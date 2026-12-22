#include "uimg.h"

#include <cfloat>
#include <cmath>
#include <cstdint>

#include <imgui_internal.h>

namespace
{
	//one place for the window titles. docking like a pro
	constexpr const char* editorTitle = "Shader Editor";
	constexpr const char* viewportTitle = "Viewport";
	constexpr const char* controleTitle = "Controls";
	constexpr const char* referenceTitle = "Reference";

	struct Row3 { const char* a; const char* b; const char* c; };

	constexpr Row3 zUniforms[] =
	{
		{"iResolution", "vec3", "Viewport, you know in xyz, x = width, y = height, z = in or out"},
		{"iTime", "float", "Seconds since the shader started. Affected by Pause, Reset"},
		{"iTimeDelta", "float", "Seconds to the last frame..."},
		{"iFrame", "int", "Frame counter"},
		{"iMouse", "vec4", "xy = mouse, z > 0 while the button is held."},
	};

	void drawTable(const char* id, const char* h1, const char* h2, const char* h3, const Row3* rows, int count)
	{
		float w1 = ImGui::CalcTextSize(h1).x;
		float w2 = ImGui::CalcTextSize(h2).x;
		for (int i = 0; i < count; i++)
		{
			w1 = fmaxf(w1, ImGui::CalcTextSize(rows[i].a).x);
			w2 = fmaxf(w2, ImGui::CalcTextSize(rows[i].b).x);
		}
		float pad = ImGui::GetStyle().CellPadding.x * 2.0f;

		if (ImGui::BeginTable(id, 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
		{
			ImGui::TableSetupColumn(h1, ImGuiTableColumnFlags_WidthFixed, w1 + pad);
			ImGui::TableSetupColumn(h2, ImGuiTableColumnFlags_WidthFixed, w2 + pad);
			ImGui::TableSetupColumn(h3, ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();

			for (int i = 0; i < count; i++)
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::TextUnformatted(rows[i].a);
				ImGui::TableSetColumnIndex(1);
				ImGui::TextUnformatted(rows[i].b);
				ImGui::TableSetColumnIndex(2);
				ImGui::TextWrapped("%s", rows[i].c);
			}
			ImGui::EndTable();
		}
	}

	//call right after ImGui::image 
	void updateMouse(AppState& state, const RenderTarget& target, ImVec2 scale)
	{
		const ImVec2 origin = ImGui::GetItemRectMin();
		const ImVec2 mouse = ImGui::GetMousePos();
		const float mx = (mouse.x - origin.x) * scale.x;
		const float my = target.h - (mouse.y - origin.y) * scale.y;

		float* m = state.mouse;
		if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(0))
		{
			state.dragging = true;
			state.sceneDirty = true;
			m[0] = mx; m[1] = my;
			m[2] = mx; m[3] = my;
		}
		else if (state.dragging && ImGui::IsMouseDown(0))
		{
			state.sceneDirty = true;
			m[0] = mx; m[1] = my;
			m[3] = -fabsf(m[3]);
		}
		else if (state.dragging)
		{
			state.dragging = false;
			state.sceneDirty = true;
			m[2] = -fabsf(m[2]);
		}
	}
}

namespace ui
{
	void buildDefaultLayout(ImGuiID dockspaceID, ImVec2 size)
	{
		ImGui::DockBuilderRemoveNode(dockspaceID);
		ImGui::DockBuilderAddNode(dockspaceID, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspaceID, size);

		ImGuiID right;
		ImGuiID left = ImGui::DockBuilderSplitNode(dockspaceID, ImGuiDir_Left, 0.5f, nullptr, &right);

		ImGuiID leftBottom;
		ImGuiID leftTop = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.4f, nullptr, &leftBottom);

		ImGui::DockBuilderDockWindow(viewportTitle, right);
		ImGui::DockBuilderDockWindow(controleTitle, leftTop);
		ImGui::DockBuilderDockWindow(referenceTitle, leftTop);
		ImGui::DockBuilderDockWindow(editorTitle, leftBottom);

		ImGui::DockBuilderFinish(dockspaceID);
	}

	void drawEditor(AppState& state)
	{
		ImGui::Begin(editorTitle);

		const float logHeight = 120.f;
		const float boxHeight = fmaxf(ImGui::GetContentRegionAvail().y - logHeight, 60.0f);
		if (ImGui::InputTextMultiline("##code", state.code, sizeof(state.code), ImVec2(-FLT_MIN, boxHeight), ImGuiInputTextFlags_AllowTabInput))
		{
			state.codeChanged = true;
		}

		ImGui::Separator();
		if (state.log.empty())
			ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Compiled OK");
		else
			ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", state.log.c_str());

		ImGui::End();
	}

	void drawViewport(AppState& state, RenderTarget& target)
	{
		ImGui::Begin(viewportTitle);

		const ImGuiIO io = ImGui::GetIO();
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		if (target.resize((int)(avail.x * io.DisplayFramebufferScale.x),
			(int)(avail.y * io.DisplayFramebufferScale.y)))
			state.sceneDirty = true;

		if (target.tex)
		{
			ImGui::Image((ImTextureID)(intptr_t)target.tex, avail, ImVec2(0, 1), ImVec2(1, 0));
			updateMouse(state, target, io.DisplayFramebufferScale);
		}

		ImGui::End();
	}

	void drawControls(AppState& state)
	{
		ImGui::Begin(controleTitle);

		ImGui::Checkbox("Pause", &state.paused);
		ImGui::SameLine();
		if (ImGui::Button("Reset"))
		{
			state.shaderTime = 0.0f;
			state.frame = 0;
			state.sceneDirty = true;
		}
		if (ImGui::Button("Reset Layout"))
			state.resetLayoutRequested = true;

		ImGui::SliderFloat("Speed", &state.speed, 0.0f, 4.0f);
		ImGui::Text("Time: %.2f s", state.shaderTime);

		const ImGuiIO& io = ImGui::GetIO();
		ImGui::Text("%.1f FPS (%.2f ms)", io.Framerate, 1000.0f / io.Framerate);

		ImGui::End();
	}

	void drawReference()
	{
		ImGui::Begin(referenceTitle);

		drawTable("uniforms", "Name", "Type", "Meaning",
			zUniforms, (int)(sizeof(zUniforms) / sizeof(zUniforms[0])));

		ImGui::Spacing();
		ImGui::TextWrapped("You only write the mainImage function. fragCoord is the pixel position"
			"(origin at the bottom-left). fragColor is the output color");

		ImGui::End();
	}
}
//#include <glad/glad.h>
//#include <cfloat>
//#include <cstdint>
//#include <cmath>
//#include <GLFW/glfw3.h>
//#include <iostream>
//#include "imgui.h"
//#include <backends/imgui_impl_glfw.h>
//#include <backends/imgui_impl_opengl3.h>
//#include <string>
//#include "imgui_internal.h"
//#include <filesystem>

//Standard CXX library
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>

//Thirdparty
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>


#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

//I am making headers
#include "config.h"
#include "shader.h"
#include "rendertarget.h"


static GLuint compileShader(GLenum type, const std::string& src, std::string& log)
{
	GLuint s = glCreateShader(type);
	const char* p = src.c_str();
	glShaderSource(s, 1, &p, nullptr);
	glCompileShader(s);

	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		char buf[2048];
		glGetShaderInfoLog(s, sizeof(buf), nullptr, buf);
		//std::cout << "Shader compile error: \n%s\n" << log << std::endl;
		log += buf;
		glDeleteShader(s);
		return 0;
	}
	return s;
}

static GLuint shaderProgram(const std::string& vertexSrc, const std::string& fragmentSrc, std::string& log)
{
	GLuint vs = compileShader(GL_VERTEX_SHADER, vertexSrc, log);
	GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentSrc, log);
	if (!vs || !fs)
	{
		if (vs) glDeleteShader(vs);
		if (fs) glDeleteShader(fs);
		return 0;
	}

	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);

	glDeleteShader(vs);
	glDeleteShader(fs);

	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		char buf[2048];
		glGetProgramInfoLog(prog, sizeof(buf), nullptr, buf);
		log += buf;
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}

struct Row3 { const char* a; const char* b; const char* c; };

static const Row3 Uniforms[] =
{
	{"iResolution", "vec3", "Viewport, you know in xyz, x = width, y = height, z = in or out"},
	{"iTime", "float", "Seconds since the shader started. Affected by Pause, Reset"},
	{"iTimeDelta", "float", "Seconds to the last frame..."},
	{"iFrame", "int", "Frame counter"},
	{"iMouse", "vec4", "xy = mouse, z > 0 while the button is held."},
};

static void drawTable(const char* id, const char* h1, const char* h2, const char* h3, const Row3* rows, int count)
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

static void drawReference()
{
	drawTable("uniforms", "Name", "Type", "Meaning", Uniforms, (int)(sizeof(Uniforms) / sizeof(Uniforms[0])));
	
	ImGui::Spacing();
	ImGui::TextWrapped("You only write in mainImage. FragCoord is the pixel position "
		"(origin at the bottom-left). fragColor is the output color");
}

static void buildDefaultLayout(ImGuiID dockspaceID, ImVec2 size)
{
	ImGui::DockBuilderRemoveNode(dockspaceID);
	ImGui::DockBuilderAddNode(dockspaceID, ImGuiDockNodeFlags_DockSpace);
	ImGui::DockBuilderSetNodeSize(dockspaceID, size);

	ImGuiID right;
	ImGuiID left = ImGui::DockBuilderSplitNode(dockspaceID, ImGuiDir_Left, 0.5f, nullptr, &right);

	ImGuiID leftBottom;
	ImGuiID leftTop = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.4f, nullptr, &leftBottom);

	ImGui::DockBuilderDockWindow("Viewport", right);
	ImGui::DockBuilderDockWindow("Controls", leftTop);
	ImGui::DockBuilderDockWindow("Reference", leftTop);
	ImGui::DockBuilderDockWindow("Shader Editor", leftBottom);

	ImGui::DockBuilderFinish(dockspaceID);

}

static std::string g_glfwError;

static void glfwErrorCallback(int code, const char* description)
{
	g_glfwError = description;
}

static void showError(const std::string& message)
{
	MessageBoxA(nullptr, message.c_str(), appName, MB_OK | MB_ICONERROR);
}

static std::string getSettingsPath()
{
	char appData[MAX_PATH];
	DWORD n = GetEnvironmentVariableA("APPDATA", appData, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return "imgui.ini";

	std::string dir = std::string(appData) + "\\" + appName;
	CreateDirectoryA(dir.c_str(), nullptr);
	return dir + "\\imgui.ini";
}

int main()
{
	float shaderTime = 0.0f;
	bool paused = false;
	float speed = 1.0f;
	int frame = 0;
	float mouse[4] = { 0, 0, 0, 0 };
	bool dragging = false;

	glfwSetErrorCallback(glfwErrorCallback);

	if (!glfwInit())
	{
		//std::cout << "Failed to init GLFW" << g_glfwError << std::endl;
		showError("Could not intialize GLFW.\n\n" + g_glfwError);
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	

	GLFWwindow* window = glfwCreateWindow(windowWidth, windowHeight, appName, nullptr, nullptr);
	if (!window)
	{
		//std::cout << "Failed to create window" << std::endl;
		showError("Could not create an OpenGL 3.3 window.\n" + g_glfwError);
		glfwTerminate();
		return -1;
	}

	glfwMakeContextCurrent(window);
	glfwSwapInterval(1);

	

	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		//std::cout << "Failed to load OpenGL functions" << std::endl;
		showError("Could not load the OpenGL functions.");
		glfwTerminate();
		return -1;
	}

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	io.FontGlobalScale = 1.2f;
	ImGui::StyleColorsDark();
	ImGui_ImplGlfw_InitForOpenGL(window, true);
	ImGui_ImplOpenGL3_Init("#version 330");

	static std::string iniPath = getSettingsPath();
	io.IniFilename = iniPath.c_str();

	
	static char code[codeBufferSize];
	std::snprintf(code, sizeof(code), "%s", zDefaultUserCode);

	std::string log;
	GLuint program = 0;
	GLint locRes = -1, locTime = -1, locDelta = -1, locFrame = -1, locMouse = -1;

	auto rebuild = [&]()
		{
			std::string fragSrc = std::string(zFragmentHeader) + code + zFragFooter;
			std::string newLog;
			GLuint newProg = shaderProgram(zVertexSource, fragSrc, newLog);
			log = newLog;
			if (newProg)
			{
				glDeleteProgram(program);
				program = newProg;
				locRes = glGetUniformLocation(program, "iResolution");
				locTime = glGetUniformLocation(program, "iTime");
				locDelta = glGetUniformLocation(program, "iTimeDelta");
				locFrame = glGetUniformLocation(program, "iFrame");
				locMouse = glGetUniformLocation(program, "iMouse");
			}
		};
	rebuild();

	GLuint vao = 0;
	glGenVertexArrays(1, &vao);

	RenderTarget target;
	std::error_code ec;
	bool buildLayout = !std::filesystem::exists(io.IniFilename, ec);

	while (!glfwWindowShouldClose(window))
	{
		glfwPollEvents();

		if (glfwGetWindowAttrib(window, GLFW_ICONIFIED))
		{
			glfwWaitEvents();
			continue;
		}

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		ImGuiID dockSpaceID = ImGui::DockSpaceOverViewport();
		if (buildLayout)
		{
			buildDefaultLayout(dockSpaceID, ImGui::GetMainViewport()->WorkSize);
			buildLayout = false;
		}
		ImGui::Begin("Shader Editor");
		


		float logHeight = 120.0f;
		ImVec2 boxSize(-FLT_MIN, ImGui::GetContentRegionAvail().y - logHeight);
		if (ImGui::InputTextMultiline("##code", code, sizeof(code), boxSize, ImGuiInputTextFlags_AllowTabInput))
		{
			rebuild();
		}

		ImGui::Separator();
		if (log.empty())
			ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Compiled OK");
		else
			ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", log.c_str());

		ImGui::End();

		//this viewport is to look at the shader we just did in real-time
		ImGui::Begin("Viewport");
		ImVec2 avail = ImGui::GetContentRegionAvail();
		target.resize((int)(avail.x * io.DisplayFramebufferScale.x),
			(int)(avail.y * io.DisplayFramebufferScale.y));
		if (target.tex)
		{
			ImGui::Image((ImTextureID)(intptr_t)target.tex, avail, ImVec2(0, 1), ImVec2(1, 0));
			
			ImVec2 p0 = ImGui::GetItemRectMin();
			ImVec2 mp = ImGui::GetMousePos();
			float mx = (mp.x - p0.x) * io.DisplayFramebufferScale.x;
			float my = target.h - (mp.y - p0.y) * io.DisplayFramebufferScale.y;

			if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(0))
			{
				dragging = true;
				mouse[0] = mx; mouse[1] = my;
				mouse[2] = mx; mouse[3] = my;
			}
			else if (dragging && ImGui::IsMouseDown(0))
			{
				mouse[0] = mx; mouse[1] = my;
				mouse[3] = -fabsf(mouse[3]);
			}
			else if (dragging)
			{
				dragging = false;
				mouse[2] = -fabsf(mouse[2]);
			}
		}

		ImGui::End();

		//this is the control window which is very small 
		ImGui::Begin("Controls");
		ImGui::Checkbox("Pause", &paused);
		ImGui::SameLine();
		if (ImGui::Button("Reset"))
		{
			shaderTime = 0.0f;
			frame = 0;
		}
		if (ImGui::Button("Reset layout"))
			buildLayout = true;
			

		ImGui::SliderFloat("Speed", &speed, 0.0f, 4.0f);
		ImGui::Text("Time: %.2f s", shaderTime);
		ImGui::Text("%.1f FPS (%.2f ms)", io.Framerate, 1000.0f / io.Framerate);
		ImGui::End();

		ImGui::Begin("Reference");
		drawReference();
		ImGui::End();

		float dt = io.DeltaTime;
		if (dt > 0.1f) dt = 0.1f;
		float shaderDt = 0.0f;
		if (!paused)
		{
			shaderDt = dt * speed;
			shaderTime += shaderDt;
			frame++;
		}

		ImGui::Render();

		//pass 1 shader -> texture
		if (program && target.fbo)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
			glViewport(0, 0, target.w, target.h);
			glUseProgram(program);
			glUniform3f(locRes, (float)target.w, (float)target.h, 1.0f);
			glUniform1f(locTime, shaderTime);
			glUniform1f(locDelta, shaderDt);
			glUniform1i(locFrame, frame);
			glUniform4f(locMouse, mouse[0], mouse[1], mouse[2], mouse[3]);
			glBindVertexArray(vao);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}

		//pass 2 ui -> window
		int w, h;
		glfwGetFramebufferSize(window, &w, &h);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(0, 0, w, h);
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		glfwSwapBuffers(window);
	}

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	target.destroy();
	glDeleteVertexArrays(1, &vao);
	glDeleteProgram(program);
	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;

}
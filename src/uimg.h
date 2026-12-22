#pragma once

#include "imgui.h"
#include "app_state.h"
#include "rendertarget.h"

namespace ui
{
	void buildDefaultLayout(ImGuiID dockspaceID, ImVec2 size);

	void drawEditor(AppState& state);
	void drawViewport(AppState& state, RenderTarget& target);
	void drawControls(AppState& state);
	void drawReference();
}
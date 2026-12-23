#pragma once

#include <string>

namespace platform
{
	//show a modal error dialog
	void showError(const std::string& message);

	//Full path of imgui.ini inside the user's settings folder
	std::string getSettingsPath();
}
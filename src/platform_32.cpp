
#include "platform_32.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "config.h"

namespace platform
{
	void showError(const std::string& message)
	{
		MessageBoxA(nullptr, message.c_str(), appName, MB_OK | MB_ICONERROR);
	}

	std::string getSettingsPath()
	{
		char appData[MAX_PATH];
		const DWORD n = GetEnvironmentVariableA("APPDATA", appData, MAX_PATH);
		if (n == 0 || n >= MAX_PATH)
			return "imgui.ini";

		const std::string dir = std::string(appData) + "\\" + appName;
		CreateDirectoryA(dir.c_str(), nullptr);
		return dir + "\\imgui.ini";
	}
}
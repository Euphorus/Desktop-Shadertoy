#pragma once

#include <string>
#include "config.h"

struct AppState
{
	//editor
	char code[codeBufferSize] = {};
	std::string log;
	bool codeChanged = false;

	//Shader time
	float shaderTime = 0.0f;
	float shaderDt = 0.0f;
	float speed = 1.0f;
	bool paused = false;
	int frame = 0;

	bool sceneDirty = true;

	//Shadertoy's iMouse, very goofy ahh
	float mouse[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	bool dragging = false;

	//layout
	bool resetLayoutRequested = false;

	void setCode(const char* text)
	{
		std::snprintf(code, sizeof(code), "%s", text);
	}

	//Advances the shader clock by one frame. realDt is in real seconds
	void advance(float realDt)
	{
		if (realDt > 0.1f) realDt = 0.1f;
		shaderDt = 0.0f;
		if (!paused)
		{
			shaderDt = realDt * speed;
			shaderTime += shaderDt;
			frame++;
		}
	}
};
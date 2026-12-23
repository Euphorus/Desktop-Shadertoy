#pragma once

#include <glad/glad.h>
#include <string>

//moving the uniforms from the main.cpp to its own stuff
struct ShaderProgram
{
	GLuint id = 0;
	GLint locResolution = -1;
	GLint locTime = -1;
	GLint locTimeDelta = -1;
	GLint locFrame = -1;
	GLint locMouse = -1;

	bool valid() const { return id != 0; }
	void use() const { glUseProgram(id); }
	void destroy();
};

//compiles and links a new program
bool rebuildShaderProgram(ShaderProgram& program, const std::string& vertexSrc, const std::string& fragmentSrc, std::string& log);

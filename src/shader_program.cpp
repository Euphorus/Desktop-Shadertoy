#include "shader_program.h"

namespace
{
	std::string shaderInfoLog(GLuint shader)
	{
		GLint length = 0;
		glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
		if (length <= 1) return {};

		std::string text(length, '\0');
		glGetShaderInfoLog(shader, length, nullptr, text.data());
		return text;
	}

	std::string programInfoLog(GLuint program)
	{
		GLint length = 0;
		glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
		if (length <= 1) return {};

		std::string text(length, '\0');
		glGetProgramInfoLog(program, length, nullptr, text.data());
		text.resize(length - 1);
		return text;
	}

	GLuint compileShader(GLenum type, const std::string& src, std::string& log)
	{
		GLuint shader = glCreateShader(type);
		const char* source = src.c_str();
		glShaderSource(shader, 1, &source, nullptr);
		glCompileShader(shader);

		GLint ok = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if (!ok)
		{
			log += shaderInfoLog(shader);
			glDeleteShader(shader);
			return 0;
		}
		return shader;
	}

	GLuint linkProgram(GLuint vs, GLuint fs, std::string& log)
	{
		GLuint program = glCreateProgram();
		glAttachShader(program, vs);
		glAttachShader(program, fs);
		glLinkProgram(program);

		glDeleteShader(vs);
		glDeleteShader(fs);

		GLint ok = 0;
		glGetProgramiv(program, GL_LINK_STATUS, &ok);
		if (!ok)
		{
			log += programInfoLog(program);
			glDeleteProgram(program);
			return 0;
		}
		return program;
	}
}

void ShaderProgram::destroy()
{
	if (id) glDeleteProgram(id);
	*this = ShaderProgram();
}

bool rebuildShaderProgram(ShaderProgram& program, const std::string& vertexSrc, const std::string& fragmentSrc, std::string& log)
{
	log.clear();

	GLuint vs = compileShader(GL_VERTEX_SHADER, vertexSrc, log);
	GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentSrc, log);
	if (!vs || !fs)
	{
		if (vs) glDeleteShader(vs);
		if (fs) glDeleteShader(fs);
		return false;
	}

	GLuint id = linkProgram(vs, fs, log);
	if (!id) return false;

	program.destroy();
	program.id = id;
	program.locResolution = glGetUniformLocation(id, "iResolution");
	program.locTime = glGetUniformLocation(id, "iTime");
	program.locTimeDelta = glGetUniformLocation(id, "iTimeDelta");
	program.locFrame = glGetUniformLocation(id, "iFrame");
	program.locMouse = glGetUniformLocation(id, "iMouse");
	return true;
}

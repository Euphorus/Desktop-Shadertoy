#pragma once

#include <glad/glad.h>
#include <iostream>

struct RenderTarget
{
	GLuint fbo = 0;
	GLuint tex = 0;
	int w = 0, h = 0;

	bool resize(int newW, int newH)
	{
		if (newW < 1 || newH < 1) return false;
		if (newW == w && newH == h) return false;
		w = newW;
		h = newH;

		if (!tex) glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		if (!fbo) glGenFramebuffers(1, &fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);

		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
			std::cout << "Framebuffer is not complete" << std::endl;

		glBindFramebuffer(GL_FRAMEBUFFER, 0);

		return true;
	}

	void destroy()
	{
		glDeleteFramebuffers(1, &fbo);
		glDeleteTextures(1, &tex);
		fbo = 0;
		tex = 0;
		w = h = 0;
	}
};
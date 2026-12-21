#include <glad/glad.h>
#include <cfloat>
#include <cstdint>
#include <cmath>
#include <GLFW/glfw3.h>
#include <iostream>
#include "imgui.h"
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <string>
#include "imgui_internal.h"
#include <filesystem>


#define NOMINMAX
#define WIN32_LEAN_AND_MEAN //what a weird way
#include <Windows.h>


static const char* vertexSource = R"(#version 330 core
void main()
{
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

static const char* fragHeader = R"(#version 330 core
uniform vec3 iResolution;
uniform float iTime;
uniform float iTimeDelta;
uniform int   iFrame;
uniform vec4  iMouse;
out vec4 FragColor;
#line 1
)";

static const char* userCode = R"(
// The MIT License
// Copyright © 2020 Inigo Quilez
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.


// Signed distance to a line segment. Tutorial on how to derive
// the formula and code: https://www.youtube.com/watch?v=PMltMdi1Wzg
//
// List of some other 2D distances:
//
//  https://www.shadertoy.com/playlist/MXdSRf
//
// and
//
//  iquilezles.org/articles/distfunctions2d

   
float sdSegment( in vec2 p, in vec2 a, in vec2 b, in float r )
{
    vec2 ba = b-a;
    vec2 pa = p-a;
    float h = clamp( dot(pa,ba)/dot(ba,ba), 0.0, 1.0 );
    return length(pa-h*ba)-r;
}

void mainImage( out vec4 fragColor, in vec2 fragCoord )
{
    // normalized pixel coordinates
	vec2 p = (2.0*fragCoord-iResolution.xy)/min(iResolution.x,iResolution.y);
    vec2 m = (2.0*iMouse.xy-iResolution.xy)/min(iResolution.x,iResolution.y);
    float px = 2.0/iResolution.y;
    
    // animation
    vec2 a = vec2(1.0,0.6)*cos( iTime*0.5 + vec2(0.0,1.00) + 0.0 );
	vec2 b = vec2(1.0,0.6)*cos( iTime*0.5 + vec2(0.0,3.00) + 1.5 );
    float r = 0.3*(0.5+0.5*cos( iTime*1.1 + 1.0 ));
    
    // shape
	float d = sdSegment( p, a, b, r );
    
    // coloring
    vec3 col = (d>0.0) ? vec3(0.9,0.6,0.3) : vec3(0.65,0.85,1.0);
	col *= 1.0 - exp2(-12.0*abs(d));
	col *= 0.8 + 0.2*cos(120.0*d);
	col = mix( col, vec3(1.0), smoothstep(1.5*px,0.0,abs(d)-0.002) );

    // probe
    if( iMouse.z>0.001 )
    {
    d = sdSegment(m, a, b, r );
    float f = min( abs(length(p-m)-abs(d))-0.0025, length(p-m)-0.015 );
    col = mix(col, vec3(1.0,1.0,0.0), smoothstep(1.5*px, 0.0, f));
    }
    
	fragColor = vec4(col,1.0);
}
)";

static const char* fragFooter = R"(
void main()
{
	vec4 col = vec4(0.0, 0.0, 0.0, 1.0);
	mainImage(col, gl_FragCoord.xy);
	FragColor = vec4(col.rgb, 1.0);
}
)";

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

struct RenderTarget
{
	GLuint fbo = 0;
	GLuint tex = 0;
	int w = 0, h = 0;

	void resize(int newW, int newH)
	{
		if (newW < 1 || newH < 1) return;
		if (newW == w && newH == h) return;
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
			std::cout << "FrameBuffer is not complete" << std::endl;

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}
};

struct Row3 { const char* a; const char* b; const char* c; };

static const Row3 Uniforms[] =
{
	{"iResolution", "vec3", "Viewport, you know in xyz, x = width, y = height, z = in or out"},
	{"iTime", "float", "Seconds since the shader started. Affected by Pause, Reset"},
	{"iTimeDelta", "float", "Seconds to the last frame..."},
	{"iFrame", "int", "Frame counter"},
	{"iMouse", "vec4", "xy = mouse, z > 0 while the button is held."},
};

static const Row3 Functions[] =
{
	{ "step",       "step(edge, x)",         "0 if x < edge, otherwise 1. A hard cut-off." },
	{ "smoothstep", "smoothstep(e0, e1, x)", "0 below e0, 1 above e1, a smooth S-curve in between. Use it for soft edges." },
	{ "mix",        "mix(a, b, t)",          "Blend: a*(1-t) + b*t. t = 0 gives a, t = 1 gives b. Works on vectors too." },
	{ "fract",      "fract(x)",              "Fractional part, x - floor(x). Repeats 0 to 1, so it is good for tiling and loops." },
	{ "mod",        "mod(x, y)",             "Remainder after dividing by y. Like fract with a custom period." },
	{ "clamp",      "clamp(x, lo, hi)",      "Limits x to the range [lo, hi]." },
	{ "length",     "length(v)",             "Size of a vector. For a position, the distance from the origin." },
	{ "distance",   "distance(a, b)",        "Distance between two points. Same as length(a - b)." },
	{ "dot",        "dot(a, b)",             "Dot product: how aligned two vectors are. dot(v, v) is length squared." },
	{ "normalize",  "normalize(v)",          "Same direction, length 1." },
	{ "sin / cos",  "sin(x), cos(x)",        "Waves between -1 and 1, repeating every 2*pi (about 6.28). Remap with 0.5 + 0.5 * sin(x)." },
	{ "atan",       "atan(y, x)",            "Angle of a point, from -pi to pi. Used for polar coordinates and spirals." },
	{ "abs",        "abs(x)",                "Absolute value. abs(p) mirrors space across the axes." },
	{ "pow",        "pow(x, y)",             "x to the power y. x must not be negative." },
	{ "min / max",  "min(a, b), max(a, b)",  "Smaller or larger of two values, per component for vectors." },
};

struct Snippet { const char* title; const char* desc; const char* code; };

static const Snippet kSnippets[] =
{
	{ "Centered, aspect-correct coordinates",
	  "Origin at the screen center, y from -0.5 to 0.5, same scale on both axes so circles stay round.",
	  "vec2 p = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;" },

	{ "0 to 1 coordinates",
	  "Simple uv. x and y each run from 0 to 1, so shapes stretch with the window.",
	  "vec2 uv = fragCoord / iResolution.xy;" },

	{ "Remap a wave to 0..1",
	  "sin and cos give -1 to 1, but brightness and mix factors need 0 to 1.",
	  "float w = 0.5 + 0.5 * sin(iTime);" },

	{ "Rainbow palette",
	  "One cosine per color channel, each shifted, sweeps through the hues. Needs uv.",
	  "vec3 col = 0.5 + 0.5 * cos(iTime + uv.xyx + vec3(0.0, 2.0, 4.0));" },

	{ "Circle with a soft edge",
	  "Distance from the center minus the radius. Negative inside, positive outside. Needs p.",
	  "float d = length(p) - 0.25;\nfloat mask = 1.0 - smoothstep(0.0, 0.01, d);" },

	{ "Box",
	  "Signed distance to a box with half-size (0.3, 0.2). Needs p.",
	  "vec2 q = abs(p) - vec2(0.3, 0.2);\nfloat d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);" },

	{ "Rotate space",
	  "Rotates p by angle a. Do this before drawing a shape to spin it.",
	  "float a = iTime;\nmat2 rot = mat2(cos(a), -sin(a), sin(a), cos(a));\np = rot * p;" },

	{ "Repeat space (tiling)",
	  "Splits space into a 4x4 grid. Inside each cell, p runs from -0.5 to 0.5.",
	  "vec2 cell = fract(p * 4.0) - 0.5;" },

	{ "Polar coordinates",
	  "Distance and angle from the center. Good for rings, spirals and flowers.",
	  "float r = length(p);\nfloat ang = atan(p.y, p.x);" },

	{ "Mouse in centered space",
	  "Puts the mouse in the same coordinate system as p, so you can compare them.",
	  "vec2 m = (iMouse.xy - 0.5 * iResolution.xy) / iResolution.y;" },

	{ "Vignette",
	  "Darkens towards the corners. Apply to col before the final output.",
	  "col *= 1.0 - 0.6 * dot(p, p);" },

	{ "Safe division",
	  "Dividing by something that can reach 0 gives infinity. max() keeps it finite.",
	  "float k = 1.0 / max(d, 0.001);" },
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
	MessageBoxA(nullptr, message.c_str(), "MiniShaderToy", MB_OK | MB_ICONERROR);
}

static std::string getSettingsPath()
{
	char appData[MAX_PATH];
	DWORD n = GetEnvironmentVariableA("APPDATA", appData, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return "imgui.ini";

	std::string dir = std::string(appData) + "\\MiniShadertoy";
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

	

	GLFWwindow* window = glfwCreateWindow(1280, 720, "MiniShaderToy", nullptr, nullptr);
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
		return -1;
	}

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	ImGui::StyleColorsDark();
	ImGui_ImplGlfw_InitForOpenGL(window, true);
	ImGui_ImplOpenGL3_Init("#version 330");

	static std::string iniPath = getSettingsPath();
	io.IniFilename = iniPath.c_str();

	
	static char code[1 << 16];
	std::snprintf(code, sizeof(code), "%s", userCode);

	std::string log;
	GLuint program = 0;
	GLint locRes = -1, locTime = -1, locDelta = -1, locFrame = -1, locMouse = -1;

	auto rebuild = [&]()
		{
			std::string fragSrc = std::string(fragHeader) + code + fragFooter;
			std::string newLog;
			GLuint newProg = shaderProgram(vertexSource, fragSrc, newLog);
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
	bool buildLayout = !std::filesystem::exists(io.IniFilename);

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
		io.FontGlobalScale = 1.2f;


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

		ImGui::Begin("References");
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
		glClearColor(0.1f, 0.1f, 0.1f, 0.1f);
		glClear(GL_COLOR_BUFFER_BIT);
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		glfwSwapBuffers(window);
	}

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	glDeleteFramebuffers(1, &target.fbo);
	glDeleteTextures(1, &target.tex);
	glDeleteVertexArrays(1, &vao);
	glDeleteProgram(program);
	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;

}
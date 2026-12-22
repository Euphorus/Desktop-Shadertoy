//Standard CXX library
#include <filesystem>
#include <string>

//Thirdparty
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

//I am making headers
#include "config.h"
#include "app_state.h"
#include "shader.h"
#include "rendertarget.h"
#include "shader_program.h"
#include "uimg.h"
#include "platform_32.h"


namespace
{
	static std::string g_glfwError;

	static void glfwErrorCallback(int code, const char* description)
	{
		g_glfwError = description;
	}

	GLFWwindow* createWindow()
	{
		glfwSetErrorCallback(glfwErrorCallback);

		if (!glfwInit())
		{
			//std::cout << "Failed to init GLFW" << g_glfwError << std::endl;
			platform::showError("Could not intialize GLFW.\n\n" + g_glfwError);
			return nullptr;
		}

		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);



		GLFWwindow* window = glfwCreateWindow(windowWidth, windowHeight, appName, nullptr, nullptr);
		if (!window)
		{
			//std::cout << "Failed to create window" << std::endl;
			platform::showError("Could not create an OpenGL 3.3 window.\n" + g_glfwError);
			glfwTerminate();
			return nullptr;
		}

		glfwMakeContextCurrent(window);
		glfwSwapInterval(1);



		if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
		{
			//std::cout << "Failed to load OpenGL functions" << std::endl;
			platform::showError("Could not load the OpenGL functions.");
			glfwTerminate();
			return nullptr;
		}

		return window;
	}

	//iniPath for the ImGui to do this thing
	void initImGui(GLFWwindow* window, const std::string& iniPath)
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();

		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.FontGlobalScale = 1.2f;
		io.IniFilename = iniPath.c_str();

		ImGui::StyleColorsDark();
		ImGui_ImplGlfw_InitForOpenGL(window, true);
		ImGui_ImplOpenGL3_Init("#version 330");

	}

	//This is the Pass 1 to run user's shader (which was in the glfwInit part)
	static void renderShaderPass(const ShaderProgram& program, const RenderTarget& target, const AppState& state, GLuint vao)
	{
		if (!program.valid() || !target.fbo) return;

		glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
		glViewport(0, 0, target.w, target.h);
		program.use();

		glUniform3f(program.locResolution, (float)target.w, (float)target.h, 1.0f);
		glUniform1f(program.locTime, state.shaderTime);
		glUniform1f(program.locTimeDelta, state.shaderDt);
		glUniform1i(program.locFrame, state.frame);
		glUniform4f(program.locMouse, state.mouse[0], state.mouse[1], state.mouse[2], state.mouse[3]);
		glBindVertexArray(vao);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	//This is the Pass 2 rendering UI
	static void renderUIPass(GLFWwindow* window)
	{
		int w, h;
		glfwGetFramebufferSize(window, &w, &h);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(0, 0, w, h);
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	}
}




int main()
{
	GLFWwindow* window = createWindow();
	if (!window) return -1;
	

	const std::string iniPath = platform::getSettingsPath();
	initImGui(window, iniPath);
	ImGuiIO& io = ImGui::GetIO();

	//Application state and GPU objects
	AppState state;
	state.setCode(zDefaultUserCode);

	ShaderProgram program;
	RenderTarget target;

	GLuint vao = 0;
	glGenVertexArrays(1, &vao);

	auto rebuild = [&]()
		{
			const std::string fragSrc = std::string(zFragmentHeader) + state.code + zFragFooter;
			if (rebuildShaderProgram(program, zVertexSource, fragSrc, state.log))
				state.sceneDirty = true;
		};
	rebuild();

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
		
		const ImGuiID dockspaceID = ImGui::DockSpaceOverViewport();
		if (buildLayout || state.resetLayoutRequested)
		{
			ui::buildDefaultLayout(dockspaceID, ImGui::GetMainViewport()->WorkSize);
			buildLayout = false;
			state.resetLayoutRequested = false;
		}

		ui::drawEditor(state);
		ui::drawViewport(state, target);
		ui::drawControls(state);
		ui::drawReference();

		if (state.codeChanged)
		{
			rebuild();
			state.codeChanged = false;
		}

		state.advance(io.DeltaTime);

		ImGui::Render();
		if(!state.paused || state.sceneDirty)
			renderShaderPass(program, target, state, vao);
		state.sceneDirty = false;
		renderUIPass(window);
		glfwSwapBuffers(window);
	}

	//Shutdown
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();

	target.destroy();
	program.destroy();
	glDeleteVertexArrays(1, &vao);

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}
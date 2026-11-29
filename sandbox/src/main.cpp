#include <exception>
#include <memory>

#include <wcore/log.hpp>
#include <wcore/version.hpp>

#include <wgfx/version.hpp>
#include <wgfx/renderer.hpp>

#include <GLFW/glfw3.h>

#include "window.hpp"

static void on_glfw_error(int code,
	const char* description)
{
	WCORE_ERROR("GLFW error {}: {}",
		code, description);
}

int main()
{
	wcore::log::init();

	WCORE_INFO("wgfx v{} sandbox running! Using wcore v{}",
		wgfx::CurrentVersionString,
		wcore::CurrentVersionString);

	// Setup GLFW //
	glfwSetErrorCallback(on_glfw_error);

	if (glfwInit() != GLFW_TRUE)
	{
		WCORE_CRITICAL("failed to initialize GLFW");
		return 1;
	}

	// No graphics API
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

	GLFWwindow* window{ glfwCreateWindow(
		1280, 720, "wgfx sandbox", nullptr, nullptr) };
	if (window == nullptr)
	{
		WCORE_CRITICAL("failed to create GLFW window");
		glfwTerminate();
		return 1;
	}

	// Setup Renderer //
	std::unique_ptr<wgfx::Renderer> renderer;
	try
	{
		wgfx::RendererDesc desc;
		desc.appName = "wgfx sandbox";
		renderer = wgfx::Renderer::create(
			desc, native_win_from_glfw(window));
	}
	catch (const std::exception& ex)
	{
		WCORE_CRITICAL(
			"failed to create renderer: {}", ex.what());
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}

	// Game Loop //
	while (glfwWindowShouldClose(window) == GLFW_FALSE)
	{
		glfwPollEvents();
		renderer->render({});
	}

	// Cleanup //
	renderer.reset();

	glfwDestroyWindow(window);
	glfwTerminate();
}
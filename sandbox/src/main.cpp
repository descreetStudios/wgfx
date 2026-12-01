#include <exception>
#include <memory>
#include <vector>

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

static void on_framebuffer_size(GLFWwindow* window,
	int width, int height)
{
	auto* renderer = static_cast<wgfx::Renderer*>(
		glfwGetWindowUserPointer(window));

	if (renderer != nullptr)
	{
		renderer->resize(
			static_cast<unsigned>(width),
			static_cast<unsigned>(height));
	}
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
		desc.clearColor = { 0.6f, 0.0f, 0.6f, 1.0f };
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

	glfwSetWindowUserPointer(window, renderer.get());
	glfwSetFramebufferSizeCallback(window, on_framebuffer_size);

	// Setup Resources //
	const std::vector<wgfx::Vertex> vertices{
		{ { -0.5f, -0.5f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 0.0f, 0.0f } },
		{ { 0.5f, -0.5f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 1.0f, 0.0f } },
		{ { -0.5f,  0.5f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 0.0f, 1.0f } },
		{ { 0.5f,  0.5f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 1.0f, 1.0f } }
	};
	const std::vector<u32> indices{ 0, 1, 2, 2, 1, 3 };

	const wgfx::MeshHandle mesh{
		renderer->create_mesh({ vertices, indices }) };
	const wgfx::MaterialHandle material{
		renderer->create_material({}) };

	std::vector<wgfx::RenderItem> items{
		{ mesh, material, glm::mat4{ 1.0f } }
	};

	// Game Loop //
	while (glfwWindowShouldClose(window) == GLFW_FALSE)
	{
		glfwPollEvents();
		// Don't spin CPU to 100%.
		glfwWaitEventsTimeout(1.0 / 60.0);

		wgfx::RenderFrame frame;
		frame.items = items;
		renderer->render(frame);
	}

	// Cleanup //
	glfwSetWindowUserPointer(window, nullptr);
	renderer.reset();

	glfwDestroyWindow(window);
	glfwTerminate();
}
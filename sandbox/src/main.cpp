#include <exception>
#include <memory>
#include <vector>

#include <wcore/log.hpp>
#include <wcore/version.hpp>

#include <wgfx/version.hpp>
#include <wgfx/renderer.hpp>

#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>

#include "window.hpp"

namespace
{
	void append_face(
		std::vector<wgfx::Vertex>& vertices,
		std::vector<u32>& indices,
		const glm::vec3& a, const glm::vec3& b,
		const glm::vec3& c, const glm::vec3& d,
		const glm::vec3& normal)
	{
		const u32 base{ static_cast<u32>(vertices.size()) };

		vertices.push_back({ a, normal, { 0.0f, 0.0f } });
		vertices.push_back({ b, normal, { 1.0f, 0.0f } });
		vertices.push_back({ c, normal, { 1.0f, 1.0f } });
		vertices.push_back({ d, normal, { 0.0f, 1.0f } });

		indices.insert(indices.end(), {
			base, base + 1, base + 2,
			base, base + 2, base + 3 });
	}
} // namespace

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
	std::vector<wgfx::Vertex> vertices;
	std::vector<u32> indices;
	vertices.reserve(24);
	indices.reserve(36);

	append_face(vertices, indices,
		{ -0.5f, -0.5f,  0.5f }, {  0.5f, -0.5f,  0.5f },
		{  0.5f,  0.5f,  0.5f }, { -0.5f,  0.5f,  0.5f },
		{  0.0f,  0.0f,  1.0f });
	append_face(vertices, indices,
		{  0.5f, -0.5f, -0.5f }, { -0.5f, -0.5f, -0.5f },
		{ -0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f, -0.5f },
		{  0.0f,  0.0f, -1.0f });
	append_face(vertices, indices,
		{  0.5f, -0.5f,  0.5f }, {  0.5f, -0.5f, -0.5f },
		{  0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f,  0.5f },
		{  1.0f,  0.0f,  0.0f });
	append_face(vertices, indices,
		{ -0.5f, -0.5f, -0.5f }, { -0.5f, -0.5f,  0.5f },
		{ -0.5f,  0.5f,  0.5f }, { -0.5f,  0.5f, -0.5f },
		{ -1.0f,  0.0f,  0.0f });
	append_face(vertices, indices,
		{  0.5f,  0.5f, -0.5f }, { -0.5f,  0.5f, -0.5f },
		{ -0.5f,  0.5f,  0.5f }, {  0.5f,  0.5f,  0.5f },
		{  0.0f,  1.0f,  0.0f });
	append_face(vertices, indices,
		{ -0.5f, -0.5f, -0.5f }, {  0.5f, -0.5f, -0.5f },
		{  0.5f, -0.5f,  0.5f }, { -0.5f, -0.5f,  0.5f },
		{  0.0f, -1.0f,  0.0f });

	const wgfx::MeshHandle mesh{
		renderer->create_mesh({ vertices, indices }) };
	const wgfx::MaterialHandle material{
		renderer->create_material({}) };

	const glm::vec3 eye{ 0.0f, 0.0f, 3.0f };
	const glm::vec3 target{ 0.0f };
	const glm::vec3 up{ 0.0f, 1.0f, 0.0f };

	std::vector<wgfx::RenderItem> items{
		{ mesh, material, glm::mat4{ 1.0f } }
	};

	wgfx::RenderFrame frame;
	frame.camera.position = eye;
	frame.items = items;

	// Game Loop //
	while (glfwWindowShouldClose(window) == GLFW_FALSE)
	{
		glfwPollEvents();

		if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
		{
			glfwWaitEvents();
			continue;
		}

		const float time{ static_cast<float>(glfwGetTime()) };

		items[0].model =
			glm::rotate(glm::mat4{ 1.0f }, time,
				glm::vec3{ 0.0f, 1.0f, 0.0f }) *
			glm::rotate(glm::mat4{ 1.0f }, time * 0.5f,
				glm::vec3{ 1.0f, 0.0f, 0.0f });

		int width{ 0 };
		int height{ 0 };
		glfwGetFramebufferSize(window, &width, &height);

		const float aspect{ height > 0 ?
			static_cast<float>(width) / static_cast<float>(height) :
			1.0f };

		frame.camera.view = glm::lookAt(eye, target, up);
		frame.camera.projection = glm::perspective(
			glm::radians(60.0f), aspect, 0.1f, 100.0f);
		renderer->render(frame);
	}

	// Cleanup //
	glfwSetWindowUserPointer(window, nullptr);
	renderer.reset();

	glfwDestroyWindow(window);
	glfwTerminate();
}
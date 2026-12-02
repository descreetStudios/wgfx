#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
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
#include "scene.hpp"

namespace
{
	struct AppState
	{
		wgfx::Renderer* renderer{ nullptr };
		float fov{ 60.0f };
		bool mouseLocked{ true };
		bool resetMouse{ false };
	};

	void append_face(
		std::vector<wgfx::Vertex>& vertices,
		std::vector<u32>& indices,
		const glm::vec3& a, const glm::vec3& b,
		const glm::vec3& c, const glm::vec3& d,
		const glm::vec3& normal)
	{
		const u32 base{ static_cast<u32>(vertices.size()) };
		constexpr float UvInset{ 0.5f / 64.0f };

		vertices.push_back({ a, normal, { UvInset, UvInset } });
		vertices.push_back({ b, normal,
			{ 1.0f - UvInset, UvInset } });
		vertices.push_back({ c, normal,
			{ 1.0f - UvInset, 1.0f - UvInset } });
		vertices.push_back({ d, normal,
			{ UvInset, 1.0f - UvInset } });

		indices.insert(indices.end(), {
			base, base + 1, base + 2,
			base, base + 2, base + 3 });
	}

	std::vector<u8> make_checker(unsigned size, unsigned cells)
	{
		std::vector<u8> pixels(
			static_cast<std::size_t>(size) * size * 4u);

		for (unsigned y{ 0 }; y < size; ++y)
		{
			for (unsigned x{ 0 }; x < size; ++x)
			{
				const bool light{
					((x * cells / size) + (y * cells / size)) % 2 == 0 };
				const u8 value{ static_cast<u8>(light ? 210 : 70) };
				const std::size_t i{
					(static_cast<std::size_t>(y) * size + x) * 4u };

				pixels[i + 0] = value;
				pixels[i + 1] = value;
				pixels[i + 2] = value;
				pixels[i + 3] = 255;
			}
		}

		return pixels;
	}

	u8 to_byte(float value)
	{
		return static_cast<u8>(
			std::clamp(value, 0.0f, 255.0f));
	}

	std::vector<u8> make_gradient(unsigned size)
	{
		std::vector<u8> pixels(
			static_cast<std::size_t>(size) * size * 4u);

		for (unsigned y{ 0 }; y < size; ++y)
		{
			for (unsigned x{ 0 }; x < size; ++x)
			{
				const float u{
					static_cast<float>(x) /
					static_cast<float>(size - 1) };
				const float v{
					static_cast<float>(y) /
					static_cast<float>(size - 1) };
				const std::size_t i{
					(static_cast<std::size_t>(y) * size + x) * 4u };

				pixels[i + 0] = to_byte(
					(1.0f - u) * 240.0f + u * 40.0f);
				pixels[i + 1] = to_byte(
					80.0f + v * 140.0f);
				pixels[i + 2] = to_byte(
					u * 220.0f + 20.0f);
				pixels[i + 3] = 255;
			}
		}

		return pixels;
	}

	wgfx::MaterialHandle make_material(
		wgfx::Renderer& renderer, glm::vec4 color,
		float metallic, float roughness,
		wgfx::TextureHandle texture = {})
	{
		wgfx::MaterialDesc desc;
		desc.baseColor = color;
		desc.metallic = metallic;
		desc.roughness = roughness;
		desc.baseColorTexture = texture;
		return renderer.create_material(desc);
	}
} // namespace

static void on_glfw_error(int code, const char* description)
{
	WCORE_ERROR("GLFW error {}: {}", code, description);
}

static void on_framebuffer_size(
	GLFWwindow* window, int width, int height)
{
	auto* state = static_cast<AppState*>(
		glfwGetWindowUserPointer(window));

	if (state != nullptr && state->renderer != nullptr)
	{
		state->renderer->resize(
			static_cast<unsigned>(width),
			static_cast<unsigned>(height));
	}
}

static void on_scroll(
	GLFWwindow* window, double, double yoffset)
{
	auto* state = static_cast<AppState*>(
		glfwGetWindowUserPointer(window));

	if (state != nullptr)
	{
		state->fov = glm::clamp(
			state->fov - static_cast<float>(yoffset) * 2.0f,
			30.0f, 90.0f);
	}
}

static void on_mouse_button(
	GLFWwindow* window, int button, int action, int)
{
	if (button != GLFW_MOUSE_BUTTON_RIGHT ||
		action != GLFW_PRESS)
	{
		return;
	}

	auto* state = static_cast<AppState*>(
		glfwGetWindowUserPointer(window));
	if (state == nullptr)
		return;

	state->mouseLocked = !state->mouseLocked;
	state->resetMouse = state->mouseLocked;

	glfwSetInputMode(window, GLFW_CURSOR,
		state->mouseLocked
			? GLFW_CURSOR_DISABLED
			: GLFW_CURSOR_NORMAL);
}

int main()
{
	wcore::log::init();

	WCORE_INFO("wgfx v{} sandbox running! Using wcore v{}",
		wgfx::CurrentVersionString,
		wcore::CurrentVersionString);

	glfwSetErrorCallback(on_glfw_error);

	if (glfwInit() != GLFW_TRUE)
	{
		WCORE_CRITICAL("failed to initialize GLFW");
		return 1;
	}

	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

	GLFWwindow* window{ glfwCreateWindow(
		1280, 720, "wgfx sandbox", nullptr, nullptr) };
	if (window == nullptr)
	{
		WCORE_CRITICAL("failed to create GLFW window");
		glfwTerminate();
		return 1;
	}

	std::unique_ptr<wgfx::Renderer> renderer;
	try
	{
		wgfx::RendererDesc desc;
		desc.appName = "wgfx sandbox";
		desc.clearColor = { 0.04f, 0.05f, 0.08f, 1.0f };
#if !defined(WGFX_DEBUG)
		desc.enableValidation = false;
#endif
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

	AppState state;
	state.renderer = renderer.get();

	glfwSetWindowUserPointer(window, &state);
	glfwSetFramebufferSizeCallback(window, on_framebuffer_size);
	glfwSetScrollCallback(window, on_scroll);
	glfwSetMouseButtonCallback(window, on_mouse_button);
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

	// Scene //
	const std::vector<u8> checkerPixels{ make_checker(1024, 8) };
	const std::vector<u8> gradientPixels{ make_gradient(64) };

	const wgfx::TextureHandle checkerTexture{
		renderer->create_texture(
			{ 1024, 1024, checkerPixels }) };
	const wgfx::TextureHandle gradientTexture{
		renderer->create_texture(
			{ 64, 64, gradientPixels }) };

	const wgfx::MaterialHandle groundMaterial{ make_material(
		*renderer, { 0.85f, 0.87f, 0.92f, 1.0f },
		0.0f, 0.95f, checkerTexture) };
	const wgfx::MaterialHandle redMaterial{ make_material(
		*renderer, { 0.85f, 0.18f, 0.18f, 1.0f },
		0.1f, 0.35f, checkerTexture) };
	const wgfx::MaterialHandle greenMaterial{ make_material(
		*renderer, { 0.2f, 0.75f, 0.3f, 1.0f },
		0.1f, 0.45f, checkerTexture) };
	const wgfx::MaterialHandle blueMaterial{ make_material(
		*renderer, { 0.2f, 0.4f, 0.9f, 1.0f },
		0.2f, 0.3f, checkerTexture) };
	const wgfx::MaterialHandle goldMaterial{ make_material(
		*renderer, { 0.95f, 0.72f, 0.2f, 1.0f },
		0.9f, 0.25f) };
	const wgfx::MaterialHandle gradientMaterial{ make_material(
		*renderer, { 1.0f, 1.0f, 1.0f, 1.0f },
		0.0f, 0.6f, gradientTexture) };

	std::vector<wgfx::Vertex> cubeVertices;
	std::vector<u32> cubeIndices;
	cubeVertices.reserve(24);
	cubeIndices.reserve(36);

	append_face(cubeVertices, cubeIndices,
		{ -0.5f, -0.5f,  0.5f }, {  0.5f, -0.5f,  0.5f },
		{  0.5f,  0.5f,  0.5f }, { -0.5f,  0.5f,  0.5f },
		{  0.0f,  0.0f,  1.0f });
	append_face(cubeVertices, cubeIndices,
		{  0.5f, -0.5f, -0.5f }, { -0.5f, -0.5f, -0.5f },
		{ -0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f, -0.5f },
		{  0.0f,  0.0f, -1.0f });
	append_face(cubeVertices, cubeIndices,
		{  0.5f, -0.5f,  0.5f }, {  0.5f, -0.5f, -0.5f },
		{  0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f,  0.5f },
		{  1.0f,  0.0f,  0.0f });
	append_face(cubeVertices, cubeIndices,
		{ -0.5f, -0.5f, -0.5f }, { -0.5f, -0.5f,  0.5f },
		{ -0.5f,  0.5f,  0.5f }, { -0.5f,  0.5f, -0.5f },
		{ -1.0f,  0.0f,  0.0f });
	append_face(cubeVertices, cubeIndices,
		{  0.5f,  0.5f, -0.5f }, { -0.5f,  0.5f, -0.5f },
		{ -0.5f,  0.5f,  0.5f }, {  0.5f,  0.5f,  0.5f },
		{  0.0f,  1.0f,  0.0f });
	append_face(cubeVertices, cubeIndices,
		{ -0.5f, -0.5f, -0.5f }, {  0.5f, -0.5f, -0.5f },
		{  0.5f, -0.5f,  0.5f }, { -0.5f, -0.5f,  0.5f },
		{  0.0f, -1.0f,  0.0f });

	const float half{ 12.0f };
	const std::vector<wgfx::Vertex> planeVertices{
		{ { -half, 0.0f, -half }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f } },
		{ {  half, 0.0f, -half }, { 0.0f, 1.0f, 0.0f }, { 12.0f, 0.0f } },
		{ {  half, 0.0f,  half }, { 0.0f, 1.0f, 0.0f }, { 12.0f, 12.0f } },
		{ { -half, 0.0f,  half }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 12.0f } }
	};
	const std::vector<u32> planeIndices{ 0, 1, 2, 0, 2, 3 };

	const wgfx::MeshHandle cubeMesh{
		renderer->create_mesh({ cubeVertices, cubeIndices }) };
	const wgfx::MeshHandle planeMesh{
		renderer->create_mesh({ planeVertices, planeIndices }) };

	Scene scene;
	scene.root.children.push_back(Node{
		glm::translate(glm::mat4{ 1.0f },
			glm::vec3{ 0.0f, -0.5f, 0.0f }),
		{},
		planeMesh,
		groundMaterial });

	struct CubePlacement
	{
		glm::vec3 position;
		float angle;
		wgfx::MaterialHandle material;
	};

	const CubePlacement placements[]{
		{ { -3.0f, 0.0f, -2.0f }, 0.2f, redMaterial },
		{ {  0.0f, 0.0f, -3.5f }, 0.8f, greenMaterial },
		{ {  3.0f, 0.0f, -2.0f }, 1.4f, blueMaterial },
		{ { -1.6f, 0.0f,  1.0f }, 2.0f, goldMaterial },
		{ {  1.6f, 0.0f,  1.0f }, 2.6f, gradientMaterial }
	};

	for (const CubePlacement& placement : placements)
	{
		glm::mat4 model{ glm::translate(
			glm::mat4{ 1.0f }, placement.position) };
		model = glm::rotate(model, placement.angle,
			glm::vec3{ 0.0f, 1.0f, 0.0f });

		scene.root.children.push_back(Node{
			model, {}, cubeMesh, placement.material });
	}

	std::vector<wgfx::RenderItem> items;

	// Camera //
	glm::vec3 cameraPosition{ 0.0f, 2.5f, 7.0f };
	float yaw{ -90.0f };
	float pitch{ -15.0f };

	float lastTime{ static_cast<float>(glfwGetTime()) };
	double lastX{ 0.0 };
	double lastY{ 0.0 };
	bool firstMouse{ true };

	wgfx::RenderFrame frame;

	while (glfwWindowShouldClose(window) == GLFW_FALSE)
	{
		glfwPollEvents();

		if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
			glfwSetWindowShouldClose(window, GLFW_TRUE);

		if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
		{
			glfwWaitEvents();
			continue;
		}

		const float now{ static_cast<float>(glfwGetTime()) };
		const float delta{ glm::clamp(
			now - lastTime, 0.0f, 0.1f) };
		lastTime = now;

		if (state.resetMouse)
		{
			firstMouse = true;
			state.resetMouse = false;
		}

		float dx{ 0.0f };
		float dy{ 0.0f };

		if (state.mouseLocked)
		{
			double mouseX{ 0.0 };
			double mouseY{ 0.0 };
			glfwGetCursorPos(window, &mouseX, &mouseY);

			if (firstMouse)
			{
				lastX = mouseX;
				lastY = mouseY;
				firstMouse = false;
			}

			dx = static_cast<float>(mouseX - lastX);
			dy = static_cast<float>(lastY - mouseY);
			lastX = mouseX;
			lastY = mouseY;
		}

		constexpr float Sensitivity{ 0.12f };
		yaw += dx * Sensitivity;
		pitch = glm::clamp(
			pitch + dy * Sensitivity, -89.0f, 89.0f);

		const float yawRadians{ glm::radians(yaw) };
		const float pitchRadians{ glm::radians(pitch) };
		const glm::vec3 forward{
			glm::cos(yawRadians) * glm::cos(pitchRadians),
			glm::sin(pitchRadians),
			glm::sin(yawRadians) * glm::cos(pitchRadians) };
		const glm::vec3 worldUp{ 0.0f, 1.0f, 0.0f };
		const glm::vec3 right{
			glm::normalize(glm::cross(forward, worldUp)) };

		const float speed{
			(glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS
				? 8.0f : 3.0f) * delta };

		if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
			cameraPosition += forward * speed;
		if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
			cameraPosition -= forward * speed;
		if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
			cameraPosition += right * speed;
		if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
			cameraPosition -= right * speed;
		if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
			cameraPosition += worldUp * speed;
		if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
			cameraPosition -= worldUp * speed;

		int width{ 0 };
		int height{ 0 };
		glfwGetFramebufferSize(window, &width, &height);

		const float aspect{ height > 0 ?
			static_cast<float>(width) /
				static_cast<float>(height) : 1.0f };

		frame.camera.position = cameraPosition;
		frame.camera.view = glm::lookAt(
			cameraPosition, cameraPosition + forward, worldUp);
		frame.camera.projection = glm::perspective(
			glm::radians(state.fov), aspect, 0.1f, 100.0f);

		items.clear();
		collect_render_items(scene.root, glm::mat4{ 1.0f }, items);
		frame.items = items;

		renderer->render(frame);

		static unsigned titleFrames{ 0 };
		static double titleStart{ glfwGetTime() };
		++titleFrames;

		const double titleNow{ glfwGetTime() };
		if (titleNow - titleStart >= 0.5)
		{
			char title[64]{};
			std::snprintf(title, sizeof(title),
				"wgfx sandbox - %.0f fps",
				static_cast<double>(titleFrames) /
					(titleNow - titleStart));

			glfwSetWindowTitle(window, title);
			titleFrames = 0;
			titleStart = titleNow;
		}
	}

	glfwSetWindowUserPointer(window, nullptr);
	renderer.reset();

	glfwDestroyWindow(window);
	glfwTerminate();
}

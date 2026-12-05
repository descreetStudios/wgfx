#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <utility>
#include <vector>

#include <wcore/log.hpp>
#include <wcore/version.hpp>

#include <wgfx/version.hpp>
#include <wgfx/renderer.hpp>

#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>

#include "path.hpp"
#include "window.hpp"
#include "scene.hpp"
#include "gltf_loader.hpp"

namespace
{
	struct AppState
	{
		wgfx::Renderer* renderer{ nullptr };
		float fov{ 40.0f };
		bool mouseLocked{ false };
		bool resetMouse{ false };
		bool fullscreen{ false };
		int windowedX{ 0 };
		int windowedY{ 0 };
		int windowedWidth{ 1280 };
		int windowedHeight{ 720 };
	};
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

static void toggle_fullscreen(GLFWwindow* window, AppState& state)
{
	if (!state.fullscreen)
	{
		glfwGetWindowPos(window,
			&state.windowedX, &state.windowedY);
		glfwGetWindowSize(window,
			&state.windowedWidth, &state.windowedHeight);

		GLFWmonitor* monitor{ glfwGetPrimaryMonitor() };
		const GLFWvidmode* mode{ monitor != nullptr
			? glfwGetVideoMode(monitor) : nullptr };
		if (mode == nullptr)
			return;

		glfwSetWindowMonitor(window, monitor, 0, 0,
			mode->width, mode->height, mode->refreshRate);
		state.fullscreen = true;
	}
	else
	{
		glfwSetWindowMonitor(window, nullptr,
			state.windowedX, state.windowedY,
			state.windowedWidth, state.windowedHeight,
			GLFW_DONT_CARE);
		state.fullscreen = false;
	}

	int width{ 0 };
	int height{ 0 };
	glfwGetFramebufferSize(window, &width, &height);
	if (state.renderer != nullptr)
	{
		state.renderer->resize(
			static_cast<unsigned>(width),
			static_cast<unsigned>(height));
	}
}

static void on_key(GLFWwindow* window, int key,
	int, int action, int mods)
{
	if (action != GLFW_PRESS)
		return;

	auto* state = static_cast<AppState*>(
		glfwGetWindowUserPointer(window));
	if (state == nullptr)
		return;

	const bool toggleFullscreen{ key == GLFW_KEY_F11 ||
		(key == GLFW_KEY_ENTER &&
			(mods & GLFW_MOD_ALT) != 0) };

	if (toggleFullscreen)
		toggle_fullscreen(window, *state);
	else if (key == GLFW_KEY_V && state->renderer != nullptr)
		state->renderer->set_vsync(!state->renderer->vsync());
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
	glfwSetKeyCallback(window, on_key);

	// Scene //
	if (!set_cwd_relative_to_exe()) {
		WCORE_CRITICAL(
			"failed to set working directory to: {}",
			executable_dir().string());
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}

	const std::filesystem::path ModelsPath{
		"../../../sandbox/res/models/" };

	struct ModelSpec
	{
		const char* path;
		glm::vec3 position;
		glm::vec3 rotation;
		float scale;
	};

	const std::array<ModelSpec, 6> modelSpecs{ {
		{ "Sponza/glTF/Sponza.gltf",
			{ 0.0f, 0.0f, 0.0f },
			{ 0.0f, 90.0f, 0.0f }, 6.0f },
		{ "GuitarBackpack/glTF/GuitarBackpack.gltf",
			{ -1.35f, -1.6f, -2.0f },
			{ 0.0f, 0.0f, 0.0f }, 0.5f },
		{ "DragonAttenuation/glTF/DragonAttenuation.gltf",
			{ 0.0f, -1.7f, -2.0f },
			{ 0.0f, 0.0f, 0.0f }, 0.6f },
		{ "ABeautifulGame/glTF/ABeautifulGame.gltf",
			{ 1.4f, -2.0f, -2.0f },
			{ 0.0f, 0.0f, 0.0f }, 0.5f },
		{ "DamagedHelmet/glTF/DamagedHelmet.gltf",
			{ -1.35f, -1.6f, 1.4f },
			{ 0.0f, 0.0f, 0.0f }, 0.3f },
		{ "BoomBox/glTF/BoomBox.gltf",
			{ 1.4f, -1.6f, 1.4f },
			{ 0.0f, 0.0f, 0.0f }, 0.3f } } };

	Node root;
	try
	{
		for (const ModelSpec& spec : modelSpecs)
		{
			const std::filesystem::path modelPath{
				ModelsPath / spec.path };

			Node model{ load_gltf(*renderer, modelPath.string(),
				DefaultModelSize, true) };

			Node placement;
			const glm::vec3 rotation{ glm::radians(spec.rotation) };
			placement.local =
				glm::translate(glm::mat4{ 1.0f }, spec.position) *
				glm::rotate(glm::mat4{ 1.0f }, rotation.x,
					glm::vec3{ 1.0f, 0.0f, 0.0f }) *
				glm::rotate(glm::mat4{ 1.0f }, rotation.y,
					glm::vec3{ 0.0f, 1.0f, 0.0f }) *
				glm::rotate(glm::mat4{ 1.0f }, rotation.z,
					glm::vec3{ 0.0f, 0.0f, 1.0f }) *
				glm::scale(glm::mat4{ 1.0f },
					glm::vec3{ spec.scale });
			placement.children.push_back(std::move(model));
			root.children.push_back(std::move(placement));
		}
	}
	catch (const std::exception& ex)
	{
		WCORE_CRITICAL("failed to load scene: {}", ex.what());
		glfwSetWindowUserPointer(window, nullptr);
		renderer.reset();
		glfwDestroyWindow(window);
		glfwTerminate();
		return 1;
	}

	std::vector<wgfx::RenderItem> items;

	{
		std::vector<wgfx::RenderItem> all;
		collect_render_items(root, glm::mat4{ 1.0f }, all);
		WCORE_INFO("scene has {} render items", all.size());
	}

	// Camera //
	glm::vec3 cameraPosition{ 0.0f, -1.0f, 2.0f };
	float yaw{ -90.0f };
	float pitch{ -5.0f };

	float lastTime{ static_cast<float>(glfwGetTime()) };
	double lastX{ 0.0 };
	double lastY{ 0.0 };
	bool firstMouse{ true };

	wgfx::RenderFrame frame;

	const std::array<wgfx::DirectionalLight, 1> lights{ {
		{ glm::vec3{ -0.3f, -0.5f, -1.0f },
			glm::vec3{ 1.0f }, 1.0f } } };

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
		collect_render_items(root, glm::mat4{ 1.0f }, items);
		frame.items = items;
		frame.lights = lights;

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

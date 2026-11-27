#include "window.hpp"

#if defined(_WIN32)
	#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__linux__)
	#define GLFW_EXPOSE_NATIVE_X11
	#define GLFW_EXPOSE_NATIVE_WAYLAND
#endif

#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <cstdint>

#if defined(_WIN32)
	#include <windows.h>
#endif

wgfx::NativeWindow native_win_from_glfw(GLFWwindow* window)
{
	wgfx::NativeWindow native{};

#if defined(_WIN32)
	native.system = wgfx::WindowSystem::Win32;
	native.display = GetModuleHandleW(nullptr);
	native.window = glfwGetWin32Window(window);
#elif defined(__linux__)
	if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
	{
		native.system = wgfx::WindowSystem::Wayland;
		native.display = glfwGetWaylandDisplay();
		native.window = glfwGetWaylandWindow(window);
	}
	else
	{
		native.system = wgfx::WindowSystem::Xlib;
		native.display = glfwGetX11Display();
		native.window = reinterpret_cast<void*>(
			static_cast<uintptr_t>(glfwGetX11Window(window)));
	}
#endif

	return native;
}

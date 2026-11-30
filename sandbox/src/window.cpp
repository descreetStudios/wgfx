#include "window.hpp"

// Only expose native handles for the backends CMake found on this machine.
#if defined(_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__APPLE__)
#define GLFW_EXPOSE_NATIVE_COCOA
#elif defined(__linux__)
#if defined(WGFX_USE_X11)
#define GLFW_EXPOSE_NATIVE_X11
#endif
#if defined(WGFX_USE_WAYLAND)
#define GLFW_EXPOSE_NATIVE_WAYLAND
#endif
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
#elif defined(__APPLE__)
	native.system = wgfx::WindowSystem::MacOS;
	native.window = metal_layer_from_glfw(window);
	if (native.window == nullptr)
		native.system = wgfx::WindowSystem::Unknown;
#elif defined(__linux__)
#if defined(WGFX_USE_WAYLAND)
	if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
	{
		native.system = wgfx::WindowSystem::Wayland;
		native.display = glfwGetWaylandDisplay();
		native.window = glfwGetWaylandWindow(window);
	}
#endif
#if defined(WGFX_USE_X11)
	if (native.system == wgfx::WindowSystem::Unknown)
	{
		native.system = wgfx::WindowSystem::Xlib;
		native.display = glfwGetX11Display();
		native.window = reinterpret_cast<void*>(
			static_cast<uintptr_t>(glfwGetX11Window(window)));
	}
#endif
#endif

	int width{ 0 };
	int height{ 0 };
	glfwGetFramebufferSize(window, &width, &height);
	native.width = static_cast<unsigned>(width);
	native.height = static_cast<unsigned>(height);

	return native;
}
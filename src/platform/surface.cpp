#include "surface.hpp"

#include <cstdint>

// windows.h and Xlib.h already pulled by vulkan.h
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
	#include <wayland-client.h>
#endif

namespace wgfx::platform
{
	VkResult create_surface(
		VkInstance instance,
		const NativeWindow& window,
		VkSurfaceKHR* surface) noexcept
	{
		if (surface == nullptr)
			return VK_ERROR_INITIALIZATION_FAILED;

		*surface = VK_NULL_HANDLE;

		// macOS uses a CAMetalLayer directly and has no separate display handle.
		const bool needsDisplay{
			window.system == WindowSystem::Win32 ||
			window.system == WindowSystem::Xlib ||
			window.system == WindowSystem::Wayland };

		if (window.system == WindowSystem::Unknown ||
			window.window == nullptr ||
			(needsDisplay && window.display == nullptr))
			return VK_ERROR_INITIALIZATION_FAILED;

		switch (window.system)
		{
#if defined(VK_USE_PLATFORM_WIN32_KHR)
		case WindowSystem::Win32:
		{
			VkWin32SurfaceCreateInfoKHR info{};
			info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
			info.hinstance = static_cast<HINSTANCE>(window.display);
			info.hwnd = static_cast<HWND>(window.window);
			return vkCreateWin32SurfaceKHR(
				instance, &info, nullptr, surface);
		}
#endif

#if defined(VK_USE_PLATFORM_XLIB_KHR)
		case WindowSystem::Xlib:
		{
			VkXlibSurfaceCreateInfoKHR info{};
			info.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
			info.dpy = static_cast<Display*>(window.display);
			info.window = static_cast<::Window>(
				reinterpret_cast<uintptr_t>(window.window));
			return vkCreateXlibSurfaceKHR(
				instance, &info, nullptr, surface);
		}
#endif

#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
		case WindowSystem::Wayland:
		{
			VkWaylandSurfaceCreateInfoKHR info{};
			info.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
			info.display = static_cast<wl_display*>(window.display);
			info.surface = static_cast<wl_surface*>(window.window);
			return vkCreateWaylandSurfaceKHR(
				instance, &info, nullptr, surface);
		}
#endif

#if defined(VK_USE_PLATFORM_METAL_EXT)
		case WindowSystem::MacOS:
		{
			VkMetalSurfaceCreateInfoEXT info{};
			info.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT;
			info.pLayer = window.window;
			return vkCreateMetalSurfaceEXT(
				instance, &info, nullptr, surface);
		}
#endif

		default:
			return VK_ERROR_INITIALIZATION_FAILED;
		}
	}
} // namespace wgfx::platform

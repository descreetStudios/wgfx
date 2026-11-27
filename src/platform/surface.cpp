#include "surface.hpp"

#include <cstdint>

// windows.h and Xlib.h already pulled by vulkan.h
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
	#include <wayland-client.h>
#endif

namespace wgfx::internal
{
	VkSurfaceKHR create_surface(
		VkInstance instance,
		const NativeWindow& window)
	{
		VkSurfaceKHR surface{ VK_NULL_HANDLE };
		VkResult result{ VK_ERROR_INITIALIZATION_FAILED };

		switch (window.system)
		{
#if defined(VK_USE_PLATFORM_WIN32_KHR)
		case WindowSystem::Win32:
		{
			VkWin32SurfaceCreateInfoKHR info{};
			info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
			info.hinstance = static_cast<HINSTANCE>(window.display);
			info.hwnd = static_cast<HWND>(window.window);
			result = vkCreateWin32SurfaceKHR(
				instance, &info, nullptr, &surface);
			break;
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
			result = vkCreateXlibSurfaceKHR(
				instance, &info, nullptr, &surface);
			break;
		}
#endif

#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
		case WindowSystem::Wayland:
		{
			VkWaylandSurfaceCreateInfoKHR info{};
			info.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
			info.display = static_cast<wl_display*>(window.display);
			info.surface = static_cast<wl_surface*>(window.window);
			result = vkCreateWaylandSurfaceKHR(
				instance, &info, nullptr, &surface);
			break;
		}
#endif

		default:
			return VK_NULL_HANDLE;
		}

		return result == VK_SUCCESS ? surface : VK_NULL_HANDLE;
	}
} // namespace wgfx::internal
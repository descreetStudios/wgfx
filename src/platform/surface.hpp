#pragma once

#include <wgfx/window.hpp>
#include <vulkan/vulkan.h>

namespace wgfx::platform
{
	VkSurfaceKHR create_surface(
		VkInstance instance,
		const NativeWindow& window);
} // namespace wgfx::platform
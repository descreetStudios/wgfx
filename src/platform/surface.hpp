#pragma once

#include <wgfx/window.hpp>
#include <vulkan/vulkan.h>

namespace wgfx::internal
{
	VkSurfaceKHR create_surface(
		VkInstance instance,
		const NativeWindow& window);
} // namespace wgfx::internal
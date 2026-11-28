#pragma once

#include <wgfx/window.hpp>
#include <vulkan/vulkan.h>

namespace wgfx::platform
{
	VkResult create_surface(
		VkInstance instance,
		const NativeWindow& window,
		VkSurfaceKHR* surface) noexcept;
} // namespace wgfx::platform

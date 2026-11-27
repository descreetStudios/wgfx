#pragma once

#include <string_view>

#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	std::string_view result_name(VkResult result) noexcept;

	[[noreturn]] void fail(
		VkResult result, std::string_view operation);

	PFN_vkVoidFunction instance_proc(
		VkInstance instance, const char* name) noexcept;
} // namespace wgfx::vulkan
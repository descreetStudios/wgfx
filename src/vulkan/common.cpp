#include "common.hpp"

#include <stdexcept>
#include <string>

namespace wgfx::vulkan
{
	std::string_view result_name(VkResult result) noexcept
	{
		switch (result)
		{
		case VK_SUCCESS: return "VK_SUCCESS";
		case VK_NOT_READY: return "VK_NOT_READY";
		case VK_TIMEOUT: return "VK_TIMEOUT";
		case VK_ERROR_OUT_OF_HOST_MEMORY: 
			return "VK_ERROR_OUT_OF_HOST_MEMORY";
		case VK_ERROR_OUT_OF_DEVICE_MEMORY: 
			return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
		case VK_ERROR_INITIALIZATION_FAILED: 
			return "VK_ERROR_INITIALIZATION_FAILED";
		case VK_ERROR_INCOMPATIBLE_DRIVER: 
			return "VK_ERROR_INCOMPATIBLE_DRIVER";
		case VK_ERROR_LAYER_NOT_PRESENT: 
			return "VK_ERROR_LAYER_NOT_PRESENT";
		case VK_ERROR_EXTENSION_NOT_PRESENT: 
			return "VK_ERROR_EXTENSION_NOT_PRESENT";
		case VK_ERROR_FEATURE_NOT_PRESENT: 
			return "VK_ERROR_FEATURE_NOT_PRESENT";
		default: return "UNKNOWN_VK_RESULT";
		}
	}

	[[noreturn]] void fail(
		VkResult result, std::string_view operation)
	{
		throw std::runtime_error{ 
			std::string{ operation } + " failed: " +
			std::string{ result_name(result) } };
	}

	PFN_vkVoidFunction instance_proc(
		VkInstance instance, const char* name) noexcept
	{
		return vkGetInstanceProcAddr(instance, name);
	}
} // namespace wgfx::vulkan
#include "debug_messenger.hpp"

#include <wcore/log.hpp>

#include "instance.hpp"

namespace wgfx::vulkan
{
	static VKAPI_ATTR VkBool32 VKAPI_CALL on_message(
		VkDebugUtilsMessageSeverityFlagBitsEXT severity,
		VkDebugUtilsMessageTypeFlagsEXT,
		const VkDebugUtilsMessengerCallbackDataEXT* data,
		void*)
	{
		const char* message{ data->pMessage };

		if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
			WCORE_CRITICAL("Vulkan: {}", message);
		else if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
			WCORE_WARN("Vulkan: {}", message);
		else if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT)
			WCORE_INFO("Vulkan: {}", message);
		else
			WCORE_DEBUG("Vulkan: {}", message);

		return VK_FALSE;
	}

	VkDebugUtilsMessengerCreateInfoEXT default_messenger_info() noexcept
	{
		VkDebugUtilsMessengerCreateInfoEXT info{
			VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT };

		info.messageSeverity =
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		info.messageType =
			VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		info.pfnUserCallback = &on_message;

		return info;
	}

	DebugMessenger::DebugMessenger(const Instance& instance,
		const VkDebugUtilsMessengerCreateInfoEXT& info)
		: mInstance{ instance.handle() }
	{
		if (!instance.debug_utils_enabled())
			return;

		const auto create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
			instance.proc("vkCreateDebugUtilsMessengerEXT"));
		const auto destroy = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
			instance.proc("vkDestroyDebugUtilsMessengerEXT"));

		if (!create || !destroy)
		{
			WCORE_WARN("Vulkan debug utils unavailable; skipping debug messenger");
			return;
		}
		mDestroy = destroy;

		const VkResult result{ create(mInstance, &info, nullptr, &mMessenger) };
		if (result != VK_SUCCESS)
		{
			WCORE_ERROR("failed to create Vulkan debug messenger (VkResult {})",
				static_cast<int>(result));
			mMessenger = VK_NULL_HANDLE;
		}
	}

	DebugMessenger::~DebugMessenger()
	{
		if (mMessenger != VK_NULL_HANDLE && mDestroy)
			mDestroy(mInstance, mMessenger, nullptr);
	}
} // namespace wgfx::vulkan
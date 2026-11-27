#pragma once

#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	class Instance;

	VkDebugUtilsMessengerCreateInfoEXT default_messenger_info() noexcept;

	class DebugMessenger
	{
	public:
		DebugMessenger(
			const Instance& instance,
			const VkDebugUtilsMessengerCreateInfoEXT& info);
		~DebugMessenger();

		DebugMessenger(const DebugMessenger&) = delete;
		DebugMessenger& operator=(const DebugMessenger&) = delete;

	private:
		VkInstance mInstance{ VK_NULL_HANDLE };
		VkDebugUtilsMessengerEXT mMessenger{ VK_NULL_HANDLE };
		PFN_vkDestroyDebugUtilsMessengerEXT mDestroy{ nullptr };
	};
} // namespace wgfx::vulkan
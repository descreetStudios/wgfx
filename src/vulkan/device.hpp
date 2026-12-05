#pragma once

#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	class PhysicalDevice;

	class Device
	{
	public:
		Device() = default;
		Device(const PhysicalDevice& physical,
			VkSurfaceKHR surface);
		~Device();

		Device(const Device&) = delete;
		Device& operator=(const Device&) = delete;

		VkDevice handle() const noexcept { return mDevice; }
		bool valid() const noexcept { return mDevice != VK_NULL_HANDLE; }

		VkQueue graphics_queue() const noexcept { return mGraphicsQueue; }
		VkQueue present_queue() const noexcept { return mPresentQueue; }
		bool has_present_queue() const noexcept
		{
			return mPresentQueue != VK_NULL_HANDLE;
		}

		PFN_vkWaitForPresentKHR wait_for_present() const noexcept
		{
			return mWaitForPresent;
		}

		void wait_idle() const;

	private:
		VkDevice mDevice{ VK_NULL_HANDLE };
		VkQueue mGraphicsQueue{ VK_NULL_HANDLE };
		VkQueue mPresentQueue{ VK_NULL_HANDLE };
		PFN_vkWaitForPresentKHR mWaitForPresent{ nullptr };
	};
} // namespace wgfx::vulkan
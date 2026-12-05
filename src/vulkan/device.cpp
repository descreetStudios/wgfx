#include "device.hpp"

#include <cstdint>
#include <vector>

#include <wcore/types.hpp>
#include <wcore/log.hpp>

#include "common.hpp"
#include "physical_device.hpp"

namespace wgfx::vulkan
{
	static VkDeviceQueueCreateInfo queue_create_info(
		u32 family, const float* priority)
	{
		VkDeviceQueueCreateInfo info{
			VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
		info.queueFamilyIndex = family;
		info.queueCount = 1;
		info.pQueuePriorities = priority;

		return info;
	}

	Device::Device(const PhysicalDevice& physical,
		VkSurfaceKHR surface)
	{
		if (!physical.valid())
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating a logical device from"
				"an invalid physical device");
		}

		const QueueFamilies& families{ physical.queues() };
		if (!families.graphics)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"finding a graphics queue family");
		}

		const bool wantsPresent{ surface != VK_NULL_HANDLE };

		if (wantsPresent && !families.present)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"finding a present queue family");
		}

		if (wantsPresent && !physical.has_swapchain_extension())
		{
			fail(VK_ERROR_EXTENSION_NOT_PRESENT,
				"enabling " VK_KHR_SWAPCHAIN_EXTENSION_NAME);
		}

		const float priority{ 1.0f };

		std::vector<VkDeviceQueueCreateInfo> queues;
		queues.push_back(queue_create_info(
			static_cast<u32>(*families.graphics), &priority));

		if (wantsPresent &&
			*families.present != *families.graphics)
		{
			queues.push_back(queue_create_info(
				static_cast<u32>(*families.present), &priority));
		}

		std::vector<const char*> extensions;
		if (wantsPresent)
			extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);

		if (physical.properties().apiVersion < VK_API_VERSION_1_3)
		{
			fail(VK_ERROR_FEATURE_NOT_PRESENT,
				"vulkan 1.3 for dynamic rendering");
		}

		const bool presentWaitExtensions{
			wantsPresent &&
			physical.supports_extension(
				VK_KHR_PRESENT_ID_EXTENSION_NAME) &&
			physical.supports_extension(
				VK_KHR_PRESENT_WAIT_EXTENSION_NAME) };

		VkPhysicalDevicePresentIdFeaturesKHR supportedPresentId{};
		supportedPresentId.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
		VkPhysicalDevicePresentWaitFeaturesKHR supportedPresentWait{};
		supportedPresentWait.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;

		VkPhysicalDeviceVulkan13Features supported13{};
		supported13.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

		if (presentWaitExtensions)
		{
			supportedPresentId.pNext = &supportedPresentWait;
			supported13.pNext = &supportedPresentId;
		}

		VkPhysicalDeviceFeatures2 supported{};
		supported.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		supported.pNext = &supported13;
		vkGetPhysicalDeviceFeatures2(physical.handle(), &supported);

		if (supported13.dynamicRendering != VK_TRUE)
		{
			fail(VK_ERROR_FEATURE_NOT_PRESENT,
				"dynamic rendering");
		}

		const bool usePresentWait{
			presentWaitExtensions &&
			supportedPresentId.presentId == VK_TRUE &&
			supportedPresentWait.presentWait == VK_TRUE };

		if (usePresentWait)
		{
			extensions.push_back(VK_KHR_PRESENT_ID_EXTENSION_NAME);
			extensions.push_back(
				VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
		}

		VkPhysicalDeviceVulkan13Features enabled13{};
		enabled13.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
		enabled13.dynamicRendering = VK_TRUE;

		VkPhysicalDevicePresentIdFeaturesKHR enabledPresentId{};
		enabledPresentId.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
		VkPhysicalDevicePresentWaitFeaturesKHR enabledPresentWait{};
		enabledPresentWait.sType =
			VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;

		if (usePresentWait)
		{
			enabledPresentId.presentId = VK_TRUE;
			enabledPresentWait.presentWait = VK_TRUE;
			enabledPresentId.pNext = &enabledPresentWait;
			enabled13.pNext = &enabledPresentId;
		}

		VkPhysicalDeviceFeatures2 enabled{};
		enabled.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		enabled.pNext = &enabled13;

		VkDeviceCreateInfo info{
			VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
		info.queueCreateInfoCount =
			static_cast<u32>(queues.size());
		info.pQueueCreateInfos = queues.data();
		info.enabledExtensionCount =
			static_cast<u32>(extensions.size());
		info.ppEnabledExtensionNames = extensions.data();
		info.pNext = &enabled;

		VkDevice device{ VK_NULL_HANDLE };
		const VkResult result{ vkCreateDevice(
			physical.handle(), &info, nullptr, &device) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDevice");

		if (usePresentWait)
		{
			mWaitForPresent =
				reinterpret_cast<PFN_vkWaitForPresentKHR>(
					vkGetDeviceProcAddr(
						device, "vkWaitForPresentKHR"));
		}

		VkQueue graphics{ VK_NULL_HANDLE };
		vkGetDeviceQueue(device,
			*families.graphics, 0, &graphics);

		VkQueue present{ VK_NULL_HANDLE };
		if (wantsPresent)
		{
			if (*families.present == *families.graphics)
			{
				present = graphics;
			}
			else
			{
				vkGetDeviceQueue(device,
					*families.present, 0, &present);
			}
		}

		if (graphics == VK_NULL_HANDLE ||
			(wantsPresent && present == VK_NULL_HANDLE))
		{
			vkDestroyDevice(device, nullptr);
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"retrieving device queues");
		}

		mDevice = device;
		mGraphicsQueue = graphics;
		mPresentQueue = present;

		WCORE_INFO(
			"Vulkan logical device created (graphics family: {}, "
			"present family: {}, swapchain: {}, "
			"dynamic rendering: true, present wait: {})",
			*families.graphics,
			families.present
			? static_cast<int>(*families.present) : -1,
			wantsPresent, mWaitForPresent != nullptr);
	}

	Device::~Device()
	{
		if (mDevice != VK_NULL_HANDLE)
		{
			vkDeviceWaitIdle(mDevice);
			vkDestroyDevice(mDevice, nullptr);
		}
	}

	void Device::wait_idle() const
	{
		if (mDevice == VK_NULL_HANDLE)
			return;

		const VkResult result{ vkDeviceWaitIdle(mDevice) };
		if (result != VK_SUCCESS)
			fail(result, "vkDeviceWaitIdle");
	}
} // namespace wgfx::vulkan
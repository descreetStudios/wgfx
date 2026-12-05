#include "physical_device.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include <wcore/types.hpp>
#include <wcore/log.hpp>

#include "common.hpp"
#include "instance.hpp"

namespace wgfx::vulkan
{
	static constexpr const char* SwapchainExtensionName{
		VK_KHR_SWAPCHAIN_EXTENSION_NAME };

	std::string_view device_type_name(
		VkPhysicalDeviceType type) noexcept
	{
		switch (type)
		{
		case VK_PHYSICAL_DEVICE_TYPE_OTHER:
			return "other";
		case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
			return "integrated GPU";
		case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
			return "discrete GPU";
		case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
			return "virtual GPU";
		case VK_PHYSICAL_DEVICE_TYPE_CPU:
			return "CPU";
		default: return "unknown";
		}
	}

	static std::vector<VkPhysicalDevice>
		enumerate_devices(VkInstance instance)
	{
		unsigned count{};
		if (vkEnumeratePhysicalDevices(
			instance, &count, nullptr) != VK_SUCCESS
			|| count == 0)
		{
			return {};
		}

		std::vector<VkPhysicalDevice> devices(count);
		if (vkEnumeratePhysicalDevices(
			instance, &count, devices.data()) != VK_SUCCESS)
		{
			return {};
		}

		devices.resize(count);
		return devices;
	}

	static bool has_extension(
		VkPhysicalDevice device, std::string_view name)
	{
		unsigned count{};
		if (vkEnumerateDeviceExtensionProperties(
			device, nullptr, &count, nullptr) != VK_SUCCESS
			|| count == 0)
		{
			return false;
		}

		std::vector<VkExtensionProperties> properties(count);
		if (vkEnumerateDeviceExtensionProperties(
			device, nullptr, &count, properties.data()) != VK_SUCCESS)
		{
			return false;
		}

		return std::any_of(properties.begin(), properties.end(),
			[name](const VkExtensionProperties& p)
			{ return name == p.extensionName; });
	}

	static bool surface_supported(VkPhysicalDevice device,
		unsigned family, VkSurfaceKHR surface)
	{
		VkBool32 supported{ VK_FALSE };
		const VkResult result{ vkGetPhysicalDeviceSurfaceSupportKHR(
			device, family, surface, &supported) };
		return result == VK_SUCCESS && supported == VK_TRUE;
	}

	static QueueFamilies find_queue_families(
		VkPhysicalDevice device, VkSurfaceKHR surface)
	{
		unsigned count{};
		vkGetPhysicalDeviceQueueFamilyProperties(
			device, &count, nullptr);

		std::vector<VkQueueFamilyProperties> families(count);
		vkGetPhysicalDeviceQueueFamilyProperties(
			device, &count, families.data());

		QueueFamilies out;

		for (unsigned i{ 0 }; i < count; ++i)
		{
			const bool graphics{ (families[i].queueFlags &
				VK_QUEUE_GRAPHICS_BIT) != 0 };
			const bool present{ surface != VK_NULL_HANDLE &&
				surface_supported(device, i, surface) };

			if (graphics && !out.graphics)
				out.graphics = i;
			if (present && !out.present)
				out.present = i;

			if (graphics && present)
			{
				out.graphics = i;
				out.present = i;
				break;
			}
		}

		return out;
	}

	template <typename Enumerate, typename T>
	static void query_list(Enumerate&& enumerate, std::vector<T>& out)
	{
		for (unsigned attempt{ 0 }; attempt < 4; ++attempt)
		{
			u32 count{ 0 };
			VkResult result{ enumerate(&count, nullptr) };
			if (result != VK_SUCCESS || count == 0)
			{
				out.clear();
				return;
			}

			out.resize(count);
			result = enumerate(&count, out.data());
			if (result == VK_SUCCESS)
			{
				out.resize(count);
				return;
			}

			if (result != VK_INCOMPLETE)
			{
				out.clear();
				return;
			}
		}

		out.clear();
	}

	SwapchainSupport query_swapchain_support(
		VkPhysicalDevice device, VkSurfaceKHR surface)
	{
		SwapchainSupport out;
		if (surface == VK_NULL_HANDLE)
			return out;

		if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			device, surface, &out.capabilities) != VK_SUCCESS)
		{
			return {};
		}

		query_list([device, surface](
			u32* count, VkSurfaceFormatKHR* formats)
			{
				return vkGetPhysicalDeviceSurfaceFormatsKHR(
					device, surface, count, formats);
			}, out.formats);

		query_list([device, surface](
			u32* count, VkPresentModeKHR* modes)
			{
				return vkGetPhysicalDeviceSurfacePresentModesKHR(
					device, surface, count, modes);
			}, out.presentModes);

		return out;
	}

	static int score(VkPhysicalDeviceType type) noexcept
	{
		switch (type)
		{
		case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
		case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
		case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
		case VK_PHYSICAL_DEVICE_TYPE_OTHER: return 1;
		default: return 0;
		}
	}

	PhysicalDevice::PhysicalDevice(
		const Instance& instance, VkSurfaceKHR surface)
	{
		const auto devices = enumerate_devices(instance.handle());

		const bool instanceSupports13{
			instance.api_version() >= VK_API_VERSION_1_3 };

		int bestScore{ -1 };

		for (VkPhysicalDevice candidate : devices)
		{
			const QueueFamilies queues{
				find_queue_families(candidate, surface) };
			if (!queues.graphics)
				continue;

			SwapchainSupport support;
			if (surface != VK_NULL_HANDLE)
			{
				if (!queues.present)
					continue;
				if (!has_extension(candidate, SwapchainExtensionName))
					continue;

				support = query_swapchain_support(candidate, surface);
				if (!support.adequate())
					continue;

				if ((support.capabilities.supportedUsageFlags &
					VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0)
				{
					continue;
				}
			}

			VkPhysicalDeviceProperties properties{};
			vkGetPhysicalDeviceProperties(candidate, &properties);

			if (!instanceSupports13 ||
				properties.apiVersion < VK_API_VERSION_1_3)
				continue;

			const int candidateScore{ score(properties.deviceType) };
			if (candidateScore <= bestScore)
				continue;

			bestScore = candidateScore;
			mDevice = candidate;
			mProperties = properties;
			mQueues = queues;
			mSwapchain = std::move(support);
		}

		if (mDevice == VK_NULL_HANDLE)
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"selecting a physical device");

		vkGetPhysicalDeviceFeatures(mDevice, &mFeatures);
		vkGetPhysicalDeviceMemoryProperties(mDevice, &mMemory);
		mSwapchainExtension = has_extension(
			mDevice, SwapchainExtensionName);

		WCORE_INFO(
			"Vulkan physical device: {} ({}, api: {}.{}.{}, driver: {})",
			mProperties.deviceName,
			device_type_name(mProperties.deviceType),
			VK_VERSION_MAJOR(mProperties.apiVersion),
			VK_VERSION_MINOR(mProperties.apiVersion),
			VK_VERSION_PATCH(mProperties.apiVersion),
			mProperties.driverVersion);
		WCORE_INFO("  queue families: graphics: {}, present: {}",
			mQueues.graphics ? static_cast<int>(*mQueues.graphics) : -1,
			mQueues.present ? static_cast<int>(*mQueues.present) : -1);
		WCORE_INFO("  swapchain extension: {}", mSwapchainExtension);

		if (surface != VK_NULL_HANDLE)
		{
			WCORE_INFO(
				"  swapchain: {} format(s), {} present mode(s), "
				"{}-{} images",
				mSwapchain.formats.size(),
				mSwapchain.presentModes.size(),
				mSwapchain.capabilities.minImageCount,
				mSwapchain.capabilities.maxImageCount);
		}

		WCORE_INFO(
			"  limits: max 2D image = {}px, max array layers = {}, "
			"max memory allocations = {}",
			mProperties.limits.maxImageDimension2D,
			mProperties.limits.maxImageArrayLayers,
			mProperties.limits.maxMemoryAllocationCount);
	}

	bool PhysicalDevice::supports_extension(
		std::string_view name) const noexcept
	{
		return mDevice != VK_NULL_HANDLE &&
			has_extension(mDevice, name);
	}
} // namespace wgfx::vulkan
#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	class Instance;

	struct QueueFamilies
	{
		std::optional<unsigned> graphics;
		std::optional<unsigned> present;

		bool complete() const noexcept
		{
			return graphics.has_value() && present.has_value();
		}

		bool shared() const noexcept
		{
			return complete() && *graphics == *present;
		}
	};

	struct SwapchainSupport
	{
		VkSurfaceCapabilitiesKHR capabilities{};
		std::vector<VkSurfaceFormatKHR> formats;
		std::vector<VkPresentModeKHR> presentModes;

		bool adequate() const noexcept
		{
			return !formats.empty() && !presentModes.empty();
		}
	};

	SwapchainSupport query_swapchain_support(
		VkPhysicalDevice device, VkSurfaceKHR surface);

	std::string_view device_type_name(
		VkPhysicalDeviceType type) noexcept;

	class PhysicalDevice
	{
	public:
		PhysicalDevice() = default;
		PhysicalDevice(const Instance& instance,
			VkSurfaceKHR surface);

		PhysicalDevice(const PhysicalDevice&) = delete;
		PhysicalDevice& operator=(const PhysicalDevice&) = delete;

		VkPhysicalDevice handle() const noexcept { return mDevice; }
		bool valid() const noexcept { return mDevice != VK_NULL_HANDLE; }

		const VkPhysicalDeviceProperties& properties() const noexcept
		{
			return mProperties;
		}

		const VkPhysicalDeviceFeatures& features() const noexcept
		{
			return mFeatures;
		}

		const VkPhysicalDeviceMemoryProperties& memory_properties() const noexcept
		{
			return mMemory;
		}

		const QueueFamilies& queues() const noexcept { return mQueues; }
		const SwapchainSupport& swapchain() const noexcept { return mSwapchain; }

		bool has_swapchain_extension() const noexcept
		{
			return mSwapchainExtension;
		}

		bool supports_extension(std::string_view name) const noexcept;

		std::string_view name() const noexcept
		{
			return mProperties.deviceName;
		}

	private:
		VkPhysicalDevice mDevice{ VK_NULL_HANDLE };
		VkPhysicalDeviceProperties mProperties{};
		VkPhysicalDeviceFeatures mFeatures{};
		VkPhysicalDeviceMemoryProperties mMemory{};
		QueueFamilies mQueues{};
		SwapchainSupport mSwapchain{};
		bool mSwapchainExtension{ false };
	};
} // namespace wgfx::vulkan
#pragma once

#include <vector>

#include <vulkan/vulkan.h>

#include "physical_device.hpp"

namespace wgfx::vulkan
{
	class Device;

	VkSurfaceFormatKHR choose_surface_format(
		const std::vector<VkSurfaceFormatKHR>& formats);
	VkPresentModeKHR choose_present_mode(
		const std::vector<VkPresentModeKHR>& modes,
		bool vsync = true) noexcept;
	VkExtent2D choose_extent(
		const VkSurfaceCapabilitiesKHR& capabilities,
		unsigned width, unsigned height) noexcept;
	unsigned choose_image_count(
		const VkSurfaceCapabilitiesKHR& capabilities) noexcept;
	VkCompositeAlphaFlagBitsKHR choose_composite_alpha(
		VkCompositeAlphaFlagsKHR supported) noexcept;

	class Swapchain
	{
	public:
		Swapchain() = default;
		Swapchain(const PhysicalDevice& physical,
			const Device& device, VkSurfaceKHR surface,
			unsigned width, unsigned height,
			bool vsync = true);
		~Swapchain();

		Swapchain(const Swapchain&) = delete;
		Swapchain& operator=(const Swapchain&) = delete;

		bool valid() const noexcept
		{
			return mSwapchain != VK_NULL_HANDLE;
		}

		VkSwapchainKHR handle() const noexcept { return mSwapchain; }
		VkFormat format() const noexcept { return mFormat; }
		VkColorSpaceKHR color_space() const noexcept { return mColorSpace; }
		VkPresentModeKHR present_mode() const noexcept { return mPresentMode; }
		VkExtent2D extent() const noexcept { return mExtent; }
		unsigned width() const noexcept { return mExtent.width; }
		unsigned height() const noexcept { return mExtent.height; }

		const std::vector<VkImage>& images() const noexcept
		{
			return mImages;
		}

		const std::vector<VkImageView>& image_views() const noexcept
		{
			return mImageViews;
		}

		unsigned image_count() const noexcept
		{
			return static_cast<unsigned>(mImages.size());
		}

		// A zero size destroys the swapchain.
		void recreate(unsigned width, unsigned height);

		bool vsync() const noexcept { return mVsync; }
		void set_vsync(bool enabled);

	private:
		void create(unsigned width, unsigned height);
		void destroy() noexcept;

		VkPhysicalDevice mPhysical{ VK_NULL_HANDLE };
		VkDevice mDevice{ VK_NULL_HANDLE };
		VkSurfaceKHR mSurface{ VK_NULL_HANDLE };
		unsigned mGraphicsFamily{ 0 };
		unsigned mPresentFamily{ 0 };
		bool mSharedQueues{ true };
		bool mVsync{ true };

		VkSwapchainKHR mSwapchain{ VK_NULL_HANDLE };
		VkFormat mFormat{ VK_FORMAT_UNDEFINED };
		VkColorSpaceKHR mColorSpace{
			VK_COLOR_SPACE_SRGB_NONLINEAR_KHR };
		VkPresentModeKHR mPresentMode{ VK_PRESENT_MODE_FIFO_KHR };
		VkExtent2D mExtent{};
		std::vector<VkImage> mImages;
		std::vector<VkImageView> mImageViews;
	};
} // namespace wgfx::vulkan
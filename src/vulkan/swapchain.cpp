#include "swapchain.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#include <wcore/types.hpp>
#include <wcore/log.hpp>

#include "common.hpp"
#include "device.hpp"

namespace wgfx::vulkan
{
	VkSurfaceFormatKHR choose_surface_format(
		const std::vector<VkSurfaceFormatKHR>& formats)
	{
		for (const VkSurfaceFormatKHR& format : formats)
		{
			if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
				format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				return format;
			}
		}

		for (const VkSurfaceFormatKHR& format : formats)
		{
			if (format.format == VK_FORMAT_R8G8B8A8_SRGB &&
				format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				return format;
			}
		}

		// A single undefined format means the surface accepts any format.
		if (formats.size() == 1 &&
			formats.front().format == VK_FORMAT_UNDEFINED)
		{
			return { VK_FORMAT_B8G8R8A8_SRGB,
				VK_COLOR_SPACE_SRGB_NONLINEAR_KHR };
		}

		if (!formats.empty())
			return formats.front();

		return { VK_FORMAT_B8G8R8A8_SRGB,
			VK_COLOR_SPACE_SRGB_NONLINEAR_KHR };
	}

	VkPresentModeKHR choose_present_mode(
		const std::vector<VkPresentModeKHR>& modes,
		bool vsync) noexcept
	{
		if (!vsync)
		{
			for (VkPresentModeKHR mode : modes)
			{
				if (mode == VK_PRESENT_MODE_MAILBOX_KHR)
					return mode;
			}

			for (VkPresentModeKHR mode : modes)
			{
				if (mode == VK_PRESENT_MODE_IMMEDIATE_KHR)
					return mode;
			}
		}

		return VK_PRESENT_MODE_FIFO_KHR;
	}

	VkExtent2D choose_extent(
		const VkSurfaceCapabilitiesKHR& capabilities,
		unsigned width, unsigned height) noexcept
	{
		if (capabilities.currentExtent.width !=
			std::numeric_limits<u32>::max())
		{
			return capabilities.currentExtent;
		}

		VkExtent2D extent{ width, height };
		extent.width = std::clamp(extent.width,
			capabilities.minImageExtent.width,
			capabilities.maxImageExtent.width);
		extent.height = std::clamp(extent.height,
			capabilities.minImageExtent.height,
			capabilities.maxImageExtent.height);

		return extent;
	}

	unsigned choose_image_count(
		const VkSurfaceCapabilitiesKHR& capabilities) noexcept
	{
		unsigned count{ capabilities.minImageCount + 1 };
		if (capabilities.maxImageCount > 0 &&
			count > capabilities.maxImageCount)
		{
			count = capabilities.maxImageCount;
		}

		return count;
	}

	VkCompositeAlphaFlagBitsKHR choose_composite_alpha(
		VkCompositeAlphaFlagsKHR supported) noexcept
	{
		constexpr VkCompositeAlphaFlagBitsKHR Candidates[]{
			VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
			VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
			VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
			VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
		};

		for (VkCompositeAlphaFlagBitsKHR candidate : Candidates)
		{
			if ((supported & candidate) != 0)
				return candidate;
		}

		return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	}

	Swapchain::Swapchain(const PhysicalDevice& physical,
		const Device& device, VkSurfaceKHR surface,
		unsigned width, unsigned height, bool vsync)
		: mPhysical{ physical.handle() }
		, mDevice{ device.handle() }
		, mSurface{ surface }
		, mVsync{ vsync }
	{
		const QueueFamilies& queues{ physical.queues() };
		mGraphicsFamily = queues.graphics.value_or(0);
		mPresentFamily = queues.present.value_or(mGraphicsFamily);
		mSharedQueues = mGraphicsFamily == mPresentFamily;

		create(width, height);
	}

	Swapchain::~Swapchain()
	{
		if (mDevice != VK_NULL_HANDLE)
			vkDeviceWaitIdle(mDevice);

		destroy();
	}

	void Swapchain::recreate(unsigned width, unsigned height)
	{
		// Nothing may reference the old images while it is replaced.
		if (mDevice != VK_NULL_HANDLE)
		{
			const VkResult result{ vkDeviceWaitIdle(mDevice) };
			if (result != VK_SUCCESS)
				fail(result, "vkDeviceWaitIdle");
		}

		if (width == 0 || height == 0)
		{
			destroy();
			return;
		}

		create(width, height);
	}

	void Swapchain::set_vsync(bool enabled)
	{
		if (mVsync == enabled)
			return;

		mVsync = enabled;
		recreate(width(), height());
	}

	void Swapchain::create(unsigned width, unsigned height)
	{
		if (mDevice == VK_NULL_HANDLE ||
			mSurface == VK_NULL_HANDLE)
		{
			destroy();
			return;
		}

		const SwapchainSupport support{
			query_swapchain_support(mPhysical, mSurface) };
		if (!support.adequate())
		{
			WCORE_INFO("swapchain support is not adequate; "
				"skipping swapchain");
			destroy();
			return;
		}

		const bool fixedExtent{
			support.capabilities.currentExtent.width !=
			std::numeric_limits<u32>::max() };
		if (!fixedExtent && (width == 0 || height == 0))
		{
			destroy();
			return;
		}

		const VkSurfaceFormatKHR surfaceFormat{
			choose_surface_format(support.formats) };
		const VkPresentModeKHR presentMode{
			choose_present_mode(support.presentModes, mVsync) };
		const VkExtent2D extent{
			choose_extent(support.capabilities, width, height) };

		if (extent.width == 0 || extent.height == 0)
		{
			destroy();
			return;
		}

		if ((support.capabilities.supportedUsageFlags &
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0)
		{
			fail(VK_ERROR_FORMAT_NOT_SUPPORTED,
				"swapchain color attachment usage");
		}

		u32 familyIndices[2]{
			mGraphicsFamily, mPresentFamily };
		const bool concurrent{ !mSharedQueues };

		VkSwapchainCreateInfoKHR info{
			VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
		info.surface = mSurface;
		info.minImageCount =
			choose_image_count(support.capabilities);
		info.imageFormat = surfaceFormat.format;
		info.imageColorSpace = surfaceFormat.colorSpace;
		info.imageExtent = extent;
		info.imageArrayLayers = 1;
		info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		info.imageSharingMode = concurrent
			? VK_SHARING_MODE_CONCURRENT
			: VK_SHARING_MODE_EXCLUSIVE;
		info.queueFamilyIndexCount = concurrent ? 2u : 0u;
		info.pQueueFamilyIndices = concurrent
			? familyIndices : nullptr;
		info.preTransform = support.capabilities.currentTransform;
		info.compositeAlpha = choose_composite_alpha(
			support.capabilities.supportedCompositeAlpha);
		info.presentMode = presentMode;
		info.clipped = VK_TRUE;
		info.oldSwapchain = mSwapchain;

		VkSwapchainKHR swapchain{ VK_NULL_HANDLE };
		const VkResult createResult{ vkCreateSwapchainKHR(
			mDevice, &info, nullptr, &swapchain) };
		if (createResult != VK_SUCCESS)
			fail(createResult, "vkCreateSwapchainKHR");

		unsigned imageCount{ 0 };
		VkResult result{ vkGetSwapchainImagesKHR(
			mDevice, swapchain, &imageCount, nullptr) };
		if (result != VK_SUCCESS)
		{
			vkDestroySwapchainKHR(mDevice, swapchain, nullptr);
			destroy();
			fail(result, "vkGetSwapchainImagesKHR");
		}

		std::vector<VkImage> images(imageCount);
		result = vkGetSwapchainImagesKHR(mDevice, swapchain,
			&imageCount, images.data());
		if (result != VK_SUCCESS)
		{
			vkDestroySwapchainKHR(mDevice, swapchain, nullptr);
			destroy();
			fail(result, "vkGetSwapchainImagesKHR");
		}
		images.resize(imageCount);

		std::vector<VkImageView> views;
		views.reserve(images.size());

		for (VkImage image : images)
		{
			VkImageViewCreateInfo viewInfo{
				VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
			viewInfo.image = image;
			viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
			viewInfo.format = surfaceFormat.format;
			viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
			viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
			viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
			viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
			viewInfo.subresourceRange.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			viewInfo.subresourceRange.baseMipLevel = 0;
			viewInfo.subresourceRange.levelCount = 1;
			viewInfo.subresourceRange.baseArrayLayer = 0;
			viewInfo.subresourceRange.layerCount = 1;

			VkImageView view{ VK_NULL_HANDLE };
			const VkResult viewResult{ vkCreateImageView(
				mDevice, &viewInfo, nullptr, &view) };
			if (viewResult != VK_SUCCESS)
			{
				for (VkImageView created : views)
					vkDestroyImageView(mDevice, created, nullptr);

				vkDestroySwapchainKHR(mDevice, swapchain, nullptr);
				destroy();
				fail(viewResult, "vkCreateImageView");
			}

			views.push_back(view);
		}

		destroy();

		mSwapchain = swapchain;
		mFormat = surfaceFormat.format;
		mColorSpace = surfaceFormat.colorSpace;
		mPresentMode = presentMode;
		mExtent = extent;
		mImages = std::move(images);
		mImageViews = std::move(views);

		WCORE_INFO(
			"Vulkan swapchain created ({}x{}, {} images, format {}, "
			"color space {}, present mode {})",
			mExtent.width, mExtent.height, image_count(),
			static_cast<int>(mFormat),
			static_cast<int>(mColorSpace),
			static_cast<int>(presentMode));
	}

	void Swapchain::destroy() noexcept
	{
		if (mDevice != VK_NULL_HANDLE)
		{
			for (VkImageView view : mImageViews)
				vkDestroyImageView(mDevice, view, nullptr);

			if (mSwapchain != VK_NULL_HANDLE)
			{
				vkDestroySwapchainKHR(
					mDevice, mSwapchain, nullptr);
			}
		}

		mSwapchain = VK_NULL_HANDLE;
		mFormat = VK_FORMAT_UNDEFINED;
		mColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		mPresentMode = VK_PRESENT_MODE_FIFO_KHR;
		mExtent = {};
		mImages.clear();
		mImageViews.clear();
	}
} // namespace wgfx::vulkan
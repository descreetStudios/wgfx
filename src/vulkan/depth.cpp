#include "depth.hpp"

#include "allocator.hpp"
#include "common.hpp"

namespace wgfx::vulkan
{
	VkFormat choose_depth_format(VkPhysicalDevice device)
	{
		constexpr VkFormat Candidates[]{
			VK_FORMAT_D32_SFLOAT,
			VK_FORMAT_D16_UNORM
		};

		for (VkFormat format : Candidates)
		{
			VkFormatProperties properties{};
			vkGetPhysicalDeviceFormatProperties(
				device, format, &properties);

			if ((properties.optimalTilingFeatures &
				VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0)
			{
				return format;
			}
		}

		fail(VK_ERROR_FORMAT_NOT_SUPPORTED, "depth format");
	}

	DepthBuffer::~DepthBuffer()
	{
		destroy();
	}

	void DepthBuffer::create(const Allocator& allocator,
		VkExtent2D extent, VkFormat format)
	{
		destroy();

		if (extent.width == 0 || extent.height == 0)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating an empty depth buffer");
		}

		mDevice = allocator.device();
		mAllocator = allocator.handle();

		VkImageCreateInfo imageInfo{
			VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		imageInfo.imageType = VK_IMAGE_TYPE_2D;
		imageInfo.format = format;
		imageInfo.extent = { extent.width, extent.height, 1 };
		imageInfo.mipLevels = 1;
		imageInfo.arrayLayers = 1;
		imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
		imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
		imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
		imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

		VmaAllocationCreateInfo allocInfo{};
		allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

		const VkResult result{ vmaCreateImage(mAllocator,
			&imageInfo, &allocInfo, &mImage, &mAllocation, nullptr) };
		if (result != VK_SUCCESS)
		{
			mDevice = VK_NULL_HANDLE;
			mAllocator = VK_NULL_HANDLE;
			mImage = VK_NULL_HANDLE;
			mAllocation = VK_NULL_HANDLE;
			fail(result, "vmaCreateImage (depth)");
		}

		VkImageViewCreateInfo viewInfo{
			VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		viewInfo.image = mImage;
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.format = format;
		viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		viewInfo.subresourceRange.baseMipLevel = 0;
		viewInfo.subresourceRange.levelCount = 1;
		viewInfo.subresourceRange.baseArrayLayer = 0;
		viewInfo.subresourceRange.layerCount = 1;

		const VkResult viewResult{ vkCreateImageView(
			mDevice, &viewInfo, nullptr, &mView) };
		if (viewResult != VK_SUCCESS)
		{
			vmaDestroyImage(mAllocator, mImage, mAllocation);
			mDevice = VK_NULL_HANDLE;
			mAllocator = VK_NULL_HANDLE;
			mImage = VK_NULL_HANDLE;
			mAllocation = VK_NULL_HANDLE;
			fail(viewResult, "vkCreateImageView (depth)");
		}
	}

	void DepthBuffer::destroy() noexcept
	{
		if (mDevice != VK_NULL_HANDLE && mView != VK_NULL_HANDLE)
			vkDestroyImageView(mDevice, mView, nullptr);

		if (mAllocator != VK_NULL_HANDLE && mImage != VK_NULL_HANDLE)
			vmaDestroyImage(mAllocator, mImage, mAllocation);

		mDevice = VK_NULL_HANDLE;
		mAllocator = VK_NULL_HANDLE;
		mImage = VK_NULL_HANDLE;
		mAllocation = VK_NULL_HANDLE;
		mView = VK_NULL_HANDLE;
	}
} // namespace wgfx::vulkan

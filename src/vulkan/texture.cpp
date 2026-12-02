#include "texture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>

#include "allocator.hpp"
#include "buffer.hpp"
#include "common.hpp"

namespace wgfx::vulkan
{
	namespace
	{
		struct CommandPoolGuard
		{
			VkDevice device{ VK_NULL_HANDLE };
			VkCommandPool pool{ VK_NULL_HANDLE };

			~CommandPoolGuard()
			{
				if (pool != VK_NULL_HANDLE)
					vkDestroyCommandPool(device, pool, nullptr);
			}
		};

		unsigned mip_level_count(
			unsigned width, unsigned height) noexcept
		{
			unsigned levels{ 1 };
			unsigned size{ std::max(width, height) };
			while (size > 1)
			{
				size /= 2;
				++levels;
			}
			return levels;
		}

		void transition_image(VkCommandBuffer cmd, VkImage image,
			VkImageLayout oldLayout, VkImageLayout newLayout,
			VkAccessFlags srcAccess, VkAccessFlags dstAccess,
			VkPipelineStageFlags srcStage,
			VkPipelineStageFlags dstStage,
			unsigned baseMip = 0, unsigned levelCount = 1)
		{
			VkImageMemoryBarrier barrier{
				VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
			barrier.oldLayout = oldLayout;
			barrier.newLayout = newLayout;
			barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.image = image;
			barrier.subresourceRange.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			barrier.subresourceRange.baseMipLevel = baseMip;
			barrier.subresourceRange.levelCount = levelCount;
			barrier.subresourceRange.baseArrayLayer = 0;
			barrier.subresourceRange.layerCount = 1;
			barrier.srcAccessMask = srcAccess;
			barrier.dstAccessMask = dstAccess;

			vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0,
				0, nullptr, 0, nullptr, 1, &barrier);
		}

		void upload_pixels(const Allocator& allocator, VkQueue queue,
			unsigned queueFamily, VkImage image,
			unsigned width, unsigned height, unsigned mipLevels,
			std::span<const u8> pixels)
		{
			const VkDeviceSize size{
				static_cast<VkDeviceSize>(width) * height * 4u };

			Buffer staging{ allocator, size,
				VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
				VMA_MEMORY_USAGE_AUTO,
				VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT };

			void* mapped{ staging.map() };
			std::memcpy(mapped, pixels.data(),
				static_cast<std::size_t>(size));
			staging.unmap();

			if (!staging.flush())
				fail(VK_ERROR_MEMORY_MAP_FAILED,
					"vmaFlushAllocation (texture)");

			const VkDevice device{ allocator.device() };
			const VkCommandPoolCreateInfo poolInfo{
				VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
				nullptr,
				VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
				queueFamily };

			CommandPoolGuard guard{ device, VK_NULL_HANDLE };
			VkResult result{ vkCreateCommandPool(
				device, &poolInfo, nullptr, &guard.pool) };
			if (result != VK_SUCCESS)
				fail(result, "vkCreateCommandPool (texture)");

			const VkCommandBufferAllocateInfo allocInfo{
				VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
				nullptr, guard.pool,
				VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };

			VkCommandBuffer cmd{ VK_NULL_HANDLE };
			result = vkAllocateCommandBuffers(device, &allocInfo, &cmd);
			if (result != VK_SUCCESS)
				fail(result, "vkAllocateCommandBuffers (texture)");

			const VkCommandBufferBeginInfo begin{
				VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
				nullptr,
				VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
				nullptr };

			result = vkBeginCommandBuffer(cmd, &begin);
			if (result != VK_SUCCESS)
				fail(result, "vkBeginCommandBuffer (texture)");

			transition_image(cmd, image,
				VK_IMAGE_LAYOUT_UNDEFINED,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				0, VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
				VK_PIPELINE_STAGE_TRANSFER_BIT);

			VkBufferImageCopy region{};
			region.imageSubresource.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			region.imageSubresource.mipLevel = 0;
			region.imageSubresource.baseArrayLayer = 0;
			region.imageSubresource.layerCount = 1;
			region.imageExtent = { width, height, 1 };

			vkCmdCopyBufferToImage(cmd, staging.handle(), image,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

			unsigned mipWidth{ width };
			unsigned mipHeight{ height };

			for (unsigned level{ 1 }; level < mipLevels; ++level)
			{
				transition_image(cmd, image,
					VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
					VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
					VK_ACCESS_TRANSFER_WRITE_BIT,
					VK_ACCESS_TRANSFER_READ_BIT,
					VK_PIPELINE_STAGE_TRANSFER_BIT,
					VK_PIPELINE_STAGE_TRANSFER_BIT,
					level - 1, 1);

				transition_image(cmd, image,
					VK_IMAGE_LAYOUT_UNDEFINED,
					VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
					0, VK_ACCESS_TRANSFER_WRITE_BIT,
					VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
					VK_PIPELINE_STAGE_TRANSFER_BIT,
					level, 1);

				const unsigned nextWidth{
					std::max(mipWidth / 2, 1u) };
				const unsigned nextHeight{
					std::max(mipHeight / 2, 1u) };

				VkImageBlit blit{};
				blit.srcSubresource.aspectMask =
					VK_IMAGE_ASPECT_COLOR_BIT;
				blit.srcSubresource.mipLevel = level - 1;
				blit.srcSubresource.layerCount = 1;
				blit.srcOffsets[1] = {
					static_cast<int32_t>(mipWidth),
					static_cast<int32_t>(mipHeight), 1 };
				blit.dstSubresource.aspectMask =
					VK_IMAGE_ASPECT_COLOR_BIT;
				blit.dstSubresource.mipLevel = level;
				blit.dstSubresource.layerCount = 1;
				blit.dstOffsets[1] = {
					static_cast<int32_t>(nextWidth),
					static_cast<int32_t>(nextHeight), 1 };

				vkCmdBlitImage(cmd, image,
					VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
					image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
					1, &blit, VK_FILTER_LINEAR);

				transition_image(cmd, image,
					VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
					VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
					VK_ACCESS_TRANSFER_READ_BIT,
					VK_ACCESS_SHADER_READ_BIT,
					VK_PIPELINE_STAGE_TRANSFER_BIT,
					VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
					level - 1, 1);

				mipWidth = nextWidth;
				mipHeight = nextHeight;
			}

			transition_image(cmd, image,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_ACCESS_TRANSFER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_PIPELINE_STAGE_TRANSFER_BIT,
				VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
				mipLevels - 1, 1);

			result = vkEndCommandBuffer(cmd);
			if (result != VK_SUCCESS)
				fail(result, "vkEndCommandBuffer (texture)");

			VkSubmitInfo submit{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
			submit.commandBufferCount = 1;
			submit.pCommandBuffers = &cmd;

			result = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
			if (result != VK_SUCCESS)
				fail(result, "vkQueueSubmit (texture)");

			result = vkQueueWaitIdle(queue);
			if (result != VK_SUCCESS)
				fail(result, "vkQueueWaitIdle (texture)");
		}
	} // namespace

	Texture::Texture(const Allocator& allocator, VkQueue queue,
		unsigned queueFamily, unsigned width, unsigned height,
		std::span<const u8> pixels)
	{
		create(allocator, queue, queueFamily, width, height, pixels);
	}

	Texture::~Texture()
	{
		destroy();
	}

	Texture::Texture(Texture&& other) noexcept
		: mDevice{ other.mDevice }
		, mAllocator{ other.mAllocator }
		, mImage{ other.mImage }
		, mAllocation{ other.mAllocation }
		, mView{ other.mView }
		, mSampler{ other.mSampler }
		, mWidth{ other.mWidth }
		, mHeight{ other.mHeight }
		, mMipLevels{ other.mMipLevels }
	{
		other.mDevice = VK_NULL_HANDLE;
		other.mAllocator = VK_NULL_HANDLE;
		other.mImage = VK_NULL_HANDLE;
		other.mAllocation = VK_NULL_HANDLE;
		other.mView = VK_NULL_HANDLE;
		other.mSampler = VK_NULL_HANDLE;
		other.mWidth = 0;
		other.mHeight = 0;
		other.mMipLevels = 0;
	}

	Texture& Texture::operator=(Texture&& other) noexcept
	{
		if (this != &other)
		{
			destroy();
			mDevice = other.mDevice;
			mAllocator = other.mAllocator;
			mImage = other.mImage;
			mAllocation = other.mAllocation;
			mView = other.mView;
			mSampler = other.mSampler;
			mWidth = other.mWidth;
			mHeight = other.mHeight;
			mMipLevels = other.mMipLevels;

			other.mDevice = VK_NULL_HANDLE;
			other.mAllocator = VK_NULL_HANDLE;
			other.mImage = VK_NULL_HANDLE;
			other.mAllocation = VK_NULL_HANDLE;
			other.mView = VK_NULL_HANDLE;
			other.mSampler = VK_NULL_HANDLE;
			other.mWidth = 0;
			other.mHeight = 0;
			other.mMipLevels = 0;
		}

		return *this;
	}

	void Texture::create(const Allocator& allocator, VkQueue queue,
		unsigned queueFamily, unsigned width, unsigned height,
		std::span<const u8> pixels)
	{
		destroy();

		const std::size_t expected{
			static_cast<std::size_t>(width) * height * 4u };
		if (width == 0 || height == 0 ||
			pixels.size() < expected)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating an empty texture");
		}

		mDevice = allocator.device();
		mAllocator = allocator.handle();

		const unsigned mipLevels{ mip_level_count(width, height) };

		try
		{
			VkImageCreateInfo imageInfo{
				VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
			imageInfo.imageType = VK_IMAGE_TYPE_2D;
			imageInfo.format = VK_FORMAT_R8G8B8A8_SRGB;
			imageInfo.extent = { width, height, 1 };
			imageInfo.mipLevels = mipLevels;
			imageInfo.arrayLayers = 1;
			imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
			imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
			imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT |
				VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
				VK_IMAGE_USAGE_TRANSFER_DST_BIT;
			imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

			VmaAllocationCreateInfo allocInfo{};
			allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

			VkResult result{ vmaCreateImage(mAllocator,
				&imageInfo, &allocInfo,
				&mImage, &mAllocation, nullptr) };
			if (result != VK_SUCCESS)
				fail(result, "vmaCreateImage (texture)");

			VkImageViewCreateInfo viewInfo{
				VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
			viewInfo.image = mImage;
			viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
			viewInfo.format = VK_FORMAT_R8G8B8A8_SRGB;
			viewInfo.subresourceRange.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			viewInfo.subresourceRange.baseMipLevel = 0;
			viewInfo.subresourceRange.levelCount = mipLevels;
			viewInfo.subresourceRange.baseArrayLayer = 0;
			viewInfo.subresourceRange.layerCount = 1;

			result = vkCreateImageView(
				mDevice, &viewInfo, nullptr, &mView);
			if (result != VK_SUCCESS)
				fail(result, "vkCreateImageView (texture)");

			VkSamplerCreateInfo samplerInfo{
				VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
			samplerInfo.magFilter = VK_FILTER_LINEAR;
			samplerInfo.minFilter = VK_FILTER_LINEAR;
			samplerInfo.mipmapMode =
				VK_SAMPLER_MIPMAP_MODE_LINEAR;
			samplerInfo.addressModeU =
				VK_SAMPLER_ADDRESS_MODE_REPEAT;
			samplerInfo.addressModeV =
				VK_SAMPLER_ADDRESS_MODE_REPEAT;
			samplerInfo.addressModeW =
				VK_SAMPLER_ADDRESS_MODE_REPEAT;
			samplerInfo.anisotropyEnable = VK_FALSE;
			samplerInfo.maxAnisotropy = 1.0f;
			samplerInfo.compareEnable = VK_FALSE;
			samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
			samplerInfo.borderColor =
				VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
			samplerInfo.minLod = 0.0f;
			samplerInfo.maxLod = static_cast<float>(mipLevels);

			result = vkCreateSampler(
				mDevice, &samplerInfo, nullptr, &mSampler);
			if (result != VK_SUCCESS)
				fail(result, "vkCreateSampler (texture)");

			upload_pixels(allocator, queue, queueFamily,
				mImage, width, height, mipLevels, pixels);

			mWidth = width;
			mHeight = height;
			mMipLevels = mipLevels;
		}
		catch (...)
		{
			destroy();
			throw;
		}
	}

	void Texture::destroy() noexcept
	{
		if (mDevice != VK_NULL_HANDLE && mSampler != VK_NULL_HANDLE)
			vkDestroySampler(mDevice, mSampler, nullptr);

		if (mDevice != VK_NULL_HANDLE && mView != VK_NULL_HANDLE)
			vkDestroyImageView(mDevice, mView, nullptr);

		if (mAllocator != VK_NULL_HANDLE && mImage != VK_NULL_HANDLE)
			vmaDestroyImage(mAllocator, mImage, mAllocation);

		mDevice = VK_NULL_HANDLE;
		mAllocator = VK_NULL_HANDLE;
		mImage = VK_NULL_HANDLE;
		mAllocation = VK_NULL_HANDLE;
		mView = VK_NULL_HANDLE;
		mSampler = VK_NULL_HANDLE;
		mWidth = 0;
		mHeight = 0;
		mMipLevels = 0;
	}
} // namespace wgfx::vulkan

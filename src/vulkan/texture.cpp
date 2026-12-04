#include "texture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <vector>

#include <wcore/types.hpp>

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

		VkFormat to_vk_format(TextureFormat format) noexcept
		{
			switch (format)
			{
			case TextureFormat::RGBA8Srgb:
				return VK_FORMAT_R8G8B8A8_SRGB;
			case TextureFormat::RGBA8Unorm:
				return VK_FORMAT_R8G8B8A8_UNORM;
			case TextureFormat::RGBA16Float:
				return VK_FORMAT_R16G16B16A16_SFLOAT;
			case TextureFormat::RG16Float:
				return VK_FORMAT_R16G16_SFLOAT;
			}

			return VK_FORMAT_UNDEFINED;
		}

		unsigned bytes_per_pixel(TextureFormat format) noexcept
		{
			switch (format)
			{
			case TextureFormat::RGBA8Srgb:
			case TextureFormat::RGBA8Unorm:
				return 4;
			case TextureFormat::RGBA16Float:
				return 8;
			case TextureFormat::RG16Float:
				return 4;
			}

			return 0;
		}

		bool supports_linear_filter(TextureFormat format) noexcept
		{
			return format == TextureFormat::RGBA8Srgb ||
				format == TextureFormat::RGBA8Unorm;
		}

		VkSamplerAddressMode to_address_mode(
			TextureWrap wrap) noexcept
		{
			switch (wrap)
			{
			case TextureWrap::Repeat:
				return VK_SAMPLER_ADDRESS_MODE_REPEAT;
			case TextureWrap::MirroredRepeat:
				return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
			case TextureWrap::ClampToEdge:
				return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			case TextureWrap::ClampToBorder:
				return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
			}

			return VK_SAMPLER_ADDRESS_MODE_REPEAT;
		}

		VkFilter to_vk_filter(TextureFilter filter) noexcept
		{
			return filter == TextureFilter::Nearest
				? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
		}

		void transition_image(VkCommandBuffer cmd, VkImage image,
			VkImageLayout oldLayout, VkImageLayout newLayout,
			VkAccessFlags srcAccess, VkAccessFlags dstAccess,
			VkPipelineStageFlags srcStage,
			VkPipelineStageFlags dstStage,
			unsigned baseMip, unsigned levelCount,
			unsigned baseLayer, unsigned layerCount)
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
			barrier.subresourceRange.baseArrayLayer = baseLayer;
			barrier.subresourceRange.layerCount = layerCount;
			barrier.srcAccessMask = srcAccess;
			barrier.dstAccessMask = dstAccess;

			vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0,
				0, nullptr, 0, nullptr, 1, &barrier);
		}

		void upload_pixels(const Allocator& allocator, VkQueue queue,
			unsigned queueFamily, VkImage image,
			const TextureDesc& desc, unsigned mipLevels,
			unsigned layers)
		{
			const unsigned pixelSize{ bytes_per_pixel(desc.format) };
			const VkDeviceSize layerSize{
				static_cast<VkDeviceSize>(desc.width) *
				desc.height * pixelSize };
			const VkDeviceSize totalSize{ layerSize * layers };

			Buffer staging{ allocator, totalSize,
				VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
				VMA_MEMORY_USAGE_AUTO,
				VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT };

			void* mapped{ staging.map() };
			std::memcpy(mapped, desc.pixels.data(),
				static_cast<std::size_t>(totalSize));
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
				VK_PIPELINE_STAGE_TRANSFER_BIT,
				0, mipLevels, 0, layers);

			std::vector<VkBufferImageCopy> regions(layers);

			for (unsigned layer{ 0 }; layer < layers; ++layer)
			{
				VkBufferImageCopy& region{ regions[layer] };
				region.bufferOffset = layerSize * layer;
				region.imageSubresource.aspectMask =
					VK_IMAGE_ASPECT_COLOR_BIT;
				region.imageSubresource.mipLevel = 0;
				region.imageSubresource.baseArrayLayer = layer;
				region.imageSubresource.layerCount = 1;
				region.imageExtent = {
					desc.width, desc.height, 1 };
			}

			vkCmdCopyBufferToImage(cmd, staging.handle(), image,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				layers, regions.data());

			const VkFilter filter{ supports_linear_filter(desc.format)
				? VK_FILTER_LINEAR : VK_FILTER_NEAREST };

			unsigned mipWidth{ desc.width };
			unsigned mipHeight{ desc.height };

			for (unsigned level{ 1 }; level < mipLevels; ++level)
			{
				const unsigned nextWidth{
					std::max(mipWidth / 2, 1u) };
				const unsigned nextHeight{
					std::max(mipHeight / 2, 1u) };

				for (unsigned layer{ 0 }; layer < layers; ++layer)
				{
					transition_image(cmd, image,
						VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						VK_ACCESS_TRANSFER_WRITE_BIT,
						VK_ACCESS_TRANSFER_READ_BIT,
						VK_PIPELINE_STAGE_TRANSFER_BIT,
						VK_PIPELINE_STAGE_TRANSFER_BIT,
						level - 1, 1, layer, 1);

					VkImageBlit blit{};
					blit.srcSubresource.aspectMask =
						VK_IMAGE_ASPECT_COLOR_BIT;
					blit.srcSubresource.mipLevel = level - 1;
					blit.srcSubresource.baseArrayLayer = layer;
					blit.srcSubresource.layerCount = 1;
					blit.srcOffsets[1] = {
						static_cast<i32>(mipWidth),
						static_cast<i32>(mipHeight), 1 };
					blit.dstSubresource.aspectMask =
						VK_IMAGE_ASPECT_COLOR_BIT;
					blit.dstSubresource.mipLevel = level;
					blit.dstSubresource.baseArrayLayer = layer;
					blit.dstSubresource.layerCount = 1;
					blit.dstOffsets[1] = {
						static_cast<i32>(nextWidth),
						static_cast<i32>(nextHeight), 1 };

					vkCmdBlitImage(cmd, image,
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
						1, &blit, filter);

					transition_image(cmd, image,
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
						VK_ACCESS_TRANSFER_READ_BIT,
						VK_ACCESS_SHADER_READ_BIT,
						VK_PIPELINE_STAGE_TRANSFER_BIT,
						VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
						level - 1, 1, layer, 1);
				}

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
				mipLevels - 1, 1, 0, layers);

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
		unsigned queueFamily, const TextureDesc& desc)
	{
		create(allocator, queue, queueFamily, desc);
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
		, mLayers{ other.mLayers }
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
		other.mLayers = 0;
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
			mLayers = other.mLayers;
			mMipLevels = other.mMipLevels;

			other.mDevice = VK_NULL_HANDLE;
			other.mAllocator = VK_NULL_HANDLE;
			other.mImage = VK_NULL_HANDLE;
			other.mAllocation = VK_NULL_HANDLE;
			other.mView = VK_NULL_HANDLE;
			other.mSampler = VK_NULL_HANDLE;
			other.mWidth = 0;
			other.mHeight = 0;
			other.mLayers = 0;
			other.mMipLevels = 0;
		}

		return *this;
	}

	void Texture::create(const Allocator& allocator, VkQueue queue,
		unsigned queueFamily, const TextureDesc& desc)
	{
		destroy();

		const VkFormat format{ to_vk_format(desc.format) };
		const unsigned pixelSize{ bytes_per_pixel(desc.format) };
		const unsigned layers{ desc.layers != 0 ? desc.layers :
			(desc.type == TextureType::Cube ? 6u : 1u) };

		if (format == VK_FORMAT_UNDEFINED || pixelSize == 0 ||
			desc.width == 0 || desc.height == 0 ||
			(desc.type == TextureType::Cube &&
				(desc.width != desc.height || layers % 6 != 0)))
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating an invalid texture");
		}

		const std::size_t expected{
			static_cast<std::size_t>(desc.width) * desc.height *
			pixelSize * layers };
		if (desc.pixels.size() < expected)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating an empty texture");
		}

		const unsigned fullMipLevels{
			mip_level_count(desc.width, desc.height) };
		unsigned mipLevels{ 1 };
		if (desc.generateMips)
		{
			mipLevels = desc.mipLevels == 0 ? fullMipLevels :
				std::min(desc.mipLevels, fullMipLevels);
			mipLevels = std::max(1u, mipLevels);
		}

		mDevice = allocator.device();
		mAllocator = allocator.handle();

		try
		{
			VkImageCreateInfo imageInfo{
				VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
			imageInfo.flags = desc.type == TextureType::Cube
				? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
			imageInfo.imageType = VK_IMAGE_TYPE_2D;
			imageInfo.format = format;
			imageInfo.extent = { desc.width, desc.height, 1 };
			imageInfo.mipLevels = mipLevels;
			imageInfo.arrayLayers = layers;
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
			viewInfo.viewType = desc.type == TextureType::Cube
				? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
			viewInfo.format = format;
			viewInfo.subresourceRange.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			viewInfo.subresourceRange.baseMipLevel = 0;
			viewInfo.subresourceRange.levelCount = mipLevels;
			viewInfo.subresourceRange.baseArrayLayer = 0;
			viewInfo.subresourceRange.layerCount = layers;

			result = vkCreateImageView(
				mDevice, &viewInfo, nullptr, &mView);
			if (result != VK_SUCCESS)
				fail(result, "vkCreateImageView (texture)");

			VkSamplerCreateInfo samplerInfo{
				VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
			samplerInfo.magFilter =
				to_vk_filter(desc.sampler.magFilter);
			samplerInfo.minFilter =
				to_vk_filter(desc.sampler.minFilter);
			samplerInfo.mipmapMode =
				desc.sampler.minFilter == TextureFilter::Linear
				? VK_SAMPLER_MIPMAP_MODE_LINEAR
				: VK_SAMPLER_MIPMAP_MODE_NEAREST;
			samplerInfo.addressModeU =
				to_address_mode(desc.sampler.wrapU);
			samplerInfo.addressModeV =
				to_address_mode(desc.sampler.wrapV);
			samplerInfo.addressModeW =
				to_address_mode(desc.sampler.wrapW);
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
				mImage, desc, mipLevels, layers);

			mWidth = desc.width;
			mHeight = desc.height;
			mLayers = layers;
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
		mLayers = 0;
		mMipLevels = 0;
	}
} // namespace wgfx::vulkan
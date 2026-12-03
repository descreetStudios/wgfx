#pragma once

#include <cstdint>
#include <span>

#include <wcore/types.hpp>

#include <vulkan/vulkan.h>

#include <wgfx/frame.hpp>

#include "vma.hpp"

namespace wgfx::vulkan
{
	class Allocator;

	class Texture
	{
	public:
		Texture() = default;
		Texture(const Allocator& allocator, VkQueue queue,
			unsigned queueFamily, const TextureDesc& desc);
		~Texture();

		Texture(const Texture&) = delete;
		Texture& operator=(const Texture&) = delete;
		Texture(Texture&& other) noexcept;
		Texture& operator=(Texture&& other) noexcept;

		bool valid() const noexcept { return mImage != VK_NULL_HANDLE; }
		VkImage image() const noexcept { return mImage; }
		VkImageView view() const noexcept { return mView; }
		VkSampler sampler() const noexcept { return mSampler; }
		unsigned width() const noexcept { return mWidth; }
		unsigned height() const noexcept { return mHeight; }
		unsigned layers() const noexcept { return mLayers; }
		unsigned mip_levels() const noexcept { return mMipLevels; }

		void create(const Allocator& allocator, VkQueue queue,
			unsigned queueFamily, const TextureDesc& desc);
		void destroy() noexcept;

	private:
		VkDevice mDevice{ VK_NULL_HANDLE };
		VmaAllocator mAllocator{ VK_NULL_HANDLE };
		VkImage mImage{ VK_NULL_HANDLE };
		VmaAllocation mAllocation{ VK_NULL_HANDLE };
		VkImageView mView{ VK_NULL_HANDLE };
		VkSampler mSampler{ VK_NULL_HANDLE };
		unsigned mWidth{ 0 };
		unsigned mHeight{ 0 };
		unsigned mLayers{ 0 };
		unsigned mMipLevels{ 0 };
	};
} // namespace wgfx::vulkan

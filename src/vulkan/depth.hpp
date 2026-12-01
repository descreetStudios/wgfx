#pragma once

#include <vulkan/vulkan.h>

#include "vma.hpp"

namespace wgfx::vulkan
{
	class Allocator;

	VkFormat choose_depth_format(VkPhysicalDevice device);

	class DepthBuffer
	{
	public:
		DepthBuffer() = default;
		~DepthBuffer();

		DepthBuffer(const DepthBuffer&) = delete;
		DepthBuffer& operator=(const DepthBuffer&) = delete;

		void create(const Allocator& allocator, VkExtent2D extent,
			VkFormat format);
		void destroy() noexcept;

		bool valid() const noexcept { return mView != VK_NULL_HANDLE; }
		VkImage image() const noexcept { return mImage; }
		VkImageView view() const noexcept { return mView; }

	private:
		VkDevice mDevice{ VK_NULL_HANDLE };
		VmaAllocator mAllocator{ VK_NULL_HANDLE };
		VkImage mImage{ VK_NULL_HANDLE };
		VmaAllocation mAllocation{ VK_NULL_HANDLE };
		VkImageView mView{ VK_NULL_HANDLE };
	};
} // namespace wgfx::vulkan

#pragma once

#include <cstddef>

#include <vulkan/vulkan.h>

#include "vma.hpp"

namespace wgfx::vulkan
{
	class Allocator;

	class Buffer
	{
	public:
		Buffer() = default;
		Buffer(const Allocator& allocator, VkDeviceSize size,
			VkBufferUsageFlags usage,
			VmaMemoryUsage memoryUsage,
			VmaAllocationCreateFlags flags = 0);
		~Buffer();

		Buffer(const Buffer&) = delete;
		Buffer& operator=(const Buffer&) = delete;
		Buffer(Buffer&& other) noexcept;
		Buffer& operator=(Buffer&& other) noexcept;

		bool valid() const noexcept { return mBuffer != VK_NULL_HANDLE; }
		VkBuffer handle() const noexcept { return mBuffer; }
		VkDeviceSize size() const noexcept { return mSize; }
		VmaAllocation allocation() const noexcept { return mAllocation; }

		void create(const Allocator& allocator, VkDeviceSize size,
			VkBufferUsageFlags usage,
			VmaMemoryUsage memoryUsage,
			VmaAllocationCreateFlags flags = 0);

		void* map() const;
		void unmap() const noexcept;
		bool flush(VkDeviceSize offset = 0,
			VkDeviceSize size = VK_WHOLE_SIZE) const noexcept;
		void destroy() noexcept;

	private:
		VmaAllocator mAllocator{ VK_NULL_HANDLE };
		VkBuffer mBuffer{ VK_NULL_HANDLE };
		VmaAllocation mAllocation{ VK_NULL_HANDLE };
		VkDeviceSize mSize{ 0 };
		mutable bool mMapped{ false };
	};

	void upload_buffer(const Allocator& allocator, VkQueue queue,
		unsigned queueFamily, Buffer& destination,
		const void* data, VkDeviceSize size);
} // namespace wgfx::vulkan
#include "buffer.hpp"

#include <cstring>

#include "allocator.hpp"
#include "common.hpp"

namespace wgfx::vulkan
{
	Buffer::Buffer(const Allocator& allocator, VkDeviceSize size,
		VkBufferUsageFlags usage, VmaMemoryUsage memoryUsage,
		VmaAllocationCreateFlags flags)
	{
		create(allocator, size, usage, memoryUsage, flags);
	}

	Buffer::~Buffer()
	{
		destroy();
	}

	Buffer::Buffer(Buffer&& other) noexcept
		: mAllocator{ other.mAllocator }
		, mBuffer{ other.mBuffer }
		, mAllocation{ other.mAllocation }
		, mSize{ other.mSize }
		, mMapped{ other.mMapped }
	{
		other.mAllocator = VK_NULL_HANDLE;
		other.mBuffer = VK_NULL_HANDLE;
		other.mAllocation = VK_NULL_HANDLE;
		other.mSize = 0;
		other.mMapped = false;
	}

	Buffer& Buffer::operator=(Buffer&& other) noexcept
	{
		if (this != &other)
		{
			destroy();
			mAllocator = other.mAllocator;
			mBuffer = other.mBuffer;
			mAllocation = other.mAllocation;
			mSize = other.mSize;
			mMapped = other.mMapped;

			other.mAllocator = VK_NULL_HANDLE;
			other.mBuffer = VK_NULL_HANDLE;
			other.mAllocation = VK_NULL_HANDLE;
			other.mSize = 0;
			other.mMapped = false;
		}
		return *this;
	}

	void Buffer::create(const Allocator& allocator, VkDeviceSize size,
		VkBufferUsageFlags usage, VmaMemoryUsage memoryUsage,
		VmaAllocationCreateFlags flags)
	{
		destroy();

		if (size == 0)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating an empty buffer");
		}

		mAllocator = allocator.handle();
		mBuffer = VK_NULL_HANDLE;
		mAllocation = VK_NULL_HANDLE;

		VkBufferCreateInfo bufferInfo{
			VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
		bufferInfo.size = size;
		bufferInfo.usage = usage;
		bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

		VmaAllocationCreateInfo allocInfo{};
		allocInfo.usage = memoryUsage;
		allocInfo.flags = flags;

		const VkResult result{ vmaCreateBuffer(mAllocator,
			&bufferInfo, &allocInfo, &mBuffer, &mAllocation, nullptr) };
		if (result != VK_SUCCESS)
		{
			mAllocator = VK_NULL_HANDLE;
			mBuffer = VK_NULL_HANDLE;
			mAllocation = VK_NULL_HANDLE;
			fail(result, "vmaCreateBuffer");
		}

		mSize = size;
	}

	void* Buffer::map() const
	{
		void* data{ nullptr };
		const VkResult result{ vmaMapMemory(
			mAllocator, mAllocation, &data) };
		if (result != VK_SUCCESS)
			fail(result, "vmaMapMemory");

		mMapped = true;
		return data;
	}

	void Buffer::unmap() const noexcept
	{
		if (!mMapped)
			return;

		vmaUnmapMemory(mAllocator, mAllocation);
		mMapped = false;
	}

	bool Buffer::flush(VkDeviceSize offset,
		VkDeviceSize size) const noexcept
	{
		return vmaFlushAllocation(
			mAllocator, mAllocation,
			offset, size) == VK_SUCCESS;
	}

	void Buffer::destroy() noexcept
	{
		if (mAllocator != VK_NULL_HANDLE &&
			mBuffer != VK_NULL_HANDLE)
		{
			unmap();
			vmaDestroyBuffer(mAllocator,
				mBuffer, mAllocation);
		}

		mAllocator = VK_NULL_HANDLE;
		mBuffer = VK_NULL_HANDLE;
		mAllocation = VK_NULL_HANDLE;
		mSize = 0;
		mMapped = false;
	}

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
	} // namespace

	void upload_buffer(const Allocator& allocator, VkQueue queue,
		unsigned queueFamily, Buffer& destination,
		const void* data, VkDeviceSize size)
	{
		if (size == 0 || data == nullptr)
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"uploading an empty buffer");
		}

		Buffer staging{ allocator, size,
			VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
			VMA_MEMORY_USAGE_AUTO,
			VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT };

		void* mapped{ staging.map() };
		std::memcpy(mapped, data, static_cast<std::size_t>(size));
		staging.unmap();

		if (!staging.flush())
			fail(VK_ERROR_MEMORY_MAP_FAILED, "vmaFlushAllocation");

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
			fail(result, "vkCreateCommandPool (staging)");

		const VkCommandBufferAllocateInfo allocInfo{
			VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
			nullptr, guard.pool,
			VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1 };

		VkCommandBuffer cmd{ VK_NULL_HANDLE };
		result = vkAllocateCommandBuffers(device, &allocInfo, &cmd);
		if (result != VK_SUCCESS)
			fail(result, "vkAllocateCommandBuffers (staging)");

		const VkCommandBufferBeginInfo begin{
			VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
			nullptr,
			VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
			nullptr };

		result = vkBeginCommandBuffer(cmd, &begin);
		if (result != VK_SUCCESS)
			fail(result, "vkBeginCommandBuffer (staging)");

		const VkBufferCopy copy{ 0, 0, size };
		vkCmdCopyBuffer(cmd, staging.handle(),
			destination.handle(), 1, &copy);

		VkBufferMemoryBarrier barrier{
			VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER };
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.dstAccessMask =
			VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT |
			VK_ACCESS_INDEX_READ_BIT;
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.buffer = destination.handle();
		barrier.offset = 0;
		barrier.size = size;

		vkCmdPipelineBarrier(cmd,
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
			0, 0, nullptr, 1, &barrier, 0, nullptr);

		result = vkEndCommandBuffer(cmd);
		if (result != VK_SUCCESS)
			fail(result, "vkEndCommandBuffer (staging)");

		VkSubmitInfo submit{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
		submit.commandBufferCount = 1;
		submit.pCommandBuffers = &cmd;

		result = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
		if (result != VK_SUCCESS)
			fail(result, "vkQueueSubmit (staging)");

		result = vkQueueWaitIdle(queue);
		if (result != VK_SUCCESS)
			fail(result, "vkQueueWaitIdle (staging)");
	}
} // namespace wgfx::vulkan
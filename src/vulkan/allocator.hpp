#pragma once

#include <vulkan/vulkan.h>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include <vk_mem_alloc.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace wgfx::vulkan
{
	class Instance;
	class PhysicalDevice;
	class Device;

	class Allocator
	{
	public:
		Allocator() = default;
		Allocator(const Instance& instance,
			const PhysicalDevice& physical,
			const Device& device);
		~Allocator();

		Allocator(const Allocator&) = delete;
		Allocator& operator=(const Allocator&) = delete;

		bool valid() const noexcept
		{
			return mAllocator != VK_NULL_HANDLE;
		}

		VmaAllocator handle() const noexcept { return mAllocator; }
		VkDevice device() const noexcept { return mDevice; }

	private:
		VmaAllocator mAllocator{ VK_NULL_HANDLE };
		VkDevice mDevice{ VK_NULL_HANDLE };
	};
} // namespace wgfx::vulkan
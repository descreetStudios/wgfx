#define VMA_IMPLEMENTATION
#include "allocator.hpp"

#include "common.hpp"
#include "device.hpp"
#include "instance.hpp"
#include "physical_device.hpp"

namespace wgfx::vulkan
{
	Allocator::Allocator(const Instance& instance,
		const PhysicalDevice& physical,
		const Device& device)
		: mDevice{ device.handle() }
	{
		VmaAllocatorCreateInfo info{};
		info.instance = instance.handle();
		info.physicalDevice = physical.handle();
		info.device = mDevice;
		info.vulkanApiVersion = instance.api_version();

		const VkResult result{ vmaCreateAllocator(&info, &mAllocator) };
		if (result != VK_SUCCESS)
			fail(result, "vmaCreateAllocator");
	}

	Allocator::~Allocator()
	{
		if (mAllocator != VK_NULL_HANDLE)
			vmaDestroyAllocator(mAllocator);
	}
} // namespace wgfx::vulkan
#pragma once

#include <vulkan/vulkan.h>

namespace wgfx
{
	struct NativeWindow;
} // namespace wgfx

namespace wgfx::vulkan
{
	class Instance;

	class Surface
	{
	public:
		Surface(const Instance& instance,
			const NativeWindow& window);
		~Surface();

		Surface(const Surface&) = delete;
		Surface& operator=(const Surface&) = delete;

		VkSurfaceKHR handle() const noexcept { return mSurface; }
		bool valid() const noexcept { return mSurface != VK_NULL_HANDLE; }

	private:
		VkInstance mInstance{ VK_NULL_HANDLE };
		VkSurfaceKHR mSurface{ VK_NULL_HANDLE };
	};
} // namespace wgfx::vulkan

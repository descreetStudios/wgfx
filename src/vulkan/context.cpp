#include "context.hpp"

namespace wgfx::vulkan
{
	static InstanceDesc with_window_system(
		InstanceDesc desc, const NativeWindow& window)
	{
		desc.windowSystem = window.system;
		return desc;
	}

	Context::Context(const InstanceDesc& desc,
		const NativeWindow& window)
		: mInstance{ with_window_system(desc, window) }
		, mDebug{ mInstance, default_messenger_info() }
		, mSurface{ mInstance, window }
		, mPhysicalDevice{ mInstance, mSurface.handle() }
		, mDevice{ mPhysicalDevice, mSurface.handle() }
		, mAllocator{ mInstance, mPhysicalDevice, mDevice }
		, mSwapchain{ mPhysicalDevice, mDevice,
			mSurface.handle(), window.width, window.height }
	{
	}
} // namespace wgfx::vulkan

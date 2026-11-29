#include "surface.hpp"

#include <wgfx/window.hpp>

#include "platform/surface.hpp"
#include "common.hpp"
#include "instance.hpp"

namespace wgfx::vulkan
{
	Surface::Surface(const Instance& instance,
		const NativeWindow& window)
		: mInstance{ instance.handle() }
	{
		if (window.system == WindowSystem::Unknown)
			return;

		const VkResult result{ platform::create_surface(
			mInstance, window, &mSurface) };
		if (result != VK_SUCCESS)
			fail(result, "creating surface");
	}

	Surface::~Surface()
	{
		if (mSurface != VK_NULL_HANDLE)
			vkDestroySurfaceKHR(mInstance, mSurface, nullptr);
	}
} // namespace wgfx::vulkan
#pragma once

#include <wgfx/window.hpp>

#include "debug_messenger.hpp"
#include "instance.hpp"
#include "surface.hpp"

namespace wgfx::vulkan
{
	class Context
	{
	public:
		Context(const InstanceDesc& desc, const NativeWindow& window);

		VkInstance instance() const noexcept { return mInstance.handle(); }
		VkSurfaceKHR surface() const noexcept { return mSurface.handle(); }
		bool has_surface() const noexcept { return mSurface.valid(); }
		unsigned api_version() const noexcept { return mInstance.api_version(); }
		bool validation_enabled() const noexcept { return mInstance.validation_enabled(); }
		bool debug_utils_enabled() const noexcept { return mInstance.debug_utils_enabled(); }

	private:
		// Destruction is reverse declaration order
		Instance mInstance;
		DebugMessenger mDebug;
		Surface mSurface;
	};
} // namespace wgfx::vulkan

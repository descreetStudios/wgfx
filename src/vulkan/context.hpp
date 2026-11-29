#pragma once

#include <string_view>

#include <wgfx/window.hpp>

#include "debug_messenger.hpp"
#include "instance.hpp"
#include "physical_device.hpp"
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

		const PhysicalDevice& physical_device() const noexcept { return mPhysicalDevice; }
		bool has_device() const noexcept { return mPhysicalDevice.valid(); }
		std::string_view device_name() const noexcept { return mPhysicalDevice.name(); }
		const QueueFamilies& queues() const noexcept { return mPhysicalDevice.queues(); }

	private:
		// Destruction is reverse declaration order
		Instance mInstance;
		DebugMessenger mDebug;
		Surface mSurface;
		PhysicalDevice mPhysicalDevice;
	};
} // namespace wgfx::vulkan

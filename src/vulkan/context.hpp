#pragma once

#include <string>
#include <string_view>

#include <wgfx/window.hpp>

#include "debug_messenger.hpp"
#include "instance.hpp"
#include "device.hpp"
#include "physical_device.hpp"
#include "surface.hpp"
#include "swapchain.hpp"
#include "allocator.hpp"

namespace wgfx::vulkan
{
	class Context
	{
	public:
		Context(const InstanceDesc& desc, const NativeWindow& window,
			bool vsync = true);

		VkInstance instance() const noexcept { return mInstance.handle(); }
		VkSurfaceKHR surface() const noexcept { return mSurface.handle(); }
		bool has_surface() const noexcept { return mSurface.valid(); }
		unsigned api_version() const noexcept { return mInstance.api_version(); }
		std::string api_version_string() const;
		bool validation_enabled() const noexcept { return mInstance.validation_enabled(); }
		bool debug_utils_enabled() const noexcept { return mInstance.debug_utils_enabled(); }

		const PhysicalDevice& physical_device() const noexcept { return mPhysicalDevice; }
		bool has_device() const noexcept { return mPhysicalDevice.valid(); }
		std::string_view device_name() const noexcept { return mPhysicalDevice.name(); }
		const QueueFamilies& queues() const noexcept { return mPhysicalDevice.queues(); }

		VkDevice device() const noexcept { return mDevice.handle(); }
		VkQueue graphics_queue() const noexcept
		{
			return mDevice.graphics_queue();
		}
		VkQueue present_queue() const noexcept
		{
			return mDevice.present_queue();
		}
		bool has_present_queue() const noexcept
		{
			return mDevice.has_present_queue();
		}
		PFN_vkWaitForPresentKHR wait_for_present() const noexcept
		{
			return mDevice.wait_for_present();
		}

		const Allocator& allocator() const noexcept { return mAllocator; }

		const Swapchain& swapchain() const noexcept { return mSwapchain; }
		bool has_swapchain() const noexcept { return mSwapchain.valid(); }
		void resize(unsigned width, unsigned height)
		{
			mSwapchain.recreate(width, height);
		}

		bool vsync() const noexcept { return mSwapchain.vsync(); }
		void set_vsync(bool enabled)
		{
			mSwapchain.set_vsync(enabled);
		}

	private:
		// Destruction is reverse declaration order
		Instance mInstance;
		DebugMessenger mDebug;
		Surface mSurface;
		PhysicalDevice mPhysicalDevice;
		Device mDevice;
		Allocator mAllocator;
		Swapchain mSwapchain;
	};
} // namespace wgfx::vulkan

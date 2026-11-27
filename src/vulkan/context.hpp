#pragma once

#include "debug_messenger.hpp"
#include "instance.hpp"

namespace wgfx::vulkan
{
	class Context
	{
	public:
		explicit Context(const InstanceDesc& desc);

		VkInstance instance() const noexcept { return mInstance.handle(); }
		unsigned api_version() const noexcept { return mInstance.api_version(); }
		bool validation_enabled() const noexcept { return mInstance.validation_enabled(); }
		bool debug_utils_enabled() const noexcept { return mInstance.debug_utils_enabled(); }

	private:
		// Destruction ordered
		Instance mInstance;
		DebugMessenger mDebug;
	};
} // namespace wgfx::vulkan
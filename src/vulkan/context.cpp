#include "context.hpp"

namespace wgfx::vulkan
{
	Context::Context(const InstanceDesc& desc)
		: mInstance{ desc }
		, mDebug{ mInstance, default_messenger_info() }
	{
	}
} // namespace wgfx::vulkan
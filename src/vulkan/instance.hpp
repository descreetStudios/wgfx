#pragma once

#include <string>

#include <wgfx/window.hpp>
#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	struct InstanceDesc
	{
		std::string appName{ "wgfx app" };
		std::string engineName{ "wgfx" };
		unsigned appVersion{ 1 };
		bool enableValidation{ false };
		bool enableDebugUtils{ false };
		WindowSystem windowSystem{ WindowSystem::Unknown };
	};

	class Instance
	{
	public:
		explicit Instance(const InstanceDesc& desc);
		~Instance();

		Instance(const Instance&) = delete;
		Instance& operator=(const Instance&) = delete;

		VkInstance handle() const noexcept { return mInstance; }
		unsigned api_version() const noexcept { return mAPIVersion; }
		bool validation_enabled() const noexcept { return mValidationEnabled; }
		bool debug_utils_enabled() const noexcept { return mDebugUtilsEnabled; }

		PFN_vkVoidFunction proc(const char* name) const noexcept;

	private:
		VkInstance mInstance{ VK_NULL_HANDLE };
		unsigned mAPIVersion{ VK_API_VERSION_1_0 };
		bool mValidationEnabled{ false };
		bool mDebugUtilsEnabled{ false };
	};
} // namespace wgfx::vulkan

#include <catch2/catch_test_macros.hpp>

#include <wcore/log.hpp>

#include <string>

#include <vulkan/vulkan.h>

#include <vulkan/common.hpp>
#include <vulkan/context.hpp>
#include <vulkan/debug_messenger.hpp>
#include <vulkan/instance.hpp>

TEST_CASE("result names cover common VkResults", "[vulkan]")
{
	using namespace wgfx::vulkan;

	REQUIRE(std::string{ result_name(VK_SUCCESS) } == "VK_SUCCESS");
	REQUIRE(std::string{ result_name(VK_ERROR_OUT_OF_HOST_MEMORY) } ==
		"VK_ERROR_OUT_OF_HOST_MEMORY");
	REQUIRE(std::string{ result_name(VK_ERROR_LAYER_NOT_PRESENT) } ==
		"VK_ERROR_LAYER_NOT_PRESENT");
	REQUIRE(std::string{ result_name(VK_ERROR_EXTENSION_NOT_PRESENT) } ==
		"VK_ERROR_EXTENSION_NOT_PRESENT");
	REQUIRE(std::string{ result_name(static_cast<VkResult>(-999999)) } ==
		"UNKNOWN_VK_RESULT");
}

TEST_CASE("default messenger info has the expected flags",
	"[vulkan]")
{
	const auto info = wgfx::vulkan::default_messenger_info();

	REQUIRE(info.sType == VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT);
	REQUIRE(info.pNext == nullptr);
	REQUIRE(info.pfnUserCallback != nullptr);
	REQUIRE((info.messageSeverity &
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0);
	REQUIRE((info.messageSeverity &
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0);
	REQUIRE((info.messageSeverity &
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) == 0);
	REQUIRE((info.messageType &
		VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) != 0);
}

TEST_CASE("instance negotiates a supported API version", "[vulkan][gpu]")
{
	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Instance instance{ desc };

	REQUIRE(instance.handle() != VK_NULL_HANDLE);
	REQUIRE(instance.api_version() >= VK_API_VERSION_1_0);
	REQUIRE(instance.api_version() <= VK_API_VERSION_1_3);
	REQUIRE_FALSE(instance.validation_enabled());
	REQUIRE_FALSE(instance.debug_utils_enabled());
}

TEST_CASE("instance loads and misses instance-level functions",
	"[vulkan][gpu]")
{
	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Instance instance{ desc };

	// vkCreateInstance is a global function and is not returned for a
	// non-null instance; use genuine instance-level commands instead.
	REQUIRE(instance.proc("vkDestroyInstance") != nullptr);
	REQUIRE(instance.proc("vkEnumeratePhysicalDevices") != nullptr);
	REQUIRE(instance.proc("this_function_does_not_exist") == nullptr);
}

TEST_CASE("debug utils flag matches loaded function pointer",
	"[vulkan][gpu]")
{
	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = true;

	const wgfx::vulkan::Instance instance{ desc };
	const bool hasProc = instance.proc(
		"vkCreateDebugUtilsMessengerEXT") != nullptr;

	REQUIRE(instance.debug_utils_enabled() == hasProc);
}

TEST_CASE("debug messenger skips safely when debug utils are unavailable",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Instance instance{ desc };
	const auto info = wgfx::vulkan::default_messenger_info();

	REQUIRE_FALSE(instance.debug_utils_enabled());
	REQUIRE_NOTHROW([&] {
		wgfx::vulkan::DebugMessenger messenger{ instance, info };
		}());
}

TEST_CASE("debug messenger can be created and destroyed",
	"[vulkan][gpu]")
{
	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = true;
	desc.enableDebugUtils = true;

	const wgfx::vulkan::Instance instance{ desc };
	const auto info = wgfx::vulkan::default_messenger_info();

	if (instance.debug_utils_enabled())
	{
		REQUIRE_NOTHROW([&] {
			wgfx::vulkan::DebugMessenger messenger{ instance, info };
			}());
	}
}

TEST_CASE("context exposes its instance", "[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Context context{ desc };

	REQUIRE(context.instance() != VK_NULL_HANDLE);
	REQUIRE(context.api_version() != 0u);
	REQUIRE_FALSE(context.validation_enabled());
}
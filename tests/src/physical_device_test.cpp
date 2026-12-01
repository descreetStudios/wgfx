#include <catch2/catch_test_macros.hpp>

#include <wcore/log.hpp>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <vulkan/vulkan.h>

#include "vulkan/context.hpp"
#include "vulkan/depth.hpp"
#include "vulkan/instance.hpp"
#include "vulkan/physical_device.hpp"
#include "vulkan/surface.hpp"

TEST_CASE("physical device type names are stable", "[vulkan]")
{
	using namespace wgfx::vulkan;

	REQUIRE(device_type_name(VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) ==
		"discrete GPU");
	REQUIRE(device_type_name(VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) ==
		"integrated GPU");
	REQUIRE(device_type_name(VK_PHYSICAL_DEVICE_TYPE_CPU) == "CPU");
	REQUIRE(device_type_name(
		static_cast<VkPhysicalDeviceType>(99)) == "unknown");
}

TEST_CASE("physical device selection exposes queues and limits",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Instance instance{ desc };
	const wgfx::vulkan::PhysicalDevice device{
		instance, VK_NULL_HANDLE };

	REQUIRE(device.valid());
	REQUIRE_FALSE(device.name().empty());
	REQUIRE(device.queues().graphics.has_value());
	REQUIRE_FALSE(device.queues().present.has_value());
	REQUIRE_FALSE(device.swapchain().adequate());
	REQUIRE(device.properties().limits.maxImageDimension2D >= 1024);
	REQUIRE(device.memory_properties().memoryHeapCount > 0);
}

TEST_CASE("depth format selection returns a supported format",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Instance instance{ desc };
	const wgfx::vulkan::PhysicalDevice device{
		instance, VK_NULL_HANDLE };

	const VkFormat format{
		wgfx::vulkan::choose_depth_format(device.handle()) };

	REQUIRE((format == VK_FORMAT_D32_SFLOAT ||
		format == VK_FORMAT_D16_UNORM));

	VkFormatProperties properties{};
	vkGetPhysicalDeviceFormatProperties(
		device.handle(), format, &properties);

	REQUIRE((properties.optimalTilingFeatures &
		VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0);
}

TEST_CASE("context selects a physical device without a surface",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Context context{
		desc, wgfx::NativeWindow{} };

	REQUIRE(context.has_device());
	REQUIRE_FALSE(context.device_name().empty());
	REQUIRE(context.queues().graphics.has_value());
	REQUIRE(context.physical_device().valid());
}

#if defined(_WIN32)
TEST_CASE("swapchain support is queried for a Win32 surface",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC", L"wgfx device test",
		WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		64, 64, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr) };
	REQUIRE(hwnd != nullptr);

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;
	desc.windowSystem = wgfx::WindowSystem::Win32;

	wgfx::NativeWindow window;
	window.system = wgfx::WindowSystem::Win32;
	window.display = GetModuleHandleW(nullptr);
	window.window = hwnd;

	{
		const wgfx::vulkan::Instance instance{ desc };
		const wgfx::vulkan::Surface surface{ instance, window };
		REQUIRE(surface.valid());

		const wgfx::vulkan::PhysicalDevice device{
			instance, surface.handle() };

		REQUIRE(device.valid());
		REQUIRE(device.queues().complete());
		REQUIRE(device.has_swapchain_extension());
		REQUIRE(device.swapchain().adequate());
		REQUIRE_FALSE(device.swapchain().formats.empty());
		REQUIRE_FALSE(device.swapchain().presentModes.empty());
		REQUIRE(device.swapchain().capabilities.minImageCount >= 1);
	}

	DestroyWindow(hwnd);
}
#endif
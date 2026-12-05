#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <vector>

#include <wcore/types.hpp>
#include <wcore/log.hpp>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <vulkan/vulkan.h>

#include "vulkan/context.hpp"
#include "vulkan/device.hpp"
#include "vulkan/instance.hpp"
#include "vulkan/physical_device.hpp"
#include "vulkan/surface.hpp"
#include "vulkan/swapchain.hpp"

TEST_CASE("swapchain surface format prefers sRGB", "[vulkan]")
{
	using namespace wgfx::vulkan;

	const std::vector<VkSurfaceFormatKHR> formats{
		{ VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR },
		{ VK_FORMAT_R8G8B8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR },
		{ VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR }
	};

	const VkSurfaceFormatKHR chosen{ choose_surface_format(formats) };
	REQUIRE(chosen.format == VK_FORMAT_B8G8R8A8_SRGB);
	REQUIRE(chosen.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR);
}

TEST_CASE("swapchain surface format handles undefined and empty lists",
	"[vulkan]")
{
	using namespace wgfx::vulkan;

	const std::vector<VkSurfaceFormatKHR> undefined{
		{ VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR }
	};
	REQUIRE(choose_surface_format(undefined).format ==
		VK_FORMAT_B8G8R8A8_SRGB);

	const VkSurfaceFormatKHR fallback{ choose_surface_format({}) };
	REQUIRE(fallback.format == VK_FORMAT_B8G8R8A8_SRGB);
}

TEST_CASE("swapchain present mode selects FIFO", "[vulkan]")
{
	using namespace wgfx::vulkan;

	const std::vector<VkPresentModeKHR> modes{
		VK_PRESENT_MODE_MAILBOX_KHR,
		VK_PRESENT_MODE_FIFO_KHR
	};
	REQUIRE(choose_present_mode(modes) == VK_PRESENT_MODE_FIFO_KHR);
	REQUIRE(choose_present_mode({}) == VK_PRESENT_MODE_FIFO_KHR);
}

TEST_CASE("swapchain present mode stays in FIFO when vsync is on",
	"[vulkan]")
{
	using namespace wgfx::vulkan;

	const std::vector<VkPresentModeKHR> modes{
		VK_PRESENT_MODE_IMMEDIATE_KHR,
		VK_PRESENT_MODE_MAILBOX_KHR,
		VK_PRESENT_MODE_FIFO_KHR
	};
	REQUIRE(choose_present_mode(modes, true) ==
		VK_PRESENT_MODE_FIFO_KHR);
}

TEST_CASE("swapchain present mode prefers unsynced modes without vsync",
	"[vulkan]")
{
	using namespace wgfx::vulkan;

	const std::vector<VkPresentModeKHR> withMailbox{
		VK_PRESENT_MODE_IMMEDIATE_KHR,
		VK_PRESENT_MODE_MAILBOX_KHR,
		VK_PRESENT_MODE_FIFO_KHR
	};
	REQUIRE(choose_present_mode(withMailbox, false) ==
		VK_PRESENT_MODE_MAILBOX_KHR);

	const std::vector<VkPresentModeKHR> immediateOnly{
		VK_PRESENT_MODE_IMMEDIATE_KHR,
		VK_PRESENT_MODE_FIFO_KHR
	};
	REQUIRE(choose_present_mode(immediateOnly, false) ==
		VK_PRESENT_MODE_IMMEDIATE_KHR);

	const std::vector<VkPresentModeKHR> fifoOnly{
		VK_PRESENT_MODE_FIFO_KHR
	};
	REQUIRE(choose_present_mode(fifoOnly, false) ==
		VK_PRESENT_MODE_FIFO_KHR);
}

TEST_CASE("swapchain extent follows surface capabilities", "[vulkan]")
{
	using namespace wgfx::vulkan;

	VkSurfaceCapabilitiesKHR capabilities{};
	capabilities.minImageExtent = { 64, 64 };
	capabilities.maxImageExtent = { 4096, 4096 };
	capabilities.currentExtent = {
		std::numeric_limits<u32>::max(),
		std::numeric_limits<u32>::max() };

	VkExtent2D extent{ choose_extent(capabilities, 10, 10) };
	REQUIRE(extent.width == 64);
	REQUIRE(extent.height == 64);

	extent = choose_extent(capabilities, 800, 600);
	REQUIRE(extent.width == 800);
	REQUIRE(extent.height == 600);

	extent = choose_extent(capabilities, 9000, 9000);
	REQUIRE(extent.width == 4096);
	REQUIRE(extent.height == 4096);

	capabilities.currentExtent = { 320, 200 };
	extent = choose_extent(capabilities, 800, 600);
	REQUIRE(extent.width == 320);
	REQUIRE(extent.height == 200);
}

TEST_CASE("swapchain image count stays within limits", "[vulkan]")
{
	using namespace wgfx::vulkan;

	VkSurfaceCapabilitiesKHR capabilities{};
	capabilities.minImageCount = 2;
	REQUIRE(choose_image_count(capabilities) == 3);

	capabilities.maxImageCount = 2;
	REQUIRE(choose_image_count(capabilities) == 2);

	capabilities.minImageCount = 1;
	capabilities.maxImageCount = 3;
	REQUIRE(choose_image_count(capabilities) == 2);
}

TEST_CASE("swapchain composite alpha prefers opaque", "[vulkan]")
{
	using namespace wgfx::vulkan;

	REQUIRE(choose_composite_alpha(
		VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR |
		VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ==
		VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR);

	REQUIRE(choose_composite_alpha(
		VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ==
		VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR);
}

#if defined(_WIN32)
TEST_CASE("swapchain creates images and views for a Win32 surface",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC", L"wgfx swapchain test",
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
	window.width = 64;
	window.height = 64;

	{
		const wgfx::vulkan::Instance instance{ desc };
		const wgfx::vulkan::Surface surface{ instance, window };
		const wgfx::vulkan::PhysicalDevice physical{
			instance, surface.handle() };
		const wgfx::vulkan::Device device{
			physical, surface.handle() };

		wgfx::vulkan::Swapchain swapchain{
			physical, device, surface.handle(), 64, 64 };

		REQUIRE(swapchain.valid());
		REQUIRE(swapchain.image_count() >= 2);
		REQUIRE(swapchain.images().size() ==
			swapchain.image_views().size());
		REQUIRE(swapchain.format() != VK_FORMAT_UNDEFINED);
		REQUIRE(swapchain.width() > 0);
		REQUIRE(swapchain.height() > 0);

		REQUIRE_NOTHROW(swapchain.recreate(128, 96));
		REQUIRE(swapchain.valid());
		REQUIRE(swapchain.image_count() >= 2);
	}

	DestroyWindow(hwnd);
}

TEST_CASE("context creates and recreates a Win32 swapchain",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC", L"wgfx context test",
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
	window.width = 64;
	window.height = 64;

	{
		wgfx::vulkan::Context context{ desc, window };
		REQUIRE(context.has_swapchain());
		REQUIRE(context.swapchain().image_count() >= 2);

		context.resize(0, 0);
		REQUIRE_FALSE(context.has_swapchain());
		REQUIRE(context.swapchain().image_count() == 0);

		context.resize(64, 64);
		REQUIRE(context.has_swapchain());
	}

	DestroyWindow(hwnd);
}

TEST_CASE("context uses the surface extent when the window size is unknown",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC", L"wgfx extent test",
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
	// Deliberately leave width/height at 0: the surface may know
	// its extent even though the caller does not.

	{
		wgfx::vulkan::Context context{ desc, window };
		const VkSurfaceCapabilitiesKHR& capabilities{
			context.physical_device().swapchain().capabilities };

		const bool fixedExtent{
			capabilities.currentExtent.width !=
			std::numeric_limits<u32>::max() };

		if (fixedExtent)
		{
			REQUIRE(context.has_swapchain());
			REQUIRE(context.swapchain().width() ==
				capabilities.currentExtent.width);
			REQUIRE(context.swapchain().height() ==
				capabilities.currentExtent.height);
		}
		else
		{
			// No surface extent and no window size: no swapchain.
			REQUIRE_FALSE(context.has_swapchain());
		}
	}

	DestroyWindow(hwnd);
}
#endif
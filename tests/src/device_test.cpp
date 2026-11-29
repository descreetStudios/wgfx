#include <catch2/catch_test_macros.hpp>

#include <wcore/log.hpp>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <vulkan/vulkan.h>

#include "vulkan/device.hpp"
#include "vulkan/instance.hpp"
#include "vulkan/physical_device.hpp"
#include "vulkan/surface.hpp"

TEST_CASE("logical device exposes a graphics queue without a surface",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	wgfx::vulkan::InstanceDesc desc;
	desc.enableValidation = false;
	desc.enableDebugUtils = false;

	const wgfx::vulkan::Instance instance{ desc };
	const wgfx::vulkan::PhysicalDevice physical{
		instance, VK_NULL_HANDLE };
	const wgfx::vulkan::Device device{
		physical, VK_NULL_HANDLE };

	REQUIRE(device.valid());
	REQUIRE(device.graphics_queue() != VK_NULL_HANDLE);
	REQUIRE_FALSE(device.has_present_queue());
	REQUIRE(device.present_queue() == VK_NULL_HANDLE);
	REQUIRE_NOTHROW(device.wait_idle());
}

#if defined(_WIN32)
TEST_CASE("logical device exposes a present queue for a Win32 surface",
	"[vulkan][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC",
		L"wgfx logical device test", WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, 64, 64,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr) };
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

		const wgfx::vulkan::PhysicalDevice physical{
			instance, surface.handle() };
		const wgfx::vulkan::Device device{
			physical, surface.handle() };

		REQUIRE(device.valid());
		REQUIRE(device.graphics_queue() != VK_NULL_HANDLE);
		REQUIRE(device.has_present_queue());
		REQUIRE(device.present_queue() != VK_NULL_HANDLE);
		REQUIRE_NOTHROW(device.wait_idle());
	}

	DestroyWindow(hwnd);
}
#endif
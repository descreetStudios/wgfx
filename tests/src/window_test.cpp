#include <catch2/catch_test_macros.hpp>

#include <wgfx/window.hpp>

TEST_CASE("default native window is unknown", "[window]")
{
	const wgfx::NativeWindow window{};

	REQUIRE(window.system == wgfx::WindowSystem::Unknown);
	REQUIRE(window.display == nullptr);
	REQUIRE(window.window == nullptr);
}

TEST_CASE("window systems are distinct values", "[window]")
{
	REQUIRE(wgfx::WindowSystem::Unknown != wgfx::WindowSystem::Win32);
	REQUIRE(wgfx::WindowSystem::Win32 != wgfx::WindowSystem::Xlib);
	REQUIRE(wgfx::WindowSystem::Xlib != wgfx::WindowSystem::Wayland);
	REQUIRE(wgfx::WindowSystem::Wayland != wgfx::WindowSystem::MacOS);
	REQUIRE(wgfx::WindowSystem::Win32 != wgfx::WindowSystem::MacOS);
}

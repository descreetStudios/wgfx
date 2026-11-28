#include <catch2/catch_test_macros.hpp>

#include <wgfx/renderer.hpp>

// These tests need a working Vulkan driver.
TEST_CASE("renderer creates an instance with a default native window",
	"[renderer][gpu]")
{
	wgfx::RendererDesc desc;
	desc.appName = "wgfx tests";

	std::unique_ptr<wgfx::Renderer> renderer;
	REQUIRE_NOTHROW(renderer = wgfx::Renderer::create(
		desc, wgfx::NativeWindow{}));
	REQUIRE(renderer != nullptr);
	REQUIRE_FALSE(renderer->has_surface());
	REQUIRE(renderer->api_version() != 0u);
	REQUIRE_NOTHROW(renderer->render());
}

TEST_CASE("renderer can be created and destroyed repeatedly",
	"[renderer][gpu]")
{
	for (int i{ 0 }; i < 2; ++i)
	{
		auto renderer = wgfx::Renderer::create(
			{}, wgfx::NativeWindow{});
		REQUIRE(renderer != nullptr);
		REQUIRE_FALSE(renderer->has_surface());
	}
}

TEST_CASE("renderer works with validation disabled",
	"[renderer][gpu]")
{
	wgfx::RendererDesc desc;
	desc.enableValidation = false;

	auto renderer = wgfx::Renderer::create(
		desc, wgfx::NativeWindow{});
	REQUIRE(renderer != nullptr);
	REQUIRE_FALSE(renderer->has_surface());
}

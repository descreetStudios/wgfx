#include <catch2/catch_test_macros.hpp>

#include <wgfx/frame.hpp>

TEST_CASE("resource handles default to invalid", "[frame]")
{
	wgfx::MeshHandle mesh;
	wgfx::MaterialHandle material;
	wgfx::TextureHandle texture;

	REQUIRE(mesh.id == 0u);
	REQUIRE_FALSE(static_cast<bool>(mesh));
	REQUIRE(material.id == 0u);
	REQUIRE_FALSE(static_cast<bool>(material));
	REQUIRE(texture.id == 0u);
	REQUIRE_FALSE(static_cast<bool>(texture));
}

TEST_CASE("render frame defaults to empty lists", "[frame]")
{
	const wgfx::RenderFrame frame;

	REQUIRE(frame.items.empty());
	REQUIRE(frame.lights.empty());
}
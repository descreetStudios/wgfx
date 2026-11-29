#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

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
	REQUIRE_NOTHROW(renderer->render({}));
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

TEST_CASE("renderer accepts opaque handles and a render frame",
	"[renderer][gpu]")
{
	auto renderer = wgfx::Renderer::create({}, wgfx::NativeWindow{});
	REQUIRE(renderer != nullptr);

	const std::vector<wgfx::Vertex> vertices{
		{ { 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 0.0f, 0.0f } },
		{ { 1.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 1.0f, 0.0f } },
		{ { 0.0f, 1.0f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 0.0f, 1.0f } }
	};
	const std::vector<u32> indices{ 0, 1, 2 };

	const auto mesh = renderer->create_mesh({ vertices, indices });
	const auto material = renderer->create_material({});

	REQUIRE(mesh);
	REQUIRE(material);

	const auto mesh2 = renderer->create_mesh({ vertices, indices });
	const auto material2 = renderer->create_material({});

	REQUIRE(mesh2);
	REQUIRE(material2);
	REQUIRE(mesh.id != mesh2.id);
	REQUIRE(material.id != material2.id);

	renderer->destroy_mesh(mesh2);
	renderer->destroy_material(material2);

	std::vector<wgfx::RenderItem> items{
		{ mesh, material, glm::mat4{ 1.0f } }
	};
	std::vector<wgfx::DirectionalLight> lights{
		{ { 0.0f, -1.0f, 0.0f },{ 1.0f, 1.0f, 1.0f }, 1.0f }
	};

	wgfx::RenderFrame frame;
	frame.items = items;
	frame.lights = lights;

	REQUIRE_NOTHROW(renderer->render(frame));

	renderer->destroy_material(material);
	renderer->destroy_mesh(mesh);
}
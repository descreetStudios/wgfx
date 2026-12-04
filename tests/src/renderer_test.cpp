#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

#include <wcore/log.hpp>

#include <wgfx/renderer.hpp>

#if defined(_WIN32)
#include <windows.h>
#endif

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
	REQUIRE_NOTHROW(renderer->render({}));
}

#if defined(_WIN32)
TEST_CASE("renderer presents frames and recovers from a resize",
	"[renderer][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC", L"wgfx renderer test",
		WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		128, 96, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr) };
	REQUIRE(hwnd != nullptr);

	wgfx::NativeWindow window;
	window.system = wgfx::WindowSystem::Win32;
	window.display = GetModuleHandleW(nullptr);
	window.window = hwnd;
	window.width = 128;
	window.height = 96;

	{
		wgfx::RendererDesc desc;
		desc.enableValidation = false;

		auto renderer = wgfx::Renderer::create(desc, window);
		REQUIRE(renderer != nullptr);
		REQUIRE(renderer->has_swapchain());
		REQUIRE(renderer->swapchain_image_count() >= 2);

		renderer->set_clear_color({ 0.1f, 0.2f, 0.3f, 1.0f });
		for (int i{ 0 }; i < 3; ++i)
			REQUIRE_NOTHROW(renderer->render({}));

		REQUIRE_NOTHROW(renderer->resize(96, 64));
		for (int i{ 0 }; i < 2; ++i)
			REQUIRE_NOTHROW(renderer->render({}));
	}

	DestroyWindow(hwnd);
}

TEST_CASE("renderer uploads textures and renders textured materials",
	"[renderer][gpu]")
{
	const wcore::log::LogSilencer silence;

	HWND hwnd{ CreateWindowExW(0, L"STATIC", L"wgfx texture test",
		WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		128, 96, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr) };
	REQUIRE(hwnd != nullptr);

	wgfx::NativeWindow window;
	window.system = wgfx::WindowSystem::Win32;
	window.display = GetModuleHandleW(nullptr);
	window.window = hwnd;
	window.width = 128;
	window.height = 96;

	{
		wgfx::RendererDesc desc;
		desc.enableValidation = false;

		auto renderer = wgfx::Renderer::create(desc, window);
		REQUIRE(renderer != nullptr);
		REQUIRE(renderer->has_swapchain());

		std::vector<u8> pixels(4u * 4u * 4u, 255);
		for (unsigned i{ 0 }; i < 16; ++i)
		{
			pixels[i * 4 + 0] = static_cast<u8>(i * 16);
			pixels[i * 4 + 1] = static_cast<u8>(255 - i * 16);
			pixels[i * 4 + 2] = static_cast<u8>((i % 4) * 64);
		}

		const wgfx::TextureHandle texture{
			renderer->create_texture({ 4, 4, pixels }) };
		REQUIRE(texture);

		wgfx::MaterialDesc materialDesc;
		materialDesc.baseColor = { 0.9f, 0.6f, 0.3f, 1.0f };
		materialDesc.metallic = 0.25f;
		materialDesc.roughness = 0.5f;
		materialDesc.baseColorTexture = texture;
		materialDesc.metallicRoughnessTexture = texture;
		materialDesc.normalTexture = texture;
		materialDesc.normalScale = 0.75f;
		materialDesc.occlusionTexture = texture;
		materialDesc.occlusionStrength = 0.5f;
		materialDesc.emissiveTexture = texture;
		materialDesc.emissiveFactor = { 0.1f, 0.2f, 0.3f };

		const wgfx::MaterialHandle material{
			renderer->create_material(materialDesc) };
		REQUIRE(material);

		const std::vector<wgfx::Vertex> vertices{
			{ { -0.5f, -0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 1.0f } },
			{ {  0.5f, -0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f, 1.0f } },
			{ {  0.5f,  0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f },
				{ 1.0f, 0.0f, 0.0f, 1.0f } },
			{ { -0.5f,  0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f },
				{ 1.0f, 0.0f, 0.0f, 1.0f } }
		};
		const std::vector<u32> indices{ 0, 1, 2, 0, 2, 3 };

		const wgfx::MeshHandle mesh{
			renderer->create_mesh({ vertices, indices }) };
		REQUIRE(mesh);

		const std::vector<wgfx::RenderItem> items{
			{ mesh, material, glm::mat4{ 1.0f } } };

		wgfx::RenderFrame frame;
		frame.items = items;

		for (int i{ 0 }; i < 3; ++i)
			REQUIRE_NOTHROW(renderer->render(frame));

		REQUIRE_NOTHROW(renderer->resize(96, 64));
		REQUIRE_NOTHROW(renderer->render(frame));

		renderer->destroy_material(material);
		renderer->destroy_texture(texture);
		renderer->destroy_mesh(mesh);
	}

	DestroyWindow(hwnd);
}
#endif

TEST_CASE("renderer rebinds a material after its texture is destroyed",
	"[renderer][gpu]")
{
	auto renderer = wgfx::Renderer::create(
		{}, wgfx::NativeWindow{});
	REQUIRE(renderer != nullptr);

	std::vector<u8> pixels(4u * 4u * 4u, 255);

	const wgfx::TextureHandle texture{
		renderer->create_texture({ 4, 4, pixels }) };
	REQUIRE(texture);

	wgfx::MaterialDesc desc;
	desc.baseColorTexture = texture;
	desc.metallicRoughnessTexture = texture;
	desc.normalTexture = texture;
	desc.occlusionTexture = texture;
	desc.emissiveTexture = texture;

	const wgfx::MaterialHandle material{
		renderer->create_material(desc) };
	REQUIRE(material);

	renderer->destroy_texture(texture);
	renderer->destroy_material(material);
}

TEST_CASE("renderer keeps metallic-roughness and occlusion separate",
	"[renderer][gpu]")
{
	auto renderer = wgfx::Renderer::create(
		{}, wgfx::NativeWindow{});
	REQUIRE(renderer != nullptr);

	std::vector<u8> pixels(4u * 4u * 4u, 255);

	wgfx::TextureDesc maskDesc{ 4, 4, pixels };
	maskDesc.format = wgfx::TextureFormat::RGBA8Unorm;

	const wgfx::TextureHandle metalRough{
		renderer->create_texture(maskDesc) };
	REQUIRE(metalRough);

	const wgfx::TextureHandle occlusion{
		renderer->create_texture(maskDesc) };
	REQUIRE(occlusion);
	REQUIRE(metalRough.id != occlusion.id);

	wgfx::MaterialDesc desc;
	desc.metallicRoughnessTexture = metalRough;
	desc.occlusionTexture = occlusion;

	const wgfx::MaterialHandle material{
		renderer->create_material(desc) };
	REQUIRE(material);

	renderer->destroy_texture(metalRough);
	renderer->destroy_texture(occlusion);
	renderer->destroy_material(material);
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
		{ { 0.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 1.0f } },
		{ { 1.0f, 0.0f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 1.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 1.0f } },
		{ { 0.0f, 1.0f, 0.0f },{ 0.0f, 0.0f, 1.0f },{ 0.0f, 1.0f },
			{ 1.0f, 0.0f, 0.0f, 1.0f } }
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

	std::vector<wgfx::DirectionalLight> manyLights(
		wgfx::MaxDirectionalLights + 3);
	frame.lights = manyLights;
	REQUIRE_NOTHROW(renderer->render(frame));

	renderer->destroy_material(material);
	renderer->destroy_mesh(mesh);
}

TEST_CASE("renderer creates textures with explicit formats and cube faces",
	"[renderer][gpu]")
{
	auto renderer = wgfx::Renderer::create(
		{}, wgfx::NativeWindow{});
	REQUIRE(renderer != nullptr);

	std::vector<u8> rgba8(4u * 4u * 4u, 255);

	wgfx::TextureDesc unorm{ 4, 4, rgba8 };
	unorm.format = wgfx::TextureFormat::RGBA8Unorm;
	unorm.sampler.wrapU = wgfx::TextureWrap::ClampToEdge;
	unorm.sampler.minFilter = wgfx::TextureFilter::Nearest;

	const wgfx::TextureHandle unormTexture{
		renderer->create_texture(unorm) };
	REQUIRE(unormTexture);

	std::vector<u8> rgba16f(4u * 4u * 8u, 0);
	wgfx::TextureDesc hdr{ 4, 4, rgba16f };
	hdr.format = wgfx::TextureFormat::RGBA16Float;
	hdr.generateMips = false;

	const wgfx::TextureHandle hdrTexture{
		renderer->create_texture(hdr) };
	REQUIRE(hdrTexture);

	std::vector<u8> rg16f(4u * 4u * 4u, 0);
	wgfx::TextureDesc brdf{ 4, 4, rg16f };
	brdf.format = wgfx::TextureFormat::RG16Float;
	brdf.generateMips = false;

	const wgfx::TextureHandle brdfTexture{
		renderer->create_texture(brdf) };
	REQUIRE(brdfTexture);

	std::vector<u8> cube(4u * 4u * 4u * 6u, 255);
	wgfx::TextureDesc cubeDesc{ 4, 4, cube };
	cubeDesc.type = wgfx::TextureType::Cube;
	cubeDesc.layers = 6;

	const wgfx::TextureHandle cubeTexture{
		renderer->create_texture(cubeDesc) };
	REQUIRE(cubeTexture);

	renderer->destroy_texture(cubeTexture);
	renderer->destroy_texture(brdfTexture);
	renderer->destroy_texture(hdrTexture);
	renderer->destroy_texture(unormTexture);
}

TEST_CASE("renderer clear color is configurable",
	"[renderer][gpu]")
{
	auto renderer = wgfx::Renderer::create(
		{}, wgfx::NativeWindow{});
	REQUIRE(renderer != nullptr);
	REQUIRE(renderer->clear_color().a == 1.0f);

	renderer->set_clear_color({ 0.25f, 0.5f, 0.75f, 1.0f });
	REQUIRE(renderer->clear_color().r == 0.25f);
	REQUIRE(renderer->clear_color().g == 0.5f);
	REQUIRE(renderer->clear_color().b == 0.75f);

	REQUIRE_NOTHROW(renderer->render({}));
}
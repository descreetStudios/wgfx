#pragma once

#include <cstdint>
#include <span>

#include <wcore/types.hpp>

#include <glm/glm.hpp>

namespace wgfx
{
	struct Vertex
	{
		glm::vec3 position;
		glm::vec3 normal;
		glm::vec2 uv;
	};

	struct MeshHandle
	{
		u64 id{ 0 };

		explicit operator bool() const noexcept { return id != 0; }
	};

	struct MaterialHandle
	{
		u64 id{ 0 };

		explicit operator bool() const noexcept { return id != 0; }
	};

	struct TextureHandle
	{
		u64 id{ 0 };

		explicit operator bool() const noexcept { return id != 0; }
	};

	struct MeshDesc
	{
		std::span<const Vertex> vertices;
		std::span<const u32> indices;
	};

	struct TextureDesc
	{
		unsigned width{ 0 };
		unsigned height{ 0 };
		std::span<const u8> pixels;
	};

	struct MaterialDesc
	{
		glm::vec4 baseColor{ 1.0f };
		float metallic{ 0.0f };
		float roughness{ 1.0f };
		TextureHandle baseColorTexture{};
	};

	inline constexpr unsigned MaxDirectionalLights{ 4 };

	struct CameraData
	{
		glm::mat4 view{ 1.0f };
		glm::mat4 projection{ 1.0f };
		glm::vec3 position{ 0.0f };
	};

	struct DirectionalLight
	{
		glm::vec3 direction{ 0.0f, -1.0f, 0.0f };
		glm::vec3 color{ 1.0f };
		float intensity{ 1.0f };
	};

	struct RenderItem
	{
		MeshHandle mesh;
		MaterialHandle material;
		glm::mat4 model{ 1.0f };
	};

	struct RenderFrame
	{
		CameraData camera;
		std::span<const RenderItem> items;
		std::span<const DirectionalLight> lights;
	};
} // namespace wgfx
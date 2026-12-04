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
		glm::vec4 tangent{ 0.0f, 0.0f, 0.0f, 0.0f };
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

	enum class TextureFormat : u8
	{
		RGBA8Srgb,
		RGBA8Unorm,
		RGBA16Float,
		RG16Float,
	};

	enum class TextureType : u8
	{
		Texture2D,
		Cube,
	};

	enum class TextureWrap : u8
	{
		Repeat,
		MirroredRepeat,
		ClampToEdge,
		ClampToBorder,
	};

	enum class TextureFilter : u8
	{
		Nearest,
		Linear,
	};

	struct TextureSamplerDesc
	{
		TextureWrap wrapU{ TextureWrap::Repeat };
		TextureWrap wrapV{ TextureWrap::Repeat };
		TextureWrap wrapW{ TextureWrap::Repeat };
		TextureFilter minFilter{ TextureFilter::Linear };
		TextureFilter magFilter{ TextureFilter::Linear };
	};

	struct TextureDesc
	{
		unsigned width{ 0 };
		unsigned height{ 0 };
		std::span<const u8> pixels;
		TextureFormat format{ TextureFormat::RGBA8Srgb };
		TextureType type{ TextureType::Texture2D };
		unsigned layers{ 0 };
		unsigned mipLevels{ 0 };
		bool generateMips{ true };
		TextureSamplerDesc sampler{};
	};

	struct MaterialDesc
	{
		glm::vec4 baseColor{ 1.0f };
		float metallic{ 0.0f };
		float roughness{ 1.0f };
		TextureHandle baseColorTexture{};
		TextureHandle metallicRoughnessTexture{};
		TextureHandle normalTexture{};
		float normalScale{ 1.0f };
		TextureHandle occlusionTexture{};
		float occlusionStrength{ 1.0f };
		TextureHandle emissiveTexture{};
		glm::vec3 emissiveFactor{ 0.0f };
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
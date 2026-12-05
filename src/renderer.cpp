#include <wgfx/renderer.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <exception>
#include <unordered_map>
#include <vector>

#include <wcore/log.hpp>

#include "vulkan/context.hpp"
#include "vulkan/presenter.hpp"
#include "vulkan/mesh.hpp"
#include "vulkan/texture.hpp"

namespace wgfx
{
	static vulkan::InstanceDesc to_instance_desc(
		const RendererDesc& desc)
	{
		vulkan::InstanceDesc out{};
		out.appName = desc.appName.empty() ?
			"wgfx app" : std::string{ desc.appName };
		out.engineName = desc.engineName.empty() ?
			"wgfx" : std::string{ desc.engineName };
		out.appVersion = desc.appVersion;
#ifdef WGFX_DEBUG
		out.enableValidation = desc.enableValidation;
#else
		out.enableValidation = false;
#endif
		out.enableDebugUtils = true;
		return out;
	}

	struct MaterialData
	{
		MaterialDesc desc{};
		VkDescriptorSet descriptorSet{ VK_NULL_HANDLE };
	};

	constexpr std::array<TextureHandle MaterialDesc::*,
		vulkan::MaterialTextureCount> MaterialTextureMembers{
		&MaterialDesc::baseColorTexture,
		&MaterialDesc::metallicRoughnessTexture,
		&MaterialDesc::normalTexture,
		&MaterialDesc::occlusionTexture,
		&MaterialDesc::emissiveTexture,
	};

	static bool material_references_texture(
		const MaterialDesc& desc, TextureHandle texture) noexcept
	{
		for (const auto member : MaterialTextureMembers)
		{
			if ((desc.*member).id == texture.id)
				return true;
		}

		return false;
	}

	static void clear_material_texture(
		MaterialDesc& desc, TextureHandle texture) noexcept
	{
		for (const auto member : MaterialTextureMembers)
		{
			if ((desc.*member).id == texture.id)
				(desc.*member) = {};
		}
	}

	struct Renderer::Impl
	{
		explicit Impl(const RendererDesc& desc,
			const NativeWindow& window)
			: context{ to_instance_desc(desc), window, desc.vsync }
			, presenter{ context }
			, width{ window.width }
			, height{ window.height }
			, clearColor{ desc.clearColor }
			, vsync{ desc.vsync }
		{
			const auto& queues = context.queues();
			WCORE_INFO(
				"Vulkan context created (api: {}, device: {}, "
				"graphics queue: {}, present queue: {}, validation: {}, "
				"debug utils: {}, surface: {})",
				context.api_version_string(),
				context.device_name(),
				queues.graphics ? static_cast<int>(*queues.graphics) : -1,
				queues.present ? static_cast<int>(*queues.present) : -1,
				context.validation_enabled(),
				context.debug_utils_enabled(),
				context.has_surface());

			if (context.has_swapchain())
			{
				const vulkan::Swapchain& swapchain{
					context.swapchain() };
				WCORE_INFO(
					"Vulkan swapchain ready ({}x{}, {} images, "
					"format {})", swapchain.width(),
					swapchain.height(), swapchain.image_count(),
					static_cast<int>(swapchain.format()));
			}
			else
			{
				WCORE_INFO(
					"Vulkan swapchain not created "
					"(no surface or zero-sized window)");
			}
		}

		~Impl()
		{
			presenter.wait_idle();
		}

		vulkan::MaterialTexture resolve_texture(
			TextureHandle handle, VkImageView fallbackView,
			VkSampler fallbackSampler,
			TextureHandle& resolved) const
		{
			resolved = handle;
			if (!handle)
				return { fallbackView, fallbackSampler };

			const auto found{ textures.find(handle.id) };
			if (found == textures.end())
			{
				resolved = {};
				return { fallbackView, fallbackSampler };
			}

			return { found->second.view(), found->second.sampler() };
		}

		vulkan::MaterialTextures build_material_textures(
			MaterialDesc& desc) const
		{
			vulkan::MaterialTextures out{};

			out[vulkan::MaterialBaseColor] = resolve_texture(
				desc.baseColorTexture,
				presenter.default_texture_view(),
				presenter.default_texture_sampler(),
				desc.baseColorTexture);

			out[vulkan::MaterialMetallicRoughness] = resolve_texture(
				desc.metallicRoughnessTexture,
				presenter.default_texture_view(),
				presenter.default_texture_sampler(),
				desc.metallicRoughnessTexture);

			out[vulkan::MaterialNormal] = resolve_texture(
				desc.normalTexture,
				presenter.default_normal_view(),
				presenter.default_normal_sampler(),
				desc.normalTexture);

			out[vulkan::MaterialOcclusion] = resolve_texture(
				desc.occlusionTexture,
				presenter.default_texture_view(),
				presenter.default_texture_sampler(),
				desc.occlusionTexture);

			out[vulkan::MaterialEmissive] = resolve_texture(
				desc.emissiveTexture,
				presenter.default_emissive_view(),
				presenter.default_emissive_sampler(),
				desc.emissiveTexture);

			return out;
		}

		vulkan::Context context;
		std::unordered_map<u64, vulkan::Mesh> meshes;
		std::unordered_map<u64, vulkan::Texture> textures;
		std::unordered_map<u64, MaterialData> materials;
		vulkan::Presenter presenter;
		std::vector<vulkan::DrawItem> draws;

		unsigned width{ 0 };
		unsigned height{ 0 };
		glm::vec4 clearColor{ 0.05f, 0.06f, 0.09f, 1.0f };
		bool vsync{ true };

		u64 nextMesh{ 1 };
		u64 nextMaterial{ 1 };
		u64 nextTexture{ 1 };
	};

	Renderer::Renderer(std::unique_ptr<Impl> impl)
		: mImpl{ std::move(impl) }
	{
	}

	Renderer::~Renderer() = default;

	std::unique_ptr<Renderer> Renderer::create(
		const RendererDesc& desc, const NativeWindow& window)
	{
		return std::unique_ptr<Renderer>{
			new Renderer{ std::make_unique<Impl>(desc, window) } };
	}

	unsigned Renderer::api_version() const noexcept
	{
		return mImpl->context.api_version();
	}

	bool Renderer::has_surface() const noexcept
	{
		return mImpl->context.has_surface();
	}

	bool Renderer::has_swapchain() const noexcept
	{
		return mImpl->context.has_swapchain();
	}

	unsigned Renderer::swapchain_image_count() const noexcept
	{
		return mImpl->context.swapchain().image_count();
	}

	glm::vec4 Renderer::clear_color() const noexcept
	{
		return mImpl->clearColor;
	}

	void Renderer::set_clear_color(glm::vec4 color) noexcept
	{
		mImpl->clearColor = color;
	}

	bool Renderer::vsync() const noexcept
	{
		return mImpl->vsync;
	}

	void Renderer::set_vsync(bool enabled)
	{
		if (mImpl->vsync == enabled)
			return;

		try
		{
			mImpl->presenter.wait_idle();
			mImpl->context.set_vsync(enabled);
			mImpl->vsync = mImpl->context.vsync();
			mImpl->presenter.recreate(mImpl->context);
		}
		catch (const std::exception& ex)
		{
			mImpl->vsync = mImpl->context.vsync();
			mImpl->presenter.mark_needs_recreate();
			WCORE_ERROR(
				"failed to set vsync: {}", ex.what());
		}
	}

	MeshHandle Renderer::create_mesh(const MeshDesc& mesh)
	{
		const u64 id{ mImpl->nextMesh };

		mImpl->meshes.try_emplace(id,
			mImpl->context.allocator(),
			mImpl->context.graphics_queue(),
			mImpl->context.queues().graphics.value_or(0),
			mesh.vertices, mesh.indices);

		++mImpl->nextMesh;
		return MeshHandle{ id };
	}

	void Renderer::destroy_mesh(MeshHandle mesh)
	{
		if (!mesh)
			return;

		mImpl->presenter.wait_idle();
		mImpl->meshes.erase(mesh.id);
	}

	MaterialHandle Renderer::create_material(const MaterialDesc& material)
	{
		const u64 id{ mImpl->nextMaterial++ };

		MaterialDesc resolved{ material };
		const vulkan::MaterialTextures textures{
			mImpl->build_material_textures(resolved) };

		MaterialData data;
		data.desc = resolved;
		data.descriptorSet = mImpl->presenter.create_material_set(
			textures);

		mImpl->materials.emplace(id, data);
		return MaterialHandle{ id };
	}

	void Renderer::destroy_material(MaterialHandle material)
	{
		if (!material)
			return;

		const auto found{ mImpl->materials.find(material.id) };
		if (found == mImpl->materials.end())
			return;

		mImpl->presenter.wait_idle();
		mImpl->presenter.destroy_material_set(
			found->second.descriptorSet);
		mImpl->materials.erase(found);
	}

	TextureHandle Renderer::create_texture(const TextureDesc& texture)
	{
		const u64 id{ mImpl->nextTexture };

		mImpl->textures.try_emplace(id,
			mImpl->context.allocator(),
			mImpl->context.graphics_queue(),
			mImpl->context.queues().graphics.value_or(0),
			texture);

		++mImpl->nextTexture;
		return TextureHandle{ id };
	}

	void Renderer::destroy_texture(TextureHandle texture)
	{
		if (!texture)
			return;

		const auto found = mImpl->textures.find(texture.id);
		if (found == mImpl->textures.end())
			return;

		mImpl->presenter.wait_idle();

		for (auto& entry : mImpl->materials)
		{
			MaterialData& material{ entry.second };
			if (!material_references_texture(
				material.desc, texture))
			{
				continue;
			}

			mImpl->presenter.destroy_material_set(
				material.descriptorSet);
			clear_material_texture(material.desc, texture);
			material.descriptorSet =
				mImpl->presenter.create_material_set(
					mImpl->build_material_textures(
						material.desc));
		}

		mImpl->textures.erase(found);
	}

	void Renderer::resize(unsigned width, unsigned height)
	{
		mImpl->width = width;
		mImpl->height = height;

		try
		{
			mImpl->presenter.wait_idle();
			mImpl->context.resize(width, height);
			mImpl->presenter.recreate(mImpl->context);
		}
		catch (const std::exception& ex)
		{
			mImpl->presenter.mark_needs_recreate();
			WCORE_ERROR(
				"failed to recreate swapchain: {}", ex.what());
		}
	}

	void Renderer::render(const RenderFrame& frame)
	{
		if (mImpl->presenter.needs_recreate())
			resize(mImpl->width, mImpl->height);

		std::vector<vulkan::DrawItem>& draws{ mImpl->draws };
		draws.clear();

		if (draws.capacity() < frame.items.size())
			draws.reserve(frame.items.size());

		glm::mat4 projection{ frame.camera.projection };
		projection[1][1] *= -1.0f;

		const glm::mat4 viewProjection{ projection * frame.camera.view };

		vulkan::FrameUniforms frameUniforms;
		frameUniforms.viewProjection = viewProjection;
		frameUniforms.cameraPosition =
			glm::vec4{ frame.camera.position, 1.0f };

		const std::size_t lightCount{ std::min<std::size_t>(
			frame.lights.size(), MaxDirectionalLights) };
		frameUniforms.lightCount.x =
			static_cast<unsigned>(lightCount);

		for (std::size_t i{ 0 }; i < lightCount; ++i)
		{
			const DirectionalLight& light{ frame.lights[i] };
			const glm::vec3 direction{
				glm::length(light.direction) > 0.0f
					? glm::normalize(-light.direction)
					: glm::vec3{ 0.0f, 1.0f, 0.0f } };

			frameUniforms.lightDirection[i] =
				glm::vec4{ direction, light.intensity };
			frameUniforms.lightColor[i] =
				glm::vec4{ light.color, 0.0f };
		}

		for (const RenderItem& item : frame.items)
		{
			const auto mesh = mImpl->meshes.find(item.mesh.id);
			if (mesh == mImpl->meshes.end())
				continue;

			vulkan::DrawItem draw{};
			draw.vertexBuffer = mesh->second.vertex_buffer();
			draw.indexBuffer = mesh->second.index_buffer();
			draw.indexCount = mesh->second.index_count();
			draw.object.model = item.model;
			draw.object.normalMatrix =
				glm::transpose(glm::inverse(item.model));

			const auto material =
				mImpl->materials.find(item.material.id);
			if (material != mImpl->materials.end())
			{
				draw.materialSet =
					material->second.descriptorSet;
				draw.material = &material->second.desc;
			}
			else
			{
				draw.materialSet =
					mImpl->presenter.default_material_set();
			}

			draws.push_back(draw);
		}

		mImpl->presenter.render(
			mImpl->context, frameUniforms,
			mImpl->clearColor, draws);
	}
} // namespace wgfx
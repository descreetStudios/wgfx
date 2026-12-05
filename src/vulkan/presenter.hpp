#pragma once

#include <array>
#include <span>
#include <vector>

#include <glm/glm.hpp>

#include <wcore/types.hpp>

#include <wgfx/frame.hpp>

#include "buffer.hpp"
#include "depth.hpp"
#include "pipeline.hpp"
#include "texture.hpp"

namespace wgfx::vulkan
{
	class Context;
	class Swapchain;

	struct FrameUniforms
	{
		glm::mat4 viewProjection{ 1.0f };
		glm::vec4 cameraPosition{ 0.0f };
		glm::vec4 lightDirection[MaxDirectionalLights]{};
		glm::vec4 lightColor[MaxDirectionalLights]{};
		glm::uvec4 lightCount{ 0u };
	};

	struct ObjectUniforms
	{
		glm::mat4 model{ 1.0f };
		glm::mat4 normalMatrix{ 1.0f };
		glm::vec4 baseColor{ 1.0f };
		glm::vec4 materialParams{ 0.0f, 1.0f, 1.0f, 1.0f };
		glm::vec4 emissiveFactor{ 0.0f };
	};

	static_assert(sizeof(FrameUniforms) % 16 == 0);
	static_assert(sizeof(ObjectUniforms) % 16 == 0);

	enum MaterialTextureBinding : unsigned
	{
		MaterialBaseColor = 0,
		MaterialMetallicRoughness,
		MaterialNormal,
		MaterialOcclusion,
		MaterialEmissive,
		MaterialTextureCount,
	};

	struct MaterialTexture
	{
		VkImageView view{ VK_NULL_HANDLE };
		VkSampler sampler{ VK_NULL_HANDLE };
	};

	using MaterialTextures =
		std::array<MaterialTexture, MaterialTextureCount>;

	struct DrawItem
	{
		VkBuffer vertexBuffer{ VK_NULL_HANDLE };
		VkBuffer indexBuffer{ VK_NULL_HANDLE };
		unsigned indexCount{ 0 };
		ObjectUniforms object{};

		const MaterialDesc* material{ nullptr };
		VkDescriptorSet materialSet{ VK_NULL_HANDLE };
	};

	class Presenter
	{
	public:
		static constexpr unsigned FramesInFlight{ 3 };
		static constexpr unsigned MaxDraws{ 4096 };
		static constexpr unsigned MaxMaterials{ 128 };

		Presenter() = default;
		explicit Presenter(const Context& context);
		~Presenter();

		Presenter(const Presenter&) = delete;
		Presenter& operator=(const Presenter&) = delete;

		bool valid() const noexcept
		{
			return mDevice != VK_NULL_HANDLE && mPipeline.valid();
		}

		bool needs_recreate() const noexcept { return mNeedsRecreate; }
		void mark_needs_recreate() noexcept { mNeedsRecreate = true; }

		void recreate(const Context& context);

		VkDescriptorSet create_material_set(
			const MaterialTextures& textures);
		void destroy_material_set(VkDescriptorSet set) const noexcept;

		VkImageView default_texture_view() const noexcept
		{
			return mDefaultTexture.view();
		}

		VkSampler default_texture_sampler() const noexcept
		{
			return mDefaultTexture.sampler();
		}

		VkImageView default_normal_view() const noexcept
		{
			return mDefaultNormalTexture.view();
		}

		VkSampler default_normal_sampler() const noexcept
		{
			return mDefaultNormalTexture.sampler();
		}

		VkImageView default_emissive_view() const noexcept
		{
			return mDefaultEmissiveTexture.view();
		}

		VkSampler default_emissive_sampler() const noexcept
		{
			return mDefaultEmissiveTexture.sampler();
		}

		VkDescriptorSet default_material_set() const noexcept
		{
			return mDefaultMaterialSet;
		}

		void render(const Context& context,
			const FrameUniforms& frameUniforms,
			glm::vec4 clearColor,
			std::span<const DrawItem> draws) noexcept;

		void wait_idle() const noexcept;

	private:
		void create(const Context& context);
		void create_sync_objects();
		void create_set_layouts();
		void create_material_pool();
		void create_default_texture(const Context& context);
		void create_swapchain_resources(const Context& context);
		void create_command_buffers();
		void create_uniform_buffers(const Context& context);
		void create_frame_descriptor_resources();
		void create_object_descriptor_resources();
		void create_depth_buffers(const Context& context,
			const Swapchain& swapchain);
		void create_render_finished_semaphores(unsigned imageCount);
		bool update_uniforms(unsigned frame,
			const FrameUniforms& frameUniforms,
			std::span<const DrawItem> draws) noexcept;
		void record(unsigned frame, const Swapchain& swapchain,
			unsigned imageIndex, VkClearColorValue clearColor,
			std::span<const DrawItem> draws) noexcept;
		void report(VkResult result) const noexcept;
		void destroy_swapchain_resources() noexcept;
		void destroy() noexcept;

		VkDevice mDevice{ VK_NULL_HANDLE };
		VkQueue mGraphics{ VK_NULL_HANDLE };
		VkQueue mPresent{ VK_NULL_HANDLE };
		unsigned mGraphicsFamily{ 0 };

		Pipeline mPipeline;

		VkDescriptorSetLayout mFrameSetLayout{ VK_NULL_HANDLE };
		VkDescriptorSetLayout mObjectSetLayout{ VK_NULL_HANDLE };
		VkDescriptorSetLayout mMaterialSetLayout{ VK_NULL_HANDLE };
		VkDescriptorPool mFramePool{ VK_NULL_HANDLE };
		VkDescriptorPool mObjectPool{ VK_NULL_HANDLE };
		VkDescriptorPool mMaterialPool{ VK_NULL_HANDLE };
		std::array<VkDescriptorSet, FramesInFlight> mFrameSets{};
		std::array<VkDescriptorSet, FramesInFlight> mObjectSets{};
		VkDescriptorSet mDefaultMaterialSet{ VK_NULL_HANDLE };
		Texture mDefaultTexture;
		Texture mDefaultNormalTexture;
		Texture mDefaultEmissiveTexture;

		VkCommandPool mCommandPool{ VK_NULL_HANDLE };
		std::vector<VkCommandBuffer> mCommands;

		std::array<Buffer, FramesInFlight> mFrameUniformBuffers;
		std::array<void*, FramesInFlight> mFrameMapped{};

		std::array<Buffer, FramesInFlight> mObjectUniformBuffers;
		std::array<void*, FramesInFlight> mObjectMapped{};
		VkDeviceSize mObjectUniformStride{ 0 };

		VkFormat mDepthFormat{ VK_FORMAT_UNDEFINED };
		std::array<DepthBuffer, FramesInFlight> mDepthBuffers;

		std::array<VkSemaphore, FramesInFlight> mImageAvailable{};
		std::vector<VkSemaphore> mRenderFinished;
		std::array<VkFence, FramesInFlight> mInFlight{};

		PFN_vkWaitForPresentKHR mWaitForPresent{ nullptr };
		u64 mPresentId{ 1 };
		u64 mCompletedPresentId{ 0 };
		std::vector<u64> mImagePresentIds;

		unsigned mFrame{ 0 };
		bool mNeedsRecreate{ false };
	};
} // namespace wgfx::vulkan
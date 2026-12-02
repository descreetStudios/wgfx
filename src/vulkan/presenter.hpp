#pragma once

#include <array>
#include <vector>
#include <span>

#include <glm/glm.hpp>

#include "buffer.hpp"
#include "depth.hpp"
#include "pipeline.hpp"

namespace wgfx::vulkan
{
	class Context;
	class Swapchain;

	struct DrawItem
	{
		VkBuffer vertexBuffer{ VK_NULL_HANDLE };
		VkBuffer indexBuffer{ VK_NULL_HANDLE };
		unsigned indexCount{ 0 };
		glm::mat4 mvp{ 1.0f };
		glm::mat4 model{ 1.0f };
	};

	class Presenter
	{
	public:
		static constexpr unsigned FramesInFlight{ 3 };
		static constexpr unsigned MaxDraws{ 64 };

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

		void release() noexcept;
		void recreate(const Context& context);

		void render(const Context& context, glm::vec4 clearColor,
			std::span<const DrawItem> draws) noexcept;

		void wait_idle() const noexcept;

	private:
		void create(const Context& context);
		void create_sync_objects();
		void create_command_buffers();
		void create_uniform_buffers(const Context& context);
		void create_descriptor_resources();
		void create_depth_buffers(const Context& context,
			const Swapchain& swapchain);
		void create_render_finished_semaphores(unsigned imageCount);
		bool update_uniforms(unsigned frame,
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
		VkCommandPool mCommandPool{ VK_NULL_HANDLE };
		std::vector<VkCommandBuffer> mCommands;

		VkDescriptorSetLayout mDescriptorSetLayout{ VK_NULL_HANDLE };
		VkDescriptorPool mDescriptorPool{ VK_NULL_HANDLE };
		std::array<VkDescriptorSet, FramesInFlight> mDescriptorSets{};
		std::array<Buffer, FramesInFlight> mUniformBuffers;
		std::array<void*, FramesInFlight> mUniformMapped{};
		VkDeviceSize mUniformStride{ 0 };

		VkFormat mDepthFormat{ VK_FORMAT_UNDEFINED };
		std::array<DepthBuffer, FramesInFlight> mDepthBuffers;

		std::array<VkSemaphore, FramesInFlight> mImageAvailable{};
		std::vector<VkSemaphore> mRenderFinished;
		std::array<VkFence, FramesInFlight> mInFlight{};

		unsigned mFrame{ 0 };
		bool mNeedsRecreate{ false };
	};
} // namespace wgfx::vulkan

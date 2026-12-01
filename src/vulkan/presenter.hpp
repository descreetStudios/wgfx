#pragma once

#include <array>
#include <vector>
#include <span>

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
	};

	class Presenter
	{
	public:
		static constexpr unsigned FramesInFlight{ 3 };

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

		VkResult render(const Context& context,
			VkClearColorValue clearColor,
			std::span<const DrawItem> draws) noexcept;

		void wait_idle() const noexcept;

	private:
		void create(const Context& context);
		void create_sync_objects();
		void create_command_buffers();
		void create_render_finished_semaphores(unsigned imageCount);
		void record(unsigned frame, const Swapchain& swapchain,
			unsigned imageIndex, VkClearColorValue clearColor,
			std::span<const DrawItem> draws) noexcept;
		void destroy_swapchain_resources() noexcept;
		void destroy() noexcept;

		VkDevice mDevice{ VK_NULL_HANDLE };
		VkQueue mGraphics{ VK_NULL_HANDLE };
		VkQueue mPresent{ VK_NULL_HANDLE };
		unsigned mGraphicsFamily{ 0 };

		Pipeline mPipeline;
		VkCommandPool mCommandPool{ VK_NULL_HANDLE };
		std::vector<VkCommandBuffer> mCommands;

		std::array<VkSemaphore, FramesInFlight> mImageAvailable{};
		std::vector<VkSemaphore> mRenderFinished;
		std::array<VkFence, FramesInFlight> mInFlight{};

		unsigned mFrame{ 0 };
		bool mNeedsRecreate{ false };
	};
} // namespace wgfx::vulkan

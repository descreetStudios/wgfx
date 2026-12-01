#pragma once

#include <array>
#include <vector>

#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	class Context;
	class Swapchain;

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
			return mDevice != VK_NULL_HANDLE && !mFramebuffers.empty();
		}

		bool needs_recreate() const noexcept { return mNeedsRecreate; }

		void release() noexcept;

		void recreate(const Context& context);

		VkResult render(const Context& context,
			VkClearColorValue clearColor) noexcept;

		void wait_idle() const noexcept;

	private:
		void create(const Context& context);
		void create_sync_objects();
		void create_render_pass(VkFormat format);
		void create_framebuffers(const Swapchain& swapchain);
		void create_render_finished_semaphores(unsigned imageCount);
		void record(unsigned frame, const Swapchain& swapchain,
			unsigned imageIndex, VkClearColorValue clearColor) noexcept;
		void destroy_swapchain_resources() noexcept;
		void destroy() noexcept;

		VkDevice mDevice{ VK_NULL_HANDLE };
		VkQueue mGraphics{ VK_NULL_HANDLE };
		VkQueue mPresent{ VK_NULL_HANDLE };
		unsigned mGraphicsFamily{ 0 };

		VkRenderPass mRenderPass{ VK_NULL_HANDLE };
		VkCommandPool mCommandPool{ VK_NULL_HANDLE };
		std::vector<VkFramebuffer> mFramebuffers;
		std::vector<VkCommandBuffer> mCommands;

		std::array<VkSemaphore, FramesInFlight> mImageAvailable{};
		std::vector<VkSemaphore> mRenderFinished;
		std::array<VkFence, FramesInFlight> mInFlight{};

		unsigned mFrame{ 0 };
		bool mNeedsRecreate{ false };
	};
} // namespace wgfx::vulkan
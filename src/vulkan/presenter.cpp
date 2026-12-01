#include "presenter.hpp"

#include <limits>

#include <wcore/types.hpp>

#include "common.hpp"
#include "context.hpp"
#include "swapchain.hpp"

namespace wgfx::vulkan
{
	Presenter::Presenter(const Context& context)
	{
		create(context);
	}

	Presenter::~Presenter()
	{
		destroy();
	}

	void Presenter::create(const Context& context)
	{
		mDevice = context.device();
		mGraphics = context.graphics_queue();
		mPresent = context.present_queue();
		mGraphicsFamily = context.queues().graphics.value_or(0);

		if (mDevice == VK_NULL_HANDLE || mGraphics == VK_NULL_HANDLE)
			return;

		try
		{
			create_sync_objects();

			if (context.has_swapchain())
			{
				create_render_pass(context.swapchain().format());
				create_framebuffers(context.swapchain());
				create_render_finished_semaphores(
					context.swapchain().image_count());
			}
		}
		catch (...)
		{
			destroy();
			throw;
		}
	}

	void Presenter::create_sync_objects()
	{
		const VkSemaphoreCreateInfo semaphoreInfo{
			VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
		const VkFenceCreateInfo fenceInfo{
			VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
			nullptr, VK_FENCE_CREATE_SIGNALED_BIT };

		for (unsigned i{ 0 }; i < FramesInFlight; ++i)
		{
			VkResult result{ vkCreateSemaphore(
				mDevice, &semaphoreInfo, nullptr, &mImageAvailable[i]) };
			if (result != VK_SUCCESS)
				fail(result, "vkCreateSemaphore");

			result = vkCreateFence(
				mDevice, &fenceInfo, nullptr, &mInFlight[i]);
			if (result != VK_SUCCESS)
				fail(result, "vkCreateFence");
		}
	}

	void Presenter::create_render_finished_semaphores(unsigned imageCount)
	{
		const VkSemaphoreCreateInfo semaphoreInfo{
			VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };

		mRenderFinished.reserve(imageCount);
		for (unsigned i{ 0 }; i < imageCount; ++i)
		{
			VkSemaphore semaphore{ VK_NULL_HANDLE };
			const VkResult result{ vkCreateSemaphore(
				mDevice, &semaphoreInfo, nullptr, &semaphore) };
			if (result != VK_SUCCESS)
				fail(result, "vkCreateSemaphore");

			mRenderFinished.push_back(semaphore);
		}

		if (mRenderFinished.empty())
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating render-finished semaphores "
				"for a swapchain with no images");
	}

	void Presenter::create_render_pass(VkFormat format)
	{
		VkAttachmentDescription color{};
		color.format = format;
		color.samples = VK_SAMPLE_COUNT_1_BIT;
		color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

		const VkAttachmentReference colorRef{
			0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };

		VkSubpassDescription subpass{};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorRef;

		VkSubpassDependency acquire{};
		acquire.srcSubpass = VK_SUBPASS_EXTERNAL;
		acquire.dstSubpass = 0;
		acquire.srcStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		acquire.srcAccessMask = 0;
		acquire.dstStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		acquire.dstAccessMask =
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		VkSubpassDependency release{};
		release.srcSubpass = 0;
		release.dstSubpass = VK_SUBPASS_EXTERNAL;
		release.srcStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		release.srcAccessMask =
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		release.dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
		release.dstAccessMask = 0;

		const VkSubpassDependency dependencies[]{ acquire, release };

		VkRenderPassCreateInfo info{
			VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
		info.attachmentCount = 1;
		info.pAttachments = &color;
		info.subpassCount = 1;
		info.pSubpasses = &subpass;
		info.dependencyCount = 2;
		info.pDependencies = dependencies;

		const VkResult result{ vkCreateRenderPass(
			mDevice, &info, nullptr, &mRenderPass) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateRenderPass");
	}

	void Presenter::create_framebuffers(const Swapchain& swapchain)
	{
		for (VkImageView view : swapchain.image_views())
		{
			VkFramebufferCreateInfo info{
				VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
			info.renderPass = mRenderPass;
			info.attachmentCount = 1;
			info.pAttachments = &view;
			info.width = swapchain.width();
			info.height = swapchain.height();
			info.layers = 1;

			VkFramebuffer framebuffer{ VK_NULL_HANDLE };
			const VkResult result{ vkCreateFramebuffer(
				mDevice, &info, nullptr, &framebuffer) };
			if (result != VK_SUCCESS)
				fail(result, "vkCreateFramebuffer");

			mFramebuffers.push_back(framebuffer);
		}

		if (mFramebuffers.empty())
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating framebuffers for a swapchain with no images");

		const VkCommandPoolCreateInfo poolInfo{
			VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
			nullptr,
			VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
			mGraphicsFamily };

		VkResult result{ vkCreateCommandPool(
			mDevice, &poolInfo, nullptr, &mCommandPool) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateCommandPool");

		const VkCommandBufferAllocateInfo allocInfo{
			VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
			nullptr, mCommandPool,
			VK_COMMAND_BUFFER_LEVEL_PRIMARY, FramesInFlight };

		mCommands.resize(FramesInFlight);
		result = vkAllocateCommandBuffers(
			mDevice, &allocInfo, mCommands.data());
		if (result != VK_SUCCESS)
			fail(result, "vkAllocateCommandBuffers");
	}

	void Presenter::release() noexcept
	{
		destroy();
	}

	void Presenter::recreate(const Context& context)
	{
		destroy();
		create(context);
	}

	void Presenter::record(unsigned frame, const Swapchain& swapchain,
		unsigned imageIndex, VkClearColorValue clearColor) noexcept
	{
		const VkCommandBuffer cmd{ mCommands[frame] };
		vkResetCommandBuffer(cmd, 0);

		const VkCommandBufferBeginInfo begin{
			VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
			nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr };
		vkBeginCommandBuffer(cmd, &begin);

		VkClearValue clear{};
		clear.color = clearColor;

		VkRenderPassBeginInfo renderPassInfo{
			VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
		renderPassInfo.renderPass = mRenderPass;
		renderPassInfo.framebuffer = mFramebuffers[imageIndex];
		renderPassInfo.renderArea.offset = { 0, 0 };
		renderPassInfo.renderArea.extent = swapchain.extent();
		renderPassInfo.clearValueCount = 1;
		renderPassInfo.pClearValues = &clear;

		vkCmdBeginRenderPass(cmd, &renderPassInfo,
			VK_SUBPASS_CONTENTS_INLINE);
		vkCmdEndRenderPass(cmd);
		vkEndCommandBuffer(cmd);
	}

	VkResult Presenter::render(const Context& context,
		VkClearColorValue clearColor) noexcept
	{
		if (!valid() || mPresent == VK_NULL_HANDLE)
			return VK_SUCCESS;

		const unsigned frame{ mFrame };
		const VkFence fence{ mInFlight[frame] };

		VkResult result{ vkWaitForFences(
			mDevice, 1, &fence, VK_TRUE,
			std::numeric_limits<u64>::max()) };
		if (result != VK_SUCCESS)
			return result;
		result = vkResetFences(mDevice, 1, &fence);
		if (result != VK_SUCCESS)
			return result;

		u32 imageIndex{ 0 };
		result = vkAcquireNextImageKHR(mDevice,
			context.swapchain().handle(),
			std::numeric_limits<u64>::max(),
			mImageAvailable[frame], VK_NULL_HANDLE, &imageIndex);

		if (result == VK_ERROR_OUT_OF_DATE_KHR ||
			result == VK_ERROR_SURFACE_LOST_KHR)
		{
			mNeedsRecreate = true;
			return result;
		}
		if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
			return result;
		if (result == VK_SUBOPTIMAL_KHR)
			mNeedsRecreate = true;

		if (static_cast<size_t>(imageIndex) >= mFramebuffers.size() ||
			static_cast<size_t>(imageIndex) >= mRenderFinished.size())
		{
			mNeedsRecreate = true;
			return VK_ERROR_OUT_OF_DATE_KHR;
		}

		record(frame, context.swapchain(), imageIndex, clearColor);

		const VkSemaphore waitSemaphores[]{ mImageAvailable[frame] };
		const VkPipelineStageFlags waitStages[]{
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
		const VkSemaphore signalSemaphores[]{
			mRenderFinished[imageIndex] };
		const VkCommandBuffer commands[]{ mCommands[frame] };

		VkSubmitInfo submit{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
		submit.waitSemaphoreCount = 1;
		submit.pWaitSemaphores = waitSemaphores;
		submit.pWaitDstStageMask = waitStages;
		submit.commandBufferCount = 1;
		submit.pCommandBuffers = commands;
		submit.signalSemaphoreCount = 1;
		submit.pSignalSemaphores = signalSemaphores;

		result = vkQueueSubmit(mGraphics, 1, &submit, fence);
		if (result != VK_SUCCESS)
		{
			mNeedsRecreate = true;
			return result;
		}

		const VkSwapchainKHR swapchain{ context.swapchain().handle() };
		VkPresentInfoKHR present{ VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		present.waitSemaphoreCount = 1;
		present.pWaitSemaphores = signalSemaphores;
		present.swapchainCount = 1;
		present.pSwapchains = &swapchain;
		present.pImageIndices = &imageIndex;

		result = vkQueuePresentKHR(mPresent, &present);
		if (result != VK_SUCCESS)
			mNeedsRecreate = true;

		if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
			mFrame = (frame + 1) % FramesInFlight;

		return result;
	}

	void Presenter::destroy_swapchain_resources() noexcept
	{
		for (VkSemaphore semaphore : mRenderFinished)
			vkDestroySemaphore(mDevice, semaphore, nullptr);
		mRenderFinished.clear();

		for (VkFramebuffer framebuffer : mFramebuffers)
			vkDestroyFramebuffer(mDevice, framebuffer, nullptr);
		mFramebuffers.clear();

		mCommands.clear();

		if (mCommandPool != VK_NULL_HANDLE)
		{
			vkDestroyCommandPool(mDevice, mCommandPool, nullptr);
			mCommandPool = VK_NULL_HANDLE;
		}
		if (mRenderPass != VK_NULL_HANDLE)
		{
			vkDestroyRenderPass(mDevice, mRenderPass, nullptr);
			mRenderPass = VK_NULL_HANDLE;
		}
	}

	void Presenter::destroy() noexcept
	{
		if (mDevice == VK_NULL_HANDLE)
			return;

		vkDeviceWaitIdle(mDevice);
		destroy_swapchain_resources();

		for (unsigned i{ 0 }; i < FramesInFlight; ++i)
		{
			if (mInFlight[i] != VK_NULL_HANDLE)
				vkDestroyFence(mDevice, mInFlight[i], nullptr);
			if (mImageAvailable[i] != VK_NULL_HANDLE)
				vkDestroySemaphore(mDevice, mImageAvailable[i], nullptr);

			mInFlight[i] = VK_NULL_HANDLE;
			mImageAvailable[i] = VK_NULL_HANDLE;
		}

		mDevice = VK_NULL_HANDLE;
		mGraphics = VK_NULL_HANDLE;
		mPresent = VK_NULL_HANDLE;
		mGraphicsFamily = 0;
		mFrame = 0;
		mNeedsRecreate = false;
	}

	void Presenter::wait_idle() const noexcept
	{
		if (mDevice != VK_NULL_HANDLE)
			vkDeviceWaitIdle(mDevice);
	}
} // namespace wgfx::vulkan
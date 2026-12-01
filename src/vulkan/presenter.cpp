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
				const Swapchain& swapchain{ context.swapchain() };
				create_command_buffers();
				mPipeline.create(mDevice, swapchain.format());
				create_render_finished_semaphores(
					swapchain.image_count());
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

	void Presenter::create_command_buffers()
	{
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
		unsigned imageIndex, VkClearColorValue clearColor,
		std::span<const DrawItem> draws) noexcept
	{
		const VkCommandBuffer cmd{ mCommands[frame] };
		vkResetCommandBuffer(cmd, 0);

		const VkCommandBufferBeginInfo begin{
			VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
			nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr };
		vkBeginCommandBuffer(cmd, &begin);

		VkImageMemoryBarrier toColor{
			VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		toColor.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		toColor.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		toColor.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toColor.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toColor.image = swapchain.images()[imageIndex];
		toColor.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		toColor.subresourceRange.baseMipLevel = 0;
		toColor.subresourceRange.levelCount = 1;
		toColor.subresourceRange.baseArrayLayer = 0;
		toColor.subresourceRange.layerCount = 1;
		toColor.srcAccessMask = 0;
		toColor.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		vkCmdPipelineBarrier(cmd,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			0, 0, nullptr, 0, nullptr, 1, &toColor);

		VkClearValue clear{};
		clear.color = clearColor;

		VkRenderingAttachmentInfo colorAttachment{
			VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
		colorAttachment.imageView = swapchain.image_views()[imageIndex];
		colorAttachment.imageLayout =
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		colorAttachment.clearValue = clear;

		VkRenderingInfo rendering{
			VK_STRUCTURE_TYPE_RENDERING_INFO };
		rendering.renderArea.offset = { 0, 0 };
		rendering.renderArea.extent = swapchain.extent();
		rendering.layerCount = 1;
		rendering.colorAttachmentCount = 1;
		rendering.pColorAttachments = &colorAttachment;

		vkCmdBeginRendering(cmd, &rendering);

		VkViewport viewport{};
		viewport.width = static_cast<float>(swapchain.width());
		viewport.height = static_cast<float>(swapchain.height());
		viewport.minDepth = 0.0f;
		viewport.maxDepth = 1.0f;
		vkCmdSetViewport(cmd, 0, 1, &viewport);

		VkRect2D scissor{ { 0, 0 }, swapchain.extent() };
		vkCmdSetScissor(cmd, 0, 1, &scissor);

		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
			mPipeline.handle());

		const VkDeviceSize vertexOffset{ 0 };

		for (const DrawItem& draw : draws)
		{
			if (draw.vertexBuffer == VK_NULL_HANDLE ||
				draw.indexBuffer == VK_NULL_HANDLE ||
				draw.indexCount == 0)
			{
				continue;
			}

			vkCmdBindVertexBuffers(cmd, 0, 1,
				&draw.vertexBuffer, &vertexOffset);
			vkCmdBindIndexBuffer(cmd, draw.indexBuffer,
				0, VK_INDEX_TYPE_UINT32);
			vkCmdDrawIndexed(cmd, draw.indexCount,
				1, 0, 0, 0);
		}

		vkCmdEndRendering(cmd);

		VkImageMemoryBarrier toPresent{
			VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		toPresent.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toPresent.image = swapchain.images()[imageIndex];
		toPresent.subresourceRange = toColor.subresourceRange;
		toPresent.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		toPresent.dstAccessMask = 0;

		vkCmdPipelineBarrier(cmd,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
			0, 0, nullptr, 0, nullptr, 1, &toPresent);

		vkEndCommandBuffer(cmd);
	}

	VkResult Presenter::render(const Context& context,
		VkClearColorValue clearColor,
		std::span<const DrawItem> draws) noexcept
	{
		if (!valid() || mPresent == VK_NULL_HANDLE)
			return VK_SUCCESS;

		const Swapchain& swapchain{ context.swapchain() };

		const unsigned frame{ mFrame };
		const VkFence fence{ mInFlight[frame] };

		VkResult result{ vkWaitForFences(
			mDevice, 1, &fence, VK_TRUE,
			std::numeric_limits<u64>::max()) };
		if (result != VK_SUCCESS)
			return result;

		u32 imageIndex{ 0 };
		result = vkAcquireNextImageKHR(mDevice,
			swapchain.handle(),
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

		if (static_cast<size_t>(imageIndex) >=
			swapchain.image_views().size() ||
			static_cast<size_t>(imageIndex) >= mRenderFinished.size())
		{
			mNeedsRecreate = true;
			return VK_ERROR_OUT_OF_DATE_KHR;
		}

		record(frame, swapchain, imageIndex, clearColor, draws);

		const VkSemaphore waitSemaphores[]{ mImageAvailable[frame] };
		const VkPipelineStageFlags waitStages[]{
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
		const VkSemaphore signalSemaphores[]{
			mRenderFinished[imageIndex] };
		const VkCommandBuffer commands[]{ mCommands[frame] };

		result = vkResetFences(mDevice, 1, &fence);
		if (result != VK_SUCCESS)
			return result;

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

		const VkSwapchainKHR handle{ swapchain.handle() };
		VkPresentInfoKHR present{ VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		present.waitSemaphoreCount = 1;
		present.pWaitSemaphores = signalSemaphores;
		present.swapchainCount = 1;
		present.pSwapchains = &handle;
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
		mPipeline.destroy();

		for (VkSemaphore semaphore : mRenderFinished)
			vkDestroySemaphore(mDevice, semaphore, nullptr);
		mRenderFinished.clear();

		mCommands.clear();

		if (mCommandPool != VK_NULL_HANDLE)
		{
			vkDestroyCommandPool(mDevice, mCommandPool, nullptr);
			mCommandPool = VK_NULL_HANDLE;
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

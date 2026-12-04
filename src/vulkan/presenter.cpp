#include "presenter.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>

#include <wcore/log.hpp>
#include <wcore/types.hpp>

#include "common.hpp"
#include "context.hpp"
#include "swapchain.hpp"

namespace wgfx::vulkan
{
	namespace
	{
		ObjectUniforms pack_object_uniforms(
			const ObjectUniforms& object,
			const MaterialDesc* material)
		{
			ObjectUniforms packed{ object };

			if (material != nullptr)
			{
				packed.baseColor = material->baseColor;
				packed.materialParams = glm::vec4{
					material->metallic,
					material->roughness,
					material->normalScale,
					material->occlusionStrength };
				packed.emissiveFactor = glm::vec4{
					material->emissiveFactor, 0.0f };
			}

			return packed;
		}
	} // namespace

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
			create_set_layouts();
			create_material_pool();
			create_default_texture(context);

			if (context.has_swapchain())
				create_swapchain_resources(context);

			mNeedsRecreate = false;
		}
		catch (...)
		{
			destroy();
			throw;
		}
	}

	void Presenter::create_swapchain_resources(const Context& context)
	{
		const Swapchain& swapchain{ context.swapchain() };
		create_command_buffers();
		create_uniform_buffers(context);
		create_frame_descriptor_resources();
		create_object_descriptor_resources();
		create_depth_buffers(context, swapchain);
		mPipeline.create(mDevice, swapchain.format(),
			mDepthFormat, mFrameSetLayout, mObjectSetLayout,
			mMaterialSetLayout);
		create_render_finished_semaphores(swapchain.image_count());
	}

	void Presenter::create_set_layouts()
	{
		VkDescriptorSetLayoutBinding frameBinding{};
		frameBinding.binding = 0;
		frameBinding.descriptorType =
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		frameBinding.descriptorCount = 1;
		frameBinding.stageFlags =
			VK_SHADER_STAGE_VERTEX_BIT |
			VK_SHADER_STAGE_FRAGMENT_BIT;

		VkDescriptorSetLayoutCreateInfo frameInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
		frameInfo.bindingCount = 1;
		frameInfo.pBindings = &frameBinding;

		VkResult result{ vkCreateDescriptorSetLayout(
			mDevice, &frameInfo, nullptr, &mFrameSetLayout) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDescriptorSetLayout (frame)");

		VkDescriptorSetLayoutBinding objectBinding{};
		objectBinding.binding = 0;
		objectBinding.descriptorType =
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
		objectBinding.descriptorCount = 1;
		objectBinding.stageFlags =
			VK_SHADER_STAGE_VERTEX_BIT |
			VK_SHADER_STAGE_FRAGMENT_BIT;

		VkDescriptorSetLayoutCreateInfo objectInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
		objectInfo.bindingCount = 1;
		objectInfo.pBindings = &objectBinding;

		result = vkCreateDescriptorSetLayout(
			mDevice, &objectInfo, nullptr, &mObjectSetLayout);
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDescriptorSetLayout (object)");

		std::array<VkDescriptorSetLayoutBinding,
			MaterialTextureCount> materialBindings{};

		for (unsigned i{ 0 }; i < MaterialTextureCount; ++i)
		{
			VkDescriptorSetLayoutBinding& binding{
				materialBindings[i] };
			binding.binding = i;
			binding.descriptorType =
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			binding.descriptorCount = 1;
			binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
		}

		VkDescriptorSetLayoutCreateInfo materialInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
		materialInfo.bindingCount = MaterialTextureCount;
		materialInfo.pBindings = materialBindings.data();

		result = vkCreateDescriptorSetLayout(
			mDevice, &materialInfo, nullptr, &mMaterialSetLayout);
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDescriptorSetLayout (material)");
	}

	void Presenter::create_material_pool()
	{
		VkDescriptorPoolSize poolSize{
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			MaxMaterials * MaterialTextureCount };

		VkDescriptorPoolCreateInfo poolInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
		poolInfo.flags =
			VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
		poolInfo.maxSets = MaxMaterials;
		poolInfo.poolSizeCount = 1;
		poolInfo.pPoolSizes = &poolSize;

		const VkResult result{ vkCreateDescriptorPool(
			mDevice, &poolInfo, nullptr, &mMaterialPool) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDescriptorPool (material)");
	}

	void Presenter::create_default_texture(const Context& context)
	{
		const u8 white[]{ 255, 255, 255, 255 };
		const u8 flatNormal[]{ 128, 128, 255, 255 };
		const u8 black[]{ 0, 0, 0, 255 };

		const auto create = [&context](Texture& texture,
			const u8* pixels, TextureFormat format)
			{
				TextureDesc desc;
				desc.width = 1;
				desc.height = 1;
				desc.pixels = { pixels, 4 };
				desc.format = format;
				desc.generateMips = false;

				texture.create(context.allocator(),
					context.graphics_queue(),
					context.queues().graphics.value_or(0),
					desc);
			};

		create(mDefaultTexture, white, TextureFormat::RGBA8Srgb);
		create(mDefaultNormalTexture, flatNormal,
			TextureFormat::RGBA8Unorm);
		create(mDefaultEmissiveTexture, black,
			TextureFormat::RGBA8Srgb);

		MaterialTextures defaults{};
		defaults[MaterialBaseColor] = {
			mDefaultTexture.view(), mDefaultTexture.sampler() };
		defaults[MaterialMetallicRoughness] = {
			mDefaultTexture.view(), mDefaultTexture.sampler() };
		defaults[MaterialNormal] = {
			mDefaultNormalTexture.view(),
			mDefaultNormalTexture.sampler() };
		defaults[MaterialOcclusion] = {
			mDefaultTexture.view(), mDefaultTexture.sampler() };
		defaults[MaterialEmissive] = {
			mDefaultEmissiveTexture.view(),
			mDefaultEmissiveTexture.sampler() };

		mDefaultMaterialSet = create_material_set(defaults);
	}

	VkDescriptorSet Presenter::create_material_set(
		const MaterialTextures& textures)
	{
		if (mMaterialPool == VK_NULL_HANDLE ||
			mMaterialSetLayout == VK_NULL_HANDLE)
		{
			return VK_NULL_HANDLE;
		}

		for (const MaterialTexture& texture : textures)
		{
			if (texture.view == VK_NULL_HANDLE ||
				texture.sampler == VK_NULL_HANDLE)
			{
				return VK_NULL_HANDLE;
			}
		}

		VkDescriptorSetAllocateInfo allocInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
		allocInfo.descriptorPool = mMaterialPool;
		allocInfo.descriptorSetCount = 1;
		allocInfo.pSetLayouts = &mMaterialSetLayout;

		VkDescriptorSet set{ VK_NULL_HANDLE };
		const VkResult result{ vkAllocateDescriptorSets(
			mDevice, &allocInfo, &set) };
		if (result != VK_SUCCESS)
			fail(result, "vkAllocateDescriptorSets (material)");

		std::array<VkDescriptorImageInfo,
			MaterialTextureCount> imageInfos{};
		std::array<VkWriteDescriptorSet,
			MaterialTextureCount> writes{};

		for (unsigned i{ 0 }; i < MaterialTextureCount; ++i)
		{
			imageInfos[i].sampler = textures[i].sampler;
			imageInfos[i].imageView = textures[i].view;
			imageInfos[i].imageLayout =
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

			writes[i].sType =
				VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			writes[i].dstSet = set;
			writes[i].dstBinding = i;
			writes[i].descriptorCount = 1;
			writes[i].descriptorType =
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			writes[i].pImageInfo = &imageInfos[i];
		}

		vkUpdateDescriptorSets(mDevice, MaterialTextureCount,
			writes.data(), 0, nullptr);
		return set;
	}

	void Presenter::destroy_material_set(VkDescriptorSet set) const noexcept
	{
		if (set == VK_NULL_HANDLE || mMaterialPool == VK_NULL_HANDLE)
			return;

		vkFreeDescriptorSets(mDevice, mMaterialPool, 1, &set);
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

	void Presenter::create_uniform_buffers(const Context& context)
	{
		const VkDeviceSize alignment{ std::max<VkDeviceSize>(1,
			context.physical_device().properties()
				.limits.minUniformBufferOffsetAlignment) };
		const VkDeviceSize elementSize{
			static_cast<VkDeviceSize>(sizeof(ObjectUniforms)) };

		mObjectUniformStride =
			((elementSize + alignment - 1) / alignment) * alignment;

		for (unsigned i{ 0 }; i < FramesInFlight; ++i)
		{
			mFrameUniformBuffers[i].create(context.allocator(),
				static_cast<VkDeviceSize>(sizeof(FrameUniforms)),
				VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
				VMA_MEMORY_USAGE_AUTO,
				VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT);

			mFrameMapped[i] = mFrameUniformBuffers[i].map();

			mObjectUniformBuffers[i].create(context.allocator(),
				mObjectUniformStride * MaxDraws,
				VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
				VMA_MEMORY_USAGE_AUTO,
				VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT);

			mObjectMapped[i] = mObjectUniformBuffers[i].map();
		}
	}

	void Presenter::create_frame_descriptor_resources()
	{
		VkDescriptorPoolSize poolSize{
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
			FramesInFlight };

		VkDescriptorPoolCreateInfo poolInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
		poolInfo.maxSets = FramesInFlight;
		poolInfo.poolSizeCount = 1;
		poolInfo.pPoolSizes = &poolSize;

		VkResult result{ vkCreateDescriptorPool(
			mDevice, &poolInfo, nullptr, &mFramePool) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDescriptorPool (frame)");

		std::array<VkDescriptorSetLayout, FramesInFlight> layouts{};
		layouts.fill(mFrameSetLayout);

		VkDescriptorSetAllocateInfo allocInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
		allocInfo.descriptorPool = mFramePool;
		allocInfo.descriptorSetCount = FramesInFlight;
		allocInfo.pSetLayouts = layouts.data();

		result = vkAllocateDescriptorSets(
			mDevice, &allocInfo, mFrameSets.data());
		if (result != VK_SUCCESS)
			fail(result, "vkAllocateDescriptorSets (frame)");

		for (unsigned i{ 0 }; i < FramesInFlight; ++i)
		{
			VkDescriptorBufferInfo bufferInfo{
				mFrameUniformBuffers[i].handle(), 0,
				static_cast<VkDeviceSize>(sizeof(FrameUniforms)) };

			VkWriteDescriptorSet write{
				VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
			write.dstSet = mFrameSets[i];
			write.dstBinding = 0;
			write.descriptorCount = 1;
			write.descriptorType =
				VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			write.pBufferInfo = &bufferInfo;

			vkUpdateDescriptorSets(
				mDevice, 1, &write, 0, nullptr);
		}
	}

	void Presenter::create_object_descriptor_resources()
	{
		VkDescriptorPoolSize poolSize{
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
			FramesInFlight };

		VkDescriptorPoolCreateInfo poolInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
		poolInfo.maxSets = FramesInFlight;
		poolInfo.poolSizeCount = 1;
		poolInfo.pPoolSizes = &poolSize;

		VkResult result{ vkCreateDescriptorPool(
			mDevice, &poolInfo, nullptr, &mObjectPool) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateDescriptorPool (object)");

		std::array<VkDescriptorSetLayout, FramesInFlight> layouts{};
		layouts.fill(mObjectSetLayout);

		VkDescriptorSetAllocateInfo allocInfo{
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
		allocInfo.descriptorPool = mObjectPool;
		allocInfo.descriptorSetCount = FramesInFlight;
		allocInfo.pSetLayouts = layouts.data();

		result = vkAllocateDescriptorSets(
			mDevice, &allocInfo, mObjectSets.data());
		if (result != VK_SUCCESS)
			fail(result, "vkAllocateDescriptorSets (object)");

		for (unsigned i{ 0 }; i < FramesInFlight; ++i)
		{
			VkDescriptorBufferInfo bufferInfo{
				mObjectUniformBuffers[i].handle(), 0,
				static_cast<VkDeviceSize>(sizeof(ObjectUniforms)) };

			VkWriteDescriptorSet write{
				VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
			write.dstSet = mObjectSets[i];
			write.dstBinding = 0;
			write.descriptorCount = 1;
			write.descriptorType =
				VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			write.pBufferInfo = &bufferInfo;

			vkUpdateDescriptorSets(
				mDevice, 1, &write, 0, nullptr);
		}
	}

	void Presenter::create_depth_buffers(const Context& context,
		const Swapchain& swapchain)
	{
		mDepthFormat = choose_depth_format(
			context.physical_device().handle());

		for (unsigned i{ 0 }; i < FramesInFlight; ++i)
		{
			mDepthBuffers[i].create(context.allocator(),
				swapchain.extent(), mDepthFormat);
		}
	}

	void Presenter::recreate(const Context& context)
	{
		if (mDevice == VK_NULL_HANDLE)
		{
			create(context);
			return;
		}

		vkDeviceWaitIdle(mDevice);
		destroy_swapchain_resources();

		if (context.has_swapchain())
			create_swapchain_resources(context);

		mFrame = 0;
		mNeedsRecreate = false;
	}

	bool Presenter::update_uniforms(unsigned frame,
		const FrameUniforms& frameUniforms,
		std::span<const DrawItem> draws) noexcept
	{
		if (mFrameMapped[frame] == nullptr ||
			mObjectMapped[frame] == nullptr)
		{
			return false;
		}

		std::memcpy(mFrameMapped[frame], &frameUniforms,
			sizeof(FrameUniforms));

		if (!mFrameUniformBuffers[frame].flush(0,
			static_cast<VkDeviceSize>(sizeof(FrameUniforms))))
		{
			return false;
		}

		unsigned drawIndex{ 0 };

		for (const DrawItem& draw : draws)
		{
			if (draw.vertexBuffer == VK_NULL_HANDLE ||
				draw.indexBuffer == VK_NULL_HANDLE ||
				draw.indexCount == 0)
			{
				continue;
			}

			if (drawIndex >= MaxDraws)
				break;

			const VkDeviceSize offset{
				static_cast<VkDeviceSize>(drawIndex) *
				mObjectUniformStride };

			const ObjectUniforms object{
				pack_object_uniforms(draw.object, draw.material) };

			std::memcpy(
				static_cast<std::byte*>(mObjectMapped[frame]) + offset,
				&object, sizeof(ObjectUniforms));

			++drawIndex;
		}

		if (drawIndex == 0)
			return true;

		return mObjectUniformBuffers[frame].flush(0,
			static_cast<VkDeviceSize>(drawIndex) *
			mObjectUniformStride);
	}

	void Presenter::record(
		unsigned frame, const Swapchain& swapchain,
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

		VkImageMemoryBarrier toDepth{
			VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		toDepth.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		toDepth.newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
		toDepth.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toDepth.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toDepth.image = mDepthBuffers[frame].image();
		toDepth.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		toDepth.subresourceRange.baseMipLevel = 0;
		toDepth.subresourceRange.levelCount = 1;
		toDepth.subresourceRange.baseArrayLayer = 0;
		toDepth.subresourceRange.layerCount = 1;
		toDepth.srcAccessMask = 0;
		toDepth.dstAccessMask =
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

		vkCmdPipelineBarrier(cmd,
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
			0, 0, nullptr, 0, nullptr, 1, &toDepth);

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

		VkRenderingAttachmentInfo depthAttachment{
			VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
		depthAttachment.imageView = mDepthBuffers[frame].view();
		depthAttachment.imageLayout =
			VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
		depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		depthAttachment.clearValue.depthStencil = { 1.0f, 0 };

		VkRenderingInfo rendering{
			VK_STRUCTURE_TYPE_RENDERING_INFO };
		rendering.renderArea.offset = { 0, 0 };
		rendering.renderArea.extent = swapchain.extent();
		rendering.layerCount = 1;
		rendering.colorAttachmentCount = 1;
		rendering.pColorAttachments = &colorAttachment;
		rendering.pDepthAttachment = &depthAttachment;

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

		vkCmdBindDescriptorSets(cmd,
			VK_PIPELINE_BIND_POINT_GRAPHICS,
			mPipeline.layout(), 0, 1,
			&mFrameSets[frame], 0, nullptr);

		const VkDeviceSize vertexOffset{ 0 };
		unsigned drawIndex{ 0 };

		for (const DrawItem& draw : draws)
		{
			if (draw.vertexBuffer == VK_NULL_HANDLE ||
				draw.indexBuffer == VK_NULL_HANDLE ||
				draw.indexCount == 0)
			{
				continue;
			}

			if (drawIndex >= MaxDraws)
				break;

			const VkDeviceSize offset{
				static_cast<VkDeviceSize>(drawIndex) *
				mObjectUniformStride };
			const u32 dynamicOffset{ static_cast<u32>(offset) };
			vkCmdBindDescriptorSets(cmd,
				VK_PIPELINE_BIND_POINT_GRAPHICS,
				mPipeline.layout(), 1, 1,
				&mObjectSets[frame], 1, &dynamicOffset);

			if (draw.materialSet != VK_NULL_HANDLE ||
				mDefaultMaterialSet != VK_NULL_HANDLE)
			{
				const VkDescriptorSet materialSet{
					draw.materialSet != VK_NULL_HANDLE
						? draw.materialSet
						: mDefaultMaterialSet };

				vkCmdBindDescriptorSets(cmd,
					VK_PIPELINE_BIND_POINT_GRAPHICS,
					mPipeline.layout(), 2, 1,
					&materialSet, 0, nullptr);
			}

			vkCmdBindVertexBuffers(cmd, 0, 1,
				&draw.vertexBuffer, &vertexOffset);
			vkCmdBindIndexBuffer(cmd, draw.indexBuffer,
				0, VK_INDEX_TYPE_UINT32);
			vkCmdDrawIndexed(cmd, draw.indexCount,
				1, 0, 0, 0);

			++drawIndex;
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

	void Presenter::render(const Context& context,
		const FrameUniforms& frameUniforms,
		glm::vec4 clearColor,
		std::span<const DrawItem> draws) noexcept
	{
		if (!valid() || mPresent == VK_NULL_HANDLE ||
			!context.has_swapchain())
		{
			return;
		}

		const Swapchain& swapchain{ context.swapchain() };

		const unsigned frame{ mFrame };
		const VkFence fence{ mInFlight[frame] };

		VkResult result{ vkWaitForFences(
			mDevice, 1, &fence, VK_TRUE,
			std::numeric_limits<u64>::max()) };
		if (result != VK_SUCCESS)
		{
			report(result);
			return;
		}

		if (!update_uniforms(frame, frameUniforms, draws))
		{
			WCORE_ERROR("failed to upload frame uniforms");
			return;
		}

		u32 imageIndex{ 0 };
		result = vkAcquireNextImageKHR(mDevice,
			swapchain.handle(),
			std::numeric_limits<u64>::max(),
			mImageAvailable[frame], VK_NULL_HANDLE, &imageIndex);

		if (result == VK_ERROR_OUT_OF_DATE_KHR ||
			result == VK_ERROR_SURFACE_LOST_KHR)
		{
			mNeedsRecreate = true;
			report(result);
			return;
		}
		if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
		{
			report(result);
			return;
		}
		if (result == VK_SUBOPTIMAL_KHR)
			mNeedsRecreate = true;

		if (static_cast<size_t>(imageIndex) >=
			swapchain.image_views().size() ||
			static_cast<size_t>(imageIndex) >= mRenderFinished.size())
		{
			mNeedsRecreate = true;
			report(VK_ERROR_OUT_OF_DATE_KHR);
			return;
		}

		VkClearColorValue clear{};
		clear.float32[0] = clearColor.r;
		clear.float32[1] = clearColor.g;
		clear.float32[2] = clearColor.b;
		clear.float32[3] = clearColor.a;

		record(frame, swapchain, imageIndex, clear, draws);

		const VkSemaphore waitSemaphores[]{ mImageAvailable[frame] };
		const VkPipelineStageFlags waitStages[]{
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
		const VkSemaphore signalSemaphores[]{
			mRenderFinished[imageIndex] };
		const VkCommandBuffer commands[]{ mCommands[frame] };

		result = vkResetFences(mDevice, 1, &fence);
		if (result != VK_SUCCESS)
		{
			report(result);
			return;
		}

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
			report(result);
			return;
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

		report(result);
	}

	void Presenter::report(VkResult result) const noexcept
	{
		if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR ||
			result == VK_ERROR_OUT_OF_DATE_KHR ||
			result == VK_ERROR_SURFACE_LOST_KHR)
		{
			return;
		}

		WCORE_ERROR("failed to render frame: {}", result_name(result));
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

		for (DepthBuffer& depth : mDepthBuffers)
			depth.destroy();
		mDepthFormat = VK_FORMAT_UNDEFINED;

		for (Buffer& buffer : mFrameUniformBuffers)
			buffer.destroy();
		mFrameMapped.fill(nullptr);

		for (Buffer& buffer : mObjectUniformBuffers)
			buffer.destroy();
		mObjectMapped.fill(nullptr);
		mObjectUniformStride = 0;

		if (mFramePool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(mDevice, mFramePool, nullptr);
			mFramePool = VK_NULL_HANDLE;
		}
		mFrameSets.fill(VK_NULL_HANDLE);

		if (mObjectPool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(mDevice, mObjectPool, nullptr);
			mObjectPool = VK_NULL_HANDLE;
		}
		mObjectSets.fill(VK_NULL_HANDLE);
	}

	void Presenter::destroy() noexcept
	{
		if (mDevice == VK_NULL_HANDLE)
			return;

		vkDeviceWaitIdle(mDevice);
		destroy_swapchain_resources();

		mDefaultTexture.destroy();
		mDefaultNormalTexture.destroy();
		mDefaultEmissiveTexture.destroy();
		mDefaultMaterialSet = VK_NULL_HANDLE;

		if (mMaterialPool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(
				mDevice, mMaterialPool, nullptr);
			mMaterialPool = VK_NULL_HANDLE;
		}

		if (mMaterialSetLayout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(
				mDevice, mMaterialSetLayout, nullptr);
			mMaterialSetLayout = VK_NULL_HANDLE;
		}

		if (mObjectSetLayout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(
				mDevice, mObjectSetLayout, nullptr);
			mObjectSetLayout = VK_NULL_HANDLE;
		}

		if (mFrameSetLayout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(
				mDevice, mFrameSetLayout, nullptr);
			mFrameSetLayout = VK_NULL_HANDLE;
		}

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
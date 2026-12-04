#include "pipeline.hpp"

#include <cstddef>
#include <iterator>

#include <wcore/types.hpp>

#include <wgfx/frame.hpp>

#include "common.hpp"
#include "triangle_frag.hpp"
#include "triangle_vert.hpp"

namespace wgfx::vulkan
{
	namespace
	{
		VkShaderModule create_shader_module(VkDevice device,
			const u32* code, std::size_t wordCount,
			const char* label)
		{
			VkShaderModuleCreateInfo info{
				VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
			info.codeSize = wordCount * sizeof(u32);
			info.pCode = code;

			VkShaderModule module{ VK_NULL_HANDLE };
			const VkResult result{ vkCreateShaderModule(
				device, &info, nullptr, &module) };
			if (result != VK_SUCCESS)
				fail(result, label);

			return module;
		}
	} // namespace

	Pipeline::~Pipeline()
	{
		destroy();
	}

	void Pipeline::create(VkDevice device, VkFormat colorFormat,
		VkFormat depthFormat, VkDescriptorSetLayout frameLayout,
		VkDescriptorSetLayout objectLayout,
		VkDescriptorSetLayout materialLayout)
	{
		destroy();
		mDevice = device;

		VkShaderModule vert{ VK_NULL_HANDLE };
		VkShaderModule frag{ VK_NULL_HANDLE };

		try
		{
			if (device == VK_NULL_HANDLE)
			{
				fail(VK_ERROR_INITIALIZATION_FAILED,
					"creating a pipeline without a device");
			}

			vert = create_shader_module(device,
				shaders::wgfx_triangle_vert,
				std::size(shaders::wgfx_triangle_vert),
				"vkCreateShaderModule (triangle.vert)");
			frag = create_shader_module(device,
				shaders::wgfx_triangle_frag,
				std::size(shaders::wgfx_triangle_frag),
				"vkCreateShaderModule (triangle.frag)");

			const VkDescriptorSetLayout setLayouts[]{
				frameLayout, objectLayout, materialLayout };

			VkPipelineLayoutCreateInfo layoutInfo{
				VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
			layoutInfo.setLayoutCount =
				static_cast<u32>(std::size(setLayouts));
			layoutInfo.pSetLayouts = setLayouts;

			VkResult result{ vkCreatePipelineLayout(
				device, &layoutInfo, nullptr, &mLayout) };
			if (result != VK_SUCCESS)
				fail(result, "vkCreatePipelineLayout");

			VkPipelineShaderStageCreateInfo stages[2]{};
			stages[0].sType =
				VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = vert;
			stages[0].pName = "main";

			stages[1].sType =
				VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = frag;
			stages[1].pName = "main";

			const VkVertexInputBindingDescription binding{
				0,
				static_cast<u32>(sizeof(wgfx::Vertex)),
				VK_VERTEX_INPUT_RATE_VERTEX };

			const VkVertexInputAttributeDescription attributes[]{
				{ 0, 0, VK_FORMAT_R32G32B32_SFLOAT,
					static_cast<u32>(offsetof(wgfx::Vertex, position)) },
				{ 1, 0, VK_FORMAT_R32G32B32_SFLOAT,
					static_cast<u32>(offsetof(wgfx::Vertex, normal)) },
				{ 2, 0, VK_FORMAT_R32G32_SFLOAT,
					static_cast<u32>(offsetof(wgfx::Vertex, uv)) },
				{ 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,
					static_cast<u32>(offsetof(wgfx::Vertex, tangent)) }
			};

			VkPipelineVertexInputStateCreateInfo vertexInput{
				VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
			vertexInput.vertexBindingDescriptionCount = 1;
			vertexInput.pVertexBindingDescriptions = &binding;
			vertexInput.vertexAttributeDescriptionCount =
				static_cast<u32>(std::size(attributes));
			vertexInput.pVertexAttributeDescriptions = attributes;

			VkPipelineInputAssemblyStateCreateInfo inputAssembly{
				VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
			inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
			inputAssembly.primitiveRestartEnable = VK_FALSE;

			VkPipelineViewportStateCreateInfo viewportState{
				VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
			viewportState.viewportCount = 1;
			viewportState.scissorCount = 1;

			VkPipelineRasterizationStateCreateInfo rasterization{
				VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
			rasterization.depthClampEnable = VK_FALSE;
			rasterization.rasterizerDiscardEnable = VK_FALSE;
			rasterization.polygonMode = VK_POLYGON_MODE_FILL;
			rasterization.cullMode = VK_CULL_MODE_NONE;
			rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			rasterization.depthBiasEnable = VK_FALSE;
			rasterization.lineWidth = 1.0f;

			VkPipelineMultisampleStateCreateInfo multisample{
				VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
			multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
			multisample.sampleShadingEnable = VK_FALSE;

			VkPipelineDepthStencilStateCreateInfo depthStencil{
				VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
			depthStencil.depthTestEnable = VK_TRUE;
			depthStencil.depthWriteEnable = VK_TRUE;
			depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
			depthStencil.depthBoundsTestEnable = VK_FALSE;
			depthStencil.stencilTestEnable = VK_FALSE;

			VkPipelineColorBlendAttachmentState blendAttachment{};
			blendAttachment.blendEnable = VK_FALSE;
			blendAttachment.colorWriteMask =
				VK_COLOR_COMPONENT_R_BIT |
				VK_COLOR_COMPONENT_G_BIT |
				VK_COLOR_COMPONENT_B_BIT |
				VK_COLOR_COMPONENT_A_BIT;

			VkPipelineColorBlendStateCreateInfo colorBlend{
				VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
			colorBlend.logicOpEnable = VK_FALSE;
			colorBlend.attachmentCount = 1;
			colorBlend.pAttachments = &blendAttachment;

			const VkDynamicState dynamicStates[]{
				VK_DYNAMIC_STATE_VIEWPORT,
				VK_DYNAMIC_STATE_SCISSOR };

			VkPipelineDynamicStateCreateInfo dynamic{
				VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
			dynamic.dynamicStateCount =
				static_cast<u32>(std::size(dynamicStates));
			dynamic.pDynamicStates = dynamicStates;

			VkPipelineRenderingCreateInfo rendering{
				VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
			rendering.colorAttachmentCount = 1;
			rendering.pColorAttachmentFormats = &colorFormat;
			rendering.depthAttachmentFormat = depthFormat;

			VkGraphicsPipelineCreateInfo info{
				VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
			info.pNext = &rendering;
			info.stageCount =
				static_cast<u32>(std::size(stages));
			info.pStages = stages;
			info.pVertexInputState = &vertexInput;
			info.pInputAssemblyState = &inputAssembly;
			info.pViewportState = &viewportState;
			info.pRasterizationState = &rasterization;
			info.pMultisampleState = &multisample;
			info.pDepthStencilState = &depthStencil;
			info.pColorBlendState = &colorBlend;
			info.pDynamicState = &dynamic;
			info.layout = mLayout;
			info.renderPass = VK_NULL_HANDLE;
			info.subpass = 0;

			result = vkCreateGraphicsPipelines(device,
				VK_NULL_HANDLE, 1, &info, nullptr, &mPipeline);
			if (result != VK_SUCCESS)
				fail(result, "vkCreateGraphicsPipelines");
		}
		catch (...)
		{
			if (frag != VK_NULL_HANDLE)
				vkDestroyShaderModule(device, frag, nullptr);
			if (vert != VK_NULL_HANDLE)
				vkDestroyShaderModule(device, vert, nullptr);

			destroy();
			throw;
		}

		vkDestroyShaderModule(device, frag, nullptr);
		vkDestroyShaderModule(device, vert, nullptr);
	}

	void Pipeline::destroy() noexcept
	{
		if (mDevice == VK_NULL_HANDLE)
			return;

		if (mPipeline != VK_NULL_HANDLE)
		{
			vkDestroyPipeline(mDevice, mPipeline, nullptr);
			mPipeline = VK_NULL_HANDLE;
		}

		if (mLayout != VK_NULL_HANDLE)
		{
			vkDestroyPipelineLayout(mDevice, mLayout, nullptr);
			mLayout = VK_NULL_HANDLE;
		}

		mDevice = VK_NULL_HANDLE;
	}
} // namespace wgfx::vulkan
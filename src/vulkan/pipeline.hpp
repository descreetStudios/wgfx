#pragma once

#include <vulkan/vulkan.h>

namespace wgfx::vulkan
{
	class Pipeline
	{
	public:
		Pipeline() = default;
		~Pipeline();

		Pipeline(const Pipeline&) = delete;
		Pipeline& operator=(const Pipeline&) = delete;

		bool valid() const noexcept
		{
			return mPipeline != VK_NULL_HANDLE;
		}

		VkPipeline handle() const noexcept { return mPipeline; }
		VkPipelineLayout layout() const noexcept { return mLayout; }

		void create(VkDevice device, VkFormat colorFormat,
			VkFormat depthFormat, VkDescriptorSetLayout frameLayout,
			VkDescriptorSetLayout objectLayout,
			VkDescriptorSetLayout materialLayout);
		void destroy() noexcept;

	private:
		VkDevice mDevice{ VK_NULL_HANDLE };
		VkPipelineLayout mLayout{ VK_NULL_HANDLE };
		VkPipeline mPipeline{ VK_NULL_HANDLE };
	};
} // namespace wgfx::vulkan
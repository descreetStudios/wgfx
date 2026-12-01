#include "mesh.hpp"

#include "allocator.hpp"
#include "common.hpp"

namespace wgfx::vulkan
{
	Mesh::Mesh(const Allocator& allocator, VkQueue queue,
		unsigned queueFamily,
		std::span<const wgfx::Vertex> vertices,
		std::span<const u32> indices)
	{
		if (vertices.empty() || indices.empty())
		{
			fail(VK_ERROR_INITIALIZATION_FAILED,
				"creating an empty mesh");
		}

		mVertexBuffer.create(allocator, vertices.size_bytes(),
			VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
			VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE);

		mIndexBuffer.create(allocator, indices.size_bytes(),
			VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
			VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE);

		mIndexCount = static_cast<unsigned>(indices.size());

		upload_buffer(allocator, queue, queueFamily, mVertexBuffer,
			vertices.data(), vertices.size_bytes());
		upload_buffer(allocator, queue, queueFamily, mIndexBuffer,
			indices.data(), indices.size_bytes());
	}
} // namespace wgfx::vulkan
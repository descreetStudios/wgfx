#pragma once

#include <span>

#include <vulkan/vulkan.h>

#include <wgfx/frame.hpp>

#include "buffer.hpp"

namespace wgfx::vulkan
{
	class Allocator;

	class Mesh
	{
	public:
		Mesh() = default;
		Mesh(const Allocator& allocator, VkQueue queue,
			unsigned queueFamily,
			std::span<const wgfx::Vertex> vertices,
			std::span<const u32> indices);
		~Mesh() = default;

		Mesh(const Mesh&) = delete;
		Mesh& operator=(const Mesh&) = delete;
		Mesh(Mesh&&) noexcept = default;
		Mesh& operator=(Mesh&&) noexcept = default;

		bool valid() const noexcept
		{
			return mVertexBuffer.valid() && mIndexBuffer.valid();
		}

		VkBuffer vertex_buffer() const noexcept
		{
			return mVertexBuffer.handle();
		}

		VkBuffer index_buffer() const noexcept
		{
			return mIndexBuffer.handle();
		}

		unsigned index_count() const noexcept { return mIndexCount; }

	private:
		Buffer mVertexBuffer;
		Buffer mIndexBuffer;
		unsigned mIndexCount{ 0 };
	};
} // namespace wgfx::vulkan
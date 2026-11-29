#pragma once

#include <memory>
#include <string_view>

#include <wgfx/frame.hpp>
#include <wgfx/window.hpp>

namespace wgfx
{
	struct RendererDesc
	{
		std::string_view appName{ "wgfx app" };
		std::string_view engineName{ "wgfx" };
		unsigned appVersion{ 1 };
		bool enableValidation{ true };
	};

	class Renderer
	{
	public:
		static std::unique_ptr<Renderer> create(
			const RendererDesc& desc,
			const NativeWindow& window);

		~Renderer();

		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;

		unsigned api_version() const noexcept;
		bool has_surface() const noexcept;
		bool has_swapchain() const noexcept;
		unsigned swapchain_image_count() const noexcept;

		// TODO: Data should be copied into renderer-owned storage
		// in a later step; for now the handles are opaque IDs.
		MeshHandle create_mesh(const MeshDesc& mesh);
		void destroy_mesh(MeshHandle mesh);

		MaterialHandle create_material(const MaterialDesc& material);
		void destroy_material(MaterialHandle material);

		void resize(unsigned width, unsigned height);
		void render(const RenderFrame& frame);

	private:
		struct Impl;
		explicit Renderer(std::unique_ptr<Impl> impl);

		std::unique_ptr<Impl> mImpl;
	};
} // namespace wgfx
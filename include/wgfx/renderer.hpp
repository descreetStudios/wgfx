#pragma once

#include <memory>
#include <string_view>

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

		void render();

	private:
		struct Impl;
		explicit Renderer(std::unique_ptr<Impl> impl);

		std::unique_ptr<Impl> mImpl;
	};
} // namespace wgfx

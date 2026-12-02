#include <wgfx/frame.hpp>
#include <wgfx/renderer.hpp>
#include <wgfx/version.hpp>
#include <wgfx/window.hpp>

namespace
{
	[[maybe_unused]] void public_headers_compile()
	{
		wgfx::RendererDesc desc;
		wgfx::RenderFrame frame;
		wgfx::NativeWindow window;
		wgfx::TextureDesc texture;

		(void)desc;
		(void)frame;
		(void)window;
		(void)texture;
	}
}

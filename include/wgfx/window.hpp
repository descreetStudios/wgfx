#pragma once

namespace wgfx
{
	enum class WindowSystem
	{
		Unknown,
		Win32,
		Xlib,
		Wayland
	};

	struct NativeWindow
	{
		WindowSystem system{};
		void* display{ nullptr };
		void* window{ nullptr };
	};
} // namespace wgfx
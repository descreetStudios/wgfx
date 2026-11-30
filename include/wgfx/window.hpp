#pragma once

namespace wgfx
{
	enum class WindowSystem
	{
		Unknown,
		Win32,
		Xlib,
		Wayland,
		MacOS
	};

	struct NativeWindow
	{
		WindowSystem system{};
		void* display{ nullptr };
		void* window{ nullptr };

		unsigned width{ 0 };
		unsigned height{ 0 };
	};
} // namespace wgfx
#pragma once

#include <wgfx/window.hpp>

struct GLFWwindow;

wgfx::NativeWindow native_win_from_glfw(GLFWwindow* window);

#pragma once

#include <wgfx/window.hpp>

struct GLFWwindow;

wgfx::NativeWindow native_win_from_glfw(GLFWwindow* window);

// macOS only: returns the CAMetalLayer backing
// the GLFW window's content view.
void* metal_layer_from_glfw(GLFWwindow* window);

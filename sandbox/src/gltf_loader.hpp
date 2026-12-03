#pragma once

#include <string_view>

#include "scene.hpp"

Node load_gltf(wgfx::Renderer& renderer, std::string_view path);

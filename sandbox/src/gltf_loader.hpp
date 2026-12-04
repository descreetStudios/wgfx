#pragma once

#include <string_view>

#include "scene.hpp"

inline constexpr float DefaultModelSize{ 2.0f };

Node load_gltf(wgfx::Renderer& renderer, std::string_view path,
	float targetSize = DefaultModelSize, bool center = false);

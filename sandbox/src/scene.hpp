#pragma once

#include <vector>

#include <glm/glm.hpp>

#include <wgfx/frame.hpp>
#include <wgfx/renderer.hpp>

struct Node
{
	glm::mat4 local{ 1.0f };
	std::vector<Node> children;

	wgfx::MeshHandle mesh;
	wgfx::MaterialHandle material;
};

struct Scene
{
	Node root;
	wgfx::CameraData camera;
	std::vector<wgfx::DirectionalLight> lights;
};

void collect_render_items(const Node& node,
	const glm::mat4& parentWorld,
	std::vector<wgfx::RenderItem>& out);
#include "scene.hpp"

void collect_render_items(const Node& node,
	const glm::mat4& parentWorld,
	std::vector<wgfx::RenderItem>& out)
{
	const glm::mat4 world{ parentWorld * node.local };

	if (node.mesh)
		out.push_back({ node.mesh, node.material, world });

	for (const Node& child : node.children)
		collect_render_items(child, world, out);
}

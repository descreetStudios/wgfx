#include "gltf_loader.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include <wcore/log.hpp>

#include <cgltf.h>
#include <glm/gtc/matrix_transform.hpp>
#include <stb_image.h>

#include "mikktspace/mikktspace.h"

namespace
{
	struct CgltfOwner
	{
		cgltf_data* data{ nullptr };

		~CgltfOwner()
		{
			if (data != nullptr)
				cgltf_free(data);
		}
	};

	std::string directory_of(const std::string& path)
	{
		const std::size_t slash{ path.find_last_of("/\\") };
		return slash == std::string::npos
			? std::string{}
			: path.substr(0, slash + 1);
	}

	struct Aabb
	{
		glm::vec3 min{ std::numeric_limits<float>::max() };
		glm::vec3 max{ std::numeric_limits<float>::lowest() };
		bool valid{ false };

		void extend(const glm::vec3& point)
		{
			min = glm::min(min, point);
			max = glm::max(max, point);
			valid = true;
		}

		void extend_transformed(const glm::vec3& localMin,
			const glm::vec3& localMax, const glm::mat4& transform)
		{
			for (int i{ 0 }; i < 8; ++i)
			{
				const glm::vec3 corner{
					(i & 1) != 0 ? localMax.x : localMin.x,
					(i & 2) != 0 ? localMax.y : localMin.y,
					(i & 4) != 0 ? localMax.z : localMin.z };

				extend(glm::vec3{ transform * glm::vec4{ corner, 1.0f } });
			}
		}
	};

	bool primitive_bounds(const cgltf_primitive& primitive,
		glm::vec3& outMin, glm::vec3& outMax)
	{
		const cgltf_accessor* positions{ cgltf_find_accessor(
			&primitive, cgltf_attribute_type_position, 0) };
		if (positions == nullptr || positions->count == 0)
			return false;

		if (positions->has_min && positions->has_max)
		{
			outMin = { positions->min[0], positions->min[1],
				positions->min[2] };
			outMax = { positions->max[0], positions->max[1],
				positions->max[2] };
			return true;
		}

		outMin = glm::vec3{ std::numeric_limits<float>::max() };
		outMax = glm::vec3{ std::numeric_limits<float>::lowest() };

		for (cgltf_size i{ 0 }; i < positions->count; ++i)
		{
			glm::vec3 position{ 0.0f };
			if (!cgltf_accessor_read_float(positions, i,
				&position.x, 3))
			{
				continue;
			}

			outMin = glm::min(outMin, position);
			outMax = glm::max(outMax, position);
		}

		return outMin.x <= outMax.x && outMin.y <= outMax.y &&
			outMin.z <= outMax.z;
	}

	std::string image_label(const cgltf_image& image)
	{
		if (image.uri != nullptr)
			return image.uri;
		if (image.name != nullptr)
			return image.name;
		return "<unnamed>";
	}

	wgfx::TextureHandle create_texture(wgfx::Renderer& renderer,
		const cgltf_image& image, const std::string& directory,
		wgfx::TextureFormat format)
	{
		int width{ 0 };
		int height{ 0 };
		stbi_uc* pixels{ nullptr };

		if (image.buffer_view != nullptr)
		{
			const stbi_uc* data{ static_cast<const stbi_uc*>(
				cgltf_buffer_view_data(image.buffer_view)) };
			pixels = stbi_load_from_memory(data,
				static_cast<int>(image.buffer_view->size),
				&width, &height, nullptr, 4);
		}
		else if (image.uri != nullptr &&
			std::strncmp(image.uri, "data:", 5) != 0)
		{
			const std::string path{ directory + image.uri };
			pixels = stbi_load(path.c_str(), &width, &height,
				nullptr, 4);
		}

		if (pixels == nullptr)
		{
			throw std::runtime_error(
				"failed to decode glTF image '" + image_label(image) +
				"': " + stbi_failure_reason());
		}

		const std::span<const u8> view{ pixels,
			static_cast<std::size_t>(width) * height * 4u };

		wgfx::TextureDesc desc;
		desc.width = static_cast<unsigned>(width);
		desc.height = static_cast<unsigned>(height);
		desc.pixels = view;
		desc.format = format;

		const wgfx::TextureHandle texture{
			renderer.create_texture(desc) };

		stbi_image_free(pixels);
		return texture;
	}

	std::vector<wgfx::MaterialHandle> create_materials(
		wgfx::Renderer& renderer, const cgltf_data& data,
		const std::unordered_map<const cgltf_image*,
			wgfx::TextureHandle>& textures)
	{
		std::vector<wgfx::MaterialHandle> materials(
			data.materials_count);

		const auto assign_texture = [&textures](
			const cgltf_texture_view& view,
			wgfx::TextureHandle& out)
		{
			if (view.texture == nullptr ||
				view.texture->image == nullptr)
			{
				return;
			}

			const auto found{ textures.find(view.texture->image) };
			if (found != textures.end())
				out = found->second;
		};

		for (cgltf_size i{ 0 }; i < data.materials_count; ++i)
		{
			const cgltf_material& source{ data.materials[i] };

			wgfx::MaterialDesc desc;
			if (source.has_pbr_metallic_roughness)
			{
				const cgltf_pbr_metallic_roughness& pbr{
					source.pbr_metallic_roughness };

				desc.baseColor = { pbr.base_color_factor[0],
					pbr.base_color_factor[1],
					pbr.base_color_factor[2],
					pbr.base_color_factor[3] };
				desc.metallic = pbr.metallic_factor;
				desc.roughness = pbr.roughness_factor;

				assign_texture(pbr.base_color_texture,
					desc.baseColorTexture);
				assign_texture(pbr.metallic_roughness_texture,
					desc.metallicRoughnessTexture);
			}

			assign_texture(source.normal_texture, desc.normalTexture);
			desc.normalScale = source.normal_texture.scale;

			assign_texture(source.occlusion_texture,
				desc.occlusionTexture);
			desc.occlusionStrength = source.occlusion_texture.scale;

			assign_texture(source.emissive_texture,
				desc.emissiveTexture);
			desc.emissiveFactor = {
				source.emissive_factor[0],
				source.emissive_factor[1],
				source.emissive_factor[2] };

			// TODO: Approximate transmission with the volume attenuation color,
			// since the renderer has no transmission pass yet.
			if (source.has_transmission &&
				source.transmission.transmission_factor > 0.0f &&
				source.has_volume && !desc.baseColorTexture)
			{
				desc.baseColor = {
					source.volume.attenuation_color[0],
					source.volume.attenuation_color[1],
					source.volume.attenuation_color[2], 1.0f };
			}

			materials[i] = renderer.create_material(desc);
		}

		return materials;
	}

	struct TangentMesh
	{
		std::span<wgfx::Vertex> vertices;
		std::span<const u32> indices;
	};

	const TangentMesh& tangent_mesh(const SMikkTSpaceContext* context)
	{
		return *static_cast<const TangentMesh*>(context->m_pUserData);
	}

	std::size_t tangent_index(
		const SMikkTSpaceContext* context, int face, int vert)
	{
		const TangentMesh& mesh{ tangent_mesh(context) };
		return mesh.indices[static_cast<std::size_t>(face) * 3u +
			static_cast<std::size_t>(vert)];
	}

	int tangent_face_count(const SMikkTSpaceContext* context)
	{
		return static_cast<int>(tangent_mesh(context).indices.size() / 3u);
	}

	int tangent_face_vertices(const SMikkTSpaceContext*, int)
	{
		return 3;
	}

	void tangent_position(const SMikkTSpaceContext* context,
		float out[], int face, int vert)
	{
		const glm::vec3& position{
			tangent_mesh(context).vertices[
				tangent_index(context, face, vert)].position };
		out[0] = position.x;
		out[1] = position.y;
		out[2] = position.z;
	}

	void tangent_normal(const SMikkTSpaceContext* context,
		float out[], int face, int vert)
	{
		glm::vec3 normal{ tangent_mesh(context).vertices[
			tangent_index(context, face, vert)].normal };

		const float length{ glm::length(normal) };
		normal = length > 0.0f
			? normal / length
			: glm::vec3{ 0.0f, 1.0f, 0.0f };

		out[0] = normal.x;
		out[1] = normal.y;
		out[2] = normal.z;
	}

	void tangent_texcoord(const SMikkTSpaceContext* context,
		float out[], int face, int vert)
	{
		const glm::vec2& uv{ tangent_mesh(context).vertices[
			tangent_index(context, face, vert)].uv };
		out[0] = uv.x;
		out[1] = uv.y;
	}

	void tangent_set(const SMikkTSpaceContext* context,
		const float tangent[], float sign, int face, int vert)
	{
		const TangentMesh& mesh{ tangent_mesh(context) };
		mesh.vertices[tangent_index(context, face, vert)].tangent = {
			tangent[0], tangent[1], tangent[2], sign };
	}

	void generate_tangents(std::span<wgfx::Vertex> vertices,
		std::span<const u32> indices)
	{
		TangentMesh mesh{ vertices, indices };

		SMikkTSpaceInterface interface{};
		interface.m_getNumFaces = tangent_face_count;
		interface.m_getNumVerticesOfFace = tangent_face_vertices;
		interface.m_getPosition = tangent_position;
		interface.m_getNormal = tangent_normal;
		interface.m_getTexCoord = tangent_texcoord;
		interface.m_setTSpaceBasic = tangent_set;

		SMikkTSpaceContext context{ &interface, &mesh };
		if (genTangSpaceDefault(&context) == 0)
			WCORE_WARN("failed to generate tangents for a primitive");
	}

	wgfx::MeshHandle create_mesh(wgfx::Renderer& renderer,
		const cgltf_primitive& primitive)
	{
		if (primitive.type != cgltf_primitive_type_triangles)
			return {};

		const cgltf_accessor* positions{ cgltf_find_accessor(
			&primitive, cgltf_attribute_type_position, 0) };
		if (positions == nullptr || positions->count == 0)
			return {};

		const cgltf_accessor* normals{ cgltf_find_accessor(
			&primitive, cgltf_attribute_type_normal, 0) };
		const cgltf_accessor* uvs{ cgltf_find_accessor(
			&primitive, cgltf_attribute_type_texcoord, 0) };
		const cgltf_accessor* tangents{ cgltf_find_accessor(
			&primitive, cgltf_attribute_type_tangent, 0) };

		std::vector<wgfx::Vertex> vertices(positions->count);

		for (cgltf_size i{ 0 }; i < positions->count; ++i)
		{
			wgfx::Vertex& vertex{ vertices[i] };
			cgltf_accessor_read_float(positions, i,
				&vertex.position.x, 3);

			if (normals != nullptr)
			{
				cgltf_accessor_read_float(normals, i,
					&vertex.normal.x, 3);
			}
			else vertex.normal = { 0.0f, 1.0f, 0.0f };

			if (uvs != nullptr)
			{
				cgltf_accessor_read_float(uvs, i,
					&vertex.uv.x, 2);
			}
			else vertex.uv = { 0.0f, 0.0f };

			if (tangents != nullptr)
			{
				cgltf_accessor_read_float(tangents, i,
					&vertex.tangent.x, 4);
			}
		}

		std::vector<u32> indices;
		if (primitive.indices != nullptr)
		{
			indices.resize(primitive.indices->count);
			for (cgltf_size i{ 0 };
				i < primitive.indices->count; ++i)
			{
				indices[i] = static_cast<u32>(
					cgltf_accessor_read_index(
						primitive.indices, i));
			}
		}
		else
		{
			indices.resize(positions->count);
			for (cgltf_size i{ 0 }; i < positions->count; ++i)
				indices[i] = static_cast<u32>(i);
		}

		if (tangents == nullptr && primitive.material != nullptr &&
			primitive.material->normal_texture.texture != nullptr)
		{
			generate_tangents(vertices, indices);
		}

		return renderer.create_mesh({ vertices, indices });
	}

	std::vector<std::vector<wgfx::MeshHandle>> create_meshes(
		wgfx::Renderer& renderer, const cgltf_data& data)
	{
		std::vector<std::vector<wgfx::MeshHandle>> meshes(
			data.meshes_count);

		for (cgltf_size i{ 0 }; i < data.meshes_count; ++i)
		{
			const cgltf_mesh& mesh{ data.meshes[i] };
			meshes[i].resize(mesh.primitives_count);

			for (cgltf_size j{ 0 };
				j < mesh.primitives_count; ++j)
			{
				meshes[i][j] = create_mesh(
					renderer, mesh.primitives[j]);
			}
		}

		return meshes;
	}

	Node build_node(const cgltf_data& data,
		const cgltf_node& source, const glm::mat4& parentWorld,
		const std::vector<std::vector<wgfx::MeshHandle>>& meshes,
		const std::vector<wgfx::MaterialHandle>& materials,
		Aabb& bounds)
	{
		Node node;

		cgltf_float transform[16]{};
		cgltf_node_transform_local(&source, transform);
		std::memcpy(&node.local, transform, sizeof(transform));

		const glm::mat4 world{ parentWorld * node.local };

		if (source.mesh != nullptr)
		{
			const cgltf_size meshIndex{
				cgltf_mesh_index(&data, source.mesh) };
			const cgltf_mesh& mesh{ *source.mesh };

			for (cgltf_size i{ 0 };
				i < mesh.primitives_count; ++i)
			{
				const wgfx::MeshHandle handle{
					meshes[meshIndex][i] };
				if (!handle)
					continue;

				glm::vec3 localMin{ 0.0f };
				glm::vec3 localMax{ 0.0f };
				if (primitive_bounds(mesh.primitives[i],
					localMin, localMax))
				{
					bounds.extend_transformed(
						localMin, localMax, world);
				}

				Node primitive;
				primitive.mesh = handle;

				const cgltf_material* material{
					mesh.primitives[i].material };
				if (material != nullptr)
				{
					const cgltf_size materialIndex{
						cgltf_material_index(
							&data, material) };
					primitive.material =
						materials[materialIndex];
				}

				node.children.push_back(primitive);
			}
		}

		for (cgltf_size i{ 0 };
			i < source.children_count; ++i)
		{
			node.children.push_back(build_node(data,
				*source.children[i], world, meshes, materials,
				bounds));
		}

		return node;
	}
} // namespace

Node load_gltf(wgfx::Renderer& renderer, std::string_view path,
	float targetSize, bool center)
{
	const std::string filePath{ path };
	const cgltf_options options{};

	CgltfOwner owner;
	if (cgltf_parse_file(&options, 
		filePath.c_str(), &owner.data) != cgltf_result_success)
	{
		throw std::runtime_error(
			"failed to parse glTF: " + filePath);
	}

	if (cgltf_load_buffers(&options, owner.data,
		filePath.c_str()) != cgltf_result_success)
	{
		throw std::runtime_error(
			"failed to load glTF buffers: " + filePath);
	}

	if (cgltf_validate(owner.data) != cgltf_result_success)
		throw std::runtime_error("invalid glTF: " + filePath);

	const cgltf_data& data{ *owner.data };
	const std::string directory{ directory_of(filePath) };

	std::unordered_map<const cgltf_image*, wgfx::TextureFormat>
		imageFormats;

	const auto add_image = [&imageFormats](
		const cgltf_texture_view& view,
		wgfx::TextureFormat format)
	{
		if (view.texture != nullptr && view.texture->image != nullptr)
			imageFormats.emplace(view.texture->image, format);
	};

	for (cgltf_size i{ 0 }; i < data.materials_count; ++i)
	{
		const cgltf_material& material{ data.materials[i] };

		if (material.has_pbr_metallic_roughness)
		{
			const cgltf_pbr_metallic_roughness& pbr{
				material.pbr_metallic_roughness };
			add_image(pbr.base_color_texture,
				wgfx::TextureFormat::RGBA8Srgb);
			add_image(pbr.metallic_roughness_texture,
				wgfx::TextureFormat::RGBA8Unorm);
		}

		add_image(material.normal_texture,
			wgfx::TextureFormat::RGBA8Unorm);
		add_image(material.occlusion_texture,
			wgfx::TextureFormat::RGBA8Unorm);
		add_image(material.emissive_texture,
			wgfx::TextureFormat::RGBA8Srgb);
	}

	std::unordered_map<const cgltf_image*,
		wgfx::TextureHandle> textures;
	for (cgltf_size i{ 0 }; i < data.images_count; ++i)
	{
		const cgltf_image& image{ data.images[i] };
		const auto format = imageFormats.find(&image);
		if (format == imageFormats.end())
			continue;

		try
		{
			textures.emplace(&image,
				create_texture(renderer, image, directory,
					format->second));
		}
		catch (const std::exception& ex)
		{
			WCORE_WARN("skipping texture '{}': {}",
				image_label(image), ex.what());
		}
	}

	const std::vector<wgfx::MaterialHandle> materials{
		create_materials(renderer, data, textures) };
	const std::vector<std::vector<wgfx::MeshHandle>> meshes{
		create_meshes(renderer, data) };

	Node root;
	Aabb bounds;
	const cgltf_scene* scene{ data.scene != nullptr
		? data.scene
		: (data.scenes_count > 0 ? &data.scenes[0] : nullptr) };

	if (scene != nullptr)
	{
		for (cgltf_size i{ 0 }; i < scene->nodes_count; ++i)
		{
			root.children.push_back(build_node(data,
				*scene->nodes[i], glm::mat4{ 1.0f }, meshes,
				materials, bounds));
		}
	}
	else
	{
		for (cgltf_size i{ 0 }; i < data.nodes_count; ++i)
		{
			if (data.nodes[i].parent == nullptr)
			{
				root.children.push_back(build_node(data,
					data.nodes[i], glm::mat4{ 1.0f }, meshes,
					materials, bounds));
			}
		}
	}

	float scale{ 1.0f };
	if (targetSize > 0.0f && bounds.valid)
	{
		const glm::vec3 size{ bounds.max - bounds.min };
		const float extent{
			std::max({ size.x, size.y, size.z }) };

		if (std::isfinite(extent) && extent > 0.0f)
		{
			scale = targetSize / extent;

			WCORE_INFO(
				"normalized glTF scale by {:.4f} "
				"(extent {:.4f} -> {:.4f})",
				scale, extent, targetSize);
		}
		else
		{
			WCORE_WARN(
				"skipping glTF scale normalization for "
				"'{}': invalid bounds", filePath);
		}
	}

	if (bounds.valid && (scale != 1.0f || center))
	{
		glm::mat4 transform{ glm::scale(
			glm::mat4{ 1.0f }, glm::vec3{ scale }) };

		if (center)
		{
			const glm::vec3 centerPoint{
				(bounds.min + bounds.max) * 0.5f };
			transform = glm::translate(glm::mat4{ 1.0f },
				-centerPoint * scale) * transform;
		}

		root.local = transform;
	}

	WCORE_INFO(
		"loaded glTF '{}' ({} meshes, {} materials, {} images)",
		filePath, data.meshes_count, data.materials_count,
		data.images_count);

	return root;
}

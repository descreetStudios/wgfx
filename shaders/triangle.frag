#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUv;

layout(set = 0, binding = 0) uniform Camera
{
	mat4 mvp;
	mat4 model;
	vec4 baseColor;
	vec4 materialParams;
} ubo;

layout(set = 1, binding = 0) uniform sampler2D baseColorTexture;

layout(location = 0) out vec4 FragColor;

const vec3 LightDirection = normalize(vec3(0.3, 0.5, 1.0));

void main()
{
	const vec3 normal = normalize(vNormal);
	const vec3 albedo =
		ubo.baseColor.rgb * texture(baseColorTexture, vUv).rgb;
	const float metallic = ubo.materialParams.x;
	const float roughness = ubo.materialParams.y;

	const float ndotl = max(dot(normal, LightDirection), 0.0);
	const vec3 diffuse =
		albedo * (1.0 - metallic) * (0.15 + 0.85 * ndotl);

	const vec3 halfVector =
		normalize(LightDirection + vec3(0.0, 0.0, 1.0));
	const float shininess = mix(64.0, 4.0, roughness);
	const float specular =
		pow(max(dot(normal, halfVector), 0.0), shininess) *
		(1.0 - roughness) * metallic;

	FragColor = vec4(diffuse + vec3(specular), 1.0);
}

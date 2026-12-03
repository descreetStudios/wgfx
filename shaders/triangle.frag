#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUv;
layout(location = 2) in vec3 vWorldPosition;

layout(set = 0, binding = 0) uniform Frame
{
	mat4 viewProjection;
	vec4 cameraPosition;
	vec4 lightDirection[4]; // MaxDirectionalLights
	vec4 lightColor[4];
	uvec4 lightCount;
} frame;

layout(set = 1, binding = 0) uniform Object
{
	mat4 model;
	mat4 normalMatrix;
	vec4 baseColor;
	vec4 materialParams;
} object;

layout(set = 2, binding = 0) uniform sampler2D baseColorTexture;

layout(location = 0) out vec4 FragColor;

void main()
{
	const vec3 normal = normalize(vNormal);
	const vec3 viewDirection =
		normalize(frame.cameraPosition.xyz - vWorldPosition);
	const vec3 albedo =
		object.baseColor.rgb * texture(baseColorTexture, vUv).rgb;
	const float metallic = object.materialParams.x;
	const float roughness = object.materialParams.y;

	const float shininess = mix(64.0, 4.0, roughness);
	vec3 color = albedo * 0.15;

	for (uint i = 0u; i < frame.lightCount.x; ++i)
	{
		const vec3 lightDirection =
			normalize(frame.lightDirection[i].xyz);
		const vec3 radiance =
			frame.lightColor[i].rgb * frame.lightDirection[i].w;

		const float ndotl =
			max(dot(normal, lightDirection), 0.0);
		const vec3 halfVector =
			normalize(lightDirection + viewDirection);
		const float specular =
			pow(max(dot(normal, halfVector), 0.0), shininess) *
			(1.0 - roughness) * metallic;

		const vec3 diffuse =
			albedo * (1.0 - metallic) * ndotl;

		color += (diffuse + vec3(specular)) * radiance;
	}

	FragColor = vec4(color, 1.0);
}

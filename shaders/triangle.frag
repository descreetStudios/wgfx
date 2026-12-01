#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUv;

layout(location = 0) out vec4 FragColor;

const vec3 LightDirection = normalize(vec3(0.3, 0.5, 1.0));

void main()
{
	const vec3 normal = normalize(vNormal);
	const float ndotl = max(dot(normal, LightDirection), 0.0);
	const vec3 baseColor = vec3(vUv, 1.0 - vUv.x);
	FragColor = vec4(baseColor * (0.2 + 0.8 * ndotl), 1.0);
}

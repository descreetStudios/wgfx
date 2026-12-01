#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;

layout(location = 0) out vec3 vColor;

const vec3 LightDirection = normalize(vec3(0.3, 0.5, 1.0));

void main()
{
	gl_Position = vec4(inPosition, 1.0);

	const float ndotl = max(dot(normalize(inNormal), LightDirection), 0.0);
	vColor = vec3(inUv, 0.5) * (0.2 + 0.8 * ndotl);
}

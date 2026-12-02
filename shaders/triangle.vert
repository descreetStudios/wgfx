#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;

layout(set = 0, binding = 0) uniform Camera
{
	mat4 mvp;
	mat4 model;
	vec4 baseColor;
	vec4 materialParams;
} ubo;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec2 vUv;

void main()
{
	gl_Position = ubo.mvp * vec4(inPosition, 1.0);
	vNormal = mat3(ubo.model) * inNormal;
	vUv = inUv;
}

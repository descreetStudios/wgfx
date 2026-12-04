#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec4 inTangent;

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

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec2 vUv;
layout(location = 2) out vec3 vWorldPosition;
layout(location = 3) out vec4 vTangent;

void main()
{
	const vec4 worldPosition =
		object.model * vec4(inPosition, 1.0);

	gl_Position = frame.viewProjection * worldPosition;
	vNormal = mat3(object.normalMatrix) * inNormal;
	vUv = inUv;
	vWorldPosition = worldPosition.xyz;
	vTangent = vec4(mat3(object.model) * inTangent.xyz, inTangent.w);
}

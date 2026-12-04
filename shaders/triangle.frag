#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUv;
layout(location = 2) in vec3 vWorldPosition;
layout(location = 3) in vec4 vTangent;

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
	vec4 emissiveFactor;
} object;

layout(set = 2, binding = 0) uniform sampler2D baseColorTexture;
layout(set = 2, binding = 1) uniform sampler2D metallicRoughnessTexture;
layout(set = 2, binding = 2) uniform sampler2D normalTexture;
layout(set = 2, binding = 3) uniform sampler2D occlusionTexture;
layout(set = 2, binding = 4) uniform sampler2D emissiveTexture;

layout(location = 0) out vec4 FragColor;

const float Pi = 3.14159265359;

float distribution_ggx(float nDotH, float roughness)
{
	const float a = roughness * roughness;
	const float a2 = a * a;
	const float denom = nDotH * nDotH * (a2 - 1.0) + 1.0;
	return a2 / max(Pi * denom * denom, 1e-7);
}

float geometry_schlick_ggx(float nDotX, float roughness)
{
	const float r = roughness + 1.0;
	const float k = (r * r) / 8.0;
	return nDotX / max(nDotX * (1.0 - k) + k, 1e-7);
}

vec3 fresnel_schlick(float cosTheta, vec3 f0)
{
	return f0 + (1.0 - f0) *
		pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

mat3 build_tbn(vec3 n)
{
	const vec3 projected = vTangent.xyz -
		n * dot(n, vTangent.xyz);
	const float projectedLength = dot(projected, projected);

	if (projectedLength > 1e-12)
	{
		const vec3 t = projected * inversesqrt(projectedLength);
		const vec3 b = cross(n, t) * vTangent.w;
		return mat3(t, b, n);
	}

	const vec3 dp1 = dFdx(vWorldPosition);
	const vec3 dp2 = dFdy(vWorldPosition);
	const vec2 duv1 = dFdx(vUv);
	const vec2 duv2 = dFdy(vUv);

	vec3 t = cross(dp2, n) * duv1.x + cross(n, dp1) * duv2.x;
	vec3 b = cross(dp2, n) * duv1.y + cross(n, dp1) * duv2.y;
	const float lengthSquared = max(dot(t, t), dot(b, b));

	if (lengthSquared > 1e-12)
	{
		const float inv = inversesqrt(lengthSquared);
		t *= inv;
		b *= inv;
	}
	else
	{
		const vec3 up = abs(n.z) < 0.999
			? vec3(0.0, 0.0, 1.0)
			: vec3(1.0, 0.0, 0.0);
		t = normalize(cross(up, n));
		b = cross(n, t);
	}

	return mat3(t, b, n);
}

void main()
{
	const vec3 geometricNormal = normalize(vNormal);
	const mat3 tbn = build_tbn(geometricNormal);
	const vec3 sampledNormal =
		texture(normalTexture, vUv).xyz * 2.0 - 1.0;
	const vec3 n = normalize(tbn * vec3(
		sampledNormal.xy * object.materialParams.z, sampledNormal.z));
	const vec3 v = normalize(frame.cameraPosition.xyz - vWorldPosition);

	const vec3 albedo =
		object.baseColor.rgb * texture(baseColorTexture, vUv).rgb;
	const vec3 metallicRoughness =
		texture(metallicRoughnessTexture, vUv).rgb;
	const float metallic = clamp(
		metallicRoughness.b * object.materialParams.x, 0.0, 1.0);
	const float roughness = clamp(
		metallicRoughness.g * object.materialParams.y, 0.04, 1.0);
	const float occlusion = mix(1.0,
		texture(occlusionTexture, vUv).r, object.materialParams.w);

	const vec3 f0 = mix(vec3(0.04), albedo, metallic);

	vec3 radianceOut = vec3(0.0);

	for (uint i = 0u; i < frame.lightCount.x; ++i)
	{
		const vec3 l = normalize(frame.lightDirection[i].xyz);
		const vec3 radiance =
			frame.lightColor[i].rgb * frame.lightDirection[i].w;

		const vec3 h = normalize(v + l);
		const float nDotL = max(dot(n, l), 0.0);
		const float nDotV = max(dot(n, v), 1e-4);
		const float nDotH = max(dot(n, h), 0.0);
		const float hDotV = max(dot(h, v), 0.0);

		const float d = distribution_ggx(nDotH, roughness);
		const float g =
			geometry_schlick_ggx(nDotV, roughness) *
			geometry_schlick_ggx(nDotL, roughness);
		const vec3 f = fresnel_schlick(hDotV, f0);

		const vec3 specular =
			(d * g * f) / max(4.0 * nDotV * nDotL, 1e-4);
		const vec3 kd = (vec3(1.0) - f) * (1.0 - metallic);
		const vec3 diffuse = kd * albedo / Pi;

		radianceOut += (diffuse + specular) * radiance * nDotL;
	}

	const vec3 ambient = albedo * 0.15 * occlusion;
	const vec3 emissive = texture(emissiveTexture, vUv).rgb *
		object.emissiveFactor.rgb;
	FragColor = vec4(ambient + radianceOut + emissive, 1.0);
}

#version 450


layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec4 inNormal;
layout(location = 2) in vec4 inSurface;

layout(std140, binding = 0) uniform Uniforms {
	mat4 model;
	mat4 projection;
	mat4 inverseModel;
	mat4 clipCorrection;
	vec4 parameters;
	vec4 viewport;
	vec4 crownGradient;
	vec4 pavilionGradient;
	vec4 lightSweep;
	vec4 crownSweep;
	vec4 rightCrownSweep;
	vec4 leftCrownSweep;
	vec4 pavilionSweep;
	vec4 rightPavilionSweep;
	vec4 leftPavilionSweep;
	vec4 sparkleShape;
	vec4 sparkleHalo;
	vec4 facetProjection;
	vec4 composition;
	vec4 planes[17];
	vec4 anchors[16];
} u;

layout(location = 0) out vec3 v_localPosition;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec3 v_worldPosition;
layout(location = 3) out vec3 v_facetWeights;

void main() {
	vec4 world = u.model * inPosition;
	vec4 position = u.projection * world;
	position.z = position.z * 2.0 - position.w;
	gl_Position = u.clipCorrection * position;
	v_localPosition = inPosition.xyz;
	v_normal = normalize((u.model * inNormal).xyz);
	v_worldPosition = world.xyz;
	v_facetWeights = (inSurface.z == 3.0)
		? vec3(inSurface.xy, 1.0 - inSurface.x - inSurface.y)
		: vec3(
			inSurface.z == 0.0 ? 1.0 : 0.0,
			inSurface.z == 1.0 ? 1.0 : 0.0,
			inSurface.z == 2.0 ? 1.0 : 0.0);
}

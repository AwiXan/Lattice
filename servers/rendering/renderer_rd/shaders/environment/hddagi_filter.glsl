#[compute]

#version 450

#VERSION_DEFINES

#define WG_SIZE 8

layout(local_size_x = WG_SIZE, local_size_y = WG_SIZE, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform texture2D depth_buffer;
layout(set = 0, binding = 1) uniform texture2D normal_roughness_buffer;
layout(set = 0, binding = 2) uniform texture2D specular_buffer;
layout(set = 0, binding = 3) uniform texture2D blend_buffer;
layout(r32ui, set = 0, binding = 4) uniform restrict writeonly uimage2D dst_specular_buffer;
layout(rg8, set = 0, binding = 5) uniform restrict writeonly image2D dst_blend_buffer;
layout(set = 0, binding = 6) uniform sampler linear_sampler;

layout(constant_id = 1) const bool sc_use_full_projection_matrix = false;
layout(constant_id = 0) const bool sc_half_res = false;

#ifdef HALF_SIZE
#define RADIUS 6
#else
#define RADIUS 12
#endif

#define ROUGHNESS_TO_REFLECTION_TRESHOOLD 0.25 // As in gi.glsl.

layout(set = 0, binding = 7, std140) uniform SceneData {
	mat4x4 inv_projection[2];
	mat4x4 cam_transform;
	vec4 eye_offset[2];

	ivec2 screen_size;
	float pad1;
	float pad2;
}
scene_data;

layout(push_constant, std430) uniform Params {
	bool orthogonal;
	float z_near;
	float z_far;
	uint view_index;

	vec4 proj_info;

	ivec2 filter_dir;
	uint res_shift; // Reflections for one pixel in 1 << res_shift each way, with sc_half_res.
	float roughness_threshold;

	float filter_strength;
	float pad0;
	float pad1;
	float pad2;
}
params;

// View-space Z reconstruction (matches reverse-Z in gi.glsl; only Z is needed for bilateral depth weight).
float reconstruct_depth_z(ivec2 screen_pos) {
	float d = texelFetch(sampler2D(depth_buffer, linear_sampler), screen_pos, 0).r;
	if (sc_use_full_projection_matrix) {
		mat4 inv_proj = scene_data.inv_projection[params.view_index];
		return (inv_proj[2].z * d + inv_proj[3].z) / (inv_proj[2].w * d + inv_proj[3].w);
	} else {
		float ndc_z = d * 2.0 - 1.0;
		float z;
		if (params.orthogonal) {
			z = -(ndc_z * (params.z_far - params.z_near) - (params.z_far + params.z_near)) * 0.5;
		} else {
			z = 2.0 * params.z_near * params.z_far / (params.z_far + params.z_near + ndc_z * (params.z_far - params.z_near));
		}
		return -z;
	}
}

vec4 fetch_normal_and_roughness(ivec2 pos) {
	vec4 normal_roughness = texelFetch(sampler2D(normal_roughness_buffer, linear_sampler), pos, 0);
	if (normal_roughness.xyz != vec3(0)) {
		normal_roughness.xyz = normalize(normal_roughness.xyz * 2.0 - 1.0);
		bool dynamic_object = normal_roughness.a > 0.5;
		if (dynamic_object) {
			normal_roughness.a = 1.0 - normal_roughness.a;
		}
		normal_roughness.a /= (127.0 / 255.0);
	}
	return normal_roughness;
}

uint rgbe_encode(vec3 rgb) {
	const float rgbe_max = uintBitsToFloat(0x477F8000);
	const float rgbe_min = uintBitsToFloat(0x37800000);

	rgb = clamp(rgb, 0, rgbe_max);

	float max_channel = max(max(rgbe_min, rgb.r), max(rgb.g, rgb.b));

	float bias = uintBitsToFloat((floatBitsToUint(max_channel) + 0x07804000) & 0x7F800000);

	uvec3 urgb = floatBitsToUint(rgb + bias);
	uint e = (floatBitsToUint(bias) << 4) + 0x10000000;
	return e | (urgb.b << 18) | (urgb.g << 9) | (urgb.r & 0x1FF);
}

// Writes what a pixel has to the destination as it is: both passes of the filter
// read the other one's output, so pixels it does not filter must be there too.
void copy_through(ivec2 p_pos) {
	vec2 blend = texelFetch(sampler2D(blend_buffer, linear_sampler), p_pos, 0).rg;
	imageStore(dst_specular_buffer, p_pos, uvec4(rgbe_encode(texelFetch(sampler2D(specular_buffer, linear_sampler), p_pos, 0).rgb)));
	imageStore(dst_blend_buffer, p_pos, vec4(blend, 0, 0));
}

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 dst_size = imageSize(dst_specular_buffer);
	if (any(greaterThanEqual(pos, dst_size))) {
		return;
	}

	ivec2 depth_pos = pos;
	if (sc_half_res) {
		depth_pos = min(depth_pos << params.res_shift, scene_data.screen_size - 1);
	}

	vec4 normal_roughness = fetch_normal_and_roughness(depth_pos);

	if (normal_roughness.rgb == vec3(0.0) || normal_roughness.a >= params.roughness_threshold) {
		copy_through(pos);
		return;
	}

	float depth = reconstruct_depth_z(depth_pos);

	vec3 specular_rgb_accum = vec3(0.0);
	float specular_alpha_accum = 0.0;
	float total_weight = 0.0;
	float diffuse_blend = texelFetch(sampler2D(blend_buffer, linear_sampler), pos, 0).r;

#ifdef HALF_SIZE
	// Over the same stretch of the screen below half resolution too.
	int base_radius = max(1, RADIUS >> (int(params.res_shift) - 1));
#else
	int base_radius = RADIUS;
#endif

	// A mirror has one direction per pixel and nothing to smooth out, a rougher surface
	// has them spread out: the blur grows with roughness and reflection_filter_strength.
	float spread = clamp(normal_roughness.a / max(params.roughness_threshold, 0.001) * 1.5, 0.0, 1.0);
	int max_radius = int(float(base_radius) * 2.0);
	int radius = clamp(int(ceil(float(base_radius) * spread * params.filter_strength)), 0, max_radius);
	if (radius == 0) {
		copy_through(pos);
		return;
	}
	float depth_scale = 1.0 / (0.1 * abs(depth) + 0.2);
	float inv_radius_plus_one = 1.0 / float(radius + 1);
	ivec2 max_pos = dst_size - 1;
	ivec2 max_screen = scene_data.screen_size - 1;

	for (int i = -radius; i <= radius; i++) {
		ivec2 read_pos = clamp(pos + params.filter_dir * i, ivec2(0), max_pos);
		ivec2 sample_depth_pos = sc_half_res ? min(read_pos << params.res_shift, max_screen) : read_pos;

		vec4 nr = fetch_normal_and_roughness(sample_depth_pos);
		float dp = max(0.0, dot(nr.rgb, normal_roughness.rgb));
		float rough_w = max(0.0, 1.0 - abs(nr.a - normal_roughness.a) * 4.0);
		if (dp <= 0.0 || rough_w <= 0.0) {
			continue;
		}
		float d = reconstruct_depth_z(sample_depth_pos);

		// A tent over the kernel, not a box: no edge to the blur.
		float weight = 1.0 - float(abs(i)) * inv_radius_plus_one;
		weight *= exp(-abs(depth - d) * depth_scale);
		dp *= dp;
		dp *= dp; // dp^4: the more curvature, the less filter.
		weight *= dp * rough_w;

		if (weight > 0.0001) {
			float spec_a = texelFetch(sampler2D(blend_buffer, linear_sampler), read_pos, 0).g;
			if (spec_a > 0.0) {
				vec3 spec_rgb = texelFetch(sampler2D(specular_buffer, linear_sampler), read_pos, 0).rgb;
				specular_rgb_accum += spec_rgb * (spec_a * weight);
				specular_alpha_accum += spec_a * weight;
			}
			total_weight += weight;
		}
	}

	vec3 out_rgb = specular_alpha_accum > 0.0001 ? (specular_rgb_accum / specular_alpha_accum) : vec3(0.0);
	float out_a = total_weight > 0.0 ? (specular_alpha_accum / total_weight) : 0.0;

	imageStore(dst_specular_buffer, pos, uvec4(rgbe_encode(out_rgb)));
	imageStore(dst_blend_buffer, pos, vec4(diffuse_blend, out_a, 0.0, 0.0));
}
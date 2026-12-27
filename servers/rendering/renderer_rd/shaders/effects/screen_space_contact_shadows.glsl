#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D depth_buffer;
layout(r8, set = 0, binding = 1) uniform restrict writeonly image2D output_shadow;

layout(push_constant, std430) uniform Params {
	ivec2 screen_size;
	ivec2 light_offset;
	vec4 light_coordinate;
	float surface_thickness;
	float opacity;
	float blur;
	float taa_frame_count;
	vec2 depth_linearize;
	uint orthogonal;
	uint pad;
}
params;

#define WAVE_SIZE 64
#ifndef READ_COUNT
#define READ_COUNT 2
#endif
#define SAMPLE_COUNT ((READ_COUNT - 1) * WAVE_SIZE - 1)
#define HARD_SHADOW_SAMPLES 4
#define FADE_OUT_SAMPLES 16

// Reverse-Z
#define DEPTH_NEAR 1.0
#define DEPTH_FAR 0.0
#define Z_SIGN -1.0

#define BILINEAR_THRESHOLD 0.02

shared float DepthData[READ_COUNT * WAVE_SIZE];

// https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare
float interleaved_gradient_noise(vec2 screen_pos) {
	const vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(screen_pos, magic.xy)));
}

float get_linear_depth(float d) {
	if (params.orthogonal != 0u) {
		return mix(params.depth_linearize.y, params.depth_linearize.x, d);
	}
	return params.depth_linearize.x / max(d + params.depth_linearize.y, 1e-6);
}

void organise_groups(vec4 light, in float converging, int group_id, ivec2 group_offset, int thread_id, out bool x_major_axis, out vec2 group_start, out vec2 group_end, out vec2 group_delta, out float pixel_distance, out float group_dist_delta, out vec2 pixel_pos, out bool valid_group) {
	vec2 light_xy = floor(light.xy) + 0.5;
	vec2 light_xy_fraction = light.xy - light_xy;

	ivec2 xy = group_offset * WAVE_SIZE + params.light_offset;
	if (xy.x == 0 && xy.y == 0) {
		x_major_axis = true;
		group_start = vec2(0.0);
		group_end = vec2(0.0);
		group_delta = vec2(0.0);
		pixel_distance = 0.0;
		group_dist_delta = 0.0;
		pixel_pos = vec2(0.0);
		valid_group = false;
		return;
	}
	ivec2 sign_xy = ivec2(sign(vec2(xy)));

	// Determine group orientation and direction
	bool horizontal = abs(xy.y) > abs(xy.x) || xy.x == xy.y;
	ivec2 axis = horizontal ? ivec2(-sign_xy.y, 0) : ivec2(0, sign_xy.x);

	xy += axis * group_id;
	vec2 xy_f = vec2(xy);

	x_major_axis = abs(xy_f.x) > abs(xy_f.y);
	float main_axis = x_major_axis ? xy_f.x : xy_f.y;

	float ma_light_frac = x_major_axis ? light_xy_fraction.x : light_xy_fraction.y;
	ma_light_frac = main_axis > 0.0 ? -ma_light_frac : ma_light_frac;

	float main_axis_start = abs(main_axis) + ma_light_frac;
	if (main_axis_start < 1e-4) {
		group_start = vec2(0.0);
		group_end = vec2(0.0);
		group_delta = vec2(0.0);
		pixel_distance = 0.0;
		group_dist_delta = 0.0;
		pixel_pos = vec2(0.0);
		valid_group = false;
		return;
	}
	float main_axis_end = max(main_axis_start - float(WAVE_SIZE), 0.0);

	group_start = xy_f + light_xy;
	group_end = mix(light.xy, group_start, main_axis_end / main_axis_start);

	// Bake direction into delta so caller can use: pixel_pos += out_delta (same as custom version)
	float thread_step = float(thread_id ^ (converging > 0.0 ? (WAVE_SIZE - 1) : 0));
	float t = thread_step / float(WAVE_SIZE);

	pixel_pos = mix(group_start, group_end, t);
	pixel_distance = mix(main_axis_start, main_axis_end, t);
	group_delta = converging * (group_start - group_end);
	group_dist_delta = converging * (main_axis_start - main_axis_end);
	valid_group = true;
}

void organise_groups_orthogonal(vec4 light, int group_id, ivec2 group_offset, int thread_id, out bool x_major_axis, out vec2 group_start, out vec2 group_end, out vec2 group_delta, out float pixel_distance, out vec2 pixel_pos) {
	ivec2 xy = group_offset * WAVE_SIZE + params.light_offset;

	// Determine group orientation and direction
	bool horizontal = abs(light.x) > abs(light.y);
	ivec2 axis = horizontal ? ivec2(0.0, 1.0) : ivec2(1.0, 0.0);
	x_major_axis = horizontal;

	// Offset groups
	xy += axis * group_id;
	vec2 xy_f = vec2(xy);

	group_start = xy_f;
	group_end = group_start + WAVE_SIZE * light.xy;

	// Bake direction into delta so caller can use: pixel_pos += out_delta (same as custom version)
	pixel_pos = mix(group_start, group_end, thread_id / float(WAVE_SIZE));
	pixel_distance = thread_id;
	group_delta = group_end - group_start;
}

void main() {
	int group_id = int(gl_WorkGroupID.x);
	int thread_id = int(gl_LocalInvocationID.x);
	ivec2 group_offset = ivec2(gl_WorkGroupID.yz);
	vec4 light = params.light_coordinate;

	float converging = -(light.w); // 1 converging rays, -1 diverging rays, 0 parrella rays (orthogonal)
	vec2 group_start, group_end;
	vec2 pixel_pos;
	vec2 group_delta;
	float pixel_distance;
	float group_dist_delta = 0.0;
	bool x_major_axis;
	bool valid_group = true;
	if (converging != 0) {
		organise_groups(light, converging, group_id, group_offset, thread_id, x_major_axis, group_start, group_end, group_delta, pixel_distance, group_dist_delta, pixel_pos, valid_group);
	} else {
		organise_groups_orthogonal(light, group_id, group_offset, thread_id, x_major_axis, group_start, group_end, group_delta, pixel_distance, pixel_pos);
	}

	if (!valid_group) {
		return;
	}

	bvec2 group_below_zero = lessThan(max(group_start, group_end), vec2(0.0));
	bvec2 group_above_screen = greaterThan(min(group_start, group_end), params.screen_size);

	// Groups entirely offscreen can exit early
	if (any(group_below_zero) || any(group_above_screen)) {
		return;
	}

	float sampling_depth[READ_COUNT];
	float sample_distance[READ_COUNT];
	float depth_thickness_scale[READ_COUNT];

	bool is_edge = false;
	float neighbor_slope = 0.0;
	ivec2 write_xy = ivec2(floor(pixel_pos));
	for (int i = 0; i < READ_COUNT; i++) {
		vec2 read_xy = floor(pixel_pos);
		vec2 uv = (read_xy + 0.5) / vec2(params.screen_size);
		float depths_x = textureLod(depth_buffer, uv, 0.0).x;

		depth_thickness_scale[i] = abs(DEPTH_FAR - depths_x);
		if (i == 0) {
			float minor_axis = x_major_axis ? pixel_pos.y : pixel_pos.x;
			float bilinear = fract(minor_axis) - 0.5;
			int neighbor_bias = bilinear > 0.0 ? 1 : -1;
			ivec2 neighbor_offset = x_major_axis ? ivec2(0, neighbor_bias) : ivec2(neighbor_bias, 0);
			vec2 uv_neighbor = (vec2(ivec2(read_xy) + neighbor_offset) + 0.5) / vec2(params.screen_size);
			float neighbor_depth = textureLod(depth_buffer, uv_neighbor, 0.0).x;
			neighbor_slope = abs(depths_x - neighbor_depth) / max(depths_x, 1e-6);
			is_edge = neighbor_slope > BILINEAR_THRESHOLD;
		}

		sampling_depth[i] = depths_x;

		float stored_depth;
		if (converging != 0) {
			sample_distance[i] = pixel_distance + group_dist_delta * float(i);
			stored_depth = sample_distance[i] > 1e-4 ? (depths_x - light.z) / sample_distance[i] : 1e10;
		} else {
			sample_distance[i] = pixel_distance + (WAVE_SIZE * i);
			stored_depth = depths_x - light.z * sample_distance[i];
		}

		int idx = (i * WAVE_SIZE) + thread_id;
		DepthData[idx] = stored_depth;
		pixel_pos += group_delta;
	}

	memoryBarrierShared();
	barrier();

	// Check if a pixel is beyond the far plane (can't be shaded) or outside screen / at light singularity
	if (sampling_depth[0] <= DEPTH_FAR || (converging != 0 && sample_distance[0] <= 1e-4) || any(lessThan(write_xy, ivec2(0))) || any(greaterThanEqual(write_xy, params.screen_size))) {
		return;
	}

	float inv_d0 = 1.0 / depth_thickness_scale[0];
	float start_raw;
	if (converging != 0) {
		start_raw = (sampling_depth[0] - light.z) / sample_distance[0];
	} else {
		start_raw = sampling_depth[0] - light.z * sample_distance[0];
	}
	float step_dist = (converging != 0) ? (group_dist_delta / float(WAVE_SIZE)) : 0.0;

	float near_bias = 0.0015 + (is_edge ? 0.0 : min(neighbor_slope * 1.5, 0.006));
	float blur_factor = clamp(params.blur, 0.0, 2.0);
	float noise = interleaved_gradient_noise(vec2(write_xy) + vec2(params.taa_frame_count * 5.588238)) - 0.5;
	float enter_end = near_bias + max(params.surface_thickness * (0.12 + 0.06 * blur_factor), 0.002);
	float rel_jitter = noise * blur_factor * 0.0012;

	float linear_z0 = get_linear_depth(sampling_depth[0]);
	float world_floor = params.surface_thickness * 2.5;
	float base_thickness = max(params.surface_thickness, world_floor / max(linear_z0, 0.2));

	int sample_index = thread_id + 1;
	vec4 bucket_occ = vec4(0.0);
	float hard_occ = 0.0;

	for (int i = 0; i < SAMPLE_COUNT; i++) {
		float rel_delta;
		if (converging != 0) {
			float q_dist = sample_distance[0] + step_dist * float(i + 1);
			if (q_dist <= 1e-4) {
				break;
			}
			rel_delta = (DepthData[sample_index + i] - start_raw) * q_dist * inv_d0;
		} else {
			rel_delta = (DepthData[sample_index + i] - start_raw) * inv_d0;
		}
		rel_delta += rel_jitter;

		float ray_t = float(i) / float(SAMPLE_COUNT);
		float local_thick = mix(base_thickness, params.surface_thickness, smoothstep(0.0, 0.5, ray_t));
		float thick_start = max(local_thick, enter_end + 0.002);
		float thick_end = thick_start * (2.2 + 0.4 * blur_factor);

		float enter = smoothstep(near_bias, enter_end, rel_delta);
		float leave = 1.0 - smoothstep(thick_start, thick_end, rel_delta);
		float dist_fade = 1.0 - smoothstep(0.15, 0.95, ray_t);
		float occ = enter * leave * dist_fade;

		if (i < HARD_SHADOW_SAMPLES) {
			hard_occ = max(hard_occ, occ);
		} else {
			bucket_occ[i & 3] = max(bucket_occ[i & 3], occ);
		}
	}

	float occlusion = max(hard_occ, dot(bucket_occ, vec4(0.25)));
	float shadow = mix(1.0, 1.0 - clamp(occlusion, 0.0, 1.0), params.opacity);
	imageStore(output_shadow, write_xy, vec4(shadow, 0.0, 0.0, 0.0));
}

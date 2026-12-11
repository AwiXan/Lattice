#[compute]

#version 450

#VERSION_DEFINES

// Lumen Lite: screen-space probes that gather HDDAGI's world (see doc/awidot/lumen_lite.md).
//
// MODE_TRACE: one work group per probe, one thread per texel of its 8x8 octahedral
// radiance map. Places the probe in its tile, traces one ray per texel (screen
// space first, then HDDAGI's voxels, then HDDAGI's probes as a radiance cache)
// and blends it with last frame's radiance of the same surface.
// MODE_FILTER: same layout. Averages each texel with the neighbouring probes and
// projects the result on L1 spherical harmonics.
// MODE_GATHER: one thread per GI pixel. Interpolates the probes' irradiance at
// the pixel's normal and writes it to the GI ambient buffer.
// MODE_DEBUG: one thread per pixel, draws the debug views.

#define PROBE_OCT_SIZE 8
#define GATHER_ALPHA 0.12 // Weight of this frame's gathered ambient against the history, while little changes.
#define GROUP_SIZE 8

layout(local_size_x = GROUP_SIZE, local_size_y = GROUP_SIZE, local_size_z = 1) in;

#define M_PI 3.14159265359

#define FLAG_SCREEN_TRACES 1
#define FLAG_SPATIAL_FILTER 2
#define FLAG_HALF_RAYS 4
#define FLAG_HISTORY_VALID 8
#define FLAG_GATHER_HISTORY 16 // Last frame's gathered ambient can be reprojected.

#define HIT_NONE 0.0
#define HIT_SCREEN 1.0
#define HIT_WORLD 2.0
#define HIT_CACHE 3.0
#define HIT_BELOW 4.0 // Only samples under the surface (no light) so far.

#define DEBUG_PROBES 0
#define DEBUG_TRACE_HITS 1
#define DEBUG_RADIANCE_CACHE 2

layout(set = 0, binding = 0, std140) uniform LumenLiteData {
	mat4 projection; // View to clip, depth corrected.
	mat4 inv_projection;
	mat4 cam_basis; // View to camera-relative world (no translation).
	mat4 inv_cam_basis;
	mat4 prev_reprojection; // Camera-relative world of this frame to last frame's clip.
	vec4 cam_origin;

	ivec2 screen_size;
	ivec2 probe_count;

	uint tile_size;
	uint frame;
	uint screen_steps;
	uint flags;

	float screen_trace_distance;
	float history_alpha; // Weight of the new sample against the history.
	float pixel_angle; // Size of a pixel one unit away from the camera.
	uint pad;
}
params;

#define HDDAGI_MAX_CASCADES 8
#define REGION_SIZE 8
#define PROBE_CELLS 8

layout(rg32ui, set = 0, binding = 1) uniform restrict readonly uimage3D voxel_cascades;
layout(r8ui, set = 0, binding = 2) uniform restrict readonly uimage3D voxel_region_cascades;
layout(set = 0, binding = 3) uniform texture3D light_cascades;
layout(set = 0, binding = 4) uniform texture2DArray lightprobe_specular;
layout(set = 0, binding = 5) uniform texture3D occlusion[2];
layout(set = 0, binding = 6) uniform sampler linear_sampler;

struct ProbeCascadeData {
	vec3 position;
	float to_probe;

	ivec3 region_world_offset;
	float to_cell; // 1/bounds * grid_size

	vec3 pad;
	float exposure_normalization;

	uvec4 pad2;
};

layout(set = 0, binding = 7, std140) uniform HDDAGI {
	ivec3 grid_size;
	uint max_cascades;

	float normal_bias;
	float energy;
	float y_mult;
	float reflection_bias;

	ivec3 probe_axis_size;
	float specular_energy;

	float last_cascade_fade;
	float reflection_roughness_threshold;
	float occlusion_bias;
	float saturation;

	float normal_weight;
	float pad4_0;
	float pad4_1;
	float pad4_2;

	ProbeCascadeData cascades[HDDAGI_MAX_CASCADES];
}
hddagi;

layout(set = 0, binding = 8) uniform texture2D depth_buffer;
layout(set = 0, binding = 9) uniform texture2D normal_roughness_buffer;
layout(set = 0, binding = 10) uniform texture2D last_lit; // Last frame's lit opaque scene, half size.

layout(rgba32f, set = 0, binding = 11) uniform restrict image2D probe_position; // xyz: world position, w: depth (0 without a probe).
layout(rgba16f, set = 0, binding = 12) uniform restrict image2D probe_normal; // xyz: world normal, w: probe pixel in its tile (x + y * 16).
layout(rgba32f, set = 0, binding = 13) uniform restrict readonly image2D prev_probe_position;
layout(rgba16f, set = 0, binding = 14) uniform restrict readonly image2D prev_probe_normal;
layout(rgba16f, set = 0, binding = 15) uniform restrict image2D radiance_trace; // a: how the ray ended (HIT_*).
layout(rgba16f, set = 0, binding = 16) uniform restrict readonly image2D radiance_history;
layout(rgba16f, set = 0, binding = 17) uniform restrict image2D radiance_filtered;
layout(rgba16f, set = 0, binding = 18) uniform restrict image2D probe_sh; // 3 texels per probe: R, G, B (L0, L1 y, z, x).
layout(r32ui, set = 0, binding = 19) uniform restrict writeonly uimage2D ambient_buffer;
layout(rg8, set = 0, binding = 20) uniform restrict image2D blend_buffer;
layout(rgba16f, set = 0, binding = 21) uniform restrict writeonly image2D debug_image;
layout(rgba16f, set = 0, binding = 22) uniform restrict readonly image2D gather_history; // Last frame's ambient (rgb) and the depth it was seen at (a), per GI pixel.
layout(rgba16f, set = 0, binding = 23) uniform restrict writeonly image2D gather_result;

layout(push_constant, std430) uniform Push {
	ivec2 gi_size;
	uint res_shift;
	uint debug_mode;
}
push;

/* Helpers */

uint hash(uint x) {
	x = ((x >> 16) ^ x) * 0x45d9f3b;
	x = ((x >> 16) ^ x) * 0x45d9f3b;
	x = (x >> 16) ^ x;
	return x;
}

float hash_float(uint x) {
	return float(hash(x) & 0xFFFFFF) / float(0x1000000);
}

bool bayer_dither(float value) {
	uvec2 dt = gl_GlobalInvocationID.xy & 0x1;
	uint index = dt.x + dt.y * 2;
	const float table[4] = float[](0.0, 0.5, 0.75, 0.25);
	return value > table[index];
}

vec2 octahedron_wrap(vec2 v) {
	vec2 signVal;
	signVal.x = v.x >= 0.0 ? 1.0 : -1.0;
	signVal.y = v.y >= 0.0 ? 1.0 : -1.0;
	return (1.0 - abs(v.yx)) * signVal;
}

// Direction to [0, 1]².
vec2 octahedron_encode(vec3 n) {
	n /= (abs(n.x) + abs(n.y) + abs(n.z));
	n.xy = n.z >= 0.0 ? n.xy : octahedron_wrap(n.xy);
	n.xy = n.xy * 0.5 + 0.5;
	return n.xy;
}

vec3 octahedron_decode(vec2 f) {
	f = f * 2.0 - 1.0;
	vec3 n = vec3(f.x, f.y, 1.0 - abs(f.x) - abs(f.y));
	float t = max(-n.z, 0.0);
	n.x += n.x >= 0.0 ? -t : t;
	n.y += n.y >= 0.0 ? -t : t;
	return normalize(n);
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

vec2 pixel_to_ndc(vec2 p_pixel) {
	return (p_pixel + 0.5) / vec2(params.screen_size) * 2.0 - 1.0;
}

// Fast view-space Z reconstruction from depth (exact for perspective, asymmetric, and ortho).
float view_z_from_depth(float p_depth) {
	float z = params.inv_projection[2].z * p_depth + params.inv_projection[3].z;
	float w = params.inv_projection[2].w * p_depth + params.inv_projection[3].w;
	return z / w;
}

vec3 view_position(ivec2 p_pixel, float p_depth) {
	vec2 ndc = pixel_to_ndc(vec2(p_pixel));
	vec4 pos = params.inv_projection[0] * ndc.x + params.inv_projection[1] * ndc.y + params.inv_projection[2] * p_depth + params.inv_projection[3];
	return pos.xyz / pos.w;
}

// A pixel with geometry gives its view-space position and normal.
bool fetch_surface(ivec2 p_pixel, out vec3 r_view_pos, out vec3 r_view_normal) {
	float depth = texelFetch(sampler2D(depth_buffer, linear_sampler), p_pixel, 0).r;
	if (depth <= 0.0) {
		return false; // Sky (reverse Z).
	}
	vec3 raw_normal = texelFetch(sampler2D(normal_roughness_buffer, linear_sampler), p_pixel, 0).xyz;
	if (dot(raw_normal, raw_normal) < 0.0625) {
		return false; // Nothing written.
	}
	r_view_pos = view_position(p_pixel, depth);
	r_view_normal = normalize(raw_normal * 2.0 - 1.0);
	return true;
}

// Shared low-discrepancy R2 tile jitter: keeps probes on a regular shifted grid each frame
// so spatial filtering and B-spline gather are isotropic and free of tile-boundary seams.
ivec2 frame_tile_jitter(uint p_frame, uint p_tile_size) {
	vec2 r2 = fract(vec2(0.7548776662, 0.5698402910) * float(p_frame + 1u) + vec2(0.5));
	return min(ivec2(r2 * float(p_tile_size)), ivec2(int(p_tile_size) - 1));
}

// Centered C1 quadratic B-spline basis (support [-1.5, 1.5], partition of unity on integer grid).
vec2 bspline2(vec2 x) {
	vec2 ax = abs(x);
	vec2 inner = vec2(0.75) - ax * ax;
	vec2 outer = max(vec2(0.0), vec2(1.5) - ax);
	outer = 0.5 * outer * outer;
	return mix(outer, inner, lessThan(ax, vec2(0.5)));
}

// The facing of the surface as the depth buffer sees it (flat per triangle), not
// as its normal map or smoothed normals say: stable from pixel to pixel and
// frame to frame, so that "same plane" tests do not flicker with the pixel a probe
// happens to land on. Each axis uses the side with the smaller depth step.
vec3 fetch_geometric_normal(ivec2 p_pixel, vec3 p_view_pos, vec3 p_shading_normal) {
	ivec2 max_pixel = params.screen_size - 1;
	vec3 dx[2];
	vec3 dy[2];
	for (int i = 0; i < 2; i++) {
		int s = i * 2 - 1;
		ivec2 px = clamp(p_pixel + ivec2(s, 0), ivec2(0), max_pixel);
		ivec2 py = clamp(p_pixel + ivec2(0, s), ivec2(0), max_pixel);
		float depth_x = texelFetch(sampler2D(depth_buffer, linear_sampler), px, 0).r;
		float depth_y = texelFetch(sampler2D(depth_buffer, linear_sampler), py, 0).r;
		// Sky or off the screen: a step too large to be picked.
		dx[i] = depth_x > 0.0 ? view_position(px, depth_x) - p_view_pos : vec3(0.0, 0.0, 1e6);
		dy[i] = depth_y > 0.0 ? view_position(py, depth_y) - p_view_pos : vec3(0.0, 0.0, 1e6);
	}
	vec3 ddx = abs(dx[0].z) < abs(dx[1].z) ? -dx[0] : dx[1];
	vec3 ddy = abs(dy[0].z) < abs(dy[1].z) ? -dy[0] : dy[1];
	vec3 n = cross(ddx, ddy);
	float len = length(n);
	if (len < 1e-10 || abs(ddx.z) > 1e5 || abs(ddy.z) > 1e5) {
		return p_shading_normal;
	}
	n /= len;
	// Facing the camera, and on the side of the shading normal.
	if (dot(n, p_view_pos) > 0.0) {
		n = -n;
	}
	return dot(n, p_shading_normal) > 0.2 ? n : p_shading_normal;
}

vec3 view_to_world_dir(vec3 p_view) {
	return mat3(params.cam_basis) * p_view;
}

/* HDDAGI world: voxels and probes */

#include "hddagi_trace_inc.glsl"

ivec3 modi(ivec3 value, ivec3 p_y) {
	return mix(value % p_y, p_y - ((abs(value) - ivec3(1)) % p_y) - 1, lessThan(sign(value), ivec3(0)));
}

ivec2 probe_to_tex(ivec3 local_probe, int p_cascade) {
	ivec3 cell = modi(hddagi.cascades[p_cascade].region_world_offset + local_probe, hddagi.probe_axis_size);
	return cell.xy + ivec2(0, cell.z * int(hddagi.probe_axis_size.y));
}

// Camera-relative world to HDDAGI's space (its cascades may be squashed in Y).
vec3 to_hddagi_space(vec3 p_pos) {
	return p_pos * vec3(1.0, hddagi.y_mult, 1.0);
}

int find_cascade(vec3 p_pos) {
	for (int i = 0; i < int(hddagi.max_cascades); i++) {
		vec3 cascade_pos = (p_pos - hddagi.cascades[i].position) * hddagi.cascades[i].to_cell;
		if (all(greaterThanEqual(cascade_pos, vec3(0.0))) && all(lessThan(cascade_pos, vec3(hddagi.grid_size)))) {
			return i;
		}
	}
	return -1;
}

// The radiance HDDAGI's probes saw in a direction, around a point: what distant
// hits, misses and the sky fall back to.
vec3 radiance_cache_sample(vec3 p_pos, vec3 p_dir) {
	int cascade = find_cascade(p_pos);
	if (cascade < 0) {
		cascade = int(hddagi.max_cascades) - 1;
	}

	vec3 posf = (p_pos - hddagi.cascades[cascade].position) * hddagi.cascades[cascade].to_cell;
	posf = clamp(posf, vec3(0.0), vec3(hddagi.grid_size) - vec3(0.001));

	ivec3 posi = ivec3(posf);
	ivec3 base_probe = posi / PROBE_CELLS;

	ivec3 occ_pos = posi;
	vec3 pos_fract = posf - vec3(posi);
	occ_pos = (occ_pos + hddagi.cascades[cascade].region_world_offset * PROBE_CELLS) & (hddagi.grid_size - 1);
	occ_pos.y += (hddagi.grid_size.y + 2) * cascade;
	occ_pos += ivec3(1);
	ivec3 occ_total_size = hddagi.grid_size + ivec3(2);
	occ_total_size.y *= int(hddagi.max_cascades);
	vec3 occ_posf = (vec3(occ_pos) + pos_fract) / vec3(occ_total_size);

	vec4 occ_0 = texture(sampler3D(occlusion[0], linear_sampler), occ_posf);
	vec4 occ_1 = texture(sampler3D(occlusion[1], linear_sampler), occ_posf);
	float occ_weights[8] = float[](occ_0.x, occ_0.y, occ_0.z, occ_0.w, occ_1.x, occ_1.y, occ_1.z, occ_1.w);

	vec2 light_probe_tex_to_uv = 1.0 / vec2((LIGHTPROBE_OCT_SIZE + 2) * hddagi.probe_axis_size.x, (LIGHTPROBE_OCT_SIZE + 2) * hddagi.probe_axis_size.y * hddagi.probe_axis_size.z);
	vec2 light_uv = octahedron_encode(p_dir) * float(LIGHTPROBE_OCT_SIZE);

	vec3 accum = vec3(0.0);
	float weight_accum = 0.0;

	for (int i = 0; i < 8; i++) {
		ivec3 probe = base_probe + ((ivec3(i) >> ivec3(0, 1, 2)) & ivec3(1, 1, 1));
		vec3 probe_to_pos = posf - vec3(probe * PROBE_CELLS);

		ivec3 probe_occ = (hddagi.cascades[cascade].region_world_offset + probe) & ivec3(1);
		uint weight_index = uint(probe_occ.x) | (uint(probe_occ.y) << 1) | (uint(probe_occ.z) << 2);

		vec3 trilinear = vec3(1.0) - abs(probe_to_pos / float(PROBE_CELLS));
		float weight = trilinear.x * trilinear.y * trilinear.z * max(0.05, occ_weights[weight_index]);

		ivec2 tex_pos = probe_to_tex(probe, cascade);
		vec2 tex_uv = (vec2(tex_pos * (LIGHTPROBE_OCT_SIZE + 2) + ivec2(1)) + light_uv) * light_probe_tex_to_uv;
		accum += texture(sampler2DArray(lightprobe_specular, linear_sampler), vec3(tex_uv, float(cascade))).rgb * weight;
		weight_accum += weight;
	}

	return weight_accum > 0.0 ? accum / weight_accum : vec3(0.0);
}

// One HDDA trace through HDDAGI's voxels from a start cell. Returns 0 with the
// light of the hit, 1 on a miss, 2 when the start cell itself is solid.
int trace_voxels(vec3 p_start_cell, int p_cascade, vec3 p_dir, out vec3 r_radiance, out vec3 r_ray_pos) {
	r_ray_pos = p_start_cell / hddagi.cascades[p_cascade].to_cell + hddagi.cascades[p_cascade].position;
	ivec3 hit_cell;
	ivec3 hit_face;
	int hit_cascade;
	if (!trace_ray_hdda(r_ray_pos, p_dir, p_cascade, hit_cell, hit_face, hit_cascade)) {
		return 1;
	}
	if (hit_cascade == p_cascade && ivec3(p_start_cell) == hit_cell) {
		return 2;
	}
	hit_cell += hit_face;
	ivec3 read_cell = (hit_cell + (hddagi.cascades[hit_cascade].region_world_offset * REGION_SIZE)) & (ivec3(hddagi.grid_size) - 1);
	r_radiance = texelFetch(sampler3D(light_cascades, linear_sampler), read_cell + ivec3(0, (hddagi.grid_size.y * hit_cascade), 0), 0).rgb;
	return 0;
}

// A ray through HDDAGI's voxels; returns HIT_WORLD with the light of the hit, or
// HIT_CACHE with the radiance cache's.
// p_skip: how far along the ray is already known to be free (the screen trace saw
// nothing there); starting past it keeps rays from corners out of the next wall.
float world_trace(vec3 p_pos, vec3 p_normal, vec3 p_dir, float p_skip, out vec3 r_radiance) {
	vec3 origin = to_hddagi_space(p_pos);
	vec3 normal = normalize(to_hddagi_space(p_normal));
	vec3 dir = normalize(to_hddagi_space(p_dir));
	vec3 abs_normal = abs(normal);
	vec3 normal_push = normal / max(abs_normal.x, max(abs_normal.y, abs_normal.z));

	vec3 ray_pos = origin;
	float normal_bias_cells = clamp(hddagi.normal_bias, 0.75, 1.5);
	for (int attempt = 0; attempt < 2; attempt++) {
		// 0: just before where the screen trace last saw free space (backed off half a cell
		//    so we don't land inside a wall we approached).
		// 1: directly from the probe with tight normal bias (never punching through thin walls).
		float skip = attempt == 0 ? p_skip : 0.0;
		if (attempt == 0 && skip <= 0.0) {
			continue;
		}
		int cascade = find_cascade(origin + dir * skip);
		if (cascade < 0) {
			r_radiance = radiance_cache_sample(origin + dir * skip, dir);
			return HIT_CACHE;
		}
		float to_cell = hddagi.cascades[cascade].to_cell;
		if (attempt == 0) {
			skip = max(0.0, skip - 0.5 / to_cell);
		}
		vec3 pos = origin + dir * skip;
		// Out of the surface cell; reduced where the ray has already risen above it.
		float height_cells = skip * max(dot(dir, normal), 0.0) * to_cell;
		float bias = clamp(normal_bias_cells - height_cells, 0.35, normal_bias_cells);
		vec3 start_cell = (pos - hddagi.cascades[cascade].position) * to_cell + normal_push * bias;
		if (attempt == 1) {
			start_cell += dir * 0.5;
		}
		int result = trace_voxels(start_cell, cascade, dir, r_radiance, ray_pos);
		if (result == 0) {
			return HIT_WORLD;
		}
		if (result == 1) {
			break;
		}
	}

	r_radiance = radiance_cache_sample(ray_pos, dir);
	return HIT_CACHE;
}

/* Screen probes */

// SH coefficients in probe_sh already include cosine-convolution & 1/pi normalization.
vec3 sh_irradiance_eval(vec4 sh_r, vec4 sh_g, vec4 sh_b, vec4 n_basis) {
	return max(vec3(dot(sh_r, n_basis), dot(sh_g, n_basis), dot(sh_b, n_basis)), vec3(0.0));
}

vec3 sh_irradiance(ivec2 p_probe, vec4 n_basis) {
	vec4 r = imageLoad(probe_sh, ivec2(p_probe.x * 3 + 0, p_probe.y));
	vec4 g = imageLoad(probe_sh, ivec2(p_probe.x * 3 + 1, p_probe.y));
	vec4 b = imageLoad(probe_sh, ivec2(p_probe.x * 3 + 2, p_probe.y));
	return sh_irradiance_eval(r, g, b, n_basis);
}

#ifdef MODE_TRACE

shared vec3 probe_view_pos;
shared vec3 probe_view_normal; // Geometric (from depth), see fetch_geometric_normal().
shared bool probe_valid;
// Last frame's probes in the 3x3 tiles around where this one was, with how much each counts.
shared ivec2 history_origin;
shared float history_weight[9];
shared bool history_valid;

// Importance sampling: threads with no ray of their own (below the surface, or a dim
// direction resting this frame) trace one more ray into a bright direction instead.
shared float importance_cdf[64]; // Prefix sum of the recipients' weights (reused for mean reduction).
shared uint donor_rank[64]; // Prefix count of the donors.
shared vec4 compact_ray[64]; // Compacted donor results [0..donor_count-1].
shared int compact_target[64]; // Target texel for each compacted donor ray.

// Marches the depth buffer using pre-projected clip-space interpolation and fast Z-only
// reconstruction (no mat4*vec4 in the inner loop), with 1-step midpoint refinement and
// gather-history depth validation to prevent disocclusion color leaks.
// r_free: how far the ray went without passing behind anything.
bool screen_trace(vec3 p_origin, vec3 p_dir, float p_jitter, out vec3 r_radiance, out float r_free) {
	float max_distance = params.screen_trace_distance;
	uint steps = params.screen_steps;
	float inv_steps = 1.0 / float(steps);
	vec2 screen_size_f = vec2(params.screen_size);

	vec4 clip0 = params.projection * vec4(p_origin, 1.0);
	vec4 clip1 = params.projection * vec4(p_origin + p_dir * max_distance, 1.0);
	vec4 clip_delta = clip1 - clip0;
	float z0 = p_origin.z;
	float z_delta = p_dir.z * max_distance;

	bool free = true;
	r_free = 0.0;
	float prev_alpha = 0.0;

	for (uint i = 0; i < steps; i++) {
		float s = (float(i) + p_jitter) * inv_steps;
		float alpha = s * s;
		float t = max_distance * alpha;

		vec4 clip = clip0 + clip_delta * alpha;
		if (clip.w <= 0.0) {
			return false;
		}
		vec2 ndc = clip.xy / clip.w;
		vec2 pixelf = (ndc * 0.5 + 0.5) * screen_size_f - 0.5;
		if (any(lessThan(pixelf, vec2(0.0))) || any(greaterThanEqual(pixelf, screen_size_f))) {
			return false;
		}
		ivec2 pixel = ivec2(pixelf + 0.5);

		float depth = texelFetch(sampler2D(depth_buffer, linear_sampler), pixel, 0).r;
		if (depth <= 0.0) {
			prev_alpha = alpha;
			continue; // Sky.
		}
		float scene_z = view_z_from_depth(depth);
		float ray_z = z0 + z_delta * alpha;

		float thickness = max(0.08, t * 0.22);
		float behind = scene_z - ray_z; // View Z is negative: positive when ray is behind surface.
		if (behind > 0.0 && behind < thickness) {
			// 1-step midpoint refinement to snap hit closer to actual surface intersection.
			ivec2 hit_pixel = pixel;
			float hit_depth = depth;
			float mid_alpha = 0.5 * (prev_alpha + alpha);
			vec4 mid_clip = clip0 + clip_delta * mid_alpha;
			if (mid_clip.w > 0.0) {
				vec2 mid_pixelf = ((mid_clip.xy / mid_clip.w) * 0.5 + 0.5) * screen_size_f - 0.5;
				if (all(greaterThanEqual(mid_pixelf, vec2(0.0))) && all(lessThan(mid_pixelf, screen_size_f))) {
					ivec2 mp = ivec2(mid_pixelf + 0.5);
					float md = texelFetch(sampler2D(depth_buffer, linear_sampler), mp, 0).r;
					if (md > 0.0) {
						float mid_behind = view_z_from_depth(md) - (z0 + z_delta * mid_alpha);
						if (mid_behind > 0.0 && mid_behind < max(0.08, max_distance * mid_alpha * 0.22)) {
							hit_pixel = mp;
							hit_depth = md;
						}
					}
				}
			}

			vec3 scene_pos = view_position(hit_pixel, hit_depth);
			vec4 prev_clip = params.prev_reprojection * vec4(view_to_world_dir(scene_pos), 1.0);
			if (prev_clip.w <= 0.0) {
				return false;
			}
			vec2 prev_uv = (prev_clip.xy / prev_clip.w) * 0.5 + 0.5;
			if (any(lessThan(prev_uv, vec2(0.0))) || any(greaterThan(prev_uv, vec2(1.0)))) {
				return false;
			}
			// Reject reprojected hits whose previous frame depth was a completely different surface.
			if (bool(params.flags & FLAG_GATHER_HISTORY)) {
				ivec2 prev_gi = clamp(ivec2(prev_uv * vec2(push.gi_size)), ivec2(0), push.gi_size - 1);
				float prev_depth = imageLoad(gather_history, prev_gi).a;
				if (prev_depth <= 0.0 || abs(prev_depth - prev_clip.w) > 0.25 * prev_clip.w + 0.15) {
					return false;
				}
			}
			r_radiance = textureLod(sampler2D(last_lit, linear_sampler), prev_uv, 0.0).rgb;
			return true;
		}
		if (behind > 0.0) {
			free = false; // Behind something thick: what lies further is unknown.
		} else if (free) {
			r_free = t;
		}
		prev_alpha = alpha;
	}
	return false;
}

void main() {
	ivec2 probe = ivec2(gl_WorkGroupID.xy);
	ivec2 texel = ivec2(gl_LocalInvocationID.xy);
	ivec2 radiance_pos = probe * PROBE_OCT_SIZE + texel;
	uint tile_size = params.tile_size;

	if (gl_LocalInvocationIndex == 0) {
		// Place probe at the shared per-frame R2 tile jitter so all probes form a regular
		// shifted grid; only fall back to alternative pixels inside the tile when that pixel is sky.
		probe_valid = false;
		history_valid = false;
		ivec2 tile_origin = probe * int(tile_size);
		ivec2 shared_jitter = frame_tile_jitter(params.frame, tile_size);
		uint seed = hash(uint(probe.x) * 1973u + uint(probe.y) * 9277u + params.frame * 26699u);
		for (uint i = 0; i < 4 && !probe_valid; i++) {
			ivec2 local;
			if (i == 0) {
				local = shared_jitter;
			} else if (i == 3) {
				local = ivec2(tile_size / 2);
			} else {
				uint h = hash(seed + i * 7919u);
				local = ivec2(h % tile_size, (h >> 8) % tile_size);
			}
			ivec2 pixel = min(tile_origin + local, params.screen_size - 1);
			vec3 view_pos, shading_normal;
			if (fetch_surface(pixel, view_pos, shading_normal)) {
				vec3 view_normal = fetch_geometric_normal(pixel, view_pos, shading_normal);
				probe_valid = true;
				probe_view_pos = view_pos;
				probe_view_normal = view_normal;

				vec3 world_pos = view_to_world_dir(view_pos);
				vec3 world_normal = normalize(view_to_world_dir(view_normal));
				float depth = -view_pos.z;
				imageStore(probe_position, probe, vec4(world_pos + params.cam_origin.xyz, depth));
				imageStore(probe_normal, probe, vec4(world_normal, float((pixel.x - tile_origin.x) + (pixel.y - tile_origin.y) * 16)));

				// The same surface in last frame's probes around where this one was. They are
				// blended, nearer ones counting more, so that history glides over the probes
				// as the camera moves instead of hopping from one to the next; the ones not on
				// this surface (across an edge) do not count at all.
				if (bool(params.flags & FLAG_HISTORY_VALID)) {
					vec4 prev_clip = params.prev_reprojection * vec4(world_pos, 1.0);
					if (prev_clip.w > 0.0) {
						vec2 prev_pixel = ((prev_clip.xy / prev_clip.w) * 0.5 + 0.5) * vec2(params.screen_size);
						ivec2 prev_center = ivec2(floor(prev_pixel / float(tile_size)));
						history_origin = prev_center - ivec2(1);
						// A tile seen at a grazing angle covers that much more of its surface.
						float facing = max(abs(dot(world_normal, normalize(world_pos))), 0.15);
						float tile_world_size = float(tile_size) * depth * params.pixel_angle / facing;
						float radius = tile_world_size * 1.25 + 0.05;
						float total_weight = 0.0;
						for (int k = 0; k < 9; k++) {
							float weight = 0.0;
							ivec2 prev_probe = history_origin + ivec2(k % 3, k / 3);
							if (all(greaterThanEqual(prev_probe, ivec2(0))) && all(lessThan(prev_probe, params.probe_count))) {
								vec4 prev_pos = imageLoad(prev_probe_position, prev_probe);
								if (prev_pos.w > 0.0) {
									vec3 prev_normal = imageLoad(prev_probe_normal, prev_probe).xyz;
									vec3 offset = prev_pos.xyz - (world_pos + params.cam_origin.xyz);
									bool same_plane = abs(dot(offset, world_normal)) < 0.05 * depth / facing + 0.02;
									float distance_weight = max(0.0, 1.0 - length(offset) / radius);
									if (same_plane) {
										weight = distance_weight * distance_weight * smoothstep(0.7, 0.95, dot(prev_normal, world_normal));
									}
								}
							}
							history_weight[k] = weight;
							total_weight += weight;
						}
						history_valid = total_weight > 0.0001;
					}
				}
			}
		}
		if (!probe_valid) {
			imageStore(probe_position, probe, vec4(0.0));
			imageStore(probe_normal, probe, vec4(0.0));
		}
	}

	memoryBarrierShared();
	barrier();

	if (!probe_valid) {
		imageStore(radiance_trace, radiance_pos, vec4(0.0));
		return;
	}

	vec3 world_normal = normalize(view_to_world_dir(probe_view_normal));
	vec3 world_pos = view_to_world_dir(probe_view_pos);

	uint ray_seed = hash(uint(radiance_pos.x) * 7369u + uint(radiance_pos.y) * 1237u + params.frame * 4783u);
	vec2 jitter = vec2(hash_float(ray_seed), hash_float(ray_seed + 1u));
	vec3 dir = octahedron_decode((vec2(texel) + jitter) / float(PROBE_OCT_SIZE));

	vec4 history = vec4(0.0);
	if (history_valid) {
		// The probes of last frame this one stands in for, blended by how much each counts;
		// the ones that hold nothing in this direction (below their horizon) are left out.
		vec3 history_sum = vec3(0.0);
		float history_weight_sum = 0.0;
		float best_weight = 0.0;
		float history_hit = 0.0;
		for (int k = 0; k < 9; k++) {
			float weight = history_weight[k];
			if (weight > 0.0) {
				ivec2 prev_probe = history_origin + ivec2(k % 3, k / 3);
				vec4 h = imageLoad(radiance_history, prev_probe * PROBE_OCT_SIZE + texel);
				if (h.a > 0.0) {
					history_sum += h.rgb * weight;
					history_weight_sum += weight;
					if (weight > best_weight) {
						best_weight = weight;
						history_hit = h.a;
					}
				}
			}
		}
		if (history_weight_sum > 0.0) {
			history = vec4(history_sum / history_weight_sum, history_hit);
		}
	}

	const vec3 luminance_weights = vec3(0.2126, 0.7152, 0.0722);
	uint index = gl_LocalInvocationIndex;
	// A texel counts as above the surface if any of it can be: its centre is less than
	// half a texel below the horizon. Rays of it that land below the surface are
	// samples without light (none comes from there), so a texel across the horizon
	// keeps its value and history whichever way its jitter falls this frame.
	vec3 texel_center_dir = octahedron_decode((vec2(texel) + 0.5) / float(PROBE_OCT_SIZE));
	bool above = dot(texel_center_dir, world_normal) > -0.2;
	float history_luminance = history.a > 0.0 ? dot(history.rgb, luminance_weights) : 0.0;

	// Low quality: half of the texels keep their history this frame, and give no ray away.
	bool resting = bool(params.flags & FLAG_HALF_RAYS) && ((texel.x + texel.y + int(params.frame)) & 1) == 1 && history.a > 0.0;

	// The probe's mean history brightness via tree reduction (6 barriers instead of 13).
	importance_cdf[index] = above ? history_luminance : 0.0;
	donor_rank[index] = above ? 1u : 0u;
	memoryBarrierShared();
	barrier();
	for (uint s = 32; s > 0; s >>= 1) {
		if (index < s) {
			importance_cdf[index] += importance_cdf[index + s];
			donor_rank[index] += donor_rank[index + s];
		}
		memoryBarrierShared();
		barrier();
	}
	float mean_luminance = importance_cdf[0] / max(float(donor_rank[0]), 1.0);
	barrier();

	// Directions dim next to the rest (a quarter of the mean) trace every other frame
	// once they have history; their ray goes where the light is.
	bool dim = above && !resting && history.a > 0.0 && history_luminance < 0.25 * mean_luminance && ((texel.x + texel.y + int(params.frame >> 1u)) & 1) == 0;
	bool donor = !resting && (!above || dim);
	bool traces_own = above && !resting && !dim;

	// Recipients are drawn in proportion to their history brightness, with a floor so
	// that every direction above the surface gets a share (and all do before history).
	importance_cdf[index] = above ? history_luminance + 0.1 * mean_luminance + 0.0001 : 0.0;
	donor_rank[index] = donor ? 1u : 0u;
	memoryBarrierShared();
	barrier();
	for (uint s = 1; s < 64; s <<= 1) {
		float v = index >= s ? importance_cdf[index - s] : 0.0;
		uint c = index >= s ? donor_rank[index - s] : 0u;
		barrier();
		importance_cdf[index] += v;
		donor_rank[index] += c;
		memoryBarrierShared();
		barrier();
	}
	uint donor_count = donor_rank[63];
	float weight_total = importance_cdf[63];

	vec3 ray_dir = dir;
	int ray_target = int(index);
	uint my_donor_slot = donor_rank[index] - 1u;
	if (donor) {
		// Stratified over the donors: the k-th one takes the k-th slice of the CDF.
		float u = (float(my_donor_slot) + hash_float(ray_seed + 3u)) / float(donor_count) * weight_total;
		int lo = 0;
		int hi = 63;
		while (lo < hi) {
			int mid = (lo + hi) >> 1;
			if (importance_cdf[mid] < u) {
				lo = mid + 1;
			} else {
				hi = mid;
			}
		}
		ray_target = lo;
		ivec2 target_texel = ivec2(lo % PROBE_OCT_SIZE, lo / PROBE_OCT_SIZE);
		vec2 target_jitter = vec2(hash_float(ray_seed + 4u), hash_float(ray_seed + 5u));
		ray_dir = octahedron_decode((vec2(target_texel) + target_jitter) / float(PROBE_OCT_SIZE));
	}

	bool sampling = (traces_own || donor) && weight_total > 0.0;
	bool tracing = sampling && dot(ray_dir, world_normal) > 0.0;
	vec3 radiance = vec3(0.0);
	float hit = HIT_NONE;
	if (tracing) {
		float free_distance = 0.0;
		// Screen trace requires a populated last_lit buffer (valid after frame 0).
		if (bool(params.flags & FLAG_SCREEN_TRACES) && bool(params.flags & FLAG_HISTORY_VALID)) {
			float depth = -probe_view_pos.z;
			vec3 origin = probe_view_pos + probe_view_normal * (0.01 + depth * 0.005);
			vec3 view_dir = mat3(params.inv_cam_basis) * ray_dir;
			if (screen_trace(origin, view_dir, hash_float(ray_seed + 2u), radiance, free_distance)) {
				hit = HIT_SCREEN;
			}
		}
		if (hit == HIT_NONE) {
			hit = world_trace(world_pos, world_normal, ray_dir, free_distance, radiance);
		}
		// Keep a single bright ray from flashing the whole probe.
		float luminance = dot(radiance, luminance_weights);
		radiance *= min(1.0, 16.0 / max(luminance, 0.0001));
	}

	// Compact donor rays into [0..donor_count-1] so the gather loop below scans ~half as many entries.
	if (donor) {
		compact_ray[my_donor_slot] = vec4(radiance, hit);
		compact_target[my_donor_slot] = sampling ? ray_target : -1;
	}
	memoryBarrierShared();
	barrier();

	if (!above) {
		// Below the surface: no light to keep.
		imageStore(radiance_trace, radiance_pos, vec4(0.0));
		return;
	}

	// This texel's rays this frame: its own and the ones donated to it. Each lands
	// uniformly inside the texel, so their mean stays an unbiased estimate of it.
	vec3 sum = vec3(0.0);
	float count = 0.0;
	float last_hit = history.a > 0.0 ? history.a : HIT_BELOW;
	if (traces_own && sampling) {
		sum = radiance;
		count = 1.0;
		if (hit != HIT_NONE) {
			last_hit = hit;
		}
	}
	for (uint k = 0u; k < donor_count; k++) {
		if (compact_target[k] == int(index)) {
			sum += compact_ray[k].rgb;
			count += 1.0;
			if (compact_ray[k].a != HIT_NONE) {
				last_hit = compact_ray[k].a;
			}
		}
	}

	vec4 result;
	if (count == 0.0) {
		result = history; // Resting or dim this frame: the history stands.
	} else if (history.a > 0.0) {
		// The same weight however many rays came: the extra rays only make the sample
		// less noisy. (Weighting by the count would favour bright moments, since bright
		// directions draw more rays.)
		result = vec4(mix(history.rgb, sum / count, params.history_alpha), last_hit);
	} else {
		result = vec4(sum / count, last_hit);
	}
	imageStore(radiance_trace, radiance_pos, result);
}

#endif // MODE_TRACE

#ifdef MODE_FILTER

shared vec4 sh_r[64];
shared vec4 sh_g[64];
shared vec4 sh_b[64];
shared vec4 s_center_pos;
shared vec3 s_center_normal;
shared float s_neighbor_weight[25];
shared ivec2 s_neighbor_probe[25];

void main() {
	ivec2 probe = ivec2(gl_WorkGroupID.xy);
	ivec2 texel = ivec2(gl_LocalInvocationID.xy);
	ivec2 radiance_pos = probe * PROBE_OCT_SIZE + texel;
	uint index = gl_LocalInvocationIndex;

	if (index == 0) {
		s_center_pos = imageLoad(probe_position, probe);
		if (s_center_pos.w > 0.0) {
			s_center_normal = imageLoad(probe_normal, probe).xyz;
		}
	}
	memoryBarrierShared();
	barrier();

	// Sky tile: nothing reads radiance_filtered or probe_sh when probe_position.w <= 0.
	if (s_center_pos.w <= 0.0) {
		return;
	}

	const int radius = params.tile_size <= 8u ? 2 : 1;
	const int width = radius * 2 + 1;
	const int neighbor_count = width * width;
	const bool do_filter = bool(params.flags & FLAG_SPATIAL_FILTER);

	// Compute all 9 or 25 spatial filter neighbor weights ONCE per probe workgroup (instead of 64x).
	if (do_filter && int(index) < neighbor_count) {
		ivec2 offset = ivec2(int(index) % width, int(index) / width) - ivec2(radius);
		ivec2 n = probe + offset;
		s_neighbor_probe[index] = n;
		float w = 0.0;
		if (offset != ivec2(0) && all(greaterThanEqual(n, ivec2(0))) && all(lessThan(n, params.probe_count))) {
			vec4 n_pos = imageLoad(probe_position, n);
			if (n_pos.w > 0.0) {
				vec3 n_normal = imageLoad(probe_normal, n).xyz;
				vec3 diff = n_pos.xyz - s_center_pos.xyz;
				// Symmetric plane distance + world distance guard prevents bleeding across coplanar gaps.
				float plane_distance = max(abs(dot(diff, s_center_normal)), abs(dot(diff, n_normal)));
				float tile_world = float(params.tile_size) * s_center_pos.w * params.pixel_angle;
				float max_dist = tile_world * float(radius) * 3.5 + 0.25;
				float dist_weight = 1.0 - smoothstep(max_dist * 0.5, max_dist, length(diff));
				float surface_weight = (1.0 - smoothstep(0.5, 1.0, plane_distance / (0.05 * s_center_pos.w + 0.05))) * smoothstep(0.6, 0.9, dot(n_normal, s_center_normal)) * dist_weight;
				if (surface_weight > 0.0) {
					float neighbour_weight = pow(0.5, float(abs(offset.x) + abs(offset.y)) / float(radius));
					w = neighbour_weight * surface_weight;
				}
			}
		}
		s_neighbor_weight[index] = w;
	}
	memoryBarrierShared();
	barrier();

	vec4 radiance = imageLoad(radiance_trace, radiance_pos);

	if (radiance.a > 0.0 && do_filter) {
		vec3 accum = radiance.rgb;
		float weight_accum = 1.0;
		for (int i = 0; i < neighbor_count; i++) {
			float w = s_neighbor_weight[i];
			if (w > 0.0) {
				vec4 n_radiance = imageLoad(radiance_trace, s_neighbor_probe[i] * PROBE_OCT_SIZE + texel);
				if (n_radiance.a > 0.0) {
					accum += n_radiance.rgb * w;
					weight_accum += w;
				}
			}
		}
		radiance.rgb = accum / weight_accum;
	}

	imageStore(radiance_filtered, radiance_pos, radiance);

	// Project onto L1 spherical harmonics with exact octahedral texel solid angle
	// (fixes the 3.43x area distortion between octahedron vertices and face centers),
	// pre-convolved with the clamped cosine and normalized by 1/pi:
	//   L0 = 1/(4*pi), L1 = 1/(2*pi) * dir.yzx
	vec4 r = vec4(0.0), g = vec4(0.0), b = vec4(0.0);
	if (radiance.a > 0.0) {
		vec2 f = ((vec2(texel) + 0.5) / float(PROBE_OCT_SIZE)) * 2.0 - 1.0;
		vec3 oct_p = vec3(f.x, f.y, 1.0 - abs(f.x) - abs(f.y));
		float t = max(-oct_p.z, 0.0);
		oct_p.x += oct_p.x >= 0.0 ? -t : t;
		oct_p.y += oct_p.y >= 0.0 ? -t : t;
		float inv_len = inversesqrt(dot(oct_p, oct_p));
		vec3 dir = oct_p * inv_len;
		float solid_angle = (4.0 / float(PROBE_OCT_SIZE * PROBE_OCT_SIZE)) * (inv_len * inv_len * inv_len);
		vec4 basis = vec4(1.0 / (4.0 * M_PI), (1.0 / (2.0 * M_PI)) * dir.yzx) * solid_angle;
		r = basis * radiance.r;
		g = basis * radiance.g;
		b = basis * radiance.b;
	}
	sh_r[index] = r;
	sh_g[index] = g;
	sh_b[index] = b;

	memoryBarrierShared();
	barrier();

	for (uint s = 32; s > 0; s >>= 1) {
		if (index < s) {
			sh_r[index] += sh_r[index + s];
			sh_g[index] += sh_g[index + s];
			sh_b[index] += sh_b[index + s];
		}
		memoryBarrierShared();
		barrier();
	}

	if (index == 0) {
		imageStore(probe_sh, ivec2(probe.x * 3 + 0, probe.y), sh_r[0]);
		imageStore(probe_sh, ivec2(probe.x * 3 + 1, probe.y), sh_g[0]);
		imageStore(probe_sh, ivec2(probe.x * 3 + 2, probe.y), sh_b[0]);
	}
}

#endif // MODE_FILTER

#ifdef MODE_GATHER

shared vec4 s_probe_pos[64];
shared vec4 s_probe_norm[64];
shared vec4 s_probe_sh_r[64];
shared vec4 s_probe_sh_g[64];
shared vec4 s_probe_sh_b[64];

// Where a probe actually sits on the screen: shared R2 jitter or sky-edge fallback offset.
vec2 probe_pixel(ivec2 p_probe, float p_packed_pixel) {
	int packed_pixel = int(p_packed_pixel + 0.5);
	return vec2(p_probe * int(params.tile_size) + ivec2(packed_pixel & 15, packed_pixel >> 4)) + 0.5;
}

void main() {
	ivec2 gi_pos = ivec2(gl_GlobalInvocationID.xy);
	float tile = float(params.tile_size);
	vec2 jitter_origin = vec2(frame_tile_jitter(params.frame, params.tile_size)) + 0.5;

	// Cooperative preload of all probes needed by this 8x8 GI workgroup into shared memory.
	ivec2 wg_gi_min = ivec2(gl_WorkGroupID.xy) * GROUP_SIZE;
	ivec2 wg_gi_max = min(wg_gi_min + ivec2(GROUP_SIZE - 1), push.gi_size - 1);
	vec2 wg_px_min = vec2(min(wg_gi_min << push.res_shift, params.screen_size - 1)) + 0.5;
	vec2 wg_px_max = vec2(min(wg_gi_max << push.res_shift, params.screen_size - 1)) + 0.5;
	ivec2 s_probe_min = max(ivec2(floor((wg_px_min - jitter_origin) / tile + 0.5)) - ivec2(1), ivec2(0));
	ivec2 s_probe_max = min(ivec2(floor((wg_px_max - jitter_origin) / tile + 0.5)) + ivec2(1), params.probe_count - 1);
	ivec2 s_probe_span = max(s_probe_max - s_probe_min + ivec2(1), ivec2(0));
	uint total_probes = uint(s_probe_span.x * s_probe_span.y);
	bool use_shared = total_probes > 0u && total_probes <= 64u;

	if (use_shared) {
		uint idx = gl_LocalInvocationIndex;
		if (idx < total_probes) {
			ivec2 p_coord = s_probe_min + ivec2(int(idx) % s_probe_span.x, int(idx) / s_probe_span.x);
			vec4 p_pos = imageLoad(probe_position, p_coord);
			s_probe_pos[idx] = p_pos;
			if (p_pos.w > 0.0) {
				s_probe_norm[idx] = imageLoad(probe_normal, p_coord);
				s_probe_sh_r[idx] = imageLoad(probe_sh, ivec2(p_coord.x * 3 + 0, p_coord.y));
				s_probe_sh_g[idx] = imageLoad(probe_sh, ivec2(p_coord.x * 3 + 1, p_coord.y));
				s_probe_sh_b[idx] = imageLoad(probe_sh, ivec2(p_coord.x * 3 + 2, p_coord.y));
			}
		}
	}
	memoryBarrierShared();
	barrier();

	if (any(greaterThanEqual(gi_pos, push.gi_size))) {
		return;
	}
	ivec2 pixel = min(gi_pos << push.res_shift, params.screen_size - 1);

	vec3 view_pos, view_normal;
	if (!fetch_surface(pixel, view_pos, view_normal)) {
		imageStore(gather_result, gi_pos, vec4(0.0));
		return;
	}
	vec3 cam_rel_pos = view_to_world_dir(view_pos);
	vec3 world_pos = cam_rel_pos + params.cam_origin.xyz;
	// The shading normal (normal map included) evaluates the SH irradiance;
	// the geometric normal decides which probes lie on the same surface.
	vec3 normal = normalize(view_to_world_dir(view_normal));
	vec3 geo_normal = normalize(view_to_world_dir(fetch_geometric_normal(pixel, view_pos, view_normal)));
	vec4 n_basis = vec4(1.0, normal.yzx);
	float depth = -view_pos.z;

	vec2 pixel_center = vec2(pixel) + 0.5;
	ivec2 center_probe = ivec2(floor((pixel_center - jitter_origin) / tile + 0.5));
	float tile_world = tile * depth * params.pixel_angle;
	float inv_plane_tol = 1.0 / max(tile_world * 0.5, 0.025 * depth + 0.02);

	vec3 irradiance = vec3(0.0);
	float weight_accum = 0.0;

	// C1-continuous 3x3 quadratic B-spline gather over the regular shifted probe grid.
	// Value AND first derivative hit 0 cleanly at the 3x3 boundary -> zero square tile seams.
	for (int dy = -1; dy <= 1; dy++) {
		int py = center_probe.y + dy;
		if (py < 0 || py >= params.probe_count.y) {
			continue;
		}
		for (int dx = -1; dx <= 1; dx++) {
			int px = center_probe.x + dx;
			if (px < 0 || px >= params.probe_count.x) {
				continue;
			}
			ivec2 probe = ivec2(px, py);
			vec4 p;
			vec4 p_normal;
			vec4 sh_r = vec4(0.0);
			vec4 sh_g = vec4(0.0);
			vec4 sh_b = vec4(0.0);
			if (use_shared) {
				int s_idx = (py - s_probe_min.y) * s_probe_span.x + (px - s_probe_min.x);
				p = s_probe_pos[s_idx];
				if (p.w <= 0.0) {
					continue;
				}
				p_normal = s_probe_norm[s_idx];
				sh_r = s_probe_sh_r[s_idx];
				sh_g = s_probe_sh_g[s_idx];
				sh_b = s_probe_sh_b[s_idx];
			} else {
				p = imageLoad(probe_position, probe);
				if (p.w <= 0.0) {
					continue;
				}
				p_normal = imageLoad(probe_normal, probe);
			}

			vec2 b_w = bspline2((pixel_center - probe_pixel(probe, p_normal.w)) / tile);
			float spatial_weight = b_w.x * b_w.y;
			if (spatial_weight <= 0.0) {
				continue;
			}

			vec3 diff = p.xyz - world_pos;
			float plane_distance = max(abs(dot(diff, geo_normal)), abs(dot(diff, p_normal.xyz)));
			float geom_weight = exp(-plane_distance * inv_plane_tol) * smoothstep(0.35, 0.9, dot(geo_normal, p_normal.xyz));
			float weight = spatial_weight * geom_weight;
			if (weight > 0.0) {
				vec3 probe_irr = use_shared ? sh_irradiance_eval(sh_r, sh_g, sh_b, n_basis) : sh_irradiance(probe, n_basis);
				irradiance += probe_irr * weight;
				weight_accum += weight;
			}
		}
	}

	vec3 ambient;
	if (weight_accum > 0.0001) {
		ambient = (irradiance / weight_accum) * hddagi.energy;
	} else {
		// Thin/silhouette fallback: sample HDDAGI's world radiance cache directly so we never
		// depend on gi.glsl's diffuse buffer.
		vec3 h_pos = to_hddagi_space(cam_rel_pos);
		vec3 h_norm = normalize(to_hddagi_space(normal));
		int cascade = find_cascade(h_pos);
		float cell_bias = cascade >= 0 ? hddagi.normal_bias / hddagi.cascades[cascade].to_cell : 0.0;
		ambient = radiance_cache_sample(h_pos + h_norm * cell_bias, h_norm) * hddagi.energy;
	}

	// Per-pixel temporal filter: averages residual jitter/ray noise while passing both
	// brightness and color changes immediately.
	if (bool(params.flags & FLAG_GATHER_HISTORY)) {
		vec4 prev_clip = params.prev_reprojection * vec4(cam_rel_pos, 1.0);
		if (prev_clip.w > 0.0) {
			vec2 prev_pixel = ((prev_clip.xy / prev_clip.w) * 0.5 + 0.5) * vec2(params.screen_size);
			vec2 src_pos = (prev_pixel - 0.5) / float(1 << push.res_shift);
			ivec2 src_base = ivec2(floor(src_pos));
			vec2 src_f = src_pos - vec2(src_base);
			vec3 history_sum = vec3(0.0);
			float history_weight = 0.0;
			for (int i = 0; i < 4; i++) {
				ivec2 offset = ivec2(i & 1, i >> 1);
				ivec2 src = src_base + offset;
				if (any(lessThan(src, ivec2(0))) || any(greaterThanEqual(src, push.gi_size))) {
					continue;
				}
				vec4 h = imageLoad(gather_history, src);
				if (h.a <= 0.0) {
					continue;
				}
				vec2 bilinear = mix(1.0 - src_f, src_f, vec2(offset));
				float depth_weight = max(0.0, 1.0 - abs(h.a - prev_clip.w) / (0.04 * prev_clip.w + 0.05));
				float weight = bilinear.x * bilinear.y * depth_weight;
				history_sum += h.rgb * weight;
				history_weight += weight;
			}
			if (history_weight > 0.1) {
				vec3 history = history_sum / history_weight;
				float change = length(ambient - history) / (max(length(ambient), length(history)) + 0.03);
				float alpha = mix(GATHER_ALPHA, 1.0, smoothstep(0.25, 0.8, change));
				alpha = mix(1.0, alpha, smoothstep(0.1, 0.6, history_weight));
				ambient = mix(history, ambient, alpha);
			}
		}
	}
	imageStore(gather_result, gi_pos, vec4(ambient, depth));
	imageStore(ambient_buffer, gi_pos, uvec4(rgbe_encode(ambient)));
	// blend_buffer.r already holds gi.glsl's exact outer-cascade fade (1.0 inside, smooth fade at boundary).
}
#endif // MODE_GATHER

#ifdef MODE_DEBUG

void main() {
	ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel, params.screen_size))) {
		return;
	}

	vec3 color = vec3(0.0);

	if (push.debug_mode == DEBUG_RADIANCE_CACHE) {
		vec3 view_pos, view_normal;
		if (fetch_surface(pixel, view_pos, view_normal)) {
			vec3 pos = to_hddagi_space(view_to_world_dir(view_pos));
			vec3 normal = normalize(to_hddagi_space(view_to_world_dir(view_normal)));
			int cascade = find_cascade(pos);
			float cell_size = cascade >= 0 ? 1.0 / hddagi.cascades[cascade].to_cell : 1.0;
			color = radiance_cache_sample(pos + normal * cell_size, normal) * hddagi.energy;
		}
	} else {
		uint tile_size = params.tile_size;
		ivec2 probe = pixel / int(tile_size);
		ivec2 local = pixel - probe * int(tile_size);
		if (all(lessThan(probe, params.probe_count)) && imageLoad(probe_position, probe).w > 0.0) {
			ivec2 texel = local * PROBE_OCT_SIZE / int(tile_size);
			ivec2 radiance_pos = probe * PROBE_OCT_SIZE + texel;
			if (push.debug_mode == DEBUG_PROBES) {
				color = imageLoad(radiance_filtered, radiance_pos).rgb;
				int probe_pixel = int(imageLoad(probe_normal, probe).w + 0.5);
				if (all(equal(local, ivec2(probe_pixel % 16, probe_pixel / 16)))) {
					color = vec3(1.0, 0.0, 1.0);
				}
			} else {
				float hit = imageLoad(radiance_trace, radiance_pos).a;
				const vec3 hit_colors[5] = vec3[](vec3(0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.25, 1.0), vec3(1.0, 0.0, 0.0), vec3(0.2));
				color = hit_colors[clamp(int(hit + 0.5), 0, 4)];
			}
			if (any(equal(local, ivec2(0)))) {
				color *= 0.5; // Tile borders.
			}
		}
	}

	imageStore(debug_image, pixel, vec4(color, 1.0));
}

#endif // MODE_DEBUG

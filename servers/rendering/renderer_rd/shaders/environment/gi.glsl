#[compute]

#version 450

#VERSION_DEFINES

#ifdef SAMPLE_VOXEL_GI_NEAREST
#extension GL_EXT_samplerless_texture_functions : enable
#endif

#define square(m) ((m) * (m))

#define GROUP_SIZE 8
#define DITHER_SIZE 2

layout(local_size_x = GROUP_SIZE, local_size_y = GROUP_SIZE, local_size_z = 1) in;

#define M_PI 3.141592

/* Specialization Constants (Toggles) */

layout(constant_id = 0) const bool sc_half_res = false;
layout(constant_id = 1) const bool sc_use_full_projection_matrix = false;
layout(constant_id = 2) const bool sc_use_vrs = false;

#define HDDAGI_MAX_CASCADES 8

//set 0 for HDDAGI and render buffers

layout(rg32ui, set = 0, binding = 1) uniform restrict readonly uimage3D voxel_cascades;
layout(r8ui, set = 0, binding = 2) uniform restrict readonly uimage3D voxel_region_cascades;
layout(set = 0, binding = 3) uniform texture3D light_cascades;

layout(set = 0, binding = 4) uniform texture2DArray lightprobe_specular;
layout(set = 0, binding = 5) uniform texture2DArray lightprobe_diffuse;
layout(set = 0, binding = 6) uniform texture3D occlusion[2];

layout(set = 0, binding = 7) uniform sampler linear_sampler;
layout(set = 0, binding = 8) uniform sampler linear_sampler_with_mipmaps;

layout(r8ui, set = 0, binding = 9) uniform restrict readonly uimage3D voxel_disocclusion;
layout(r32ui, set = 0, binding = 10) uniform restrict readonly uimage3D voxel_neighbours;

struct ProbeCascadeData {
	vec3 position;
	float to_probe;

	ivec3 region_world_offset;
	float to_cell; // 1/bounds * grid_size

	vec3 pad;
	float exposure_normalization;

	uvec4 pad2;
};

layout(set = 0, binding = 12) uniform texture2D depth_buffer;
layout(set = 0, binding = 13) uniform texture2D normal_roughness_buffer;
layout(set = 0, binding = 14) uniform utexture2D voxel_gi_buffer;

layout(set = 0, binding = 15, std140) uniform HDDAGI {
	ivec3 grid_size;
	uint max_cascades;

	float normal_bias;
	float energy;
	float y_mult;
	float reflection_bias;

	ivec3 probe_axis_size;
	float specular_energy;

	float last_cascade_fade; // In probes, from the edge of the last cascade.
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

#define MAX_VOXEL_GI_INSTANCES 8

struct VoxelGIData {
	mat4 xform; // 64 - 64

	vec3 bounds; // 12 - 76
	float dynamic_range; // 4 - 80

	float bias; // 4 - 84
	float normal_bias; // 4 - 88
	bool blend_ambient; // 4 - 92
	uint mipmaps; // 4 - 96

	vec3 pad; // 12 - 108
	float exposure_normalization; // 4 - 112
};

layout(set = 0, binding = 16, std140) uniform VoxelGIs {
	VoxelGIData data[MAX_VOXEL_GI_INSTANCES];
}
voxel_gi_instances;

layout(set = 0, binding = 17) uniform texture3D voxel_gi_textures[MAX_VOXEL_GI_INSTANCES];

layout(set = 0, binding = 18, std140) uniform SceneData {
	mat4x4 inv_projection[2];
	mat4x4 cam_transform;
	vec4 eye_offset[2];

	ivec2 screen_size;
	float pad1;
	float pad2;
}
scene_data;

#ifdef USE_VRS
layout(r8ui, set = 0, binding = 19) uniform restrict readonly uimage2D vrs_buffer;
#endif
layout(r32ui, set = 0, binding = 20) uniform restrict writeonly uimage2D ambient_buffer;
layout(r32ui, set = 0, binding = 21) uniform restrict writeonly uimage2D reflection_buffer;
layout(rg8, set = 0, binding = 22) uniform restrict writeonly image2D blend_buffer;

layout(push_constant, std430) uniform Params {
	uint max_voxel_gi_instances;
	bool high_quality_vct;
	bool orthogonal;
	uint view_index;

	vec4 proj_info;

	float z_near;
	float z_far;
	uint res_shift; // Lower 8 bits: GI resolution shift; bit 8: skip HDDAGI diffuse (Lumen Lite).
	float occlusion_bias;
}
params;

#define GI_RES_SHIFT (params.res_shift & 0xFFu)
#define GI_SKIP_HDDAGI_DIFFUSE bool(params.res_shift & 0x100u)

shared vec3 group_positions[GROUP_SIZE * GROUP_SIZE];
shared vec4 group_reflections[GROUP_SIZE * GROUP_SIZE];
shared vec3 group_normals[GROUP_SIZE * GROUP_SIZE];

vec2 octahedron_wrap(vec2 v) {
	vec2 signVal;
	signVal.x = v.x >= 0.0 ? 1.0 : -1.0;
	signVal.y = v.y >= 0.0 ? 1.0 : -1.0;
	return (1.0 - abs(v.yx)) * signVal;
}

vec2 octahedron_encode(vec3 n) {
	// https://twitter.com/Stubbesaurus/status/937994790553227264
	n /= (abs(n.x) + abs(n.y) + abs(n.z));
	n.xy = n.z >= 0.0 ? n.xy : octahedron_wrap(n.xy);
	n.xy = n.xy * 0.5 + 0.5;
	return n.xy;
}

vec4 blend_color(vec4 src, vec4 dst) {
	vec4 res;
	float sa = 1.0 - src.a;
	res.a = dst.a * sa + src.a;
	if (res.a == 0.0) {
		res.rgb = vec3(0);
	} else {
		res.rgb = (dst.rgb * dst.a * sa + src.rgb * src.a) / res.a;
	}
	return res;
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

vec3 reconstruct_position(ivec2 screen_pos) {
	if (sc_use_full_projection_matrix) {
		vec4 pos;
		pos.xy = (2.0 * vec2(screen_pos) / vec2(scene_data.screen_size)) - 1.0;
		pos.z = texelFetch(sampler2D(depth_buffer, linear_sampler), screen_pos, 0).r;
		pos.w = 1.0;

		pos = scene_data.inv_projection[params.view_index] * pos;

		return pos.xyz / pos.w;
	} else {
		vec3 pos;
		pos.z = texelFetch(sampler2D(depth_buffer, linear_sampler), screen_pos, 0).r;

		pos.z = pos.z * 2.0 - 1.0;
		if (params.orthogonal) {
			pos.z = -(pos.z * (params.z_far - params.z_near) - (params.z_far + params.z_near)) / 2.0;
		} else {
			pos.z = 2.0 * params.z_near * params.z_far / (params.z_far + params.z_near + pos.z * (params.z_far - params.z_near));
		}
		pos.z = -pos.z;

		pos.xy = vec2(screen_pos) * params.proj_info.xy + params.proj_info.zw;
		if (!params.orthogonal) {
			pos.xy *= pos.z;
		}

		pos.y = -pos.y;

		return pos;
	}
}

vec4 fetch_normal_and_roughness(ivec2 pos) {
	vec4 normal_roughness = texelFetch(sampler2D(normal_roughness_buffer, linear_sampler), pos, 0);
	normal_roughness.xyz = normalize(normal_roughness.xyz * 2.0 - 1.0);
	return normal_roughness;
}

#define PROBE_CELLS 8
#define OCC_DISTANCE_MAX 16.0
#define REGION_SIZE 8

ivec3 modi(ivec3 value, ivec3 p_y) {
	// GLSL Specification says:
	// "Results are undefined if one or both operands are negative."
	// So..
	return mix(value % p_y, p_y - ((abs(value) - ivec3(1)) % p_y) - 1, lessThan(sign(value), ivec3(0)));
}

ivec2 probe_to_tex(ivec3 local_probe, int p_cascade) {
	ivec3 cell = modi(hddagi.cascades[p_cascade].region_world_offset + local_probe, hddagi.probe_axis_size);
	return cell.xy + ivec2(0, cell.z * int(hddagi.probe_axis_size.y));
}

#define ROUGHNESS_TO_REFLECTION_TRESHOOLD 0.25

bool bayer_dither(float value) {
#if DITHER_SIZE == 3

	uvec2 dt = gl_GlobalInvocationID.xy % 3;
	uint index = dt.x + dt.y * 3;

	float table[9] = float[9](0.0 / 9.0, 7.0 / 9.0, 3.0 / 9.0,
			6.0 / 9.0, 5.0 / 9.0, 2.0 / 9.0,
			4.0 / 9.0, 1.0 / 9.0, 8.0 / 9.0);

	return value > table[index];
#else

	uvec2 dt = gl_GlobalInvocationID.xy & 0x1;
	uint index = dt.x + dt.y * 2;

	const float table[4] = float[](0.0, 0.5, 0.75, 0.25);

	return value > table[index];

#endif

#if 0
	uvec2 dt = gl_GlobalInvocationID.xy & 0x3;
	uint index = dt.x + dt.y * 4;

	const float table[16] = float[](0.0625, 0.5625, 0.1875, 0.6875, 0.8125, 0.3125, 0.9375, 0.4375, 0.25, 0.75, 0.125, 0.625, 1.0, 0.5, 0.875, 0.375);

	return value > table[index];
#endif
}

uint hash(uint x) {
	x = ((x >> 16) ^ x) * 0x45d9f3b;
	x = ((x >> 16) ^ x) * 0x45d9f3b;
	x = (x >> 16) ^ x;
	return x;
}

float dist_to_box(vec3 min_bound, vec3 max_bound, bvec3 step, vec3 pos, vec3 inv_dir) {
	vec3 box = (mix(min_bound, max_bound, step) - pos) * inv_dir;
	return min(box.x, min(box.y, box.z));
}

float point_to_ray_distance(vec3 point, vec3 ray_origin, vec3 ray_direction) {
	// Normalize the ray direction
	vec3 dir_normalized = normalize(ray_direction);

	// Compute the vector from the ray origin to the point
	vec3 vec_to_point = point - ray_origin;

	// Project the vector to point onto the ray direction
	float t = dot(vec_to_point, dir_normalized);

	// Calculate the projection point on the ray
	vec3 projection = ray_origin + t * dir_normalized;

	// Return the distance between the point and its projection on the ray
	return length(point - projection);
}

//find arbitrary tangent and bitangent, then build a matrix
mat3 create_basis_from_normal(vec3 normal) {
	vec3 v0 = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
	vec3 tangent = normalize(cross(v0, normal));
	vec3 bitangent = cross(tangent, normal);
	return mat3(tangent, bitangent, normal);
}

vec3 vogel_hemisphere(int i, int n, float f) {
	float goldenAngle = 137.5077640500378546463487 * float(i);
	float theta = radians(goldenAngle);

	float phi = acos(1.0 - 2.0 * (float(i) + f) / float(n));

	float x = sin(phi) * cos(theta);
	float y = sin(phi) * sin(theta);
	float z = cos(phi);

	return vec3(x, y, z);
}

#include "hddagi_trace_inc.glsl"

void sdfvoxel_gi_process(int cascade, vec3 cascade_pos, vec3 cam_pos, vec3 cam_normal, vec3 cam_specular_normal, float roughness, bool dynamic_object, bool skip_diffuse, out vec3 diffuse_light, out vec3 specular_light) {
	vec3 posf = cascade_pos;

	if (!dynamic_object) {
		posf += cam_normal * hddagi.normal_bias;
	}

	ivec3 posi = ivec3(posf);
	ivec3 base_probe = posi / PROBE_CELLS;

	vec3 diffuse_accum = vec3(0.0);
	vec3 specular_accum = vec3(0.0);
	float weight_accum = 0.0;

	ivec3 occ_pos = posi; // faster and numerically safer to do this computation as ints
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
	vec2 light_uv = skip_diffuse ? vec2(0.0) : octahedron_encode(vec3(cam_normal)) * float(LIGHTPROBE_OCT_SIZE);
	vec2 light_uv_spec = octahedron_encode(vec3(cam_specular_normal)) * float(LIGHTPROBE_OCT_SIZE);
	float rough_mix = smoothstep(hddagi.reflection_roughness_threshold, 1.0, roughness);
	bool sample_spec = roughness < 0.99 && roughness > 0.002;
	bool sample_rough_diff = roughness > hddagi.reflection_roughness_threshold;

	for (int i = 0; i < 8; i++) {
		ivec3 probe = base_probe + ((ivec3(i) >> ivec3(0, 1, 2)) & ivec3(1, 1, 1));

		vec3 probe_pos = vec3(probe * PROBE_CELLS);

		vec3 probe_to_pos = posf - probe_pos;
		vec3 n = normalize(probe_to_pos);

		float weight = 1.0;
		if (!dynamic_object && hddagi.normal_weight > 0.001) {
			float nd = max(0.005, dot(-n, cam_normal));
			weight *= (abs(hddagi.normal_weight - 1.0) < 0.001) ? nd : pow(nd, hddagi.normal_weight);
		}

		ivec3 probe_occ = (hddagi.cascades[cascade].region_world_offset + probe) & ivec3(1);
		uint weight_index = uint(probe_occ.x) | (uint(probe_occ.y) << 1) | (uint(probe_occ.z) << 2);

		weight *= max(params.occlusion_bias, occ_weights[weight_index]);

		vec3 trilinear = vec3(1.0) - abs(probe_to_pos / float(PROBE_CELLS));
		weight *= trilinear.x * trilinear.y * trilinear.z;

		ivec2 tex_pos = probe_to_tex(probe, cascade);
		vec2 base_tex_uv = vec2(ivec2(tex_pos * (LIGHTPROBE_OCT_SIZE + 2) + ivec2(1)));

		if (!skip_diffuse) {
			vec2 tex_uv = (base_tex_uv + light_uv) * light_probe_tex_to_uv;
			vec3 probe_light = texture(sampler2DArray(lightprobe_diffuse, linear_sampler), vec3(tex_uv, float(cascade))).rgb;
			diffuse_accum += probe_light * weight;
		}

		vec2 tex_uv_spec = (base_tex_uv + light_uv_spec) * light_probe_tex_to_uv;

		vec3 probe_ref_light = sample_spec ? texture(sampler2DArray(lightprobe_specular, linear_sampler), vec3(tex_uv_spec, float(cascade))).rgb : vec3(0.0);
		vec3 probe_ref_full_light = sample_rough_diff ? texture(sampler2DArray(lightprobe_diffuse, linear_sampler), vec3(tex_uv_spec, float(cascade))).rgb : vec3(0.0);

		probe_ref_light = mix(probe_ref_light, probe_ref_full_light, rough_mix);

		specular_accum += probe_ref_light * weight;

		weight_accum += weight;
	}

	float inv_weight = 1.0 / weight_accum;
	diffuse_light = diffuse_accum * inv_weight;
	specular_light = specular_accum * inv_weight;
}

void hddagi_process(vec3 vertex, vec3 normal, vec3 reflection, float roughness, bool dynamic_object, out vec4 ambient_light, out vec4 reflection_light) {
	//make vertex orientation the world one, but still align to camera
	vertex.y *= hddagi.y_mult;
	normal.y *= hddagi.y_mult;
	reflection.y *= hddagi.y_mult;

	//renormalize
	normal = normalize(normal);
	reflection = normalize(reflection);

	vec3 cam_pos = vertex;
	vec3 cam_normal = normal;

	vec4 light_accum = vec4(0.0);
	float weight_accum = 0.0;

	vec4 light_blend_accum = vec4(0.0);
	float weight_blend_accum = 0.0;

	float blend = -1.0;

	// helper constants, compute once

	int cascade = 0x7FFFFFFF;
	vec3 cascade_pos;
	vec3 cascade_normal;
	float cell_size;

	for (int i = 0; i < hddagi.max_cascades; i++) {
		cascade_pos = (cam_pos - hddagi.cascades[i].position) * hddagi.cascades[i].to_cell;

		if (any(lessThan(cascade_pos, vec3(0.0))) || any(greaterThanEqual(cascade_pos, vec3(hddagi.grid_size)))) {
			continue; //skip cascade
		}

		cascade = i;
		cell_size = 1.0 / hddagi.cascades[i].to_cell;

		break;
	}

	if (cascade < HDDAGI_MAX_CASCADES) {
		ambient_light = vec4(0, 0, 0, 1);
		reflection_light = vec4(0, 0, 0, 1);

		bool skip_diffuse = GI_SKIP_HDDAGI_DIFFUSE;
		bool skip_probes = skip_diffuse && roughness < 0.01;
		vec3 diffuse = vec3(0.0);
		vec3 specular = vec3(0.0);
		float blend;
		{
			//process blend
			vec3 blend_from = ((vec3(hddagi.probe_axis_size) - 1) / 2.0);

			vec3 inner_pos = cam_pos * hddagi.cascades[cascade].to_probe;

			vec3 inner_dist = blend_from - abs(inner_pos);

			float min_d = min(inner_dist.x, min(inner_dist.y, inner_dist.z));

			// Into the next cascade over two probes; past the last one there is
			// only the sky's light, so that fade can be as long as asked for.
			float fade = cascade < hddagi.max_cascades - 1 ? 2.0 : hddagi.last_cascade_fade;
			blend = clamp(1.0 - smoothstep(0.5, 0.5 + fade, min_d), 0, 1);

			if (cascade < hddagi.max_cascades - 1) {
				cell_size = mix(cell_size, 1.0 / hddagi.cascades[cascade + 1].to_cell, blend);
			}

#ifndef USE_AMBIENT_BLEND
			if (cascade < hddagi.max_cascades - 1) {
				if (bayer_dither(blend)) {
					cascade++;
					cascade_pos = (cam_pos - hddagi.cascades[cascade].position) * hddagi.cascades[cascade].to_cell;
				}
				blend = 0.0;
			}
#endif
		}

		if (!skip_probes) {
			sdfvoxel_gi_process(cascade, cascade_pos, cam_pos, cam_normal, reflection, roughness, dynamic_object, skip_diffuse, diffuse, specular);
		}

#ifdef USE_AMBIENT_BLEND

		if (blend > 0.0) {
			if (cascade < hddagi.max_cascades - 1) {
				if (!skip_probes) {
					vec3 blend_cascade_pos = (cam_pos - hddagi.cascades[cascade + 1].position) * hddagi.cascades[cascade + 1].to_cell;
					vec3 diffuse2, specular2;
					sdfvoxel_gi_process(cascade + 1, blend_cascade_pos, cam_pos, cam_normal, reflection, roughness, dynamic_object, skip_diffuse, diffuse2, specular2);
					diffuse = mix(diffuse, diffuse2, blend);
					specular = mix(specular, specular2, blend);
				}

				if (bayer_dither(blend)) {
					// Apply dither for roughness here.
					cascade++;
					cascade_pos = (cam_pos - hddagi.cascades[cascade].position) * hddagi.cascades[cascade].to_cell;
				}

				blend = 0.0;
			}
		}

#endif

		ambient_light.rgb = diffuse;
		ambient_light.a = 1.0 - blend;

		if (roughness < hddagi.reflection_roughness_threshold) {
			ivec3 hit_cell;
			ivec3 hit_face;
			int hit_cascade;
			vec4 light = vec4(0);

			vec3 ray_pos = cam_pos;
			vec3 ray_dir = reflection;

			vec3 start_cell = (ray_pos - hddagi.cascades[cascade].position) * hddagi.cascades[cascade].to_cell;

			{ // Bias ray

				vec3 abs_cam_normal = abs(cam_normal);
				vec3 ray_bias = cam_normal * 1.0 / max(abs_cam_normal.x, max(abs_cam_normal.y, abs_cam_normal.z));

				start_cell += ray_bias * hddagi.reflection_bias; // large bias to pass through the reflector cell.
				ray_pos = start_cell / hddagi.cascades[cascade].to_cell + hddagi.cascades[cascade].position;
			}

			vec3 n;
			if (roughness < 0.02) {
				n = ray_dir;
			} else {
				vec2 px = vec2(gl_GlobalInvocationID.xy);
				float u1 = fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715))));
				float u2 = fract(dot(px, vec2(0.754877666, 0.569840291)));
				float alpha = roughness * roughness;
				float a2 = alpha * alpha;
				float cos_theta = sqrt(max(0.0, (1.0 - u1) / (1.0 + (a2 - 1.0) * u1)));
				float sin_theta = sqrt(max(0.0, 1.0 - cos_theta * cos_theta));
				float phi = 6.283185307 * u2;
				mat3 normal_mat = create_basis_from_normal(ray_dir);
				n = normal_mat * vec3(sin_theta * cos(phi), sin_theta * sin(phi), cos_theta);
				float ndotn = dot(n, cam_normal);
				if (ndotn < 0.02) {
					n = normalize(n + cam_normal * (0.02 - ndotn));
				}
			}

			if (trace_ray_hdda(ray_pos, n, cascade, hit_cell, hit_face, hit_cascade)) {
				bool valid = true;
				bool disoccluded = false;
				if (hit_cascade == cascade) {
					if (ivec3(start_cell) == hit_cell) {
						// self hit the start cell, ouch, load the disocclusion

						ivec3 read_cell = (hit_cell + (hddagi.cascades[hit_cascade].region_world_offset * REGION_SIZE)) & (ivec3(hddagi.grid_size) - 1);
						uint disocc = imageLoad(voxel_disocclusion, read_cell + ivec3(0, (hddagi.grid_size.y * hit_cascade), 0)).r;

						if (disocc == 0) {
							// Can happen.. guess.
							vec3 abs_normal = abs(cam_normal);
							// Find closest normal to cam normal.
							int ni = 0;
							float m = abs_normal.x;
							if (abs_normal.y > m) {
								m = abs_normal.y;
								ni = 1;
							}
							if (abs_normal.z > m) {
								ni = 2;
							}

							vec3 local = fract(start_cell) - 0.5; // create local cell.

							const vec3 axes[5] = vec3[](vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(1, 0, 0), vec3(0, 1, 0));
							// Find the closest axis to push.
							vec3 ax_a = axes[ni + 1];
							vec3 ax_b = axes[ni + 2];

							vec3 advance;
							if (abs(dot(ax_a, local)) > abs(dot(ax_b, local))) {
								advance = ax_a * sign(local);
							} else {
								advance = ax_b * sign(local);
							}

							start_cell += advance;
							hit_cell += ivec3(advance);

							read_cell = (hit_cell + (hddagi.cascades[hit_cascade].region_world_offset * REGION_SIZE)) & (ivec3(hddagi.grid_size) - 1);
							disocc = imageLoad(voxel_disocclusion, read_cell + ivec3(0, (hddagi.grid_size.y * hit_cascade), 0)).r;
						}

						// find best disocclusion direction.

						vec3 local = fract(start_cell) - 0.5; // create local cell.

						const vec3 aniso_dir[6] = vec3[](
								vec3(-1, 0, 0),
								vec3(1, 0, 0),
								vec3(0, -1, 0),
								vec3(0, 1, 0),
								vec3(0, 0, -1),
								vec3(0, 0, 1));

						int best_axis = 0;
						float best_d = -20;
						for (int i = 0; i < 6; i++) {
							if (bool(disocc & (1 << i))) {
								float d = dot(local, aniso_dir[i]);
								if (d > best_d) {
									best_axis = i;
									best_d = d;
								}
							}
						}

						hit_face = ivec3(aniso_dir[best_axis]);

						/*
						if (disocc == 0) {
							light.rgb = vec3(1,0,0);
						} else {
							light.rgb = vec3(0,1,0);
						}
						light.rgb = aniso_dir[best_axis] * 0.5 + 0.5;
						light.a = 1;
						valid=false;*/
						disoccluded = true;
					}
				}
				if (valid) {
					hit_cell += hit_face;
					ivec3 read_cell = (hit_cell + (hddagi.cascades[hit_cascade].region_world_offset * REGION_SIZE)) & (ivec3(hddagi.grid_size) - 1);
					light.rgb = texelFetch(sampler3D(light_cascades, linear_sampler), read_cell + ivec3(0, (hddagi.grid_size.y * hit_cascade), 0), 0).rgb;
					light.a = 1;

					if (!disoccluded) {
						// Filter using the neighbors: the light is one value per cell, so reading just the
						// cell hit shows the voxels as blocks in a reflection. Instead it is interpolated
						// (trilinear) around the exact point the ray hit, over the lit cells that are there.
						uint neighbour_bits = imageLoad(voxel_neighbours, read_cell + ivec3(0, (hddagi.grid_size.y * hit_cascade), 0)).r;
						float to_cell = hddagi.cascades[hit_cascade].to_cell;

						const ivec3 facing_directions[26] = ivec3[](ivec3(-1, 0, 0), ivec3(1, 0, 0), ivec3(0, -1, 0), ivec3(0, 1, 0), ivec3(0, 0, -1), ivec3(0, 0, 1), ivec3(-1, -1, -1), ivec3(-1, -1, 0), ivec3(-1, -1, 1), ivec3(-1, 0, -1), ivec3(-1, 0, 1), ivec3(-1, 1, -1), ivec3(-1, 1, 0), ivec3(-1, 1, 1), ivec3(0, -1, -1), ivec3(0, -1, 1), ivec3(0, 1, -1), ivec3(0, 1, 1), ivec3(1, -1, -1), ivec3(1, -1, 0), ivec3(1, -1, 1), ivec3(1, 0, -1), ivec3(1, 0, 1), ivec3(1, 1, -1), ivec3(1, 1, 0), ivec3(1, 1, 1));

						// Where the ray met the face of the solid cell, in cells of the hit cascade; hit_cell
						// is the open cell in front of it now. Moved into the middle layer of such cells.
						vec3 face = vec3(hit_face);
						vec3 abs_face = abs(face);
						int axis = abs_face.x >= abs_face.y && abs_face.x >= abs_face.z ? 0 : (abs_face.y >= abs_face.z ? 1 : 2);
						vec3 hit_origin = (ray_pos - hddagi.cascades[hit_cascade].position) * to_cell;
						float plane = float(hit_cell[axis]) + (face[axis] < 0.0 ? 1.0 : 0.0);
						float hit_t = abs(n[axis]) > 0.0001 ? max((plane - hit_origin[axis]) / n[axis], 0.0) : 0.0;
						vec3 base_center = vec3(hit_cell) + 0.5;
						vec3 hit_point = hit_origin + n * hit_t + face * 0.5;
						hit_point = base_center + clamp(hit_point - base_center, vec3(-0.5), vec3(0.5));

						// Across the face the weight falls off at half the speed: lit cells of the next
						// layer (around an edge) still count a little, as the surface bends there.
						vec3 falloff = mix(vec3(1.0), vec3(0.5), abs_face);
						vec3 base_d = abs(base_center - hit_point) * falloff;
						vec3 base_w = max(vec3(0.0), vec3(1.0) - base_d);
						vec4 light_accum = vec4(light.rgb, 1.0) * (base_w.x * base_w.y * base_w.z);
						while (neighbour_bits != 0) {
							uint lsb = findLSB(neighbour_bits);
							ivec3 neighbour_cell = hit_cell + facing_directions[lsb];
							vec3 neighbour_d = abs(vec3(neighbour_cell) + 0.5 - hit_point) * falloff;
							vec3 neighbour_w = max(vec3(0.0), vec3(1.0) - neighbour_d);
							float w = neighbour_w.x * neighbour_w.y * neighbour_w.z;
							if (w > 0.0) {
								read_cell = (neighbour_cell + (hddagi.cascades[hit_cascade].region_world_offset * REGION_SIZE)) & (ivec3(hddagi.grid_size) - 1);
								vec3 neighbour_light = texelFetch(sampler3D(light_cascades, linear_sampler), read_cell + ivec3(0, (hddagi.grid_size.y * hit_cascade), 0), 0).rgb;
								light_accum += vec4(neighbour_light, 1.0) * w;
							}

							neighbour_bits &= ~(1 << lsb);
						}

						if (light_accum.a > 0.0) {
							light.rgb = light_accum.rgb / light_accum.a;
						}
					}

				} else {
					//light = vec4(0,0,0,1);
				}
			}

			float rough_blend = smoothstep(0.0, hddagi.reflection_roughness_threshold, roughness);
			float probe_a = 1.0 - blend;
			float out_a = mix(light.a, probe_a, rough_blend);
			vec3 out_rgb = out_a > 0.0001 ? mix(light.rgb * light.a, specular * probe_a, rough_blend) / out_a : vec3(0.0);
			reflection_light = vec4(out_rgb, out_a);
		} else {
			reflection_light.rgb = specular;
			reflection_light.a = 1.0 - blend;
		}

		//ambient_light.rgb = cam_bias * 0.5 + 0.5;
		//reflection_light.rgb = vec3(0.0);

		ambient_light.rgb *= hddagi.energy;
		reflection_light.rgb *= hddagi.specular_energy;
		if (abs(hddagi.saturation - 1.0) > 0.001) {
			const vec3 luma_w = vec3(0.2126, 0.7152, 0.0722);
			ambient_light.rgb = max(vec3(0.0), mix(vec3(dot(ambient_light.rgb, luma_w)), ambient_light.rgb, hddagi.saturation));
			reflection_light.rgb = max(vec3(0.0), mix(vec3(dot(reflection_light.rgb, luma_w)), reflection_light.rgb, hddagi.saturation));
		}
	} else {
		ambient_light = vec4(0);
		reflection_light = vec4(0);
	}
}

float voxel_gi_ray_exit(vec3 uvw_origin, vec3 uvw_dir) {
	vec3 is_pos = step(vec3(0.0), uvw_dir);
	vec3 sign_dir = is_pos * 2.0 - 1.0;
	vec3 safe_dir = sign_dir * max(abs(uvw_dir), vec3(1e-8));
	vec3 t = (is_pos - uvw_origin) / safe_dir;
	return min(t.x, min(t.y, t.z));
}

vec4 voxel_cone_trace(texture3D probe, vec3 uvw_origin, vec3 uvw_dir, float tan_half_angle, float step_mult, float p_bias, float max_mip) {
	float max_distance = voxel_gi_ray_exit(uvw_origin, uvw_dir);
	float dist = p_bias;
	vec4 color = vec4(0.0);
	float two_tan = 2.0 * tan_half_angle;
	float growth = 1.0 + two_tan * step_mult;
	float mip_inc = log2(growth);
	bool geom = false;
	float mip = 0.0;

	const int max_steps = params.high_quality_vct ? 32 : 16;
	for (int step = 0; step < max_steps && dist < max_distance && color.a < 0.90; step++) {
		vec3 uvw_pos = uvw_origin + dist * uvw_dir;
		if (geom) {
			vec4 scolor = textureLod(sampler3D(probe, linear_sampler_with_mipmaps), uvw_pos, min(mip, max_mip));
			color += (1.0 - color.a) * scolor;
			dist *= growth;
			mip += mip_inc;
		} else {
			float raw_diam = two_tan * dist;
			float diameter = max(1.0, raw_diam);
			float cur_mip = raw_diam > 1.0 ? log2(raw_diam) : 0.0;
			vec4 scolor = textureLod(sampler3D(probe, linear_sampler_with_mipmaps), uvw_pos, min(cur_mip, max_mip));
			color += (1.0 - color.a) * scolor;
			float step_sz = diameter * step_mult;
			if (raw_diam >= 1.0 && step_sz >= 1.0) {
				mip = cur_mip + mip_inc;
				dist *= growth;
				geom = true;
			} else {
				dist += max(1.0, step_sz);
			}
		}
	}

	return color;
}

vec4 voxel_cone_trace_60_degrees(texture3D probe, vec3 uvw_origin, vec3 uvw_dir, float p_bias, float max_mip) {
	float max_distance = voxel_gi_ray_exit(uvw_origin, uvw_dir);
	float dist = p_bias;
	vec4 color = vec4(0.0);
	const float TWO_TAN_60 = 1.154; // 2.0 * 0.577
	const float STEP_MULT = 0.65;
	const float GROWTH = 1.7501; // 1.0 + TWO_TAN_60 * STEP_MULT
	const float MIP_INC = 0.80743737; // log2(GROWTH)

	const int MAX_HQ_DIFFUSE_STEPS = 12;
	float mip = 0.0;
	bool geom = (TWO_TAN_60 * dist >= 1.0) && (TWO_TAN_60 * STEP_MULT * dist >= 1.0);
	if (geom) {
		mip = log2(TWO_TAN_60 * dist);
	}
	for (int step = 0; step < MAX_HQ_DIFFUSE_STEPS && dist < max_distance && color.a < 0.90; step++) {
		vec3 uvw_pos = uvw_origin + dist * uvw_dir;
		if (geom) {
			vec4 scolor = textureLod(sampler3D(probe, linear_sampler_with_mipmaps), uvw_pos, min(mip, max_mip));
			color += (1.0 - color.a) * scolor;
			dist *= GROWTH;
			mip += MIP_INC;
		} else {
			float raw_diam = TWO_TAN_60 * dist;
			float diameter = max(1.0, raw_diam);
			float cur_mip = raw_diam > 1.0 ? log2(raw_diam) : 0.0;
			vec4 scolor = textureLod(sampler3D(probe, linear_sampler_with_mipmaps), uvw_pos, min(cur_mip, max_mip));
			color += (1.0 - color.a) * scolor;
			float step_sz = diameter * STEP_MULT;
			if (raw_diam >= 1.0 && step_sz >= 1.0) {
				mip = cur_mip + MIP_INC;
				dist *= GROWTH;
				geom = true;
			} else {
				dist += max(1.0, step_sz);
			}
		}
	}

	return color;
}

vec4 voxel_cone_trace_45_degrees(texture3D probe, vec3 uvw_origin, vec3 uvw_dir, float p_bias, float max_mip) {
	float max_distance = voxel_gi_ray_exit(uvw_origin, uvw_dir);
	float dist = p_bias;
	vec4 color = vec4(0.0);
	float mip = dist >= 1.0 ? log2(dist) + 1.0 : 1.0;

	const int MAX_DIFFUSE_STEPS = 10;
	for (int step = 0; step < MAX_DIFFUSE_STEPS && dist < max_distance && color.a < 0.90; step++) {
		vec3 uvw_pos = uvw_origin + dist * uvw_dir;
		if (dist < 1.0) {
			vec4 scolor = textureLod(sampler3D(probe, linear_sampler_with_mipmaps), uvw_pos, 1.0);
			color += (1.0 - color.a) * scolor;
			dist += 1.0;
			mip = log2(max(1.0, dist)) + 1.0;
		} else {
			vec4 scolor = textureLod(sampler3D(probe, linear_sampler_with_mipmaps), uvw_pos, min(mip, max_mip));
			color += (1.0 - color.a) * scolor;
			dist *= 2.0;
			mip += 1.0;
		}
	}

	return color;
}

void voxel_gi_compute(uint index, vec3 position, vec3 normal, vec3 ref_vec, float roughness, inout vec4 out_spec, inout vec4 out_diff, inout float out_blend) {
	VoxelGIData gi = voxel_gi_instances.data[index];
	mat3 xform3 = mat3(gi.xform);

	position = (gi.xform * vec4(position, 1.0)).xyz;
	normal = normalize(xform3 * normal);
	position += normal * gi.normal_bias;

	vec3 cell_size = 1.0 / gi.bounds;
	vec3 uvw_origin = position * cell_size;

	vec3 blendv = abs(uvw_origin * 2.0 - 1.0);
	float blend = 1.0 - max(blendv.x, max(blendv.y, blendv.z));
	if (!(blend > 0.0)) {
		return;
	}

	mat3 voxel_basis = create_basis_from_normal(normal);
	float energy_scale = gi.dynamic_range * gi.exposure_normalization;
	float max_mip = float(max(gi.mipmaps, 1u) - 1u);

	// Irradiance (diffuse)
	vec4 light = vec4(0.0);

	if (params.high_quality_vct) {
		const uint cone_dir_count = 6;
		const vec3 cone_dirs[cone_dir_count] = vec3[](
				vec3(0.0, 0.0, 1.0),
				vec3(0.866025, 0.0, 0.5),
				vec3(0.267617, 0.823639, 0.5),
				vec3(-0.700629, 0.509037, 0.5),
				vec3(-0.700629, -0.509037, 0.5),
				vec3(0.267617, -0.823639, 0.5));
		const float cone_weights[cone_dir_count] = float[](0.25, 0.15, 0.15, 0.15, 0.15, 0.15);

		for (uint i = 0; i < cone_dir_count; i++) {
			vec3 uvw_dir = (voxel_basis * cone_dirs[i]) * cell_size;
			light += cone_weights[i] * voxel_cone_trace_60_degrees(voxel_gi_textures[index], uvw_origin, uvw_dir, gi.bias, max_mip);
		}
	} else {
		const uint cone_dir_count = 4;
		const vec3 cone_dirs[cone_dir_count] = vec3[](
				vec3(0.707107, 0.0, 0.707107),
				vec3(0.0, 0.707107, 0.707107),
				vec3(-0.707107, 0.0, 0.707107),
				vec3(0.0, -0.707107, 0.707107));

		for (uint i = 0; i < cone_dir_count; i++) {
			vec3 uvw_dir = (voxel_basis * cone_dirs[i]) * cell_size;
			light += voxel_cone_trace_45_degrees(voxel_gi_textures[index], uvw_origin, uvw_dir, gi.bias, max_mip);
		}
		light *= 0.25;
	}

	light.rgb *= energy_scale;
	if (!gi.blend_ambient) {
		light.a = 1.0;
	}

	vec4 diff_contrib = light * blend;
	out_diff += diff_contrib;

	// Radiance (specular)
	if (roughness > 0.55) {
		out_spec += diff_contrib;
	} else {
		vec3 voxel_ref = normalize(xform3 * ref_vec);
		float tan_angle = max(0.03, tan(roughness * 1.555088));
		float spec_step_mult = params.high_quality_vct ? 0.5 : 0.65;
		vec4 irr_light = voxel_cone_trace(voxel_gi_textures[index], uvw_origin, voxel_ref * cell_size, tan_angle, spec_step_mult, gi.bias, max_mip);
		irr_light.rgb *= energy_scale;
		if (!gi.blend_ambient) {
			irr_light.a = 1.0;
		}
		out_spec += irr_light * blend;
	}

	out_blend += blend;
}

void process_gi(ivec2 pos, vec3 view_vertex, vec3 view_normal, float roughness, bool dynamic_object, uvec2 voxel_gi_tex, inout vec4 ambient_light, inout vec4 reflection_light) {
	mat3 cam_mat = mat3(scene_data.cam_transform);
	vec3 vertex = cam_mat * view_vertex;
	vec3 normal = normalize(cam_mat * view_normal);
	float vgi_roughness = roughness * roughness;
	vec3 reflection = vec3(0.0);
#ifndef USE_HDDAGI
	if (vgi_roughness <= 0.55) {
		vec3 view = -normalize(cam_mat * (view_vertex - scene_data.eye_offset[params.view_index].xyz));
		reflection = reflect(-view, normal);
	}
#else
	vec3 view = -normalize(cam_mat * (view_vertex - scene_data.eye_offset[params.view_index].xyz));
	reflection = reflect(-view, normal);
#endif

#ifdef USE_VOXEL_GI_INSTANCES
	{
		if (voxel_gi_tex.x < params.max_voxel_gi_instances || voxel_gi_tex.y < params.max_voxel_gi_instances) {
			vec4 amb_accum = vec4(0.0);
			vec4 spec_accum = vec4(0.0);
			float blend_accum = 0.0;

			if (voxel_gi_tex.x < params.max_voxel_gi_instances) {
				voxel_gi_compute(voxel_gi_tex.x, vertex, normal, reflection, vgi_roughness, spec_accum, amb_accum, blend_accum);
			}
			if (voxel_gi_tex.y < params.max_voxel_gi_instances && voxel_gi_tex.y != voxel_gi_tex.x) {
				voxel_gi_compute(voxel_gi_tex.y, vertex, normal, reflection, vgi_roughness, spec_accum, amb_accum, blend_accum);
			}

			if (blend_accum > 0.0) {
				float inv_blend = 1.0 / blend_accum;
				ambient_light = amb_accum * inv_blend;
				reflection_light = spec_accum * inv_blend;
			}
		}
	}
#endif

#ifdef USE_HDDAGI
	if (ambient_light.a < 0.999 || reflection_light.a < 0.999) {
		vec4 hddagi_ambient = vec4(0.0);
		vec4 hddagi_reflection = vec4(0.0);
		hddagi_process(vertex, normal, reflection, roughness, dynamic_object, hddagi_ambient, hddagi_reflection);
#ifdef USE_VOXEL_GI_INSTANCES
		ambient_light = ambient_light.a > 0.0 ? blend_color(ambient_light, hddagi_ambient) : hddagi_ambient;
		reflection_light = reflection_light.a > 0.0 ? blend_color(reflection_light, hddagi_reflection) : hddagi_reflection;
#else
		ambient_light = hddagi_ambient;
		reflection_light = hddagi_reflection;
#endif
	}
#endif
}

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);

#if defined(USE_HDDAGI) || defined(USE_VOXEL_GI_INSTANCES)

	uint vrs_x, vrs_y;
	bool thread_active = true;
#ifdef USE_VRS
	if (sc_use_vrs) {
		ivec2 vrs_pos;

		// Currently we use a 16x16 texel, possibly some day make this configurable.
		if (sc_half_res) {
			vrs_pos = pos >> (4 - int(GI_RES_SHIFT));
		} else {
			vrs_pos = pos >> 4;
		}

		uint vrs_texel = imageLoad(vrs_buffer, vrs_pos).r;
		// note, valid values for vrs_x and vrs_y are 1, 2 and 4.
		vrs_x = 1 << ((vrs_texel >> 2) & 3);
		vrs_y = 1 << (vrs_texel & 3);

		if (mod(pos.x, vrs_x) != 0) {
			thread_active = false;
		}

		if (mod(pos.y, vrs_y) != 0) {
			thread_active = false;
		}
	}
#endif

	if (thread_active) {
		if (sc_half_res) {
			pos <<= GI_RES_SHIFT;
		}

		if (any(greaterThanEqual(pos, scene_data.screen_size))) { //too large, do nothing
			thread_active = false;
		}
	}

	vec4 ambient_light = vec4(0.0);
	vec4 reflection_light = vec4(0.0);
	float roughness = 1.0;

	if (thread_active) {
		uvec2 voxel_gi_tex = uvec2(0xFFFFFFFFu);
		bool has_gi_work = true;
#ifdef USE_VOXEL_GI_INSTANCES
#ifdef SAMPLE_VOXEL_GI_NEAREST
		voxel_gi_tex = texelFetch(voxel_gi_buffer, pos, 0).rg;
#else
		voxel_gi_tex = texelFetch(usampler2D(voxel_gi_buffer, linear_sampler), pos, 0).rg;
#endif
#ifndef USE_HDDAGI
		// Early-out pixels outside all VoxelGI volumes before depth/normal fetch & position reconstruction.
		has_gi_work = voxel_gi_tex.x < params.max_voxel_gi_instances || voxel_gi_tex.y < params.max_voxel_gi_instances;
#endif
#endif

		vec3 vertex = vec3(0.0);
		vec3 normal = vec3(0.0);

		if (has_gi_work) {
			vec4 raw_nr = texelFetch(sampler2D(normal_roughness_buffer, linear_sampler), pos, 0);
			bool found_vertex = dot(raw_nr.xyz, raw_nr.xyz) > 0.0625;
			if (found_vertex) {
				vertex = reconstruct_position(pos);
				normal = normalize(raw_nr.xyz * 2.0 - 1.0);
				roughness = raw_nr.w;
				bool dynamic_object = roughness > 0.5;
				if (dynamic_object) {
					roughness = 1.0 - roughness;
				}
				roughness /= (127.0 / 255.0);
				process_gi(pos, vertex, normal, roughness, dynamic_object, voxel_gi_tex, ambient_light, reflection_light);
			}
		}

#ifdef USE_HDDAGI

		// If using reflections, blend the 4 adjacent pixels to get rid of dither
		uint group_pos = gl_LocalInvocationID.y * GROUP_SIZE + gl_LocalInvocationID.x;
		group_positions[group_pos] = vertex;
		group_normals[group_pos] = normal;
		group_reflections[group_pos] = reflection_light;
#endif
	}

#ifdef USE_HDDAGI
	memoryBarrierShared();
	barrier();

	if (thread_active) {
		if (roughness < ROUGHNESS_TO_REFLECTION_TRESHOOLD) {
			uvec2 local_group_pos_base = gl_LocalInvocationID.xy - (gl_LocalInvocationID.xy % DITHER_SIZE);
			uint local_group_pos = local_group_pos_base.y * GROUP_SIZE + local_group_pos_base.x;

			vec3 positions[DITHER_SIZE * DITHER_SIZE];
			vec3 normals[DITHER_SIZE * DITHER_SIZE];

			vec4 average = vec4(0.0);
			for (int i = 0; i < DITHER_SIZE; i++) {
				for (int j = 0; j < DITHER_SIZE; j++) {
					uint src_pos = local_group_pos + i * GROUP_SIZE + j;
					normals[i * DITHER_SIZE + j] = group_normals[src_pos];
					positions[i * DITHER_SIZE + j] = group_positions[src_pos];
					average += group_reflections[src_pos];
				}
			}

			average /= 4.0;

			const int subgroup_count = (DITHER_SIZE - 1) * (DITHER_SIZE - 1);
			uvec4 subgroups[subgroup_count] = uvec4[](
#if DITHER_SIZE == 2
					uvec4(0, 1, 2, 3)
#elif DITHER_SIZE == 3
					uvec4(0, 1, 3, 4), uvec4(1, 2, 4, 5), uvec4(3, 4, 6, 7), uvec4(4, 5, 7, 8)
#endif
			);

			const float same_plane_threshold = 0.9659258262890683; // 15 degrees tolerance

			float weight = 1.0;
			for (int i = 0; i < subgroup_count; i++) {
				uvec4 sg = subgroups[i];
				// Weight positions in plane.
				vec3 p[4] = vec3[](positions[sg.x], positions[sg.y], positions[sg.z], positions[sg.w]);
				vec3 n1 = normalize(cross(p[0] - p[2], p[0] - p[1]));
				vec3 n2 = normalize(cross(p[2] - p[3], p[2] - p[1]));
				weight *= max(0.0, smoothstep(same_plane_threshold, 1, dot(n1, n2)));

				// Weight normal difference.
				vec3 n[4] = vec3[](normals[sg.x], normals[sg.y], normals[sg.z], normals[sg.w]);
				weight *= max(0.0, smoothstep(same_plane_threshold, 1, length((n[0] + n[1] + n[2] + n[3]) / 4.0)));
			}

			reflection_light = mix(reflection_light, average, weight);
		}
	}
#endif

	if (thread_active) {
		if (sc_half_res) {
			pos >>= GI_RES_SHIFT;
		}

		uint ambient_rgbe = rgbe_encode(ambient_light.rgb);
		uint reflection_rgbe = rgbe_encode(reflection_light.rgb);
		uint blend = uint(clamp(reflection_light.a * 0xF, 0, 0xF)) | (uint(clamp(ambient_light.a * 0xF, 0, 0xF)) << 4);

		imageStore(ambient_buffer, pos, uvec4(ambient_rgbe));
		imageStore(reflection_buffer, pos, uvec4(reflection_rgbe));
		imageStore(blend_buffer, pos, vec4(ambient_light.a, reflection_light.a, 0, 0));

#ifdef USE_VRS
		if (sc_use_vrs) {
			if (vrs_x > 1) {
				imageStore(ambient_buffer, pos + ivec2(1, 0), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(1, 0), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(1, 0), uvec4(blend));
			}

			if (vrs_x > 2) {
				imageStore(ambient_buffer, pos + ivec2(2, 0), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(2, 0), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(2, 0), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(3, 0), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(3, 0), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(3, 0), uvec4(blend));
			}

			if (vrs_y > 1) {
				imageStore(ambient_buffer, pos + ivec2(0, 1), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(0, 1), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(0, 1), uvec4(blend));
			}

			if (vrs_y > 1 && vrs_x > 1) {
				imageStore(ambient_buffer, pos + ivec2(1, 1), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(1, 1), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(1, 1), uvec4(blend));
			}

			if (vrs_y > 1 && vrs_x > 2) {
				imageStore(ambient_buffer, pos + ivec2(2, 1), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(2, 1), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(2, 1), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(3, 1), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(3, 1), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(3, 1), uvec4(blend));
			}

			if (vrs_y > 2) {
				imageStore(ambient_buffer, pos + ivec2(0, 2), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(0, 2), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(0, 2), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(0, 3), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(0, 3), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(0, 3), uvec4(blend));
			}

			if (vrs_y > 2 && vrs_x > 1) {
				imageStore(ambient_buffer, pos + ivec2(1, 2), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(1, 2), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(1, 2), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(1, 3), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(1, 3), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(1, 3), uvec4(blend));
			}

			if (vrs_y > 2 && vrs_x > 2) {
				imageStore(ambient_buffer, pos + ivec2(2, 2), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(2, 2), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(2, 2), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(2, 3), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(2, 3), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(2, 3), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(3, 2), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(3, 2), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(3, 2), uvec4(blend));

				imageStore(ambient_buffer, pos + ivec2(3, 3), uvec4(ambient_rgbe));
				imageStore(reflection_buffer, pos + ivec2(3, 3), uvec4(reflection_rgbe));
				imageStore(blend_buffer, pos + ivec2(3, 3), uvec4(blend));
			}
		}
#endif
	}
#endif
}

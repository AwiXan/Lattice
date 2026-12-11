#[compute]

#version 450

#VERSION_DEFINES

#ifdef MODE_DYNAMIC
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
#else
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
#endif

#ifndef MODE_DYNAMIC

#define NO_CHILDREN 0xFFFFFFFF

struct CellChildren {
	uint children[8];
};

layout(set = 0, binding = 1, std430) buffer CellChildrenBuffer {
	CellChildren data[];
}
cell_children;

struct CellData {
	uint position; // xyz 10 bits
	uint albedo; //rgb albedo
	uint emission; //rgb normalized with e as multiplier
	uint normal; //RGB normal encoded
};

layout(set = 0, binding = 2, std430) buffer CellDataBuffer {
	CellData data[];
}
cell_data;

#endif // MODE DYNAMIC

#define LIGHT_TYPE_DIRECTIONAL 0
#define LIGHT_TYPE_OMNI 1
#define LIGHT_TYPE_SPOT 2
#define LIGHT_TYPE_AREA 3

#include "../area_lights_inc.glsl"

#if defined(MODE_COMPUTE_LIGHT) || defined(MODE_DYNAMIC_LIGHTING)

struct Light {
	uint type;
	float energy;
	float radius;
	float attenuation;

	vec3 color;
	float cos_spot_angle;

	vec3 position;
	float inv_spot_attenuation;

	vec3 direction;
	bool has_shadow;

	vec4 area_width;
	vec4 area_height;
	vec4 area_projector_rect;
};

layout(set = 0, binding = 3, std140) uniform Lights {
	Light data[MAX_LIGHTS];
}
lights;

layout(set = 1, binding = 0) uniform texture2D area_light_atlas;

#endif // MODE COMPUTE LIGHT

#ifdef MODE_SECOND_BOUNCE

layout(set = 0, binding = 5) uniform texture3D color_texture;

#endif // MODE_SECOND_BOUNCE

#ifndef MODE_DYNAMIC

layout(push_constant, std430) uniform Params {
	ivec3 limits;
	uint stack_size;

	float emission_scale;
	float propagation;
	float dynamic_range;

	uint light_count;
	uint cell_offset;
	uint cell_count;
	float aniso_strength;
	float cell_size;
}
params;

layout(set = 0, binding = 4, std430) buffer Outputs {
	vec4 data[];
}
outputs;

#endif // MODE DYNAMIC

layout(set = 0, binding = 9) uniform texture3D texture_sdf;
layout(set = 0, binding = 10) uniform sampler texture_sampler;

#ifdef MODE_WRITE_TEXTURE

layout(rgba8, set = 0, binding = 5) uniform restrict writeonly image3D color_tex;

#endif

#ifdef MODE_DYNAMIC

layout(push_constant, std430) uniform Params {
	ivec3 limits;
	uint light_count; //when not lighting
	ivec3 x_dir;
	float z_base;
	ivec3 y_dir;
	float z_sign;
	ivec3 z_dir;
	float pos_multiplier;
	ivec2 rect_pos;
	ivec2 rect_size;
	ivec2 prev_rect_ofs;
	ivec2 prev_rect_size;
	bool flip_x;
	bool flip_y;
	float dynamic_range;
	bool on_mipmap;
	float propagation;
	float cell_size;
	float pad[2];
}
params;

#ifdef MODE_DYNAMIC_LIGHTING

layout(rgba8, set = 0, binding = 5) uniform restrict readonly image2D source_albedo;
layout(rgba8, set = 0, binding = 6) uniform restrict readonly image2D source_normal;
layout(rgba8, set = 0, binding = 7) uniform restrict readonly image2D source_orm;
//layout (set=0,binding=8) uniform texture2D source_depth;
layout(rgba16f, set = 0, binding = 11) uniform restrict image2D emission;
layout(r32f, set = 0, binding = 12) uniform restrict image2D depth;

#endif

#ifdef MODE_DYNAMIC_SHRINK

layout(rgba16f, set = 0, binding = 5) uniform restrict readonly image2D source_light;
layout(r32f, set = 0, binding = 6) uniform restrict readonly image2D source_depth;

#ifdef MODE_DYNAMIC_SHRINK_WRITE

layout(rgba16f, set = 0, binding = 7) uniform restrict writeonly image2D light;
layout(r32f, set = 0, binding = 8) uniform restrict writeonly image2D depth;

#endif // MODE_DYNAMIC_SHRINK_WRITE

#ifdef MODE_DYNAMIC_SHRINK_PLOT

layout(rgba8, set = 0, binding = 11) uniform restrict image3D color_texture;

#endif //MODE_DYNAMIC_SHRINK_PLOT

#endif // MODE_DYNAMIC_SHRINK

//layout (rgba8,set=0,binding=5) uniform restrict writeonly image3D color_tex;

#endif // MODE DYNAMIC

#if defined(MODE_COMPUTE_LIGHT) || defined(MODE_DYNAMIC_LIGHTING)

float raymarch(float distance, float distance_adv, vec3 from, vec3 direction, vec3 inv_limits) {
	float occlusion = 1.0;
	float inv_adv = 1.0 / distance_adv;
	vec3 uvw = from * inv_limits;
	vec3 uvw_dir = direction * inv_limits;
	while (distance > 0.5) { //use this to avoid precision errors
		float advance = texture(sampler3D(texture_sdf, texture_sampler), uvw).r * 255.0 - 1.0;
		if (advance < 0.0) {
			occlusion = 0.0;
			break;
		}

		occlusion = min(advance, occlusion);

		advance = max(distance_adv, floor(advance * inv_adv) * distance_adv); //should always advance in multiples of distance_adv

		uvw += uvw_dir * advance;
		distance -= advance;
	}

	return occlusion;
}

float get_omni_attenuation(float distance, float inv_range, float decay) {
	float nd = distance * inv_range;
	nd *= nd;
	nd *= nd; // nd^4
	nd = max(1.0 - nd, 0.0);
	nd *= nd; // nd^2
	return nd * pow(max(distance, 0.0001), -decay);
}

float get_normal_advance(vec3 p_normal) {
	vec3 unorm = abs(p_normal);
	return 1.0 / max(max(unorm.x, unorm.y), max(unorm.z, 1e-6));
}

void clip_segment(vec4 plane, vec3 begin, inout vec3 end) {
	vec3 segment = begin - end;
	float den = dot(plane.xyz, segment);

	if (den < 0.0001) {
		return;
	}

	float dist = (dot(plane.xyz, begin) - plane.w) / den;

	if (dist < 0.0001 || dist > 1.0001) {
		return;
	}

	end = begin + segment * -dist;
}

bool compute_light_at_pos(uint index, vec3 pos, vec3 normal, bool has_normal, vec3 inv_limits, float limits_diag, inout vec3 light, inout vec3 light_dir) {
	float attenuation;
	vec3 light_pos;

	if (lights.data[index].type == LIGHT_TYPE_DIRECTIONAL) {
		light_dir = lights.data[index].direction;
		if (has_normal && dot(normal, light_dir) >= 0.0) {
			return false;
		}
		light_pos = pos - light_dir * limits_diag;
		attenuation = 1.0;
	} else {
		light_pos = lights.data[index].position;
		vec3 delta = pos - light_pos;
		float dist_sq = dot(delta, delta);
		float radius = lights.data[index].radius;
		if (dist_sq >= radius * radius || dist_sq < 1e-10) {
			return false;
		}
		// Backface cull before sqrt and pow() attenuation.
		if (has_normal && dot(normal, delta) >= 0.0) {
			return false;
		}
		float inv_dist = inversesqrt(dist_sq);
		float distance = dist_sq * inv_dist;
		light_dir = delta * inv_dist;

		float spot_factor = 1.0;
		if (lights.data[index].type == LIGHT_TYPE_SPOT) {
			float cos_spot_angle = lights.data[index].cos_spot_angle;
			float cos_angle = dot(light_dir, lights.data[index].direction);
			if (cos_angle < cos_spot_angle) {
				return false;
			}
			float scos = max(cos_angle, cos_spot_angle);
			float spot_rim = max(0.0001, (1.0 - scos) / (1.0 - cos_spot_angle));
			spot_factor = 1.0 - pow(spot_rim, lights.data[index].inv_spot_attenuation);
		}

		attenuation = get_omni_attenuation(
				distance * params.cell_size,
				1.0 / (radius * params.cell_size),
				lights.data[index].attenuation) * spot_factor;
	}

	if (attenuation < 0.01) {
		return false;
	}

	if (lights.data[index].has_shadow) {
		float distance_adv = get_normal_advance(light_dir);

		vec3 to = pos;
		if (has_normal) {
			to += normal * distance_adv * 0.51;
		} else {
			to -= sign(light_dir) * 0.45; //go near the edge towards the light direction to avoid self occlusion
		}

		//clip
		clip_segment(mix(vec4(-1.0, 0.0, 0.0, 0.0), vec4(1.0, 0.0, 0.0, float(params.limits.x - 1)), bvec4(light_dir.x < 0.0)), to, light_pos);
		clip_segment(mix(vec4(0.0, -1.0, 0.0, 0.0), vec4(0.0, 1.0, 0.0, float(params.limits.y - 1)), bvec4(light_dir.y < 0.0)), to, light_pos);
		clip_segment(mix(vec4(0.0, 0.0, -1.0, 0.0), vec4(0.0, 0.0, 1.0, float(params.limits.z - 1)), bvec4(light_dir.z < 0.0)), to, light_pos);

		float distance = length(to - light_pos);
		if (distance < 0.1) {
			return false; // hit
		}

		distance += distance_adv - mod(distance, distance_adv); //make it reach the center of the box always
		light_pos = to - light_dir * distance;

		float occlusion = raymarch(distance, distance_adv, light_pos, light_dir, inv_limits);

		if (occlusion == 0.0) {
			return false;
		}

		attenuation *= occlusion;
	}

	light = lights.data[index].color * attenuation * lights.data[index].energy;
	return true;
}

// implementation of area lights with Linearly Transformed Cosines (LTC): https://eheitzresearch.wordpress.com/415-2/
bool compute_area_light(uint index, vec3 pos, vec3 normal, inout vec3 light) {
	float EPSILON = 1e-7f;
	vec3 area_width = lights.data[index].area_width.xyz;
	vec3 area_height = lights.data[index].area_height.xyz;
	vec3 area_direction = lights.data[index].direction;
	vec3 vertex = pos;

	if (dot(area_width, area_width) < EPSILON || dot(area_height, area_height) < EPSILON) { // area is 0
		return false;
	}
	if (dot(area_direction, vertex - lights.data[index].position) <= 0) {
		return false; // vertex is behind light
	}

	float a_len = length(area_width);
	float b_len = length(area_height);
	vec3 area_width_norm = normalize(area_width);
	vec3 area_height_norm = normalize(area_height);
	float a_half_len = a_len / 2.0;
	float b_half_len = b_len / 2.0;
	vec3 light_center = lights.data[index].position;
	vec3 light_to_vert = vertex - light_center;
	vec3 pos_local_to_light = vec3(dot(light_to_vert, area_width_norm), dot(light_to_vert, area_height_norm), dot(light_to_vert, -area_direction)); // vertex in LIGHT SPACE
	bool ellipse = lights.data[index].area_width.w > 0.5; // The shape is in w.
	vec3 closest_point_local_to_light = vec3(area_light_closest_point(pos_local_to_light.xy, vec2(a_half_len, b_half_len), ellipse), 0.0); // LIGHT SPACE
	vec3 closest_point_on_light = light_center + closest_point_local_to_light.x * area_width_norm + closest_point_local_to_light.y * area_height_norm; // VIEW SPACE
	float dist = length(closest_point_on_light - vertex);

	float light_length = max(1.0 / params.cell_size, dist);
	if (light_length >= lights.data[index].radius) {
		return false;
	}
	float attenuation = get_omni_attenuation(light_length * params.cell_size, 1.0 / (lights.data[index].radius * params.cell_size), lights.data[index].attenuation) * light_length * light_length * params.cell_size * params.cell_size; // LTC integral already decreases by inverse square, so attenuation power is 2.0 by default -> subtract 2.0

	if (attenuation < 0.01) {
		return false;
	}

	vec3 points[4];
	vec3 h_area_width = area_width / 2.0;
	vec3 h_area_height = area_height / 2.0;
	points[0] = (lights.data[index].position - h_area_width - h_area_height - vertex) * params.cell_size;
	points[1] = (lights.data[index].position + h_area_width - h_area_height - vertex) * params.cell_size;
	points[2] = (lights.data[index].position + h_area_width + h_area_height - vertex) * params.cell_size;
	points[3] = (lights.data[index].position - h_area_width + h_area_height - vertex) * params.cell_size;

	if (dot(normal, normal) < 0.04) { // length(normal) < 0.2
		// if the normal is invalid, just assume, it faces the light to get full light
		// in this case, the horizon clipping could actually be skipped, since it won't clip anything.
		normal = -area_direction;
	}
	vec3 light_tex_color = vec3(1.0);
	float ltc;
	ltc_evaluate_diff(normal, points, ellipse, lights.data[index].area_projector_rect, lights.data[index].cos_spot_angle, area_light_atlas, texture_sampler, ltc, light_tex_color);
	vec3 ltc_diffuse = ltc * light_tex_color;

	light = lights.data[index].color * ltc_diffuse * attenuation * lights.data[index].energy;

	return true;
}

#endif // MODE COMPUTE LIGHT

void main() {
#ifndef MODE_DYNAMIC

	uint cell_index = gl_GlobalInvocationID.x;
	if (cell_index >= params.cell_count) {
		return;
	}
	cell_index += params.cell_offset;

	uvec3 posu = uvec3(cell_data.data[cell_index].position & 0x7FF, (cell_data.data[cell_index].position >> 11) & 0x3FF, cell_data.data[cell_index].position >> 21);
	vec4 albedo = unpackUnorm4x8(cell_data.data[cell_index].albedo);

#endif

	/////////////////COMPUTE LIGHT///////////////////////////////

#ifdef MODE_COMPUTE_LIGHT

	vec3 pos = vec3(posu) + vec3(0.5);

	uint em = cell_data.data[cell_index].emission;
	vec3 emission = vec3(uvec3(em & 0x1ff, (em >> 9) & 0x1ff, (em >> 18) & 0x1ff)) * exp2(float(em >> 27) - 24.0);
	vec3 normal = unpackSnorm4x8(cell_data.data[cell_index].normal).xyz;
	bool has_normal = dot(normal, normal) > 0.04;
	vec3 inv_limits = 1.0 / vec3(params.limits);
	float limits_diag = length(vec3(params.limits));

	vec3 accum = vec3(0.0);

	for (uint i = 0; i < params.light_count; i++) {
		if (lights.data[i].type != LIGHT_TYPE_AREA) {
			vec3 light;
			vec3 light_dir;
			if (!compute_light_at_pos(i, pos, normal, has_normal, inv_limits, limits_diag, light, light_dir)) {
				continue;
			}

			if (has_normal) {
				accum += max(0.0, dot(normal, -light_dir)) * light;
			} else {
				//all directions
				accum += light;
			}
		} else {
			vec3 light;
			if (!compute_area_light(i, pos, normal, light)) {
				continue;
			}
			accum += light;
		}
	}

	outputs.data[cell_index] = vec4(accum * albedo.rgb + emission, 0.0);

#endif //MODE_COMPUTE_LIGHT

	/////////////////SECOND BOUNCE///////////////////////////////

#ifdef MODE_SECOND_BOUNCE
	vec3 pos = vec3(posu) + vec3(0.5);
	vec3 normal = unpackSnorm4x8(cell_data.data[cell_index].normal).xyz;

	vec3 accum = outputs.data[cell_index].rgb;

	if (dot(normal, normal) > 0.04) {
		normal = normalize(normal);
		vec3 v0 = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
		vec3 tangent = normalize(cross(v0, normal));
		vec3 bitangent = cross(tangent, normal);
		mat3 normal_mat = mat3(tangent, bitangent, normal);

#define MAX_CONE_DIRS 6

		const vec3 cone_dirs[MAX_CONE_DIRS] = vec3[](
				vec3(0.0, 0.0, 1.0),
				vec3(0.866025, 0.0, 0.5),
				vec3(0.267617, 0.823639, 0.5),
				vec3(-0.700629, 0.509037, 0.5),
				vec3(-0.700629, -0.509037, 0.5),
				vec3(0.267617, -0.823639, 0.5));

		const float cone_weights[MAX_CONE_DIRS] = float[](0.25, 0.15, 0.15, 0.15, 0.15, 0.15);
		const float TWO_TAN = 1.154; // 2.0 * 0.577
		const float GROWTH = 1.577; // 1.0 + 0.577 (since dist += 0.5 * 2 * tan * dist)
		const float MIP_INC = 0.65718123; // log2(GROWTH)
		const float INIT_DIST = 1.5;
		const float INIT_MIP = 0.79160565; // log2(TWO_TAN * INIT_DIST)

		vec3 inv_limits = 1.0 / vec3(params.limits);
		vec3 uvw_origin = pos * inv_limits;
		vec3 bounce_accum = vec3(0.0);

		for (int i = 0; i < MAX_CONE_DIRS; i++) {
			vec3 uvw_dir = (normal_mat * cone_dirs[i]) * inv_limits;
			// Exact analytical ray exit of [0, 1]^3 stops cones the moment they leave the volume.
			vec3 is_pos = step(vec3(0.0), uvw_dir);
			vec3 sign_dir = is_pos * 2.0 - 1.0;
			vec3 safe_dir = sign_dir * max(abs(uvw_dir), vec3(1e-8));
			vec3 t_exit = (is_pos - uvw_origin) / safe_dir;
			float max_distance = min(t_exit.x, min(t_exit.y, t_exit.z));

			vec4 color = vec4(0.0);
			float dist = INIT_DIST;
			float mip = INIT_MIP;

			for (int step = 0; step < 14 && dist < max_distance && color.a < 0.92; step++) {
				vec3 uvw_pos = uvw_origin + dist * uvw_dir;
				vec4 scolor = textureLod(sampler3D(color_texture, texture_sampler), uvw_pos, mip);
				color += (1.0 - color.a) * scolor;
				dist *= GROWTH;
				mip += MIP_INC;
			}
			bounce_accum += color.rgb * cone_weights[i];
		}

		accum += bounce_accum * albedo.rgb * params.dynamic_range;
	}

	outputs.data[cell_index] = vec4(accum, 0.0);

#endif // MODE_SECOND_BOUNCE

	/////////////////UPDATE MIPMAPS///////////////////////////////

#ifdef MODE_UPDATE_MIPMAPS

	{
		vec3 light_accum = vec3(0.0);
		float count = 0.0;
		for (uint i = 0; i < 8; i++) {
			uint child_index = cell_children.data[cell_index].children[i];
			if (child_index == NO_CHILDREN) {
				continue;
			}
			light_accum += outputs.data[child_index].rgb;

			count += 1.0;
		}

		float divisor = mix(8.0, count, params.propagation);
		outputs.data[cell_index] = vec4(light_accum / divisor, 0.0);
	}
#endif

	///////////////////WRITE TEXTURE/////////////////////////////

#ifdef MODE_WRITE_TEXTURE
	{
		imageStore(color_tex, ivec3(posu), vec4(outputs.data[cell_index].rgb / params.dynamic_range, albedo.a));
	}
#endif

	///////////////////DYNAMIC LIGHTING/////////////////////////////

#ifdef MODE_DYNAMIC

	ivec2 pos_xy = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos_xy, params.rect_size))) {
		return; //out of bounds
	}

	ivec2 uv_xy = pos_xy;
	if (params.flip_x) {
		uv_xy.x = params.rect_size.x - pos_xy.x - 1;
	}
	if (params.flip_y) {
		uv_xy.y = params.rect_size.y - pos_xy.y - 1;
	}

#ifdef MODE_DYNAMIC_LIGHTING

	{
		vec4 albedo = imageLoad(source_albedo, uv_xy);
		if (albedo.a == 0.0) {
			// Empty background pixel in the orthographic render: skip all light evaluation & SDF raymarching.
			imageStore(emission, uv_xy, vec4(0.0));
			return;
		}

		float z = params.z_base + imageLoad(depth, uv_xy).x * params.z_sign;

		ivec3 pos = params.x_dir * (params.rect_pos.x + pos_xy.x) + params.y_dir * (params.rect_pos.y + pos_xy.y) + abs(params.z_dir) * int(z);

		vec3 normal = normalize(imageLoad(source_normal, uv_xy).xyz * 2.0 - 1.0);
		normal = vec3(params.x_dir) * normal.x * mix(1.0, -1.0, params.flip_x) + vec3(params.y_dir) * normal.y * mix(1.0, -1.0, params.flip_y) - vec3(params.z_dir) * normal.z;

		vec3 world_cell_pos = vec3(pos) * params.pos_multiplier;
		vec3 inv_limits = 1.0 / vec3(params.limits);
		float limits_diag = length(vec3(params.limits));

		vec3 accum = vec3(0.0);
		for (uint i = 0; i < params.light_count; i++) {
			if (lights.data[i].type != LIGHT_TYPE_AREA) {
				vec3 light;
				vec3 light_dir;
				if (!compute_light_at_pos(i, world_cell_pos, normal, true, inv_limits, limits_diag, light, light_dir)) {
					continue;
				}

				accum += max(0.0, dot(normal, -light_dir)) * light;
			} else {
				vec3 light;
				if (!compute_area_light(i, world_cell_pos, normal, light)) {
					continue;
				}
				accum += light;
			}
		}

		accum = accum * albedo.rgb + imageLoad(emission, uv_xy).xyz;

		imageStore(emission, uv_xy, vec4(accum, albedo.a));
		imageStore(depth, uv_xy, vec4(z));
	}

#endif // MODE DYNAMIC LIGHTING

#ifdef MODE_DYNAMIC_SHRINK

	{
		vec4 accum = vec4(0.0);
		float accum_z = 0.0;
		float count = 0.0;

		for (int i = 0; i < 4; i++) {
			ivec2 ofs = pos_xy * 2 + ivec2(i & 1, i >> 1) - params.prev_rect_ofs;
			if (any(lessThan(ofs, ivec2(0))) || any(greaterThanEqual(ofs, params.prev_rect_size))) {
				continue;
			}
			if (params.flip_x) {
				ofs.x = params.prev_rect_size.x - ofs.x - 1;
			}
			if (params.flip_y) {
				ofs.y = params.prev_rect_size.y - ofs.y - 1;
			}

			vec4 light = imageLoad(source_light, ofs);
			if (light.a == 0.0) { //ignore empty
				continue;
			}
			accum += light;
			float z = imageLoad(source_depth, ofs).x;
			accum_z += z * 0.5; //shrink half too
			count += 1.0;
		}

		if (params.on_mipmap) {
			accum.rgb /= mix(8.0, count, params.propagation);
			accum.a /= 8.0;
		} else {
			accum /= 4.0;
		}

		if (count == 0.0) {
			accum_z = 0.0; //avoid nan
		} else {
			accum_z /= count;
		}

#ifdef MODE_DYNAMIC_SHRINK_WRITE

		imageStore(light, uv_xy, accum);
		imageStore(depth, uv_xy, vec4(accum_z));
#endif

#ifdef MODE_DYNAMIC_SHRINK_PLOT

		if (accum.a < 0.001) {
			return; //do not blit if alpha is too low
		}

		ivec3 pos = params.x_dir * (params.rect_pos.x + pos_xy.x) + params.y_dir * (params.rect_pos.y + pos_xy.y) + abs(params.z_dir) * int(accum_z);

		float z_frac = fract(accum_z);

		for (int i = 0; i < 2; i++) {
			ivec3 pos3d = pos + abs(params.z_dir) * i;
			if (any(lessThan(pos3d, ivec3(0))) || any(greaterThanEqual(pos3d, params.limits))) {
				//skip if offlimits
				continue;
			}
			vec4 color_blit = accum * (i == 0 ? 1.0 - z_frac : z_frac);
			vec4 color = imageLoad(color_texture, pos3d);
			color.rgb *= params.dynamic_range;

#if 0
			color.rgb = mix(color.rgb,color_blit.rgb,color_blit.a);
			color.a+=color_blit.a;
#else

			float sa = 1.0 - color_blit.a;
			vec4 result;
			result.a = color.a * sa + color_blit.a;
			if (result.a == 0.0) {
				result = vec4(0.0);
			} else {
				result.rgb = (color.rgb * color.a * sa + color_blit.rgb * color_blit.a) / result.a;
				color = result;
			}

#endif
			color.rgb /= params.dynamic_range;
			imageStore(color_texture, pos3d, color);
			//imageStore(color_texture,pos3d,vec4(1,1,1,1));
		}
#endif // MODE_DYNAMIC_SHRINK_PLOT
	}
#endif

#endif // MODE DYNAMIC
}

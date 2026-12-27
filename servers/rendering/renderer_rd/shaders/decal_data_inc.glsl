struct DecalData {
	mat4 xform; //to decal transform
	vec3 inv_extents;
	float albedo_mix;
	vec4 albedo_rect;
	vec4 normal_rect;
	vec4 orm_rect;
	vec4 emission_rect;
	vec4 modulate;
	float emission_energy;
	uint mask;
	float upper_fade;
	float lower_fade;
	mat3x4 normal_xform;
	vec3 normal;
	float normal_fade;
	uvec4 target_ids[8];
};

float decal_blend_orm(float base_val, float decal_val, float alpha, uint mode) {
	if (mode == 1u) {
		return clamp(base_val + decal_val * alpha, 0.0, 1.0);
	} else if (mode == 2u) {
		return mix(base_val, base_val * decal_val, alpha);
	} else if (mode == 3u) {
		return clamp(base_val - decal_val * alpha, 0.0, 1.0);
	}
	return mix(base_val, decal_val, alpha);
}

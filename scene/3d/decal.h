/**************************************************************************/
/*  decal.h                                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "core/io/image.h"
#include "core/templates/local_vector.h"
#include "scene/3d/visual_instance_3d.h"

class Decal : public VisualInstance3D {
	GDCLASS(Decal, VisualInstance3D);

public:
	enum DecalTexture {
		TEXTURE_ALBEDO,
		TEXTURE_NORMAL,
		TEXTURE_ORM,
		TEXTURE_EMISSION,
		TEXTURE_MAX
	};

	enum ORMBlendMode {
		ORM_BLEND_MIX = 0,
		ORM_BLEND_ADD = 1,
		ORM_BLEND_MULTIPLY = 2,
		ORM_BLEND_SUBTRACT = 3,
	};

	enum TargetMode {
		TARGET_ALL = 0,
		TARGET_PARENT = 1,
		TARGET_NODES = 2,
	};

private:
	RID decal;
	Vector3 size = Vector3(2, 2, 2);
	Ref<Texture2D> textures[TEXTURE_MAX];
	real_t emission_energy = 1.0;
	real_t albedo_mix = 1.0;
	Color modulate = Color(1, 1, 1, 1);
	uint32_t cull_mask = (1 << 20) - 1;
	real_t normal_fade = 0.0;
	real_t upper_fade = 0.3;
	real_t lower_fade = 0.3;
	bool distance_fade_enabled = false;
	real_t distance_fade_begin = 40.0;
	real_t distance_fade_length = 10.0;

	ORMBlendMode ao_blend_mode = ORM_BLEND_MIX;
	ORMBlendMode roughness_blend_mode = ORM_BLEND_MIX;
	ORMBlendMode metallic_blend_mode = ORM_BLEND_MIX;

	TargetMode target_mode = TARGET_ALL;
	TypedArray<NodePath> target_nodes;
	bool target_include_children = true;
	LocalVector<ObjectID> tracked_target_nodes;
	bool target_update_queued = false;

	void _queue_target_instances_update();
	void _clear_tracked_target_nodes();
	void _update_target_instances();
	void _on_tracked_target_tree_changed(Node *p_child);
	void _on_tracked_target_exiting();
	void _collect_target_visual_instances(Node *p_node, Vector<RID> &r_rids, LocalVector<ObjectID> &r_tracked);

protected:
	void _notification(int p_what);
	static void _bind_methods();
	void _validate_property(PropertyInfo &p_property) const;
#ifndef DISABLE_DEPRECATED
	bool _set(const StringName &p_name, const Variant &p_value);
	bool _get(const StringName &p_name, Variant &r_property) const;
#endif // DISABLE_DEPRECATED

public:
	virtual PackedStringArray get_configuration_warnings() const override;

	void set_size(const Vector3 &p_size);
	Vector3 get_size() const;

	void set_texture(DecalTexture p_type, const Ref<Texture2D> &p_texture);
	Ref<Texture2D> get_texture(DecalTexture p_type) const;

	void set_emission_energy(real_t p_energy);
	real_t get_emission_energy() const;

	void set_albedo_mix(real_t p_mix);
	real_t get_albedo_mix() const;

	void set_modulate(Color p_modulate);
	Color get_modulate() const;

	void set_upper_fade(real_t p_energy);
	real_t get_upper_fade() const;

	void set_lower_fade(real_t p_fade);
	real_t get_lower_fade() const;

	void set_normal_fade(real_t p_fade);
	real_t get_normal_fade() const;

	void set_enable_distance_fade(bool p_enable);
	bool is_distance_fade_enabled() const;

	void set_distance_fade_begin(real_t p_distance);
	real_t get_distance_fade_begin() const;

	void set_distance_fade_length(real_t p_length);
	real_t get_distance_fade_length() const;

	void set_cull_mask(uint32_t p_layers);
	uint32_t get_cull_mask() const;

	void set_ao_blend_mode(ORMBlendMode p_mode);
	ORMBlendMode get_ao_blend_mode() const;

	void set_roughness_blend_mode(ORMBlendMode p_mode);
	ORMBlendMode get_roughness_blend_mode() const;

	void set_metallic_blend_mode(ORMBlendMode p_mode);
	ORMBlendMode get_metallic_blend_mode() const;

	void set_target_mode(TargetMode p_mode);
	TargetMode get_target_mode() const;

	void set_target_nodes(const TypedArray<NodePath> &p_nodes);
	TypedArray<NodePath> get_target_nodes() const;

	void set_target_include_children(bool p_include);
	bool is_target_include_children() const;

	static Dictionary compose_albedo_mask_image(
			int p_res,
			const Ref<Image> &p_albedo_src,
			const Color &p_tint,
			float p_opacity,
			const Vector2 &p_uv_scale,
			const Vector2 &p_uv_offset,
			float p_uv_rot_deg,
			bool p_flip_u,
			bool p_flip_v,
			bool p_tile,
			int p_mask_mode,
			const Ref<Image> &p_mask_src,
			int p_mask_channel,
			bool p_mask_invert,
			float p_mask_radius,
			float p_mask_corner_radius,
			float p_mask_softness,
			float p_mask_threshold,
			float p_mask_noise_amount,
			const Ref<Image> &p_noise_img,
			int p_stripe_count,
			float p_stripe_angle_deg,
			float p_stripe_duty);

	static Ref<Image> height_buffer_to_normal_image(
			const PackedFloat32Array &p_height,
			int p_res,
			float p_strength,
			int p_blur_radius,
			bool p_invert_height);

	static Ref<Image> compose_custom_normal_image(
			const Ref<Image> &p_norm_src,
			int p_res,
			const Vector2 &p_uv_scale,
			const Vector2 &p_uv_offset,
			float p_uv_rot_deg,
			bool p_flip_u,
			bool p_flip_v,
			bool p_tile,
			float p_strength,
			bool p_invert_y);

	static Ref<Image> compose_orm_image(
			int p_res,
			const Ref<Image> &p_orm_src,
			const Ref<Image> &p_ao_src,
			const Ref<Image> &p_rough_src,
			const Ref<Image> &p_metal_src,
			const PackedFloat32Array &p_luma_buf,
			const Vector2 &p_uv_scale,
			const Vector2 &p_uv_offset,
			float p_uv_rot_deg,
			bool p_flip_u,
			bool p_flip_v,
			bool p_tile,
			float p_ao,
			float p_roughness,
			float p_metallic,
			bool p_auto_rough,
			bool p_invert_auto_rough,
			float p_rough_min,
			float p_rough_max,
			bool p_auto_metal);

	static Ref<Image> compose_emission_image(
			int p_res,
			const Ref<Image> &p_emit_src,
			const Ref<Image> &p_albedo_img,
			const PackedFloat32Array &p_mask_buf,
			const Color &p_emit_color,
			const Vector2 &p_uv_scale,
			const Vector2 &p_uv_offset,
			float p_uv_rot_deg,
			bool p_flip_u,
			bool p_flip_v,
			bool p_tile);

	virtual AABB get_aabb() const override;

	Decal();
	~Decal();
};

VARIANT_ENUM_CAST(Decal::DecalTexture);
VARIANT_ENUM_CAST(Decal::ORMBlendMode);
VARIANT_ENUM_CAST(Decal::TargetMode);

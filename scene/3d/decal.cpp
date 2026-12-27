/**************************************************************************/
/*  decal.cpp                                                             */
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

#include "decal.h"

#include "decal_composer.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "servers/rendering/rendering_server.h"

void Decal::set_size(const Vector3 &p_size) {
	size = p_size.maxf(0.001);
	RS::get_singleton()->decal_set_size(decal, size);
	update_gizmos();
}

Vector3 Decal::get_size() const {
	return size;
}

void Decal::set_texture(DecalTexture p_type, const Ref<Texture2D> &p_texture) {
	ERR_FAIL_INDEX(p_type, TEXTURE_MAX);
	textures[p_type] = p_texture;
	RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();

#ifdef DEBUG_ENABLED
	if (p_texture.is_valid() &&
			(p_texture->is_class("AnimatedTexture") ||
					p_texture->is_class("AtlasTexture") ||
					p_texture->is_class("CameraTexture") ||
					p_texture->is_class("CanvasTexture") ||
					p_texture->is_class("MeshTexture") ||
					p_texture->is_class("Texture2DRD") ||
					p_texture->is_class("ViewportTexture"))) {
		WARN_PRINT(vformat("%s cannot be used as a Decal texture (%s). As a workaround, assign the value returned by %s's `get_image()` instead.", p_texture->get_class(), get_path(), p_texture->get_class()));
	}
#endif

	RS::get_singleton()->decal_set_texture(decal, RSE::DecalTexture(p_type), texture_rid);
	update_configuration_warnings();
}

Ref<Texture2D> Decal::get_texture(DecalTexture p_type) const {
	ERR_FAIL_INDEX_V(p_type, TEXTURE_MAX, Ref<Texture2D>());
	return textures[p_type];
}

void Decal::set_emission_energy(real_t p_energy) {
	emission_energy = p_energy;
	RS::get_singleton()->decal_set_emission_energy(decal, emission_energy);
}

real_t Decal::get_emission_energy() const {
	return emission_energy;
}

void Decal::set_albedo_mix(real_t p_mix) {
	albedo_mix = p_mix;
	RS::get_singleton()->decal_set_albedo_mix(decal, albedo_mix);
}

real_t Decal::get_albedo_mix() const {
	return albedo_mix;
}

void Decal::set_upper_fade(real_t p_fade) {
	upper_fade = MAX(p_fade, 0.0);
	RS::get_singleton()->decal_set_fade(decal, upper_fade, lower_fade);
}

real_t Decal::get_upper_fade() const {
	return upper_fade;
}

void Decal::set_lower_fade(real_t p_fade) {
	lower_fade = MAX(p_fade, 0.0);
	RS::get_singleton()->decal_set_fade(decal, upper_fade, lower_fade);
}

real_t Decal::get_lower_fade() const {
	return lower_fade;
}

void Decal::set_normal_fade(real_t p_fade) {
	normal_fade = p_fade;
	RS::get_singleton()->decal_set_normal_fade(decal, normal_fade);
}

real_t Decal::get_normal_fade() const {
	return normal_fade;
}

void Decal::set_modulate(Color p_modulate) {
	modulate = p_modulate;
	RS::get_singleton()->decal_set_modulate(decal, p_modulate);
}

Color Decal::get_modulate() const {
	return modulate;
}

void Decal::set_enable_distance_fade(bool p_enable) {
	distance_fade_enabled = p_enable;
	RS::get_singleton()->decal_set_distance_fade(decal, distance_fade_enabled, distance_fade_begin, distance_fade_length);
	notify_property_list_changed();
}

bool Decal::is_distance_fade_enabled() const {
	return distance_fade_enabled;
}

void Decal::set_distance_fade_begin(real_t p_distance) {
	distance_fade_begin = p_distance;
	RS::get_singleton()->decal_set_distance_fade(decal, distance_fade_enabled, distance_fade_begin, distance_fade_length);
}

real_t Decal::get_distance_fade_begin() const {
	return distance_fade_begin;
}

void Decal::set_distance_fade_length(real_t p_length) {
	distance_fade_length = p_length;
	RS::get_singleton()->decal_set_distance_fade(decal, distance_fade_enabled, distance_fade_begin, distance_fade_length);
}

real_t Decal::get_distance_fade_length() const {
	return distance_fade_length;
}

void Decal::set_cull_mask(uint32_t p_layers) {
	cull_mask = p_layers;
	RS::get_singleton()->decal_set_cull_mask(decal, cull_mask);
	update_configuration_warnings();
}

uint32_t Decal::get_cull_mask() const {
	return cull_mask;
}

void Decal::set_ao_blend_mode(ORMBlendMode p_mode) {
	ao_blend_mode = p_mode;
	RS::get_singleton()->decal_set_orm_blend_modes(decal, RSE::DecalORMBlendMode(ao_blend_mode), RSE::DecalORMBlendMode(roughness_blend_mode), RSE::DecalORMBlendMode(metallic_blend_mode));
}

Decal::ORMBlendMode Decal::get_ao_blend_mode() const {
	return ao_blend_mode;
}

void Decal::set_roughness_blend_mode(ORMBlendMode p_mode) {
	roughness_blend_mode = p_mode;
	RS::get_singleton()->decal_set_orm_blend_modes(decal, RSE::DecalORMBlendMode(ao_blend_mode), RSE::DecalORMBlendMode(roughness_blend_mode), RSE::DecalORMBlendMode(metallic_blend_mode));
}

Decal::ORMBlendMode Decal::get_roughness_blend_mode() const {
	return roughness_blend_mode;
}

void Decal::set_metallic_blend_mode(ORMBlendMode p_mode) {
	metallic_blend_mode = p_mode;
	RS::get_singleton()->decal_set_orm_blend_modes(decal, RSE::DecalORMBlendMode(ao_blend_mode), RSE::DecalORMBlendMode(roughness_blend_mode), RSE::DecalORMBlendMode(metallic_blend_mode));
}

Decal::ORMBlendMode Decal::get_metallic_blend_mode() const {
	return metallic_blend_mode;
}

void Decal::set_target_mode(TargetMode p_mode) {
	if (target_mode == p_mode) {
		return;
	}
	target_mode = p_mode;
	notify_property_list_changed();
	_queue_target_instances_update();
}

Decal::TargetMode Decal::get_target_mode() const {
	return target_mode;
}

void Decal::set_target_nodes(const TypedArray<NodePath> &p_nodes) {
	target_nodes = p_nodes;
	_queue_target_instances_update();
}

TypedArray<NodePath> Decal::get_target_nodes() const {
	return target_nodes;
}

void Decal::set_target_include_children(bool p_include) {
	if (target_include_children == p_include) {
		return;
	}
	target_include_children = p_include;
	_queue_target_instances_update();
}

bool Decal::is_target_include_children() const {
	return target_include_children;
}

void Decal::_clear_tracked_target_nodes() {
	for (uint32_t i = 0; i < tracked_target_nodes.size(); i++) {
		Node *n = Object::cast_to<Node>(ObjectDB::get_instance(tracked_target_nodes[i]));
		if (!n) {
			continue;
		}
		const Callable tree_cb = callable_mp(this, &Decal::_on_tracked_target_tree_changed);
		if (n->is_connected(SNAME("child_entered_tree"), tree_cb)) {
			n->disconnect(SNAME("child_entered_tree"), tree_cb);
		}
		if (n->is_connected(SNAME("child_exiting_tree"), tree_cb)) {
			n->disconnect(SNAME("child_exiting_tree"), tree_cb);
		}
		const Callable exit_cb = callable_mp(this, &Decal::_on_tracked_target_exiting);
		if (n->is_connected(SNAME("tree_exiting"), exit_cb)) {
			n->disconnect(SNAME("tree_exiting"), exit_cb);
		}
	}
	tracked_target_nodes.clear();
}

void Decal::_queue_target_instances_update() {
	if (!is_inside_tree()) {
		_clear_tracked_target_nodes();
		if (decal.is_valid()) {
			RS::get_singleton()->decal_set_target_instances(decal, target_mode != TARGET_ALL, Vector<RID>());
		}
		return;
	}
	if (target_update_queued) {
		return;
	}
	target_update_queued = true;
	callable_mp(this, &Decal::_update_target_instances).call_deferred();
}

void Decal::_on_tracked_target_tree_changed(Node *p_child) {
	if (p_child == this) {
		return;
	}
	_queue_target_instances_update();
}

void Decal::_on_tracked_target_exiting() {
	_queue_target_instances_update();
}

void Decal::_collect_target_visual_instances(Node *p_node, Vector<RID> &r_rids, LocalVector<ObjectID> &r_tracked) {
	if (!p_node || p_node == this) {
		return;
	}

	const ObjectID oid = p_node->get_instance_id();
	bool already_tracked = false;
	for (uint32_t i = 0; i < r_tracked.size(); i++) {
		if (r_tracked[i] == oid) {
			already_tracked = true;
			break;
		}
	}
	if (!already_tracked) {
		r_tracked.push_back(oid);
		const Callable tree_cb = callable_mp(this, &Decal::_on_tracked_target_tree_changed);
		if (!p_node->is_connected(SNAME("child_entered_tree"), tree_cb)) {
			p_node->connect(SNAME("child_entered_tree"), tree_cb);
		}
		if (!p_node->is_connected(SNAME("child_exiting_tree"), tree_cb)) {
			p_node->connect(SNAME("child_exiting_tree"), tree_cb);
		}
		const Callable exit_cb = callable_mp(this, &Decal::_on_tracked_target_exiting);
		if (!p_node->is_connected(SNAME("tree_exiting"), exit_cb)) {
			p_node->connect(SNAME("tree_exiting"), exit_cb);
		}
	}

	if (VisualInstance3D *vi = Object::cast_to<VisualInstance3D>(p_node)) {
		const RID inst = vi->get_instance();
		if (inst.is_valid() && r_rids.size() < 31 && !r_rids.has(inst)) {
			r_rids.push_back(inst);
		}
	}

	if (target_include_children) {
		const int count = p_node->get_child_count(true);
		for (int i = 0; i < count; i++) {
			Node *child = p_node->get_child(i, true);
			if (child && child != this) {
				_collect_target_visual_instances(child, r_rids, r_tracked);
			}
		}
	}
}

void Decal::_update_target_instances() {
	target_update_queued = false;
	_clear_tracked_target_nodes();

	if (!is_inside_tree() || target_mode == TARGET_ALL) {
		RS::get_singleton()->decal_set_target_instances(decal, false, Vector<RID>());
		return;
	}

	Vector<RID> target_rids;
	if (target_mode == TARGET_PARENT) {
		if (Node *parent = get_parent()) {
			_collect_target_visual_instances(parent, target_rids, tracked_target_nodes);
		}
	} else if (target_mode == TARGET_NODES) {
		for (int i = 0; i < target_nodes.size(); i++) {
			const NodePath path = target_nodes[i];
			if (path.is_empty()) {
				continue;
			}
			Node *target = get_node_or_null(path);
			if (target && target != this) {
				_collect_target_visual_instances(target, target_rids, tracked_target_nodes);
			}
		}
	}

	RS::get_singleton()->decal_set_target_instances(decal, true, target_rids);
}

void Decal::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_PARENTED:
		case NOTIFICATION_UNPARENTED: {
			if (target_mode != TARGET_ALL) {
				_queue_target_instances_update();
			}
		} break;
		case NOTIFICATION_EXIT_TREE: {
			target_update_queued = false;
			_clear_tracked_target_nodes();
		} break;
	}
}

Dictionary Decal::compose_albedo_mask_image(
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
		float p_stripe_duty) {
	return DecalComposer::compose_albedo_mask_image(
			p_res, p_albedo_src, p_tint, p_opacity, p_uv_scale, p_uv_offset, p_uv_rot_deg,
			p_flip_u, p_flip_v, p_tile, p_mask_mode, p_mask_src, p_mask_channel, p_mask_invert,
			p_mask_radius, p_mask_corner_radius, p_mask_softness, p_mask_threshold,
			p_mask_noise_amount, p_noise_img, p_stripe_count, p_stripe_angle_deg, p_stripe_duty);
}

Ref<Image> Decal::height_buffer_to_normal_image(
		const PackedFloat32Array &p_height,
		int p_res,
		float p_strength,
		int p_blur_radius,
		bool p_invert_height) {
	return DecalComposer::height_buffer_to_normal_image(p_height, p_res, p_strength, p_blur_radius, p_invert_height);
}

Ref<Image> Decal::compose_custom_normal_image(
		const Ref<Image> &p_norm_src,
		int p_res,
		const Vector2 &p_uv_scale,
		const Vector2 &p_uv_offset,
		float p_uv_rot_deg,
		bool p_flip_u,
		bool p_flip_v,
		bool p_tile,
		float p_strength,
		bool p_invert_y) {
	return DecalComposer::compose_custom_normal_image(
			p_norm_src, p_res, p_uv_scale, p_uv_offset, p_uv_rot_deg, p_flip_u, p_flip_v, p_tile, p_strength, p_invert_y);
}

Ref<Image> Decal::compose_orm_image(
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
		bool p_auto_metal) {
	return DecalComposer::compose_orm_image(
			p_res, p_orm_src, p_ao_src, p_rough_src, p_metal_src, p_luma_buf,
			p_uv_scale, p_uv_offset, p_uv_rot_deg, p_flip_u, p_flip_v, p_tile,
			p_ao, p_roughness, p_metallic, p_auto_rough, p_invert_auto_rough, p_rough_min, p_rough_max, p_auto_metal);
}

Ref<Image> Decal::compose_emission_image(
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
		bool p_tile) {
	return DecalComposer::compose_emission_image(
			p_res, p_emit_src, p_albedo_img, p_mask_buf, p_emit_color,
			p_uv_scale, p_uv_offset, p_uv_rot_deg, p_flip_u, p_flip_v, p_tile);
}

AABB Decal::get_aabb() const {
	AABB aabb;
	aabb.position = -size / 2;
	aabb.size = size;
	return aabb;
}

void Decal::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == "sorting_offset") {
		p_property.usage = PROPERTY_USAGE_DEFAULT;
	} else if (p_property.name == "target_nodes" && target_mode != TARGET_NODES) {
		p_property.usage = PROPERTY_USAGE_NONE;
	} else if (p_property.name == "target_include_children" && target_mode == TARGET_ALL) {
		p_property.usage = PROPERTY_USAGE_NONE;
	}
}

PackedStringArray Decal::get_configuration_warnings() const {
	PackedStringArray warnings = VisualInstance3D::get_configuration_warnings();

	if (OS::get_singleton()->get_current_rendering_method() == "dummy") {
		warnings.push_back(RTR("Decals are not available when using the dummy renderer."));
		return warnings;
	}

	if (textures[TEXTURE_ALBEDO].is_null() && textures[TEXTURE_NORMAL].is_null() && textures[TEXTURE_ORM].is_null() && textures[TEXTURE_EMISSION].is_null()) {
		warnings.push_back(RTR("The decal has no textures loaded into any of its texture properties, and will therefore not be visible."));
	}

	if ((textures[TEXTURE_NORMAL].is_valid() || textures[TEXTURE_ORM].is_valid()) && textures[TEXTURE_ALBEDO].is_null()) {
		warnings.push_back(RTR("The decal has a Normal and/or ORM texture, but no Albedo texture is set.\nAn Albedo texture with an alpha channel is required to blend the normal/ORM maps onto the underlying surface.\nIf you don't want the Albedo texture to be visible, set Albedo Mix to 0."));
	}

	if (cull_mask == 0) {
		warnings.push_back(RTR("The decal's Cull Mask has no bits enabled, which means the decal will not paint objects on any layer.\nTo resolve this, enable at least one bit in the Cull Mask property."));
	}

	return warnings;
}

void Decal::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_size", "size"), &Decal::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &Decal::get_size);

	ClassDB::bind_method(D_METHOD("set_texture", "type", "texture"), &Decal::set_texture);
	ClassDB::bind_method(D_METHOD("get_texture", "type"), &Decal::get_texture);

	ClassDB::bind_method(D_METHOD("set_emission_energy", "energy"), &Decal::set_emission_energy);
	ClassDB::bind_method(D_METHOD("get_emission_energy"), &Decal::get_emission_energy);

	ClassDB::bind_method(D_METHOD("set_albedo_mix", "energy"), &Decal::set_albedo_mix);
	ClassDB::bind_method(D_METHOD("get_albedo_mix"), &Decal::get_albedo_mix);

	ClassDB::bind_method(D_METHOD("set_modulate", "color"), &Decal::set_modulate);
	ClassDB::bind_method(D_METHOD("get_modulate"), &Decal::get_modulate);

	ClassDB::bind_method(D_METHOD("set_upper_fade", "fade"), &Decal::set_upper_fade);
	ClassDB::bind_method(D_METHOD("get_upper_fade"), &Decal::get_upper_fade);

	ClassDB::bind_method(D_METHOD("set_lower_fade", "fade"), &Decal::set_lower_fade);
	ClassDB::bind_method(D_METHOD("get_lower_fade"), &Decal::get_lower_fade);

	ClassDB::bind_method(D_METHOD("set_normal_fade", "fade"), &Decal::set_normal_fade);
	ClassDB::bind_method(D_METHOD("get_normal_fade"), &Decal::get_normal_fade);

	ClassDB::bind_method(D_METHOD("set_enable_distance_fade", "enable"), &Decal::set_enable_distance_fade);
	ClassDB::bind_method(D_METHOD("is_distance_fade_enabled"), &Decal::is_distance_fade_enabled);

	ClassDB::bind_method(D_METHOD("set_distance_fade_begin", "distance"), &Decal::set_distance_fade_begin);
	ClassDB::bind_method(D_METHOD("get_distance_fade_begin"), &Decal::get_distance_fade_begin);

	ClassDB::bind_method(D_METHOD("set_distance_fade_length", "distance"), &Decal::set_distance_fade_length);
	ClassDB::bind_method(D_METHOD("get_distance_fade_length"), &Decal::get_distance_fade_length);

	ClassDB::bind_method(D_METHOD("set_cull_mask", "mask"), &Decal::set_cull_mask);
	ClassDB::bind_method(D_METHOD("get_cull_mask"), &Decal::get_cull_mask);

	ClassDB::bind_method(D_METHOD("set_ao_blend_mode", "mode"), &Decal::set_ao_blend_mode);
	ClassDB::bind_method(D_METHOD("get_ao_blend_mode"), &Decal::get_ao_blend_mode);

	ClassDB::bind_method(D_METHOD("set_roughness_blend_mode", "mode"), &Decal::set_roughness_blend_mode);
	ClassDB::bind_method(D_METHOD("get_roughness_blend_mode"), &Decal::get_roughness_blend_mode);

	ClassDB::bind_method(D_METHOD("set_metallic_blend_mode", "mode"), &Decal::set_metallic_blend_mode);
	ClassDB::bind_method(D_METHOD("get_metallic_blend_mode"), &Decal::get_metallic_blend_mode);

	ClassDB::bind_method(D_METHOD("set_target_mode", "mode"), &Decal::set_target_mode);
	ClassDB::bind_method(D_METHOD("get_target_mode"), &Decal::get_target_mode);

	ClassDB::bind_method(D_METHOD("set_target_nodes", "nodes"), &Decal::set_target_nodes);
	ClassDB::bind_method(D_METHOD("get_target_nodes"), &Decal::get_target_nodes);

	ClassDB::bind_method(D_METHOD("set_target_include_children", "include"), &Decal::set_target_include_children);
	ClassDB::bind_method(D_METHOD("is_target_include_children"), &Decal::is_target_include_children);

	ClassDB::bind_static_method("Decal", D_METHOD("compose_albedo_mask_image", "res", "albedo_src", "tint", "opacity", "uv_scale", "uv_offset", "uv_rot_deg", "flip_u", "flip_v", "tile", "mask_mode", "mask_src", "mask_channel", "mask_invert", "mask_radius", "mask_corner_radius", "mask_softness", "mask_threshold", "mask_noise_amount", "noise_img", "stripe_count", "stripe_angle_deg", "stripe_duty"), &Decal::compose_albedo_mask_image);
	ClassDB::bind_static_method("Decal", D_METHOD("height_buffer_to_normal_image", "height", "res", "strength", "blur_radius", "invert_height"), &Decal::height_buffer_to_normal_image);
	ClassDB::bind_static_method("Decal", D_METHOD("compose_custom_normal_image", "norm_src", "res", "uv_scale", "uv_offset", "uv_rot_deg", "flip_u", "flip_v", "tile", "strength", "invert_y"), &Decal::compose_custom_normal_image);
	ClassDB::bind_static_method("Decal", D_METHOD("compose_orm_image", "res", "orm_src", "ao_src", "rough_src", "metal_src", "luma_buf", "uv_scale", "uv_offset", "uv_rot_deg", "flip_u", "flip_v", "tile", "ao", "roughness", "metallic", "auto_rough", "invert_auto_rough", "rough_min", "rough_max", "auto_metal"), &Decal::compose_orm_image);
	ClassDB::bind_static_method("Decal", D_METHOD("compose_emission_image", "res", "emit_src", "albedo_img", "mask_buf", "emit_color", "uv_scale", "uv_offset", "uv_rot_deg", "flip_u", "flip_v", "tile"), &Decal::compose_emission_image);

	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "size", PROPERTY_HINT_RANGE, "0,1024,0.001,or_greater,suffix:m"), "set_size", "get_size");

	ADD_GROUP("Textures", "texture_");
	// Only allow texture types that display correctly.
	const String texture_hint = "Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture,-StreamedTexture2D";
	ADD_PROPERTYI(PropertyInfo(Variant::OBJECT, "texture_albedo", PROPERTY_HINT_RESOURCE_TYPE, texture_hint), "set_texture", "get_texture", TEXTURE_ALBEDO);
	ADD_PROPERTYI(PropertyInfo(Variant::OBJECT, "texture_normal", PROPERTY_HINT_RESOURCE_TYPE, texture_hint), "set_texture", "get_texture", TEXTURE_NORMAL);
	ADD_PROPERTYI(PropertyInfo(Variant::OBJECT, "texture_orm", PROPERTY_HINT_RESOURCE_TYPE, texture_hint), "set_texture", "get_texture", TEXTURE_ORM);
	ADD_PROPERTYI(PropertyInfo(Variant::OBJECT, "texture_emission", PROPERTY_HINT_RESOURCE_TYPE, texture_hint), "set_texture", "get_texture", TEXTURE_EMISSION);

	ADD_GROUP("Parameters", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "emission_energy", PROPERTY_HINT_RANGE, "0,16,0.01,or_greater"), "set_emission_energy", "get_emission_energy");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "modulate"), "set_modulate", "get_modulate");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "albedo_mix", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_albedo_mix", "get_albedo_mix");
	// A Normal Fade of 1.0 causes the decal to be invisible even if fully perpendicular to a surface.
	// Due to this, limit Normal Fade to 0.999.
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "normal_fade", PROPERTY_HINT_RANGE, "0,0.999,0.001"), "set_normal_fade", "get_normal_fade");

	ADD_GROUP("Vertical Fade", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "upper_fade", PROPERTY_HINT_EXP_EASING, "attenuation"), "set_upper_fade", "get_upper_fade");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "lower_fade", PROPERTY_HINT_EXP_EASING, "attenuation"), "set_lower_fade", "get_lower_fade");

	ADD_GROUP("Distance Fade", "distance_fade_");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "distance_fade_enabled", PROPERTY_HINT_GROUP_ENABLE), "set_enable_distance_fade", "is_distance_fade_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "distance_fade_begin", PROPERTY_HINT_RANGE, "0.0,4096.0,0.01,or_greater,suffix:m"), "set_distance_fade_begin", "get_distance_fade_begin");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "distance_fade_length", PROPERTY_HINT_RANGE, "0.0,4096.0,0.01,or_greater,suffix:m"), "set_distance_fade_length", "get_distance_fade_length");

	ADD_GROUP("Cull Mask", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "cull_mask", PROPERTY_HINT_LAYERS_3D_RENDER), "set_cull_mask", "get_cull_mask");

	ADD_GROUP("ORM Blend Modes", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "ao_blend_mode", PROPERTY_HINT_ENUM, "Mix,Add,Multiply,Subtract"), "set_ao_blend_mode", "get_ao_blend_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "roughness_blend_mode", PROPERTY_HINT_ENUM, "Mix,Add,Multiply,Subtract"), "set_roughness_blend_mode", "get_roughness_blend_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "metallic_blend_mode", PROPERTY_HINT_ENUM, "Mix,Add,Multiply,Subtract"), "set_metallic_blend_mode", "get_metallic_blend_mode");

	ADD_GROUP("Target Filtering", "target_");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "target_mode", PROPERTY_HINT_ENUM, "All,Parent Only,Selected Nodes"), "set_target_mode", "get_target_mode");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "target_nodes", PROPERTY_HINT_ARRAY_TYPE, "NodePath"), "set_target_nodes", "get_target_nodes");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "target_include_children"), "set_target_include_children", "is_target_include_children");

	BIND_ENUM_CONSTANT(TEXTURE_ALBEDO);
	BIND_ENUM_CONSTANT(TEXTURE_NORMAL);
	BIND_ENUM_CONSTANT(TEXTURE_ORM);
	BIND_ENUM_CONSTANT(TEXTURE_EMISSION);
	BIND_ENUM_CONSTANT(TEXTURE_MAX);

	BIND_ENUM_CONSTANT(ORM_BLEND_MIX);
	BIND_ENUM_CONSTANT(ORM_BLEND_ADD);
	BIND_ENUM_CONSTANT(ORM_BLEND_MULTIPLY);
	BIND_ENUM_CONSTANT(ORM_BLEND_SUBTRACT);

	BIND_ENUM_CONSTANT(TARGET_ALL);
	BIND_ENUM_CONSTANT(TARGET_PARENT);
	BIND_ENUM_CONSTANT(TARGET_NODES);
}

#ifndef DISABLE_DEPRECATED
bool Decal::_set(const StringName &p_name, const Variant &p_value) {
	if (p_name == "extents") { // Compatibility with Godot 3.x.
		set_size((Vector3)p_value * 2);
		return true;
	}
	return false;
}

bool Decal::_get(const StringName &p_name, Variant &r_property) const {
	if (p_name == "extents") { // Compatibility with Godot 3.x.
		r_property = size / 2;
		return true;
	}
	return false;
}
#endif // DISABLE_DEPRECATED

Decal::Decal() {
	decal = RenderingServer::get_singleton()->decal_create();
	RS::get_singleton()->instance_set_base(get_instance(), decal);
}

Decal::~Decal() {
	ERR_FAIL_NULL(RenderingServer::get_singleton());
	RS::get_singleton()->free_rid(decal);
}

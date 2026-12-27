/**************************************************************************/
/*  decal_composer.h                                                      */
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
#include "core/math/color.h"
#include "core/math/vector2.h"
#include "core/variant/dictionary.h"
#include "core/variant/variant.h"

namespace DecalComposer {

Dictionary compose_albedo_mask_image(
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

Ref<Image> height_buffer_to_normal_image(
		const PackedFloat32Array &p_height,
		int p_res,
		float p_strength,
		int p_blur_radius,
		bool p_invert_height);

Ref<Image> compose_custom_normal_image(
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

Ref<Image> compose_orm_image(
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

Ref<Image> compose_emission_image(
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

} // namespace DecalComposer

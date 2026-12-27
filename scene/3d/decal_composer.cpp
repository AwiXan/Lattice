/**************************************************************************/
/*  decal_composer.cpp                                                    */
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

#include "decal_composer.h"

#include "core/math/math_funcs.h"
#include "core/templates/local_vector.h"

namespace DecalComposer {

enum MaskMode {
	MASK_NONE = 0,
	MASK_CUSTOM_TEXTURE = 1,
	MASK_CIRCLE = 2,
	MASK_ROUNDED_RECT = 3,
	MASK_HEXAGON = 4,
	MASK_GRUNGE = 5,
	MASK_EDGE_FADE = 6,
	MASK_STRIPES = 7,
	MASK_CUSTOM_PLUS_GRUNGE = 8,
};

enum MaskChannel {
	MASK_CH_AUTO = 0,
	MASK_CH_ALPHA = 1,
	MASK_CH_LUMA = 2,
	MASK_CH_RED = 3,
};

struct RgbaBuffer {
	const uint8_t *ptr = nullptr;
	int w = 0;
	int h = 0;
	PackedByteArray owned;

	bool is_valid() const { return ptr != nullptr && w > 0 && h > 0; }
};

static _FORCE_INLINE_ uint8_t to_u8(float p_v) {
	if (p_v <= 0.0f) {
		return 0;
	}
	if (p_v >= 1.0f) {
		return 255;
	}
	return uint8_t(p_v * 255.0f + 0.5f);
}

static _FORCE_INLINE_ float dc_smoothstep(float p_edge0, float p_edge1, float p_x) {
	if (Math::abs(p_edge1 - p_edge0) < 1e-6f) {
		return (p_x >= p_edge1) ? 1.0f : 0.0f;
	}
	const float t = CLAMP((p_x - p_edge0) / (p_edge1 - p_edge0), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

static _FORCE_INLINE_ float sd_rounded_box(float p_x, float p_y, float p_half_size, float p_corner_radius) {
	const float cr = CLAMP(p_corner_radius, 0.0f, p_half_size);
	const float qx = Math::abs(p_x) - p_half_size + cr;
	const float qy = Math::abs(p_y) - p_half_size + cr;
	const float ox = MAX(qx, 0.0f);
	const float oy = MAX(qy, 0.0f);
	const float out_len = std::sqrt(ox * ox + oy * oy);
	const float in_d = MIN(MAX(qx, qy), 0.0f);
	return out_len + in_d - cr;
}

static _FORCE_INLINE_ float sd_hexagon(float p_x_in, float p_y_in, float p_r) {
	constexpr float KX = -0.866025404f;
	constexpr float KY = 0.5f;
	constexpr float KZ = 0.577350269f;
	float px = Math::abs(p_x_in);
	float py = Math::abs(p_y_in);
	const float dot_k = MIN(KX * px + KY * py, 0.0f);
	px -= 2.0f * dot_k * KX;
	py -= 2.0f * dot_k * KY;
	px -= CLAMP(px, -KZ * p_r, KZ * p_r);
	py -= p_r;
	return std::sqrt(px * px + py * py) * (py < 0.0f ? -1.0f : 1.0f);
}

static _FORCE_INLINE_ void transform_uv(
		float p_u, float p_v,
		float p_inv_sx, float p_inv_sy,
		float p_ox, float p_oy,
		float p_cos_r, float p_sin_r,
		bool p_flip_u, bool p_flip_v,
		float &r_su, float &r_sv) {
	const float px = p_u - 0.5f;
	const float py = p_v - 0.5f;
	const float rx = (px * p_cos_r - py * p_sin_r) * p_inv_sx;
	const float ry = (px * p_sin_r + py * p_cos_r) * p_inv_sy;
	float su = rx + 0.5f + p_ox;
	float sv = ry + 0.5f + p_oy;
	if (p_flip_u) {
		su = 1.0f - su;
	}
	if (p_flip_v) {
		sv = 1.0f - sv;
	}
	r_su = su;
	r_sv = sv;
}

static RgbaBuffer prepare_rgba8(const Ref<Image> &p_img) {
	RgbaBuffer buf;
	if (p_img.is_null() || p_img->is_empty()) {
		return buf;
	}
	if (p_img->get_format() == Image::FORMAT_RGBA8 && !p_img->is_compressed()) {
		buf.owned = p_img->get_data();
		buf.w = p_img->get_width();
		buf.h = p_img->get_height();
		if (buf.owned.size() >= buf.w * buf.h * 4) {
			buf.ptr = buf.owned.ptr();
		}
		return buf;
	}
	Ref<Image> copy = p_img->duplicate();
	if (copy.is_null()) {
		return buf;
	}
	if (copy->is_compressed()) {
		copy->decompress();
	}
	if (copy->get_format() != Image::FORMAT_RGBA8) {
		copy->convert(Image::FORMAT_RGBA8);
	}
	buf.owned = copy->get_data();
	buf.w = copy->get_width();
	buf.h = copy->get_height();
	if (buf.owned.size() >= buf.w * buf.h * 4) {
		buf.ptr = buf.owned.ptr();
	}
	return buf;
}

static _FORCE_INLINE_ void sample_rgba8(
		const RgbaBuffer &p_buf,
		float p_u, float p_v,
		bool p_tile,
		float &r_r, float &r_g, float &r_b, float &r_a) {
	if (!p_buf.is_valid()) {
		r_r = 1.0f;
		r_g = 1.0f;
		r_b = 1.0f;
		r_a = 1.0f;
		return;
	}
	float su = p_u;
	float sv = p_v;
	if (p_tile) {
		su = Math::fposmod(su, 1.0f);
		sv = Math::fposmod(sv, 1.0f);
	} else if (su < 0.0f || su > 1.0f || sv < 0.0f || sv > 1.0f) {
		r_r = 0.0f;
		r_g = 0.0f;
		r_b = 0.0f;
		r_a = 0.0f;
		return;
	}
	const float wm1 = float(p_buf.w - 1);
	const float hm1 = float(p_buf.h - 1);
	const float fx = CLAMP(su * wm1, 0.0f, wm1);
	const float fy = CLAMP(sv * hm1, 0.0f, hm1);
	const int x0 = int(fx);
	const int y0 = int(fy);
	const int x1 = MIN(x0 + 1, p_buf.w - 1);
	const int y1 = MIN(y0 + 1, p_buf.h - 1);
	const float tx = fx - float(x0);
	const float ty = fy - float(y0);
	const float itx = 1.0f - tx;
	const float ity = 1.0f - ty;

	const uint8_t *row0 = p_buf.ptr + (y0 * p_buf.w) * 4;
	const uint8_t *row1 = p_buf.ptr + (y1 * p_buf.w) * 4;
	const uint8_t *p00 = row0 + x0 * 4;
	const uint8_t *p10 = row0 + x1 * 4;
	const uint8_t *p01 = row1 + x0 * 4;
	const uint8_t *p11 = row1 + x1 * 4;

	constexpr float INV_255 = 1.0f / 255.0f;
	const float w00 = itx * ity * INV_255;
	const float w10 = tx * ity * INV_255;
	const float w01 = itx * ty * INV_255;
	const float w11 = tx * ty * INV_255;

	r_r = p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11;
	r_g = p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11;
	r_b = p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11;
	r_a = p00[3] * w00 + p10[3] * w10 + p01[3] * w01 + p11[3] * w11;
}

static int detect_mask_channel(const RgbaBuffer &p_buf) {
	if (!p_buf.is_valid()) {
		return MASK_CH_LUMA;
	}
	const int n = p_buf.w * p_buf.h;
	const int step = MAX(n / 1024, 1);
	for (int i = 0; i < n; i += step) {
		if (p_buf.ptr[i * 4 + 3] < 250) {
			return MASK_CH_ALPHA;
		}
	}
	return MASK_CH_LUMA;
}

static _FORCE_INLINE_ float sample_custom_mask(const RgbaBuffer &p_buf, float p_u, float p_v, int p_channel) {
	if (!p_buf.is_valid()) {
		return 1.0f;
	}
	float r, g, b, a;
	sample_rgba8(p_buf, p_u, p_v, false, r, g, b, a);
	switch (p_channel) {
		case MASK_CH_ALPHA:
			return a;
		case MASK_CH_RED:
			return r;
		default:
			return r * 0.2126f + g * 0.7152f + b * 0.0722f;
	}
}

static _FORCE_INLINE_ float sample_noise_luma(const RgbaBuffer &p_noise, float p_u, float p_v) {
	if (!p_noise.is_valid()) {
		return 0.5f;
	}
	float r, g, b, a;
	sample_rgba8(p_noise, p_u, p_v, true, r, g, b, a);
	return r;
}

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
		float p_stripe_duty) {
	const int res = CLAMP(p_res, 16, 2048);
	const int pixel_count = res * res;

	const float uv_rot_rad = Math::deg_to_rad(p_uv_rot_deg);
	const float cos_r = std::cos(-uv_rot_rad);
	const float sin_r = std::sin(-uv_rot_rad);
	const float inv_sx = 1.0f / (Math::abs(p_uv_scale.x) > 0.0001f ? p_uv_scale.x : 0.0001f);
	const float inv_sy = 1.0f / (Math::abs(p_uv_scale.y) > 0.0001f ? p_uv_scale.y : 0.0001f);
	const float ox = p_uv_offset.x;
	const float oy = p_uv_offset.y;

	const float opacity = CLAMP(p_opacity, 0.0f, 1.0f);
	const float mask_softness = MAX(p_mask_softness, 0.0001f);
	const float mask_threshold = CLAMP(p_mask_threshold, 0.0f, 1.0f);
	const float mask_noise_amount = CLAMP(p_mask_noise_amount, 0.0f, 1.0f);
	const int stripe_count = MAX(p_stripe_count, 1);
	const float stripe_angle_rad = Math::deg_to_rad(p_stripe_angle_deg);
	const float cos_s = std::cos(stripe_angle_rad);
	const float sin_s = std::sin(stripe_angle_rad);
	const float stripe_duty = CLAMP(p_stripe_duty, 0.01f, 0.99f);
	const float half_duty = stripe_duty * 0.5f;

	const RgbaBuffer albedo_buf = prepare_rgba8(p_albedo_src);
	const bool uses_custom_mask = (p_mask_mode == MASK_CUSTOM_TEXTURE || p_mask_mode == MASK_CUSTOM_PLUS_GRUNGE);
	const RgbaBuffer mask_src_buf = uses_custom_mask ? prepare_rgba8(p_mask_src) : RgbaBuffer();
	const int effective_ch = (mask_src_buf.is_valid() && p_mask_channel == MASK_CH_AUTO) ? detect_mask_channel(mask_src_buf) : p_mask_channel;
	const bool has_noise = (p_mask_mode == MASK_GRUNGE || p_mask_mode == MASK_CUSTOM_PLUS_GRUNGE || mask_noise_amount > 0.001f);
	const RgbaBuffer noise_buf = has_noise ? prepare_rgba8(p_noise_img) : RgbaBuffer();

	PackedByteArray out_bytes;
	out_bytes.resize(pixel_count * 4);
	uint8_t *out_w = out_bytes.ptrw();

	PackedFloat32Array luma_buf;
	luma_buf.resize(pixel_count);
	float *luma_w = luma_buf.ptrw();

	PackedFloat32Array mask_buf;
	mask_buf.resize(pixel_count);
	float *mask_w = mask_buf.ptrw();

	const float inv_res = 1.0f / float(res);
	const float tint_r = p_tint.r;
	const float tint_g = p_tint.g;
	const float tint_b = p_tint.b;
	const float alpha_mul = opacity * p_tint.a;

	for (int y = 0; y < res; y++) {
		const float v = (float(y) + 0.5f) * inv_res;
		const float cy = v - 0.5f;
		const int row_off = y * res;
		for (int x = 0; x < res; x++) {
			const float u = (float(x) + 0.5f) * inv_res;
			const float cx = u - 0.5f;
			const int idx = row_off + x;

			float sr = 1.0f, sg = 1.0f, sb = 1.0f, sa = 1.0f;
			if (albedo_buf.is_valid()) {
				float su, sv;
				transform_uv(u, v, inv_sx, inv_sy, ox, oy, cos_r, sin_r, p_flip_u, p_flip_v, su, sv);
				sample_rgba8(albedo_buf, su, sv, p_tile, sr, sg, sb, sa);
			}

			const float dr = sr * tint_r;
			const float dg = sg * tint_g;
			const float db = sb * tint_b;
			luma_w[idx] = dr * 0.2126f + dg * 0.7152f + db * 0.0722f;

			float m = 1.0f;
			switch (p_mask_mode) {
				case MASK_NONE:
					m = 1.0f;
					break;
				case MASK_CUSTOM_TEXTURE:
					m = sample_custom_mask(mask_src_buf, u, v, effective_ch);
					break;
				case MASK_CIRCLE: {
					const float d = std::sqrt(cx * cx + cy * cy) - p_mask_radius;
					m = 1.0f - dc_smoothstep(-mask_softness, mask_softness, d);
				} break;
				case MASK_ROUNDED_RECT: {
					const float d = sd_rounded_box(cx, cy, MAX(p_mask_radius, 0.02f), p_mask_corner_radius);
					m = 1.0f - dc_smoothstep(-mask_softness, mask_softness, d);
				} break;
				case MASK_HEXAGON: {
					const float d = sd_hexagon(cx, cy, CLAMP(p_mask_radius, 0.01f, 0.5f));
					m = 1.0f - dc_smoothstep(-mask_softness, mask_softness, d);
				} break;
				case MASK_GRUNGE: {
					const float n_val = sample_noise_luma(noise_buf, u, v);
					m = dc_smoothstep(mask_threshold - mask_softness, mask_threshold + mask_softness, n_val);
				} break;
				case MASK_EDGE_FADE: {
					const float edge_dist = MIN(MIN(u, 1.0f - u), MIN(v, 1.0f - v));
					m = dc_smoothstep(0.0f, MAX(mask_softness * 2.0f, 0.001f), edge_dist);
				} break;
				case MASK_STRIPES: {
					const float rot_coord = cx * cos_s + cy * sin_s;
					const float phase = Math::fposmod(rot_coord * float(stripe_count) + 100.0f, 1.0f);
					const float dist_center = Math::abs(phase - 0.5f);
					m = 1.0f - dc_smoothstep(half_duty - mask_softness, half_duty + mask_softness, dist_center);
				} break;
				case MASK_CUSTOM_PLUS_GRUNGE: {
					const float base_m = sample_custom_mask(mask_src_buf, u, v, effective_ch);
					const float gn = sample_noise_luma(noise_buf, u, v);
					const float erosion = CLAMP(base_m - gn * (mask_threshold * 0.9f + 0.1f), 0.0f, 1.0f);
					m = dc_smoothstep(0.0f, MAX(mask_softness, 0.001f), erosion);
				} break;
				default:
					m = 1.0f;
					break;
			}

			if (mask_noise_amount > 0.001f && p_mask_mode != MASK_GRUNGE && p_mask_mode != MASK_CUSTOM_PLUS_GRUNGE && noise_buf.is_valid()) {
				const float wear = sample_noise_luma(noise_buf, u, v);
				const float wear_cut = CLAMP(wear * mask_noise_amount * 1.35f, 0.0f, 1.0f);
				m = CLAMP(m - wear_cut * (1.0f - m * 0.25f), 0.0f, 1.0f);
			}

			if (p_mask_invert) {
				m = 1.0f - m;
			}

			mask_w[idx] = m;

			const float final_a = CLAMP(sa * m * alpha_mul, 0.0f, 1.0f);
			uint8_t *dst = out_w + idx * 4;
			dst[0] = to_u8(dr);
			dst[1] = to_u8(dg);
			dst[2] = to_u8(db);
			dst[3] = to_u8(final_a);
		}
	}

	Dictionary ret;
	ret["image"] = Image::create_from_data(res, res, false, Image::FORMAT_RGBA8, out_bytes);
	ret["luma"] = luma_buf;
	ret["mask"] = mask_buf;
	return ret;
}

Ref<Image> height_buffer_to_normal_image(
		const PackedFloat32Array &p_height,
		int p_res,
		float p_strength,
		int p_blur_radius,
		bool p_invert_height) {
	const int res = CLAMP(p_res, 16, 2048);
	const int pixel_count = res * res;
	if (p_height.size() < pixel_count) {
		return Ref<Image>();
	}

	const float *h_ptr = p_height.ptr();
	LocalVector<float> buf_a;
	LocalVector<float> buf_b;
	const int blur_radius = CLAMP(p_blur_radius, 0, 4);

	if (blur_radius > 0) {
		buf_a.resize(pixel_count);
		buf_b.resize(pixel_count);
		memcpy(buf_a.ptr(), h_ptr, pixel_count * sizeof(float));

		float *src = buf_a.ptr();
		float *dst = buf_b.ptr();
		constexpr float INV_9 = 1.0f / 9.0f;
		for (int pass = 0; pass < blur_radius; pass++) {
			for (int y = 0; y < res; y++) {
				const int y0 = MAX(y - 1, 0) * res;
				const int y1 = y * res;
				const int y2 = MIN(y + 1, res - 1) * res;
				for (int x = 0; x < res; x++) {
					const int x0 = MAX(x - 1, 0);
					const int x2 = MIN(x + 1, res - 1);
					dst[y1 + x] = (src[y0 + x0] + src[y0 + x] + src[y0 + x2] +
										  src[y1 + x0] + src[y1 + x] + src[y1 + x2] +
										  src[y2 + x0] + src[y2 + x] + src[y2 + x2]) *
							INV_9;
				}
			}
			float *swap = src;
			src = dst;
			dst = swap;
		}
		h_ptr = src;
	}

	PackedByteArray out_bytes;
	out_bytes.resize(pixel_count * 3);
	uint8_t *out_w = out_bytes.ptrw();

	const float scale = p_strength * (p_invert_height ? -1.0f : 1.0f) * 0.5f;
	for (int y = 0; y < res; y++) {
		const int y0 = MAX(y - 1, 0) * res;
		const int y1 = y * res;
		const int y2 = MIN(y + 1, res - 1) * res;
		for (int x = 0; x < res; x++) {
			const int x0 = MAX(x - 1, 0);
			const int x2 = MIN(x + 1, res - 1);

			const float tl = h_ptr[y0 + x0];
			const float t = h_ptr[y0 + x];
			const float tr = h_ptr[y0 + x2];
			const float l = h_ptr[y1 + x0];
			const float r = h_ptr[y1 + x2];
			const float bl = h_ptr[y2 + x0];
			const float b = h_ptr[y2 + x];
			const float br = h_ptr[y2 + x2];

			const float dx = ((tr + 2.0f * r + br) - (tl + 2.0f * l + bl)) * scale;
			const float dy = ((bl + 2.0f * b + br) - (tl + 2.0f * t + tr)) * scale;
			const float nx = -dx;
			const float ny = dy;
			const float nz = 1.0f;
			const float inv_len = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);

			uint8_t *dst = out_w + (y1 + x) * 3;
			dst[0] = to_u8(nx * inv_len * 0.5f + 0.5f);
			dst[1] = to_u8(ny * inv_len * 0.5f + 0.5f);
			dst[2] = to_u8(nz * inv_len * 0.5f + 0.5f);
		}
	}

	return Image::create_from_data(res, res, false, Image::FORMAT_RGB8, out_bytes);
}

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
		bool p_invert_y) {
	const RgbaBuffer src_buf = prepare_rgba8(p_norm_src);
	if (!src_buf.is_valid()) {
		return Ref<Image>();
	}
	const int res = CLAMP(p_res, 16, 2048);
	const float uv_rot_rad = Math::deg_to_rad(p_uv_rot_deg);
	const float cos_r = std::cos(-uv_rot_rad);
	const float sin_r = std::sin(-uv_rot_rad);
	const float inv_sx = 1.0f / (Math::abs(p_uv_scale.x) > 0.0001f ? p_uv_scale.x : 0.0001f);
	const float inv_sy = 1.0f / (Math::abs(p_uv_scale.y) > 0.0001f ? p_uv_scale.y : 0.0001f);
	const float inv_sign = p_invert_y ? -1.0f : 1.0f;
	const float inv_res = 1.0f / float(res);

	PackedByteArray out_bytes;
	out_bytes.resize(res * res * 3);
	uint8_t *out_w = out_bytes.ptrw();

	for (int y = 0; y < res; y++) {
		const float v = (float(y) + 0.5f) * inv_res;
		const int row_off = y * res;
		for (int x = 0; x < res; x++) {
			const float u = (float(x) + 0.5f) * inv_res;
			float su, sv;
			transform_uv(u, v, inv_sx, inv_sy, p_uv_offset.x, p_uv_offset.y, cos_r, sin_r, p_flip_u, p_flip_v, su, sv);
			float r, g, b, a;
			sample_rgba8(src_buf, su, sv, p_tile, r, g, b, a);
			const float nx = (r * 2.0f - 1.0f) * p_strength * inv_sign;
			const float ny = (g * 2.0f - 1.0f) * p_strength * inv_sign;
			const float nz = MAX(b * 2.0f - 1.0f, 0.01f);
			const float inv_len = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
			uint8_t *dst = out_w + (row_off + x) * 3;
			dst[0] = to_u8(nx * inv_len * 0.5f + 0.5f);
			dst[1] = to_u8(ny * inv_len * 0.5f + 0.5f);
			dst[2] = to_u8(nz * inv_len * 0.5f + 0.5f);
		}
	}

	return Image::create_from_data(res, res, false, Image::FORMAT_RGB8, out_bytes);
}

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
		bool p_auto_metal) {
	const int res = CLAMP(p_res, 16, 2048);
	const int pixel_count = res * res;

	const RgbaBuffer orm_buf = prepare_rgba8(p_orm_src);
	const RgbaBuffer ao_buf = prepare_rgba8(p_ao_src);
	const RgbaBuffer rgh_buf = prepare_rgba8(p_rough_src);
	const RgbaBuffer met_buf = prepare_rgba8(p_metal_src);
	const float *luma_ptr = (p_luma_buf.size() >= pixel_count) ? p_luma_buf.ptr() : nullptr;

	const float uv_rot_rad = Math::deg_to_rad(p_uv_rot_deg);
	const float cos_r = std::cos(-uv_rot_rad);
	const float sin_r = std::sin(-uv_rot_rad);
	const float inv_sx = 1.0f / (Math::abs(p_uv_scale.x) > 0.0001f ? p_uv_scale.x : 0.0001f);
	const float inv_sy = 1.0f / (Math::abs(p_uv_scale.y) > 0.0001f ? p_uv_scale.y : 0.0001f);
	const float inv_res = 1.0f / float(res);

	PackedByteArray out_bytes;
	out_bytes.resize(pixel_count * 3);
	uint8_t *out_w = out_bytes.ptrw();

	for (int y = 0; y < res; y++) {
		const float v = (float(y) + 0.5f) * inv_res;
		const int row_off = y * res;
		for (int x = 0; x < res; x++) {
			const float u = (float(x) + 0.5f) * inv_res;
			const int idx = row_off + x;
			float su, sv;
			transform_uv(u, v, inv_sx, inv_sy, p_uv_offset.x, p_uv_offset.y, cos_r, sin_r, p_flip_u, p_flip_v, su, sv);
			const float luma = luma_ptr ? luma_ptr[idx] : 0.5f;

			float out_ao = p_ao;
			float out_rgh = p_roughness;
			float out_met = p_metallic;

			if (orm_buf.is_valid()) {
				float r, g, b, a;
				sample_rgba8(orm_buf, su, sv, p_tile, r, g, b, a);
				out_ao = r;
				out_rgh = g;
				out_met = b;
			}
			if (ao_buf.is_valid()) {
				float r, g, b, a;
				sample_rgba8(ao_buf, su, sv, p_tile, r, g, b, a);
				out_ao = r;
			}
			if (rgh_buf.is_valid()) {
				float r, g, b, a;
				sample_rgba8(rgh_buf, su, sv, p_tile, r, g, b, a);
				out_rgh = r;
			} else if (p_auto_rough) {
				const float t = CLAMP(p_invert_auto_rough ? (1.0f - luma) : luma, 0.0f, 1.0f);
				out_rgh = Math::lerp(p_rough_min, p_rough_max, t);
			}
			if (met_buf.is_valid()) {
				float r, g, b, a;
				sample_rgba8(met_buf, su, sv, p_tile, r, g, b, a);
				out_met = r;
			} else if (p_auto_metal) {
				out_met = dc_smoothstep(0.45f, 0.8f, luma) * p_metallic;
			}

			uint8_t *dst = out_w + idx * 3;
			dst[0] = to_u8(out_ao);
			dst[1] = to_u8(out_rgh);
			dst[2] = to_u8(out_met);
		}
	}

	return Image::create_from_data(res, res, false, Image::FORMAT_RGB8, out_bytes);
}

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
		bool p_tile) {
	const int res = CLAMP(p_res, 16, 2048);
	const int pixel_count = res * res;
	const float *mask_ptr = (p_mask_buf.size() >= pixel_count) ? p_mask_buf.ptr() : nullptr;

	PackedByteArray out_bytes;
	out_bytes.resize(pixel_count * 3);
	uint8_t *out_w = out_bytes.ptrw();

	const RgbaBuffer emit_buf = prepare_rgba8(p_emit_src);
	if (emit_buf.is_valid()) {
		const float uv_rot_rad = Math::deg_to_rad(p_uv_rot_deg);
		const float cos_r = std::cos(-uv_rot_rad);
		const float sin_r = std::sin(-uv_rot_rad);
		const float inv_sx = 1.0f / (Math::abs(p_uv_scale.x) > 0.0001f ? p_uv_scale.x : 0.0001f);
		const float inv_sy = 1.0f / (Math::abs(p_uv_scale.y) > 0.0001f ? p_uv_scale.y : 0.0001f);
		const float inv_res = 1.0f / float(res);

		for (int y = 0; y < res; y++) {
			const float v = (float(y) + 0.5f) * inv_res;
			const int row_off = y * res;
			for (int x = 0; x < res; x++) {
				const float u = (float(x) + 0.5f) * inv_res;
				const int idx = row_off + x;
				const float m = mask_ptr ? mask_ptr[idx] : 1.0f;
				float su, sv;
				transform_uv(u, v, inv_sx, inv_sy, p_uv_offset.x, p_uv_offset.y, cos_r, sin_r, p_flip_u, p_flip_v, su, sv);
				float r, g, b, a;
				sample_rgba8(emit_buf, su, sv, p_tile, r, g, b, a);
				uint8_t *dst = out_w + idx * 3;
				dst[0] = to_u8(r * p_emit_color.r * m);
				dst[1] = to_u8(g * p_emit_color.g * m);
				dst[2] = to_u8(b * p_emit_color.b * m);
			}
		}
	} else {
		const RgbaBuffer alb_buf = prepare_rgba8(p_albedo_img);
		if (alb_buf.is_valid() && alb_buf.w * alb_buf.h >= pixel_count) {
			constexpr float INV_255 = 1.0f / 255.0f;
			for (int i = 0; i < pixel_count; i++) {
				const float m = mask_ptr ? mask_ptr[i] : 1.0f;
				const uint8_t *src = alb_buf.ptr + i * 4;
				uint8_t *dst = out_w + i * 3;
				dst[0] = to_u8(src[0] * INV_255 * p_emit_color.r * m);
				dst[1] = to_u8(src[1] * INV_255 * p_emit_color.g * m);
				dst[2] = to_u8(src[2] * INV_255 * p_emit_color.b * m);
			}
		} else {
			out_bytes.fill(0);
		}
	}

	return Image::create_from_data(res, res, false, Image::FORMAT_RGB8, out_bytes);
}

} // namespace DecalComposer

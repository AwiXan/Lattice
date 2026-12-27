#include "audio_stream_dynamic_editor_plugin.h"

#include "core/io/resource_loader.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/object/message_queue.h"
#include "editor/docks/editor_dock_manager.h"
#include "editor/editor_string_names.h"
#include "editor/editor_undo_redo_manager.h"
#include "editor/inspector/editor_inspector.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "scene/audio/audio_stream_player.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/check_box.h"
#include "scene/gui/check_button.h"
#include "scene/gui/color_rect.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/graph_node.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/menu_button.h"
#include "scene/gui/option_button.h"
#include "scene/gui/panel_container.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/scroll_container.h"
#include "scene/gui/separator.h"
#include "scene/gui/slider.h"
#include "scene/gui/spin_box.h"
#include "scene/gui/split_container.h"
#include "scene/gui/text_edit.h"
#include "scene/gui/tree.h"
#include "scene/resources/audio_stream_wav.h"
#include "scene/resources/style_box_flat.h"
#include "servers/display/display_server.h"

#include <cmath>

// ---------------------------------------------------------------------------
// AudioStreamDynamicGraphEdit (Drag & Drop audio files from FileSystem)
// ---------------------------------------------------------------------------

static PackedStringArray _extract_audio_files_from_drag(const Variant &p_data) {
	PackedStringArray result;
	if (p_data.get_type() != Variant::DICTIONARY) {
		return result;
	}
	Dictionary d = p_data;
	if (String(d.get("type", "")) != "files") {
		return result;
	}
	PackedStringArray files = d.get("files", PackedStringArray());
	for (int i = 0; i < files.size(); i++) {
		String path = files[i];
		String ext = path.get_extension().to_lower();
		if (ext == "wav" || ext == "ogg" || ext == "mp3" || ext == "sample" || ext == "oggvorbisstr" || ext == "mp3str") {
			result.push_back(path);
		} else if (ext == "tres" || ext == "res") {
			if (ResourceLoader::get_resource_type(path).begins_with("AudioStream")) {
				result.push_back(path);
			}
		}
	}
	return result;
}

bool AudioStreamDynamicGraphEdit::can_drop_data(const Point2 &p_point, const Variant &p_data) const {
	if (!_extract_audio_files_from_drag(p_data).is_empty()) {
		return true;
	}
	return GraphEdit::can_drop_data(p_point, p_data);
}

void AudioStreamDynamicGraphEdit::drop_data(const Point2 &p_point, const Variant &p_data) {
	PackedStringArray audio_files = _extract_audio_files_from_drag(p_data);
	if (!audio_files.is_empty() && drop_files_callback.is_valid()) {
		const Vector2 graph_pos = (p_point + get_scroll_offset()) / MAX(get_zoom(), 0.01f);
		drop_files_callback.call(audio_files, graph_pos);
		return;
	}
	GraphEdit::drop_data(p_point, p_data);
}

// ---------------------------------------------------------------------------
// DynamicBlend1DPreview (thresholds + live parameter cursor)
// ---------------------------------------------------------------------------

void DynamicBlend1DPreview::_notification(int p_what) {
	if (p_what != NOTIFICATION_DRAW) {
		return;
	}
	const Size2 sz = get_size();
	draw_rect(Rect2(Vector2(), sz), Color(0.08f, 0.09f, 0.11f, 0.9f), true);
	draw_rect(Rect2(Vector2(), sz), Color(0.28f, 0.32f, 0.38f, 1.0f), false, 1.0f);

	if (blend_node.is_null()) {
		return;
	}
	const PackedFloat32Array thr = blend_node->get_thresholds();
	if (thr.is_empty()) {
		return;
	}
	float min_t = thr[0];
	float max_t = thr[thr.size() - 1];
	if (Math::is_equal_approx(min_t, max_t)) {
		max_t = min_t + 1.0f;
	}

	const float pad = 6.0f * EDSCALE;
	const float span_w = MAX(1.0f, sz.x - pad * 2.0f);
	for (int i = 0; i < thr.size(); i++) {
		const float norm = CLAMP((thr[i] - min_t) / (max_t - min_t), 0.0f, 1.0f);
		const float x = pad + norm * span_w;
		draw_line(Vector2(x, 3.0f), Vector2(x, sz.y - 3.0f), Color(0.25f, 0.85f, 0.90f, 0.85f), 2.0f);
	}

	if (has_live) {
		const float norm = CLAMP((live_value - min_t) / (max_t - min_t), 0.0f, 1.0f);
		const float x = pad + norm * span_w;
		draw_line(Vector2(x, 0.0f), Vector2(x, sz.y), Color(0.98f, 0.82f, 0.25f, 1.0f), 2.5f);
	}
}

// ---------------------------------------------------------------------------
// DynamicLevelMeter (Stereo L/R dB meter)
// ---------------------------------------------------------------------------

void DynamicLevelMeter::_notification(int p_what) {
	if (p_what != NOTIFICATION_DRAW) {
		return;
	}
	const Size2 sz = get_size();
	draw_rect(Rect2(Vector2(), sz), Color(0.07f, 0.08f, 0.10f, 1.0f), true);

	auto draw_bar = [&](float p_db, float p_y, float p_h, const String &p_label) {
		const float norm = CLAMP((p_db + 60.0f) / 60.0f, 0.0f, 1.0f);
		const float label_w = 22.0f * EDSCALE;
		const float bar_w = MAX(1.0f, sz.x - label_w - 6.0f * EDSCALE);
		draw_rect(Rect2(label_w, p_y, bar_w, p_h), Color(0.14f, 0.16f, 0.20f, 1.0f), true);
		Color bar_col = Color(0.25f, 0.85f, 0.45f, 1.0f);
		if (p_db > -3.0f) {
			bar_col = Color(0.95f, 0.30f, 0.30f, 1.0f);
		} else if (p_db > -12.0f) {
			bar_col = Color(0.95f, 0.78f, 0.25f, 1.0f);
		}
		draw_rect(Rect2(label_w, p_y, bar_w * norm, p_h), bar_col, true);

		Ref<Font> font = get_theme_font(SceneStringName(font), EditorStringName(EditorFonts));
		int font_size = get_theme_font_size(SceneStringName(font_size), EditorStringName(EditorFonts));
		if (font.is_valid()) {
			draw_string(font, Vector2(4.0f, p_y + p_h - 2.0f), p_label, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, Color(0.85f, 0.85f, 0.85f));
		}
	};

	const float half_h = (sz.y - 6.0f) * 0.5f;
	draw_bar(peak_l_db, 2.0f, half_h, "L");
	draw_bar(peak_r_db, 4.0f + half_h, half_h, "R");
}

void DynamicLevelMeter::set_peaks_linear(float p_l, float p_r, float p_delta) {
	const float target_l = p_l > 1e-6f ? CLAMP((float)Math::linear_to_db(p_l), -60.0f, 0.0f) : -60.0f;
	const float target_r = p_r > 1e-6f ? CLAMP((float)Math::linear_to_db(p_r), -60.0f, 0.0f) : -60.0f;
	const float decay = 36.0f * p_delta;
	peak_l_db = target_l >= peak_l_db ? target_l : MAX(-60.0f, peak_l_db - decay);
	peak_r_db = target_r >= peak_r_db ? target_r : MAX(-60.0f, peak_r_db - decay);
	queue_redraw();
}

// ---------------------------------------------------------------------------
// DynamicEQPreview (Interactive Equalizer curve & draggable dividers)
// ---------------------------------------------------------------------------

static constexpr float EQ_VIEW_MIN_HZ = 20.0f;
static constexpr float EQ_VIEW_MAX_HZ = 20000.0f;
static constexpr float EQ_VIEW_DB_RANGE = 24.0f;

float DynamicEQPreview::_freq_to_norm(float p_hz) {
	const float clamped = CLAMP(p_hz, EQ_VIEW_MIN_HZ, EQ_VIEW_MAX_HZ);
	return std::log(clamped / EQ_VIEW_MIN_HZ) / std::log(EQ_VIEW_MAX_HZ / EQ_VIEW_MIN_HZ);
}

float DynamicEQPreview::_norm_to_freq(float p_norm) {
	const float n = CLAMP(p_norm, 0.0f, 1.0f);
	return EQ_VIEW_MIN_HZ * std::pow(EQ_VIEW_MAX_HZ / EQ_VIEW_MIN_HZ, n);
}

float DynamicEQPreview::_db_to_y(float p_db, float p_top, float p_h) {
	const float n = 0.5f - (CLAMP(p_db, -EQ_VIEW_DB_RANGE, EQ_VIEW_DB_RANGE) / (2.0f * EQ_VIEW_DB_RANGE));
	return p_top + n * p_h;
}

float DynamicEQPreview::_y_to_db(float p_y, float p_top, float p_h) {
	const float n = CLAMP((p_y - p_top) / MAX(1.0f, p_h), 0.0f, 1.0f);
	return (0.5f - n) * (2.0f * EQ_VIEW_DB_RANGE);
}

float DynamicEQPreview::_eval_eq_response_db(const Ref<AudioStreamDynamicNodeEqualizer> &p_eq, float p_hz) {
	if (p_eq.is_null()) {
		return 0.0f;
	}
	constexpr float sr = 48000.0f;
	constexpr float tau = 6.28318530717958647692f;
	const int bc = CLAMP(p_eq->get_band_count(), 2, AudioStreamDynamicNodeEqualizer::MAX_EQ_BANDS);
	PackedFloat32Array divs = p_eq->get_divider_frequencies();
	if (divs.size() != bc - 1) {
		divs = AudioStreamDynamicNodeEqualizer::compute_default_dividers(bc);
	}

	const float w = tau * (CLAMP(p_hz, 20.0f, sr * 0.48f) / sr);
	const float cos_w = std::cos(w);
	const float sin_w = std::sin(w);
	const float cos_2w = std::cos(2.0f * w);
	const float sin_2w = std::sin(2.0f * w);

	float total_db = 0.0f;
	for (int b = 0; b < bc; b++) {
		const float gain_db = p_eq->get_band_gain_db(b);
		if (std::abs(gain_db) < 0.05f) {
			continue;
		}
		float freq = 1000.0f;
		float q = 0.70710678f;
		if (b == 0) {
			freq = CLAMP(divs[0], 30.0f, 18000.0f);
		} else if (b == bc - 1) {
			freq = CLAMP(divs[bc - 2], 30.0f, 18000.0f);
		} else {
			const float f_lo = CLAMP(divs[b - 1], 30.0f, 18000.0f);
			const float f_hi = CLAMP(MAX(divs[b], f_lo * 1.12f), 30.0f, 18000.0f);
			freq = std::sqrt(f_lo * f_hi);
			q = CLAMP(freq / MAX(1.0f, f_hi - f_lo), 0.35f, 8.0f);
		}

		const float A = std::pow(10.0f, gain_db / 40.0f);
		const float w0 = tau * (freq / sr);
		const float cw0 = std::cos(w0);
		const float sw0 = std::sin(w0);
		const float alpha = sw0 / (2.0f * q);

		float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a0 = 1.0f, a1 = 0.0f, a2 = 0.0f;
		if (b == 0) {
			const float two_sqA_a = 2.0f * std::sqrt(A) * alpha;
			b0 = A * ((A + 1.0f) - (A - 1.0f) * cw0 + two_sqA_a);
			b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw0);
			b2 = A * ((A + 1.0f) - (A - 1.0f) * cw0 - two_sqA_a);
			a0 = (A + 1.0f) + (A - 1.0f) * cw0 + two_sqA_a;
			a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cw0);
			a2 = (A + 1.0f) + (A - 1.0f) * cw0 - two_sqA_a;
		} else if (b == bc - 1) {
			const float two_sqA_a = 2.0f * std::sqrt(A) * alpha;
			b0 = A * ((A + 1.0f) + (A - 1.0f) * cw0 + two_sqA_a);
			b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw0);
			b2 = A * ((A + 1.0f) + (A - 1.0f) * cw0 - two_sqA_a);
			a0 = (A + 1.0f) - (A - 1.0f) * cw0 + two_sqA_a;
			a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw0);
			a2 = (A + 1.0f) - (A - 1.0f) * cw0 - two_sqA_a;
		} else {
			b0 = 1.0f + alpha * A;
			b1 = -2.0f * cw0;
			b2 = 1.0f - alpha * A;
			a0 = 1.0f + alpha / A;
			a1 = -2.0f * cw0;
			a2 = 1.0f - alpha / A;
		}

		const float num_re = b0 + b1 * cos_w + b2 * cos_2w;
		const float num_im = -b1 * sin_w - b2 * sin_2w;
		const float den_re = a0 + a1 * cos_w + a2 * cos_2w;
		const float den_im = -a1 * sin_w - a2 * sin_2w;
		const float mag2 = (num_re * num_re + num_im * num_im) / MAX(1e-12f, den_re * den_re + den_im * den_im);
		total_db += 10.0f * std::log10(MAX(1e-8f, mag2));
	}
	return CLAMP(total_db, -EQ_VIEW_DB_RANGE, EQ_VIEW_DB_RANGE);
}

void DynamicEQPreview::setup(const Ref<AudioStreamDynamicNodeEqualizer> &p_node, int p_node_id, const Callable &p_set_inline_cb, const Callable &p_commit_cb) {
	eq_node = p_node;
	eq_node_id = p_node_id;
	set_inline_cb = p_set_inline_cb;
	commit_cb = p_commit_cb;
	set_mouse_filter(MOUSE_FILTER_STOP);
	set_tooltip_text(TTR("Drag vertically to adjust band gain (dB). Drag vertical lines to move frequency dividers. Double-click band to reset to 0 dB."));
	queue_redraw();
}

void DynamicEQPreview::_notification(int p_what) {
	if (p_what != NOTIFICATION_DRAW) {
		return;
	}
	const Size2 sz = get_size();
	const float pad_top = 16.0f * EDSCALE;
	const float pad_bot = 14.0f * EDSCALE;
	const float plot_h = MAX(20.0f, sz.y - pad_top - pad_bot);
	const float y_zero = _db_to_y(0.0f, pad_top, plot_h);

	draw_rect(Rect2(Vector2(), sz), Color(0.07f, 0.08f, 0.11f, 1.0f), true);

	if (eq_node.is_null()) {
		return;
	}

	Ref<Font> font = get_theme_font(SceneStringName(font), EditorStringName(EditorFonts));
	const int font_size = MAX(8, Math::round(9 * EDSCALE));

	// Horizontal dB grid lines
	const float db_marks[] = { 12.0f, 0.0f, -12.0f };
	for (float db : db_marks) {
		const float y = _db_to_y(db, pad_top, plot_h);
		const Color gc = (db == 0.0f) ? Color(0.32f, 0.36f, 0.44f, 0.9f) : Color(0.20f, 0.23f, 0.28f, 0.55f);
		draw_line(Vector2(0.0f, y), Vector2(sz.x, y), gc, 1.0f);
	}

	// Vertical subtle freq grid labels
	const float freq_marks[] = { 50.0f, 200.0f, 1000.0f, 5000.0f, 15000.0f };
	const char *freq_labels[] = { "50", "200", "1k", "5k", "15k" };
	for (int i = 0; i < 5; i++) {
		const float x = _freq_to_norm(freq_marks[i]) * sz.x;
		draw_line(Vector2(x, pad_top), Vector2(x, pad_top + plot_h), Color(0.20f, 0.23f, 0.28f, 0.35f), 1.0f);
		if (font.is_valid()) {
			draw_string(font, Vector2(x + 2.0f, sz.y - 3.0f), freq_labels[i], HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, Color(0.55f, 0.60f, 0.68f, 0.85f));
		}
	}

	const int bc = CLAMP(eq_node->get_band_count(), 2, AudioStreamDynamicNodeEqualizer::MAX_EQ_BANDS);
	PackedFloat32Array divs = eq_node->get_divider_frequencies();
	if (divs.size() != bc - 1) {
		divs = AudioStreamDynamicNodeEqualizer::compute_default_dividers(bc);
	}

	// Band fill bars
	for (int b = 0; b < bc; b++) {
		const float x0 = (b == 0) ? 0.0f : _freq_to_norm(divs[b - 1]) * sz.x;
		const float x1 = (b == bc - 1) ? sz.x : _freq_to_norm(divs[b]) * sz.x;
		const float gain_db = eq_node->get_band_gain_db(b);
		const float y_g = _db_to_y(gain_db, pad_top, plot_h);
		const bool active_b = (drag_kind == DRAG_BAND && drag_idx == b) || (drag_kind == DRAG_NONE && hover_band == b);
		const Color fill_c = gain_db >= 0.0f
				? Color(0.25f, 0.82f, 0.65f, active_b ? 0.30f : 0.16f)
				: Color(0.92f, 0.42f, 0.48f, active_b ? 0.30f : 0.16f);
		if (std::abs(gain_db) > 0.05f) {
			const float top_y = MIN(y_g, y_zero);
			const float h_y = std::abs(y_g - y_zero);
			draw_rect(Rect2(x0 + 1.0f, top_y, MAX(1.0f, x1 - x0 - 2.0f), h_y), fill_c, true);
		} else if (active_b) {
			draw_rect(Rect2(x0 + 1.0f, pad_top, MAX(1.0f, x1 - x0 - 2.0f), plot_h), Color(1.0f, 1.0f, 1.0f, 0.06f), true);
		}
		// Band handle dot at center
		const float cx = (x0 + x1) * 0.5f;
		draw_circle(Vector2(cx, y_g), active_b ? 4.5f * EDSCALE : 3.2f * EDSCALE, active_b ? Color(1.0f, 0.96f, 0.65f) : Color(0.75f, 0.92f, 0.98f, 0.9f));
	}

	// Draggable frequency divider lines + top labels
	for (int i = 0; i < bc - 1; i++) {
		const float hz = divs[i];
		const float x = _freq_to_norm(hz) * sz.x;
		const bool active_d = (drag_kind == DRAG_DIVIDER && drag_idx == i) || (drag_kind == DRAG_NONE && hover_divider == i);
		const Color dc = active_d ? Color(1.0f, 0.84f, 0.28f, 1.0f) : Color(0.92f, 0.66f, 0.26f, 0.68f);
		draw_line(Vector2(x, pad_top - 4.0f * EDSCALE), Vector2(x, pad_top + plot_h), dc, active_d ? 2.0f : 1.0f);
		draw_rect(Rect2(x - 3.5f * EDSCALE, pad_top - 6.0f * EDSCALE, 7.0f * EDSCALE, 7.0f * EDSCALE), dc, true);
		if (font.is_valid()) {
			const String lbl = (hz >= 1000.0f) ? vformat("%.1fk", hz / 1000.0f) : vformat("%d", (int)Math::round(hz));
			draw_string(font, Vector2(x - 14.0f * EDSCALE, pad_top - 7.5f * EDSCALE), lbl, HORIZONTAL_ALIGNMENT_CENTER, 28.0f * EDSCALE, font_size, dc);
		}
	}

	// Composite RBJ frequency response curve
	const int samples = 96;
	PackedVector2Array curve_pts;
	curve_pts.resize(samples);
	for (int i = 0; i < samples; i++) {
		const float n = (float)i / (float)(samples - 1);
		const float hz = _norm_to_freq(n);
		const float resp_db = _eval_eq_response_db(eq_node, hz);
		curve_pts.write[i] = Vector2(n * sz.x, _db_to_y(resp_db, pad_top, plot_h));
	}
	draw_polyline(curve_pts, Color(0.32f, 0.94f, 0.92f, 0.98f), 2.0f * EDSCALE, true);
	draw_rect(Rect2(Vector2(), sz), Color(0.30f, 0.34f, 0.42f, 0.85f), false, 1.0f);
}

void DynamicEQPreview::gui_input(const Ref<InputEvent> &p_event) {
	if (eq_node.is_null()) {
		return;
	}
	const Size2 sz = get_size();
	const float pad_top = 16.0f * EDSCALE;
	const float pad_bot = 14.0f * EDSCALE;
	const float plot_h = MAX(20.0f, sz.y - pad_top - pad_bot);
	const int bc = CLAMP(eq_node->get_band_count(), 2, AudioStreamDynamicNodeEqualizer::MAX_EQ_BANDS);
	PackedFloat32Array divs = eq_node->get_divider_frequencies();
	if (divs.size() != bc - 1) {
		divs = AudioStreamDynamicNodeEqualizer::compute_default_dividers(bc);
	}

	auto hit_test = [&](const Vector2 &p_pos, int &r_div, int &r_band) {
		r_div = -1;
		r_band = -1;
		float best_dist = 7.0f * EDSCALE;
		for (int i = 0; i < bc - 1; i++) {
			const float dx = std::abs(p_pos.x - _freq_to_norm(divs[i]) * sz.x);
			if (dx <= best_dist) {
				best_dist = dx;
				r_div = i;
			}
		}
		if (r_div >= 0) {
			return;
		}
		for (int b = 0; b < bc; b++) {
			const float x0 = (b == 0) ? 0.0f : _freq_to_norm(divs[b - 1]) * sz.x;
			const float x1 = (b == bc - 1) ? sz.x : _freq_to_norm(divs[b]) * sz.x;
			if (p_pos.x >= x0 && p_pos.x <= x1) {
				r_band = b;
				return;
			}
		}
	};

	if (Ref<InputEventMouseButton> mb = p_event; mb.is_valid() && mb->get_button_index() == MouseButton::LEFT) {
		if (mb->is_pressed()) {
			int d = -1, b = -1;
			hit_test(mb->get_position(), d, b);
			if (mb->is_double_click() && b >= 0) {
				const PackedFloat32Array old_divs = eq_node->get_divider_frequencies();
				const PackedFloat32Array old_gains = eq_node->get_band_gains_db();
				if (set_inline_cb.is_valid()) {
					set_inline_cb.call(true);
				}
				eq_node->set_band_gain_db(b, 0.0f);
				if (set_inline_cb.is_valid()) {
					set_inline_cb.call(false);
				}
				if (commit_cb.is_valid()) {
					commit_cb.call(eq_node_id, old_divs, old_gains, eq_node->get_divider_frequencies(), eq_node->get_band_gains_db());
				}
				queue_redraw();
				accept_event();
				return;
			}
			drag_start_divs = eq_node->get_divider_frequencies();
			drag_start_gains = eq_node->get_band_gains_db();
			if (d >= 0) {
				drag_kind = DRAG_DIVIDER;
				drag_idx = d;
			} else if (b >= 0) {
				drag_kind = DRAG_BAND;
				drag_idx = b;
				if (set_inline_cb.is_valid()) {
					set_inline_cb.call(true);
				}
				eq_node->set_band_gain_db(b, _y_to_db(mb->get_position().y, pad_top, plot_h));
				if (set_inline_cb.is_valid()) {
					set_inline_cb.call(false);
				}
			}
			queue_redraw();
			accept_event();
		} else if (drag_kind != DRAG_NONE) {
			if (commit_cb.is_valid()) {
				commit_cb.call(eq_node_id, drag_start_divs, drag_start_gains, eq_node->get_divider_frequencies(), eq_node->get_band_gains_db());
			}
			drag_kind = DRAG_NONE;
			drag_idx = -1;
			queue_redraw();
			accept_event();
		}
	} else if (Ref<InputEventMouseMotion> mm = p_event; mm.is_valid()) {
		if (drag_kind == DRAG_DIVIDER && drag_idx >= 0 && drag_idx < bc - 1) {
			const float hz = _norm_to_freq(mm->get_position().x / MAX(1.0f, sz.x));
			if (set_inline_cb.is_valid()) {
				set_inline_cb.call(true);
			}
			eq_node->set_divider_frequency(drag_idx, hz);
			if (set_inline_cb.is_valid()) {
				set_inline_cb.call(false);
			}
			queue_redraw();
			accept_event();
		} else if (drag_kind == DRAG_BAND && drag_idx >= 0 && drag_idx < bc) {
			const float db = _y_to_db(mm->get_position().y, pad_top, plot_h);
			if (set_inline_cb.is_valid()) {
				set_inline_cb.call(true);
			}
			eq_node->set_band_gain_db(drag_idx, db);
			if (set_inline_cb.is_valid()) {
				set_inline_cb.call(false);
			}
			queue_redraw();
			accept_event();
		} else {
			int d = -1, b = -1;
			hit_test(mm->get_position(), d, b);
			if (d != hover_divider || b != hover_band) {
				hover_divider = d;
				hover_band = b;
				set_default_cursor_shape(d >= 0 ? CURSOR_HSIZE : (b >= 0 ? CURSOR_VSIZE : CURSOR_ARROW));
				queue_redraw();
			}
		}
	}
}

// ---------------------------------------------------------------------------
// AudioStreamDynamicEditor Helpers
// ---------------------------------------------------------------------------

Color AudioStreamDynamicEditor::_get_port_color(AudioStreamDynamicNode::PortType p_type) {
	switch (p_type) {
		case AudioStreamDynamicNode::PORT_TYPE_TRIGGER:
			return Color(0.98f, 0.82f, 0.25f); // Yellow
		case AudioStreamDynamicNode::PORT_TYPE_AUDIO:
			return Color(0.25f, 0.85f, 0.90f); // Cyan
		case AudioStreamDynamicNode::PORT_TYPE_FLOAT:
			return Color(0.38f, 0.85f, 0.45f); // Green
		case AudioStreamDynamicNode::PORT_TYPE_BOOL:
			return Color(0.95f, 0.35f, 0.35f); // Red
		case AudioStreamDynamicNode::PORT_TYPE_INT:
		case AudioStreamDynamicNode::PORT_TYPE_STRING:
			return Color(0.75f, 0.48f, 0.96f); // Purple
		default:
			return Color(0.8f, 0.8f, 0.8f);
	}
}

Color AudioStreamDynamicEditor::_get_category_color(const String &p_category) {
	if (p_category == "Output") {
		return Color(0.72f, 0.24f, 0.26f);
	}
	if (p_category == "Input") {
		return Color(0.20f, 0.56f, 0.32f);
	}
	if (p_category == "Math") {
		return Color(0.32f, 0.42f, 0.72f);
	}
	if (p_category == "Generator") {
		return Color(0.16f, 0.52f, 0.60f);
	}
	if (p_category == "Routing") {
		return Color(0.46f, 0.30f, 0.64f);
	}
	if (p_category == "Modulation") {
		return Color(0.62f, 0.44f, 0.18f);
	}
	if (p_category == "DSP") {
		return Color(0.64f, 0.28f, 0.50f);
	}
	if (p_category == "Triggers") {
		return Color(0.66f, 0.54f, 0.16f);
	}
	return Color(0.28f, 0.32f, 0.38f);
}

bool AudioStreamDynamicEditor::_are_types_compatible(AudioStreamDynamicNode::PortType p_from, AudioStreamDynamicNode::PortType p_to) {
	if (p_from == p_to) {
		return true;
	}
	if (p_to == AudioStreamDynamicNode::PORT_TYPE_FLOAT &&
			(p_from == AudioStreamDynamicNode::PORT_TYPE_INT || p_from == AudioStreamDynamicNode::PORT_TYPE_BOOL)) {
		return true;
	}
	return false;
}

Ref<AudioStreamDynamicNode> AudioStreamDynamicEditor::_duplicate_dynamic_node(const Ref<AudioStreamDynamicNode> &p_src) {
	if (p_src.is_null()) {
		return Ref<AudioStreamDynamicNode>();
	}
	Ref<AudioStreamDynamicNode> dup = p_src->duplicate(false);
	if (dup.is_null()) {
		return dup;
	}
	// Deep-duplicate inline (unsaved) Curve subresources so pasted nodes don't share mutable curves.
	if (Ref<AudioStreamDynamicNodeMapRangeCurve> mr = dup; mr.is_valid()) {
		Ref<Curve> c = mr->get_curve();
		if (c.is_valid() && c->get_path().is_empty()) {
			mr->set_curve(c->duplicate(true));
		}
	} else if (Ref<AudioStreamDynamicNodeBlend1D> b1 = dup; b1.is_valid()) {
		TypedArray<Curve> wcs = b1->get_weight_curves().duplicate();
		bool changed = false;
		for (int i = 0; i < wcs.size(); i++) {
			Ref<Curve> c = wcs[i];
			if (c.is_valid() && c->get_path().is_empty()) {
				wcs[i] = c->duplicate(true);
				changed = true;
			}
		}
		if (changed) {
			b1->set_weight_curves(wcs);
		}
	}
	return dup;
}

static bool _stream_has_import_loop(const Ref<AudioStream> &p_stream) {
	if (p_stream.is_null()) {
		return false;
	}
	if (Ref<AudioStreamWAV> wav = p_stream; wav.is_valid()) {
		return wav->get_loop_mode() != AudioStreamWAV::LOOP_DISABLED;
	}
	return p_stream->has_loop();
}

String AudioStreamDynamicEditor::_format_wave_loop_badge(const Ref<AudioStream> &p_stream, bool p_loop, bool p_respect_import) {
	if (p_stream.is_null()) {
		return "No Stream";
	}
	if (!p_loop) {
		return "One-Shot";
	}
	if (!p_respect_import) {
		return "Loop: Forward (Full)";
	}
	if (Ref<AudioStreamWAV> wav = p_stream; wav.is_valid()) {
		String mode_name;
		switch (wav->get_loop_mode()) {
			case AudioStreamWAV::LOOP_FORWARD:
				mode_name = "Forward";
				break;
			case AudioStreamWAV::LOOP_PINGPONG:
				mode_name = "Ping-Pong";
				break;
			case AudioStreamWAV::LOOP_BACKWARD:
				mode_name = "Backward";
				break;
			default:
				return "Loop: Forward (Full)";
		}
		const int lb = wav->get_loop_begin();
		const int le = wav->get_loop_end();
		if (le > lb) {
			return vformat("Loop: %s [%d..%d]", mode_name, lb, le);
		}
		return vformat("Loop: %s (Full)", mode_name);
	}
	if (p_stream->has_loop()) {
		bool valid = false;
		Variant lo_var = p_stream->get(SNAME("loop_offset"), &valid);
		double lo = valid ? MAX(0.0, double(lo_var)) : 0.0;
		if (lo > 0.0001) {
			return vformat("Loop: Forward (%.2fs..end)", lo);
		}
		return "Loop: Forward (Import)";
	}
	return "Loop: Forward (Full)";
}

void AudioStreamDynamicEditor::_apply_node_category_style(GraphNode *p_gn, const String &p_category) {
	if (!p_gn) {
		return;
	}
	const Color accent = _get_category_color(p_category);

	Ref<StyleBoxFlat> base_tb;
	Ref<StyleBox> existing = p_gn->get_theme_stylebox(SNAME("titlebar"), SNAME("GraphNode"));
	if (Ref<StyleBoxFlat> sbf = existing; sbf.is_valid()) {
		base_tb = sbf->duplicate();
	} else {
		base_tb.instantiate();
		base_tb->set_corner_radius(CORNER_TOP_LEFT, 4 * EDSCALE);
		base_tb->set_corner_radius(CORNER_TOP_RIGHT, 4 * EDSCALE);
		base_tb->set_content_margin_individual(8 * EDSCALE, 4 * EDSCALE, 8 * EDSCALE, 4 * EDSCALE);
	}
	base_tb->set_bg_color(accent.darkened(0.28f));
	base_tb->set_border_color(accent.lightened(0.15f));
	base_tb->set_border_width(SIDE_TOP, Math::round(2.0f * EDSCALE));

	Ref<StyleBoxFlat> sel_tb = base_tb->duplicate();
	sel_tb->set_bg_color(accent.darkened(0.05f));
	sel_tb->set_border_color(accent.lightened(0.45f));
	sel_tb->set_border_width(SIDE_TOP, Math::round(2.0f * EDSCALE));

	p_gn->add_theme_style_override(SNAME("titlebar"), base_tb);
	p_gn->add_theme_style_override(SNAME("titlebar_selected"), sel_tb);
}

static bool _is_text_input_focused(Viewport *p_vp) {
	if (!p_vp) {
		return false;
	}
	Control *focus = p_vp->gui_get_focus_owner();
	return focus && (Object::cast_to<LineEdit>(focus) || Object::cast_to<TextEdit>(focus));
}

// ---------------------------------------------------------------------------
// AudioStreamDynamicEditor Setup & Catalog
// ---------------------------------------------------------------------------

void AudioStreamDynamicEditor::_init_node_catalog() {
	node_catalog.clear();
	auto add_entry = [&](const char *p_cls, const char *p_disp, const char *p_cat, const char *p_kw = "", const char *p_prop = "", const Variant &p_val = Variant()) {
		node_catalog.push_back({ p_cls, p_disp, p_cat, p_kw, p_prop, p_val });
	};
	add_entry("AudioStreamDynamicNodeParamFloat", "Param Float", "Input", "parameter scalar float variable");
	add_entry("AudioStreamDynamicNodeParamInt", "Param Int", "Input", "parameter integer int");
	add_entry("AudioStreamDynamicNodeParamBool", "Param Bool", "Input", "parameter boolean flag toggle");
	add_entry("AudioStreamDynamicNodeParamString", "Param String", "Input", "parameter string enum text");
	add_entry("AudioStreamDynamicNodeTriggerInput", "Trigger Input", "Input", "event bang trigger fire");

	add_entry("AudioStreamDynamicNodeFloatConstant", "Float Constant", "Math", "const number value literal scalar");
	add_entry("AudioStreamDynamicNodeMath", "Math", "Math", "arithmetic operator binary add sub mul div");
	add_entry("AudioStreamDynamicNodeMath", "Math: Add (+)", "Math", "plus sum add +", "operation", (int)AudioStreamDynamicNodeMath::OP_ADD);
	add_entry("AudioStreamDynamicNodeMath", "Math: Subtract (-)", "Math", "minus diff sub subtract -", "operation", (int)AudioStreamDynamicNodeMath::OP_SUBTRACT);
	add_entry("AudioStreamDynamicNodeMath", "Math: Multiply (*)", "Math", "times scale mul multiply *", "operation", (int)AudioStreamDynamicNodeMath::OP_MULTIPLY);
	add_entry("AudioStreamDynamicNodeMath", "Math: Divide (/)", "Math", "div quotient divide /", "operation", (int)AudioStreamDynamicNodeMath::OP_DIVIDE);
	add_entry("AudioStreamDynamicNodeMath", "Math: Power (^)", "Math", "pow exponent power ^", "operation", (int)AudioStreamDynamicNodeMath::OP_POWER);
	add_entry("AudioStreamDynamicNodeMath", "Math: Modulo (%)", "Math", "mod fmod remainder %", "operation", (int)AudioStreamDynamicNodeMath::OP_MODULO);
	add_entry("AudioStreamDynamicNodeMath", "Math: Min", "Math", "minimum min lower", "operation", (int)AudioStreamDynamicNodeMath::OP_MIN);
	add_entry("AudioStreamDynamicNodeMath", "Math: Max", "Math", "maximum max upper", "operation", (int)AudioStreamDynamicNodeMath::OP_MAX);
	add_entry("AudioStreamDynamicNodeMathFunc", "Math Function", "Math", "unary abs sin cos sqrt log exp db");
	add_entry("AudioStreamDynamicNodeMathFunc", "Math: 1 - x (One Minus)", "Math", "invert one minus 1-x complement", "function", (int)AudioStreamDynamicNodeMathFunc::FUNC_ONE_MINUS);
	add_entry("AudioStreamDynamicNodeMathFunc", "Math: Abs", "Math", "absolute magnitude abs", "function", (int)AudioStreamDynamicNodeMathFunc::FUNC_ABS);
	add_entry("AudioStreamDynamicNodeMathFunc", "Math: dB to Linear", "Math", "decibel volume gain db linear", "function", (int)AudioStreamDynamicNodeMathFunc::FUNC_DB_TO_LINEAR);
	add_entry("AudioStreamDynamicNodeMathFunc", "Math: Semitones to Pitch", "Math", "pitch semitone transpose ratio", "function", (int)AudioStreamDynamicNodeMathFunc::FUNC_SEMITONES_TO_PITCH);
	add_entry("AudioStreamDynamicNodeClamp", "Clamp", "Math", "limit saturate bound range min max clamp");
	add_entry("AudioStreamDynamicNodeRemap", "Remap", "Math", "remap map range linear scale normalize clamp in out min max");
	add_entry("AudioStreamDynamicNodeLerp", "Lerp", "Math", "mix interpolate blend lerp", "mode", (int)AudioStreamDynamicNodeLerp::MODE_LERP);
	add_entry("AudioStreamDynamicNodeLerp", "Inverse Lerp", "Math", "normalize unlerp inverse lerp range01", "mode", (int)AudioStreamDynamicNodeLerp::MODE_INVERSE_LERP);
	add_entry("AudioStreamDynamicNodeLerp", "Smoothstep", "Math", "ease hermite smoothstep", "mode", (int)AudioStreamDynamicNodeLerp::MODE_SMOOTHSTEP);
	add_entry("AudioStreamDynamicNodeCompare", "Compare", "Math", "condition greater less equal bool > < == !=");
	add_entry("AudioStreamDynamicNodeSelect", "Select Float", "Math", "branch ternary if else mux choose select");

	add_entry("AudioStreamDynamicNodeWavePlayer", "Wave Player", "Generator", "audio sample wav ogg mp3 loop play");
	add_entry("AudioStreamDynamicNodeRandomContainer", "Random Container", "Generator", "variation random shuffle multi");
	add_entry("AudioStreamDynamicNodeSequenceContainer", "Sequence Container", "Generator", "step round robin sequence");
	add_entry("AudioStreamDynamicNodeStitchPlayer", "Stitch Player", "Generator", "intro loop outro stitch");
	add_entry("AudioStreamDynamicNodeOscillator", "Oscillator", "Generator", "sine saw square triangle tone synth");
	add_entry("AudioStreamDynamicNodeNoiseGenerator", "Noise Generator", "Generator", "white pink noise static");

	add_entry("AudioStreamDynamicNodeBlend1D", "Blend 1D", "Routing", "crossfade blend 1d layers");
	add_entry("AudioStreamDynamicNodeBlend2D", "Blend 2D", "Routing", "blend 2d xy vector");
	add_entry("AudioStreamDynamicNodeSwitch", "Switch", "Routing", "select case string int bool switch");
	add_entry("AudioStreamDynamicNodeMixer", "Mixer", "Routing", "sum bus add audio mixer");

	add_entry("AudioStreamDynamicNodeParamSmoother", "Param Smoother", "Modulation", "smooth lag slew filter attack release");
	add_entry("AudioStreamDynamicNodeMapRangeCurve", "Map Range Curve", "Modulation", "remap range curve response shape");
	add_entry("AudioStreamDynamicNodeADSR", "ADSR", "Modulation", "envelope attack decay sustain release");
	add_entry("AudioStreamDynamicNodeLFO", "LFO", "Modulation", "oscillator modulation vibrato tremolo");

	add_entry("AudioStreamDynamicNodeGain", "Gain", "DSP", "volume amplify attenuate gain multiplier");
	add_entry("AudioStreamDynamicNodeBiquadFilter", "Biquad Filter", "DSP", "eq lowpass highpass bandpass filter cutoff");
	add_entry("AudioStreamDynamicNodeDistortion", "Distortion", "DSP", "drive saturation clip fold overdrive waveshaper bitcrush lofi");
	add_entry("AudioStreamDynamicNodeEqualizer", "Equalizer", "DSP", "eq equalizer bands frequency shelf peak tone bass mid treble divider");

	add_entry("AudioStreamDynamicNodeTriggerDelay", "Trigger Delay", "Triggers", "wait timer delay");
	add_entry("AudioStreamDynamicNodeTriggerChance", "Trigger Chance", "Triggers", "random probability gate chance");
	add_entry("AudioStreamDynamicNodeTriggerCooldown", "Trigger Cooldown", "Triggers", "debounce throttle cooldown");
	add_entry("AudioStreamDynamicNodeTriggerRepeat", "Trigger Repeat", "Triggers", "loop clock timer rate step repeat");
}

AudioStreamDynamicEditor::AudioStreamDynamicEditor() {
	set_name(TTRC("AudioStreamDynamic"));
	set_title(TTRC("AudioStreamDynamic"));
	set_icon_name("AudioStreamPlayer");
	set_default_slot(EditorDock::DOCK_SLOT_BOTTOM);
	set_available_layouts(EditorDock::DOCK_LAYOUT_HORIZONTAL | EditorDock::DOCK_LAYOUT_FLOATING);
	set_global(false);
	set_transient(true);
	set_process_shortcut_input(true);

	_init_node_catalog();

	VBoxContainer *root_vbox = memnew(VBoxContainer);
	root_vbox->set_v_size_flags(SIZE_EXPAND_FILL);
	root_vbox->set_h_size_flags(SIZE_EXPAND_FILL);
	add_child(root_vbox);

	// Top Toolbar
	HBoxContainer *toolbar = memnew(HBoxContainer);
	toolbar->add_theme_constant_override("separation", Math::round(4 * EDSCALE));
	root_vbox->add_child(toolbar);

	add_node_btn = memnew(Button);
	add_node_btn->set_text(TTR("Add Node"));
	add_node_btn->set_tooltip_text(TTR("Add Node (Shift+A)"));
	add_node_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_toolbar_add_node));
	toolbar->add_child(add_node_btn);

	presets_menu = memnew(MenuButton);
	presets_menu->set_text(TTR("Presets"));
	PopupMenu *pm = presets_menu->get_popup();
	pm->add_item(TTR("One-Shot Variations"), AudioStreamDynamic::PRESET_ONE_SHOT_VARIATIONS);
	pm->add_item(TTR("Continuous Speed Blend"), AudioStreamDynamic::PRESET_CONTINUOUS_SPEED_BLEND);
	pm->add_item(TTR("Intro - Loop - Outro"), AudioStreamDynamic::PRESET_INTRO_LOOP_OUTRO);
	pm->add_item(TTR("Surface Switch"), AudioStreamDynamic::PRESET_SURFACE_SWITCH);
	pm->connect(SceneStringName(id_pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_preset_selected));
	toolbar->add_child(presets_menu);

	toolbar->add_child(memnew(VSeparator));

	copy_btn = memnew(Button);
	copy_btn->set_tooltip_text(TTR("Copy Selected Nodes (Ctrl+C)"));
	copy_btn->set_flat(true);
	copy_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_copy_nodes_request));
	toolbar->add_child(copy_btn);

	paste_btn = memnew(Button);
	paste_btn->set_tooltip_text(TTR("Paste Nodes (Ctrl+V)"));
	paste_btn->set_flat(true);
	paste_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_paste_nodes_request));
	toolbar->add_child(paste_btn);

	dup_btn = memnew(Button);
	dup_btn->set_tooltip_text(TTR("Duplicate Selected Nodes (Ctrl+D)"));
	dup_btn->set_flat(true);
	dup_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_duplicate_nodes_request));
	toolbar->add_child(dup_btn);

	del_btn = memnew(Button);
	del_btn->set_tooltip_text(TTR("Delete Selected Nodes (Delete)"));
	del_btn->set_flat(true);
	del_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_delete_selected_pressed));
	toolbar->add_child(del_btn);

	toolbar->add_child(memnew(VSeparator));

	arrange_btn = memnew(Button);
	arrange_btn->set_text(TTR("Arrange"));
	arrange_btn->set_tooltip_text(TTR("Auto-arrange graph nodes"));
	arrange_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_arrange_pressed));
	toolbar->add_child(arrange_btn);

	frame_btn = memnew(Button);
	frame_btn->set_text(TTR("Frame"));
	frame_btn->set_tooltip_text(TTR("Frame selected or all nodes (F)"));
	frame_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_frame_pressed));
	toolbar->add_child(frame_btn);

	toolbar->add_child(memnew(VSeparator));

	live_game_status = memnew(Label);
	live_game_status->set_text(TTR("Game: Off"));
	live_game_status->set_modulate(Color(0.68f, 0.72f, 0.78f));
	toolbar->add_child(live_game_status);

	live_sync_chk = memnew(CheckButton);
	live_sync_chk->set_text(TTR("Live Sync"));
	live_sync_chk->set_tooltip_text(TTR("Automatically hot-reload graph edits into the running game"));
	live_sync_chk->set_pressed(true);
	toolbar->add_child(live_sync_chk);

	push_now_btn = memnew(Button);
	push_now_btn->set_text(TTR("Push"));
	push_now_btn->set_tooltip_text(TTR("Push current graph snapshot to running game immediately"));
	push_now_btn->set_disabled(true);
	push_now_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_push_now_pressed));
	toolbar->add_child(push_now_btn);

	watch_game_chk = memnew(CheckButton);
	watch_game_chk->set_text(TTR("Watch Game"));
	watch_game_chk->set_tooltip_text(TTR("Show live telemetry and parameter values from the running game when local preview is stopped"));
	watch_game_chk->set_pressed(true);
	toolbar->add_child(watch_game_chk);

	game_instance_opt = memnew(OptionButton);
	game_instance_opt->set_tooltip_text(TTR("Select which active runtime playback instance to inspect"));
	game_instance_opt->set_custom_minimum_size(Size2(110, 0) * EDSCALE);
	game_instance_opt->set_visible(false);
	game_instance_opt->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_on_game_instance_selected));
	toolbar->add_child(game_instance_opt);

	Control *tb_spacer = memnew(Control);
	tb_spacer->set_h_size_flags(SIZE_EXPAND_FILL);
	toolbar->add_child(tb_spacer);

	status_label = memnew(Label);
	status_label->set_modulate(Color(0.75f, 0.80f, 0.86f));
	status_label->set_text("Nodes: 0");
	toolbar->add_child(status_label);

	root_vbox->add_child(memnew(HSeparator));

	// 3-Zone Main Split
	HSplitContainer *main_split = memnew(HSplitContainer);
	main_split->set_v_size_flags(SIZE_EXPAND_FILL);
	main_split->set_h_size_flags(SIZE_EXPAND_FILL);
	root_vbox->add_child(main_split);

	// Zone 1: Left (Audition & Parameters)
	VBoxContainer *left_panel = memnew(VBoxContainer);
	left_panel->set_custom_minimum_size(Size2(256, 0) * EDSCALE);
	main_split->add_child(left_panel);

	HBoxContainer *transport_hbox = memnew(HBoxContainer);
	left_panel->add_child(transport_hbox);

	play_btn = memnew(Button);
	play_btn->set_text(TTR("Play"));
	play_btn->set_tooltip_text(TTR("Play / Stop audition (Space)"));
	play_btn->set_h_size_flags(SIZE_EXPAND_FILL);
	play_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_play_pressed));
	transport_hbox->add_child(play_btn);

	stop_btn = memnew(Button);
	stop_btn->set_text(TTR("Stop"));
	stop_btn->set_h_size_flags(SIZE_EXPAND_FILL);
	stop_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_stop_pressed));
	transport_hbox->add_child(stop_btn);

	auto_reload_chk = memnew(CheckButton);
	auto_reload_chk->set_text(TTR("Auto-Reload on Edit"));
	auto_reload_chk->set_pressed(true);
	left_panel->add_child(auto_reload_chk);

	audition_player = memnew(AudioStreamPlayer);
	left_panel->add_child(audition_player);

	left_panel->add_child(memnew(HSeparator));

	HBoxContainer *params_hdr_row = memnew(HBoxContainer);
	left_panel->add_child(params_hdr_row);

	Label *params_hdr = memnew(Label);
	params_hdr->set_text(TTR("Parameters"));
	params_hdr->set_h_size_flags(SIZE_EXPAND_FILL);
	params_hdr_row->add_child(params_hdr);

	reset_params_btn = memnew(Button);
	reset_params_btn->set_text(TTR("Reset"));
	reset_params_btn->set_tooltip_text(TTR("Reset all live parameter values to defaults"));
	reset_params_btn->set_flat(true);
	reset_params_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_reset_params_pressed));
	params_hdr_row->add_child(reset_params_btn);

	HBoxContainer *add_param_hbox = memnew(HBoxContainer);
	left_panel->add_child(add_param_hbox);

	new_param_name = memnew(LineEdit);
	new_param_name->set_placeholder(TTR("param_name"));
	new_param_name->set_h_size_flags(SIZE_EXPAND_FILL);
	new_param_name->connect(SceneStringName(text_submitted), callable_mp(this, &AudioStreamDynamicEditor::_on_add_param_pressed).unbind(1));
	add_param_hbox->add_child(new_param_name);

	new_param_type = memnew(OptionButton);
	new_param_type->add_item("Float", AudioStreamDynamic::PARAM_FLOAT);
	new_param_type->add_item("Int", AudioStreamDynamic::PARAM_INT);
	new_param_type->add_item("Bool", AudioStreamDynamic::PARAM_BOOL);
	new_param_type->add_item("String", AudioStreamDynamic::PARAM_STRING);
	new_param_type->add_item("Trigger", AudioStreamDynamic::PARAM_TRIGGER);
	add_param_hbox->add_child(new_param_type);

	add_param_btn = memnew(Button);
	add_param_btn->set_text("+");
	add_param_btn->set_tooltip_text(TTR("Add parameter"));
	add_param_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_add_param_pressed));
	add_param_hbox->add_child(add_param_btn);

	ScrollContainer *param_scroll = memnew(ScrollContainer);
	param_scroll->set_v_size_flags(SIZE_EXPAND_FILL);
	param_scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	left_panel->add_child(param_scroll);

	param_list_vbox = memnew(VBoxContainer);
	param_list_vbox->set_h_size_flags(SIZE_EXPAND_FILL);
	param_list_vbox->add_theme_constant_override("separation", Math::round(4 * EDSCALE));
	param_scroll->add_child(param_list_vbox);

	// Zone 2 + 3 Split
	HSplitContainer *center_right_split = memnew(HSplitContainer);
	center_right_split->set_h_size_flags(SIZE_EXPAND_FILL);
	center_right_split->set_v_size_flags(SIZE_EXPAND_FILL);
	main_split->add_child(center_right_split);

	// Zone 2: Center GraphEdit
	graph_edit = memnew(AudioStreamDynamicGraphEdit);
	graph_edit->set_h_size_flags(SIZE_EXPAND_FILL);
	graph_edit->set_v_size_flags(SIZE_EXPAND_FILL);
	graph_edit->set_right_disconnects(true);
	graph_edit->set_show_arrange_button(false);
	graph_edit->set_show_zoom_label(true);
	graph_edit->set_minimap_enabled(true);
	graph_edit->set_minimap_size(Size2(180, 120) * EDSCALE);
	graph_edit->set_drop_files_callback(callable_mp(this, &AudioStreamDynamicEditor::_on_drop_audio_files));
	center_right_split->add_child(graph_edit);

	// Valid connection rules
	for (int t = 0; t < AudioStreamDynamicNode::PORT_TYPE_MAX; t++) {
		graph_edit->add_valid_connection_type(t, t);
	}
	graph_edit->add_valid_connection_type(AudioStreamDynamicNode::PORT_TYPE_INT, AudioStreamDynamicNode::PORT_TYPE_FLOAT);
	graph_edit->add_valid_connection_type(AudioStreamDynamicNode::PORT_TYPE_BOOL, AudioStreamDynamicNode::PORT_TYPE_FLOAT);

	graph_edit->connect("connection_request", callable_mp(this, &AudioStreamDynamicEditor::_on_connection_request));
	graph_edit->connect("disconnection_request", callable_mp(this, &AudioStreamDynamicEditor::_on_disconnection_request));
	graph_edit->connect("connection_to_empty", callable_mp(this, &AudioStreamDynamicEditor::_on_connection_to_empty));
	graph_edit->connect("connection_from_empty", callable_mp(this, &AudioStreamDynamicEditor::_on_connection_from_empty));
	graph_edit->connect("delete_nodes_request", callable_mp(this, &AudioStreamDynamicEditor::_on_delete_nodes_request));
	graph_edit->connect("copy_nodes_request", callable_mp(this, &AudioStreamDynamicEditor::_on_copy_nodes_request));
	graph_edit->connect("cut_nodes_request", callable_mp(this, &AudioStreamDynamicEditor::_on_cut_nodes_request));
	graph_edit->connect("paste_nodes_request", callable_mp(this, &AudioStreamDynamicEditor::_on_paste_nodes_request));
	graph_edit->connect("duplicate_nodes_request", callable_mp(this, &AudioStreamDynamicEditor::_on_duplicate_nodes_request));
	graph_edit->connect("node_selected", callable_mp(this, &AudioStreamDynamicEditor::_on_node_selected));
	graph_edit->connect("node_deselected", callable_mp(this, &AudioStreamDynamicEditor::_on_node_deselected));
	graph_edit->connect("begin_node_move", callable_mp(this, &AudioStreamDynamicEditor::_on_begin_node_move));
	graph_edit->connect("end_node_move", callable_mp(this, &AudioStreamDynamicEditor::_on_end_node_move));
	graph_edit->connect("popup_request", callable_mp(this, &AudioStreamDynamicEditor::_on_popup_request));

	// Right-click context menu
	context_menu = memnew(PopupMenu);
	context_menu->connect(SceneStringName(id_pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_context_menu_id_pressed));
	add_child(context_menu);

	// Zone 3: Right (Inspector & Telemetry)
	VBoxContainer *right_panel = memnew(VBoxContainer);
	right_panel->set_custom_minimum_size(Size2(270, 0) * EDSCALE);
	center_right_split->add_child(right_panel);

	Label *meter_hdr = memnew(Label);
	meter_hdr->set_text(TTR("Output Level (L/R)"));
	right_panel->add_child(meter_hdr);

	level_meter = memnew(DynamicLevelMeter);
	level_meter->set_custom_minimum_size(Size2(0, 42) * EDSCALE);
	right_panel->add_child(level_meter);

	right_panel->add_child(memnew(HSeparator));

	Label *insp_hdr = memnew(Label);
	insp_hdr->set_text(TTR("Node Inspector"));
	right_panel->add_child(insp_hdr);

	inspector = memnew(EditorInspector);
	inspector->set_v_size_flags(SIZE_EXPAND_FILL);
	inspector->set_h_size_flags(SIZE_EXPAND_FILL);
	inspector->set_use_folding(true);
	right_panel->add_child(inspector);

	// Node Creation / Drop-to-Create Dialog
	create_dialog = memnew(ConfirmationDialog);
	create_dialog->set_title(TTR("Create AudioStreamDynamic Node"));
	create_dialog->set_min_size(Size2(340, 440) * EDSCALE);
	add_child(create_dialog);

	VBoxContainer *dlg_vbox = memnew(VBoxContainer);
	create_dialog->add_child(dlg_vbox);

	create_filter = memnew(LineEdit);
	create_filter->set_placeholder(TTR("Search nodes (e.g. add, clamp, lerp, db)..."));
	create_filter->connect(SceneStringName(text_changed), callable_mp(this, &AudioStreamDynamicEditor::_update_create_tree).unbind(1));
	create_filter->connect(SceneStringName(text_submitted), callable_mp(this, &AudioStreamDynamicEditor::_confirm_create_node).unbind(1));
	create_filter->connect(SceneStringName(gui_input), callable_mp(this, &AudioStreamDynamicEditor::_on_create_filter_gui_input));
	dlg_vbox->add_child(create_filter);

	create_tree = memnew(Tree);
	create_tree->set_hide_root(true);
	create_tree->set_v_size_flags(SIZE_EXPAND_FILL);
	create_tree->connect("item_activated", callable_mp(this, &AudioStreamDynamicEditor::_confirm_create_node));
	dlg_vbox->add_child(create_tree);

	create_dialog->connect(SceneStringName(confirmed), callable_mp(this, &AudioStreamDynamicEditor::_confirm_create_node));
}

AudioStreamDynamicEditor::~AudioStreamDynamicEditor() {
	clipboard.clear();
	if (inspector) {
		inspector->edit(nullptr);
	}
	if (stream.is_valid()) {
		stream->disconnect_changed(callable_mp(this, &AudioStreamDynamicEditor::_on_stream_changed));
	}
}

void AudioStreamDynamicEditor::_notification(int p_what) {
	if (p_what == NOTIFICATION_THEME_CHANGED || p_what == NOTIFICATION_ENTER_TREE) {
		if (add_node_btn) {
			add_node_btn->set_button_icon(get_editor_theme_icon(SNAME("Add")));
		}
		if (copy_btn) {
			copy_btn->set_button_icon(get_editor_theme_icon(SNAME("ActionCopy")));
		}
		if (paste_btn) {
			paste_btn->set_button_icon(get_editor_theme_icon(SNAME("ActionPaste")));
		}
		if (dup_btn) {
			dup_btn->set_button_icon(get_editor_theme_icon(SNAME("Duplicate")));
		}
		if (del_btn) {
			del_btn->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
		}
		if (arrange_btn) {
			arrange_btn->set_button_icon(get_editor_theme_icon(SNAME("GraphEditLayout")));
		}
		if (frame_btn) {
			frame_btn->set_button_icon(get_editor_theme_icon(SNAME("CenterView")));
		}
		if (play_btn) {
			play_btn->set_button_icon(get_editor_theme_icon(SNAME("MainPlay")));
		}
		if (stop_btn) {
			stop_btn->set_button_icon(get_editor_theme_icon(SNAME("Stop")));
		}
		if (reset_params_btn) {
			reset_params_btn->set_button_icon(get_editor_theme_icon(SNAME("Reload")));
		}
		if (push_now_btn) {
			push_now_btn->set_button_icon(get_editor_theme_icon(SNAME("Reload")));
		}
	} else if (p_what == NOTIFICATION_PROCESS) {
		const float dt = (float)get_process_delta_time();
		if (reload_pending) {
			reload_timer -= dt;
			if (reload_timer <= 0.0f) {
				reload_pending = false;
				if (audition_player && audition_player->is_playing() && auto_reload_chk && auto_reload_chk->is_pressed()) {
					if (audition_player->has_stream_playback() && stream.is_valid()) {
						// Hot-swap active local preview without restarting loops or losing live params.
						stream->compile();
					} else {
						_on_play_pressed();
					}
				}
			}
		}
		if (live_push_pending) {
			live_push_timer -= dt;
			if (live_push_timer <= 0.0f) {
				live_push_pending = false;
				_push_live_snapshot_to_game();
			}
		}
		if (_is_watching_remote_game()) {
			remote_poll_timer -= dt;
			if (remote_poll_timer <= 0.0f) {
				remote_poll_timer = 0.05f;
				Array args;
				args.push_back(stream->get_path());
				args.push_back(selected_game_instance_id);
				debugger_plugin->send_message("audio_stream_dynamic:poll_telemetry", args);
			}
		}
		_update_live_telemetry(dt);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		clipboard.clear();
		param_game_value_labels.clear();
		if (inspector) {
			inspector->edit(nullptr);
		}
		if (audition_player) {
			audition_player->stop();
		}
	}
}

void AudioStreamDynamicEditor::shortcut_input(const Ref<InputEvent> &p_event) {
	if (!is_visible_in_tree() || stream.is_null() || !graph_edit) {
		return;
	}
	Ref<InputEventKey> k = p_event;
	if (k.is_null() || !k->is_pressed() || k->is_echo()) {
		return;
	}
	if (_is_text_input_focused(get_viewport())) {
		return;
	}
	if (create_dialog && create_dialog->is_visible()) {
		return;
	}

	const Key code = k->get_keycode();
	const bool ctrl = k->is_command_or_control_pressed();
	const bool shift = k->is_shift_pressed();
	const bool alt = k->is_alt_pressed();

	if (code == Key::SPACE && !ctrl && !shift && !alt) {
		if (audition_player && audition_player->is_playing()) {
			_on_stop_pressed();
		} else {
			_on_play_pressed();
		}
		accept_event();
		return;
	}

	// Only handle graph-editing shortcuts when pointer or focus is in this editor dock.
	Control *focus = get_viewport() ? get_viewport()->gui_get_focus_owner() : nullptr;
	const bool focus_in_graph = focus && (focus == graph_edit || graph_edit->is_ancestor_of(focus));
	const bool hover_in_graph = graph_edit->get_global_rect().has_point(graph_edit->get_global_mouse_position());
	if (!focus_in_graph && !hover_in_graph) {
		return;
	}

	if (code == Key::A && shift && !ctrl && !alt) {
		_on_toolbar_add_node();
		accept_event();
	} else if (code == Key::A && ctrl && !shift && !alt) {
		for (KeyValue<int, GraphNode *> &kv : graph_node_map) {
			if (kv.value) {
				kv.value->set_selected(true);
			}
		}
		_update_toolbar_state();
		accept_event();
	} else if (code == Key::F && !ctrl && !shift && !alt) {
		_frame_nodes(!_get_selected_node_ids(false).is_empty());
		accept_event();
	}
}

void AudioStreamDynamicEditor::edit(const Ref<AudioStreamDynamic> &p_stream) {
	if (stream == p_stream) {
		return;
	}
	if (inspector) {
		inspector->edit(nullptr);
	}
	if (audition_player) {
		audition_player->stop();
	}
	if (stream.is_valid()) {
		stream->disconnect_changed(callable_mp(this, &AudioStreamDynamicEditor::_on_stream_changed));
	}

	stream = p_stream;
	live_param_cache.clear();
	last_trigger_counts.clear();
	trigger_flash_decay.clear();
	reload_pending = false;
	live_push_pending = false;
	remote_poll_timer = 0.0f;
	selected_game_instance_id = 0;
	has_remote_telemetry = false;
	remote_telemetry.clear();

	if (stream.is_valid()) {
		stream->connect_changed(callable_mp(this, &AudioStreamDynamicEditor::_on_stream_changed));
		if (inspector) {
			inspector->edit(stream.ptr());
		}
	}
	_rebuild_all();
	_update_live_game_ui();
}

void AudioStreamDynamicEditor::_on_stream_changed() {
	if (_can_sync_remote_game() && live_sync_chk && live_sync_chk->is_pressed()) {
		live_push_pending = true;
		live_push_timer = 0.08f;
	}
	if (updating_inline && audition_player && audition_player->is_playing() && auto_reload_chk && auto_reload_chk->is_pressed()) {
		reload_pending = true;
		reload_timer = 0.08f;
		return;
	}
	if (updating_graph || updating_params || updating_inline) {
		return;
	}
	if (audition_player && audition_player->is_playing() && auto_reload_chk && auto_reload_chk->is_pressed()) {
		reload_pending = true;
		reload_timer = 0.08f;
	}
	MessageQueue::get_singleton()->push_callable(callable_mp(this, &AudioStreamDynamicEditor::_rebuild_all));
}

void AudioStreamDynamicEditor::_update_toolbar_state() {
	if (!status_label || stream.is_null()) {
		if (status_label) {
			status_label->set_text("No Stream");
		}
		return;
	}
	const int total = stream->get_node_ids().size();
	const int sel = _get_selected_node_ids(false).size();
	if (sel > 0) {
		status_label->set_text(vformat("Nodes: %d  |  Selected: %d", total, sel));
	} else {
		status_label->set_text(vformat("Nodes: %d", total));
	}
	if (paste_btn) {
		paste_btn->set_disabled(clipboard.is_empty());
	}
}

void AudioStreamDynamicEditor::_rebuild_all() {
	_rebuild_graph();
	_rebuild_parameters();
	_update_toolbar_state();
}

void AudioStreamDynamicEditor::_rebuild_graph() {
	if (!graph_edit) {
		return;
	}
	updating_graph = true;

	// Preserve multi-selection across rebuilds.
	HashSet<int> selected_ids;
	for (const KeyValue<int, GraphNode *> &kv : graph_node_map) {
		if (kv.value && kv.value->is_selected()) {
			selected_ids.insert(kv.key);
		}
	}
	Object *inspected_obj = inspector ? inspector->get_edited_object() : nullptr;

	graph_edit->clear_connections();
	for (KeyValue<int, GraphNode *> &kv : graph_node_map) {
		if (kv.value) {
			graph_edit->remove_child(kv.value);
			kv.value->queue_free();
		}
	}
	graph_node_map.clear();
	blend_preview_map.clear();
	repeat_rate_label_map.clear();
	repeat_led_map.clear();
	voice_count_label_map.clear();
	scalar_value_label_map.clear();
	scalar_value_is_bool_map.clear();

	if (stream.is_null()) {
		updating_graph = false;
		return;
	}

	const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
	HashSet<uint64_t> connected_inputs;
	for (int i = 0; i < conns.size(); i++) {
		const uint64_t key = ((uint64_t)(uint32_t)conns[i].to_node << 16) | (uint64_t)(uint32_t)conns[i].to_port;
		connected_inputs.insert(key);
	}

	auto make_inline_spin = [&](int p_nid, const StringName &p_prop, float p_val, float p_min, float p_max, float p_step, bool p_allow_less = true, bool p_allow_greater = true) -> SpinBox * {
		SpinBox *sb = memnew(SpinBox);
		sb->set_min(p_min);
		sb->set_max(p_max);
		sb->set_step(p_step);
		sb->set_allow_lesser(p_allow_less);
		sb->set_allow_greater(p_allow_greater);
		sb->set_value_no_signal(p_val);
		sb->set_custom_minimum_size(Size2(72, 0) * EDSCALE);
		sb->connect(SceneStringName(value_changed), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_float_changed).bind(p_nid, p_prop));
		return sb;
	};

	auto make_scalar_badge = [&](GraphNode *p_gn, int p_nid, bool p_is_bool = false) {
		Label *val_lbl = memnew(Label);
		val_lbl->set_text(p_is_bool ? "live: false" : "live: 0.000");
		val_lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
		val_lbl->set_modulate(Color(0.68f, 0.88f, 0.72f));
		p_gn->add_child(val_lbl);
		scalar_value_label_map.insert(p_nid, val_lbl);
		scalar_value_is_bool_map.insert(p_nid, p_is_bool);
	};

	PackedInt32Array ids = stream->get_node_ids();
	for (int i = 0; i < ids.size(); i++) {
		int nid = ids[i];
		Ref<AudioStreamDynamicNode> dnode = stream->get_node(nid);
		if (dnode.is_null()) {
			continue;
		}

		GraphNode *gn = memnew(GraphNode);
		gn->set_name(itos(nid));

		// Smart contextual titles
		String node_title = vformat("%s (#%d)", dnode->get_caption(), nid);
		if (Ref<AudioStreamDynamicNodeParamFloat> pf = dnode; pf.is_valid()) {
			node_title = vformat("Param Float: %s", pf->get_param_name());
		} else if (Ref<AudioStreamDynamicNodeParamInt> pi = dnode; pi.is_valid()) {
			node_title = vformat("Param Int: %s", pi->get_param_name());
		} else if (Ref<AudioStreamDynamicNodeParamBool> pb = dnode; pb.is_valid()) {
			node_title = vformat("Param Bool: %s", pb->get_param_name());
		} else if (Ref<AudioStreamDynamicNodeParamString> ps = dnode; ps.is_valid()) {
			node_title = vformat("Param String: %s", ps->get_param_name());
		} else if (Ref<AudioStreamDynamicNodeTriggerInput> ti = dnode; ti.is_valid()) {
			node_title = vformat("Trigger: %s", ti->get_param_name());
		} else if (Ref<AudioStreamDynamicNodeMath> m = dnode; m.is_valid()) {
			static const char *op_names[] = { "Add (+)", "Sub (-)", "Mul (*)", "Div (/)", "Pow (^)", "Mod (%)", "Min", "Max" };
			const int op_i = CLAMP((int)m->get_operation(), 0, 7);
			node_title = vformat("Math: %s", op_names[op_i]);
		} else if (Ref<AudioStreamDynamicNodeLerp> lp = dnode; lp.is_valid()) {
			static const char *lp_names[] = { "Lerp", "Inverse Lerp", "Smoothstep" };
			node_title = lp_names[CLAMP((int)lp->get_mode(), 0, 2)];
		} else if (Ref<AudioStreamDynamicNodeCompare> cmp = dnode; cmp.is_valid()) {
			static const char *cmp_names[] = { "Compare (>)", "Compare (>=)", "Compare (<)", "Compare (<=)", "Compare (==)", "Compare (!=)" };
			node_title = cmp_names[CLAMP((int)cmp->get_comparison(), 0, 5)];
		}
		gn->set_title(node_title);
		gn->set_position_offset(stream->get_node_position(nid));
		gn->set_meta("node_id", nid);
		_apply_node_category_style(gn, dnode->get_category());

		int slot_idx = 0;

		// Optional header inline operator controls (non-port rows)
		if (Ref<AudioStreamDynamicNodeMath> m = dnode; m.is_valid()) {
			OptionButton *op_btn = memnew(OptionButton);
			op_btn->add_item("Add (+)", AudioStreamDynamicNodeMath::OP_ADD);
			op_btn->add_item("Subtract (-)", AudioStreamDynamicNodeMath::OP_SUBTRACT);
			op_btn->add_item("Multiply (*)", AudioStreamDynamicNodeMath::OP_MULTIPLY);
			op_btn->add_item("Divide (/)", AudioStreamDynamicNodeMath::OP_DIVIDE);
			op_btn->add_item("Power (^)", AudioStreamDynamicNodeMath::OP_POWER);
			op_btn->add_item("Modulo (%)", AudioStreamDynamicNodeMath::OP_MODULO);
			op_btn->add_item("Min", AudioStreamDynamicNodeMath::OP_MIN);
			op_btn->add_item("Max", AudioStreamDynamicNodeMath::OP_MAX);
			op_btn->select((int)m->get_operation());
			op_btn->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_option_selected).bind(nid, SNAME("operation")));
			gn->add_child(op_btn);
			slot_idx++;
		} else if (Ref<AudioStreamDynamicNodeMathFunc> mf = dnode; mf.is_valid()) {
			OptionButton *fn_btn = memnew(OptionButton);
			const char *fn_items[] = { "Abs", "Negate (-x)", "One Minus (1-x)", "Sqrt", "Square (x^2)", "Sin", "Cos", "Floor", "Ceil", "Round", "Fract", "Sign", "Exp", "Log", "dB to Linear", "Linear to dB", "Semitones to Pitch" };
			for (int k = 0; k < 17; k++) {
				fn_btn->add_item(fn_items[k], k);
			}
			fn_btn->select((int)mf->get_function());
			fn_btn->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_option_selected).bind(nid, SNAME("function")));
			gn->add_child(fn_btn);
			slot_idx++;
		} else if (Ref<AudioStreamDynamicNodeLerp> lp = dnode; lp.is_valid()) {
			HBoxContainer *hdr = memnew(HBoxContainer);
			OptionButton *md_btn = memnew(OptionButton);
			md_btn->add_item("Lerp", AudioStreamDynamicNodeLerp::MODE_LERP);
			md_btn->add_item("Inverse Lerp", AudioStreamDynamicNodeLerp::MODE_INVERSE_LERP);
			md_btn->add_item("Smoothstep", AudioStreamDynamicNodeLerp::MODE_SMOOTHSTEP);
			md_btn->select((int)lp->get_mode());
			md_btn->set_h_size_flags(SIZE_EXPAND_FILL);
			md_btn->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_option_selected).bind(nid, SNAME("mode")));
			hdr->add_child(md_btn);

			CheckBox *cl_chk = memnew(CheckBox);
			cl_chk->set_text("Clamp");
			cl_chk->set_pressed_no_signal(lp->get_clamp_result());
			cl_chk->connect(SceneStringName(toggled), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_bool_toggled).bind(nid, SNAME("clamp_result")));
			hdr->add_child(cl_chk);

			gn->add_child(hdr);
			slot_idx++;
		} else if (Ref<AudioStreamDynamicNodeCompare> cmp = dnode; cmp.is_valid()) {
			OptionButton *c_btn = memnew(OptionButton);
			c_btn->add_item("Greater (>)", AudioStreamDynamicNodeCompare::CMP_GREATER);
			c_btn->add_item("Greater Equal (>=)", AudioStreamDynamicNodeCompare::CMP_GREATER_EQUAL);
			c_btn->add_item("Less (<)", AudioStreamDynamicNodeCompare::CMP_LESS);
			c_btn->add_item("Less Equal (<=)", AudioStreamDynamicNodeCompare::CMP_LESS_EQUAL);
			c_btn->add_item("Equal (==)", AudioStreamDynamicNodeCompare::CMP_EQUAL);
			c_btn->add_item("Not Equal (!=)", AudioStreamDynamicNodeCompare::CMP_NOT_EQUAL);
			c_btn->select((int)cmp->get_comparison());
			c_btn->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_option_selected).bind(nid, SNAME("comparison")));
			gn->add_child(c_btn);
			slot_idx++;
		} else if (Ref<AudioStreamDynamicNodeRemap> rm = dnode; rm.is_valid()) {
			CheckBox *cl_chk = memnew(CheckBox);
			cl_chk->set_text("Clamp");
			cl_chk->set_pressed_no_signal(rm->get_clamp_result());
			cl_chk->connect(SceneStringName(toggled), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_bool_toggled).bind(nid, SNAME("clamp_result")));
			gn->add_child(cl_chk);
			slot_idx++;
		} else if (Ref<AudioStreamDynamicNodeDistortion> ds = dnode; ds.is_valid()) {
			HBoxContainer *hdr = memnew(HBoxContainer);
			OptionButton *dm_btn = memnew(OptionButton);
			dm_btn->add_item("Tanh (Soft Tape)", AudioStreamDynamicNodeDistortion::DRIVE_TANH);
			dm_btn->add_item("ATan (Diode)", AudioStreamDynamicNodeDistortion::DRIVE_ATAN);
			dm_btn->add_item("Hard Clip", AudioStreamDynamicNodeDistortion::DRIVE_HARD_CLIP);
			dm_btn->add_item("Wavefold", AudioStreamDynamicNodeDistortion::DRIVE_FOLD);
			dm_btn->add_item("Overdrive (Tube)", AudioStreamDynamicNodeDistortion::DRIVE_OVERDRIVE);
			dm_btn->add_item("Waveshape", AudioStreamDynamicNodeDistortion::DRIVE_WAVESHAPE);
			dm_btn->add_item("Bitcrush (Lo-Fi)", AudioStreamDynamicNodeDistortion::DRIVE_BITCRUSH);
			dm_btn->select((int)ds->get_drive_mode());
			dm_btn->set_h_size_flags(SIZE_EXPAND_FILL);
			dm_btn->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_option_selected).bind(nid, SNAME("drive_mode")));
			hdr->add_child(dm_btn);

			CheckBox *ag_chk = memnew(CheckBox);
			ag_chk->set_text("Auto Gain");
			ag_chk->set_pressed_no_signal(ds->get_auto_gain());
			ag_chk->connect(SceneStringName(toggled), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_bool_toggled).bind(nid, SNAME("auto_gain")));
			hdr->add_child(ag_chk);

			gn->add_child(hdr);
			slot_idx++;
		} else if (Ref<AudioStreamDynamicNodeEqualizer> eq = dnode; eq.is_valid()) {
			HBoxContainer *hdr = memnew(HBoxContainer);
			hdr->add_theme_constant_override("separation", Math::round(4 * EDSCALE));
			Label *b_lbl = memnew(Label);
			b_lbl->set_text("Bands");
			hdr->add_child(b_lbl);

			SpinBox *bc_sb = memnew(SpinBox);
			bc_sb->set_min(2);
			bc_sb->set_max(AudioStreamDynamicNodeEqualizer::MAX_EQ_BANDS);
			bc_sb->set_step(1);
			bc_sb->set_use_rounded_values(true);
			bc_sb->set_value_no_signal(eq->get_band_count());
			bc_sb->set_custom_minimum_size(Size2(58, 0) * EDSCALE);
			bc_sb->connect(SceneStringName(value_changed), callable_mp(this, &AudioStreamDynamicEditor::_on_inline_int_changed).bind(nid, SNAME("band_count")));
			hdr->add_child(bc_sb);

			Button *flat_btn = memnew(Button);
			flat_btn->set_text("Flat");
			flat_btn->set_tooltip_text(TTR("Reset all EQ band gains to 0 dB"));
			flat_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_eq_reset_flat).bind(nid));
			hdr->add_child(flat_btn);

			Button *rst_div_btn = memnew(Button);
			rst_div_btn->set_text("Reset Hz");
			rst_div_btn->set_tooltip_text(TTR("Reset frequency dividers to default logarithmic spacing"));
			rst_div_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_eq_reset_dividers).bind(nid));
			hdr->add_child(rst_div_btn);

			gn->add_child(hdr);
			slot_idx++;
		}

		const int in_cnt = dnode->get_input_port_count();
		const int out_cnt = dnode->get_output_port_count();
		const int rows = MAX(in_cnt, out_cnt);

		for (int r = 0; r < rows; r++) {
			HBoxContainer *row_hb = memnew(HBoxContainer);
			row_hb->add_theme_constant_override("separation", Math::round(6 * EDSCALE));
			gn->add_child(row_hb);

			bool en_l = r < in_cnt;
			int type_l = en_l ? (int)dnode->get_input_port_type(r) : 0;
			Color col_l = en_l ? _get_port_color(dnode->get_input_port_type(r)) : Color(1, 1, 1);

			const uint64_t in_key = ((uint64_t)(uint32_t)nid << 16) | (uint64_t)(uint32_t)r;
			const bool in_connected = connected_inputs.has(in_key);

			if (en_l) {
				Label *lbl = memnew(Label);
				lbl->set_text(dnode->get_input_port_name(r));
				row_hb->add_child(lbl);

				// Inline default SpinBoxes for unconnected numeric inputs on math/gain nodes.
				if (!in_connected) {
					if (Ref<AudioStreamDynamicNodeMath> m = dnode; m.is_valid()) {
						row_hb->add_child(make_inline_spin(nid, r == 0 ? SNAME("default_a") : SNAME("default_b"), r == 0 ? m->get_default_a() : m->get_default_b(), -10000.0f, 10000.0f, 0.01f));
					} else if (Ref<AudioStreamDynamicNodeMathFunc> mf = dnode; mf.is_valid() && r == 0) {
						row_hb->add_child(make_inline_spin(nid, SNAME("default_value"), mf->get_default_value(), -10000.0f, 10000.0f, 0.01f));
					} else if (Ref<AudioStreamDynamicNodeClamp> cl = dnode; cl.is_valid()) {
						if (r == 1) {
							row_hb->add_child(make_inline_spin(nid, SNAME("min_value"), cl->get_min_value(), -10000.0f, 10000.0f, 0.01f));
						} else if (r == 2) {
							row_hb->add_child(make_inline_spin(nid, SNAME("max_value"), cl->get_max_value(), -10000.0f, 10000.0f, 0.01f));
						}
					} else if (Ref<AudioStreamDynamicNodeLerp> lp = dnode; lp.is_valid()) {
						StringName pn = r == 0 ? SNAME("default_a") : (r == 1 ? SNAME("default_b") : SNAME("default_t"));
						float pv = r == 0 ? lp->get_default_a() : (r == 1 ? lp->get_default_b() : lp->get_default_t());
						row_hb->add_child(make_inline_spin(nid, pn, pv, -10000.0f, 10000.0f, 0.01f));
					} else if (Ref<AudioStreamDynamicNodeCompare> cmp = dnode; cmp.is_valid()) {
						row_hb->add_child(make_inline_spin(nid, r == 0 ? SNAME("default_a") : SNAME("default_b"), r == 0 ? cmp->get_default_a() : cmp->get_default_b(), -10000.0f, 10000.0f, 0.01f));
					} else if (Ref<AudioStreamDynamicNodeSelect> sel = dnode; sel.is_valid()) {
						if (r == 1) {
							row_hb->add_child(make_inline_spin(nid, SNAME("default_true"), sel->get_default_true(), -10000.0f, 10000.0f, 0.01f));
						} else if (r == 2) {
							row_hb->add_child(make_inline_spin(nid, SNAME("default_false"), sel->get_default_false(), -10000.0f, 10000.0f, 0.01f));
						}
					} else if (Ref<AudioStreamDynamicNodeGain> gnode = dnode; gnode.is_valid() && r == 1) {
						row_hb->add_child(make_inline_spin(nid, SNAME("gain"), gnode->get_gain(), 0.0f, 4.0f, 0.01f, false, true));
					} else if (Ref<AudioStreamDynamicNodeDistortion> ds = dnode; ds.is_valid()) {
						if (r == 1) {
							row_hb->add_child(make_inline_spin(nid, SNAME("drive"), ds->get_drive(), 0.0f, 1.0f, 0.02f, false, true));
						} else if (r == 2) {
							row_hb->add_child(make_inline_spin(nid, SNAME("mix"), ds->get_mix(), 0.0f, 1.0f, 0.02f, false, false));
						}
					} else if (Ref<AudioStreamDynamicNodeRemap> rm = dnode; rm.is_valid()) {
						if (r == 1) {
							row_hb->add_child(make_inline_spin(nid, SNAME("in_min"), rm->get_in_min(), -10000.0f, 10000.0f, 0.01f));
						} else if (r == 2) {
							row_hb->add_child(make_inline_spin(nid, SNAME("in_max"), rm->get_in_max(), -10000.0f, 10000.0f, 0.01f));
						} else if (r == 3) {
							row_hb->add_child(make_inline_spin(nid, SNAME("out_min"), rm->get_out_min(), -10000.0f, 10000.0f, 0.01f));
						} else if (r == 4) {
							row_hb->add_child(make_inline_spin(nid, SNAME("out_max"), rm->get_out_max(), -10000.0f, 10000.0f, 0.01f));
						}
					}
				}
			}

			Control *mid_spacer = memnew(Control);
			mid_spacer->set_h_size_flags(SIZE_EXPAND_FILL);
			row_hb->add_child(mid_spacer);

			bool en_r = r < out_cnt;
			int type_r = en_r ? (int)dnode->get_output_port_type(r) : 0;
			Color col_r = en_r ? _get_port_color(dnode->get_output_port_type(r)) : Color(1, 1, 1);

			if (en_r) {
				if (Ref<AudioStreamDynamicNodeFloatConstant> fc = dnode; fc.is_valid() && r == 0) {
					row_hb->add_child(make_inline_spin(nid, SNAME("value"), fc->get_value(), -10000.0f, 10000.0f, 0.01f));
				}
				Label *lbl = memnew(Label);
				lbl->set_text(dnode->get_output_port_name(r));
				lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
				row_hb->add_child(lbl);
			}

			gn->set_slot(slot_idx + r, en_l, type_l, col_l, en_r, type_r, col_r);
		}

		// Footer info & live telemetry widgets
		if (Ref<AudioStreamDynamicNodeWavePlayer> wp = dnode; wp.is_valid()) {
			Ref<AudioStream> st = wp->get_stream();
			if (st.is_valid()) {
				String fname = st->get_path().get_file();
				if (fname.is_empty()) {
					fname = st->get_class();
				}
				Label *f_lbl = memnew(Label);
				f_lbl->set_text(fname);
				f_lbl->set_modulate(Color(0.88f, 0.92f, 0.96f));
				gn->add_child(f_lbl);
			}
			Label *loop_lbl = memnew(Label);
			loop_lbl->set_text(_format_wave_loop_badge(st, wp->get_loop(), wp->get_respect_import_loop()));
			loop_lbl->set_modulate(wp->get_loop() ? Color(0.55f, 0.90f, 0.98f) : Color(0.68f, 0.72f, 0.78f));
			gn->add_child(loop_lbl);
		}

		if (Ref<AudioStreamDynamicNodeBlend1D> b1 = dnode; b1.is_valid()) {
			DynamicBlend1DPreview *prev = memnew(DynamicBlend1DPreview);
			prev->set_custom_minimum_size(Size2(160, 26) * EDSCALE);
			prev->set_blend_node(b1);
			gn->add_child(prev);
			blend_preview_map.insert(nid, prev);
		}

		if (Ref<AudioStreamDynamicNodeDistortion> ds_ft = dnode; ds_ft.is_valid() && ds_ft->get_drive_mode() == AudioStreamDynamicNodeDistortion::DRIVE_BITCRUSH) {
			HBoxContainer *bc_row = memnew(HBoxContainer);
			bc_row->add_theme_constant_override("separation", Math::round(4 * EDSCALE));
			Label *bits_lbl = memnew(Label);
			bits_lbl->set_text("Bits");
			bc_row->add_child(bits_lbl);
			bc_row->add_child(make_inline_spin(nid, SNAME("bit_depth"), ds_ft->get_bit_depth(), 1.0f, 16.0f, 0.5f, false, false));
			Label *hz_lbl = memnew(Label);
			hz_lbl->set_text("Hz");
			bc_row->add_child(hz_lbl);
			bc_row->add_child(make_inline_spin(nid, SNAME("downsample_hz"), ds_ft->get_downsample_hz(), 500.0f, 48000.0f, 100.0f, false, false));
			gn->add_child(bc_row);
		}

		if (Ref<AudioStreamDynamicNodeEqualizer> eq = dnode; eq.is_valid()) {
			DynamicEQPreview *eq_prev = memnew(DynamicEQPreview);
			eq_prev->set_custom_minimum_size(Size2(260, 116) * EDSCALE);
			eq_prev->setup(
					eq,
					nid,
					callable_mp(this, &AudioStreamDynamicEditor::_set_updating_inline),
					callable_mp(this, &AudioStreamDynamicEditor::_on_eq_preview_commit));
			gn->add_child(eq_prev);
		}

		if (Ref<AudioStreamDynamicNodeTriggerRepeat> tr = dnode; tr.is_valid()) {
			HBoxContainer *rep_row = memnew(HBoxContainer);
			rep_row->add_theme_constant_override("separation", Math::round(6 * EDSCALE));
			ColorRect *led = memnew(ColorRect);
			led->set_custom_minimum_size(Size2(10, 10) * EDSCALE);
			led->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
			led->set_color(Color(0.25f, 0.28f, 0.32f, 1.0f));
			rep_row->add_child(led);
			Label *rate_lbl = memnew(Label);
			rate_lbl->set_text("0.0 Hz");
			rate_lbl->set_modulate(Color(0.85f, 0.9f, 0.95f));
			rep_row->add_child(rate_lbl);
			gn->add_child(rep_row);
			repeat_led_map.insert(nid, led);
			repeat_rate_label_map.insert(nid, rate_lbl);
		}

		if (Ref<AudioStreamDynamicNodeMapRangeCurve> mr = dnode; mr.is_valid()) {
			Label *rng_lbl = memnew(Label);
			rng_lbl->set_text(vformat("[%.2f..%.2f] -> [%.2f..%.2f]%s", mr->get_in_min(), mr->get_in_max(), mr->get_out_min(), mr->get_out_max(), mr->get_clamp() ? " (clamped)" : ""));
			rng_lbl->set_modulate(Color(0.76f, 0.80f, 0.86f));
			gn->add_child(rng_lbl);
			make_scalar_badge(gn, nid);
		} else if (Ref<AudioStreamDynamicNodeParamSmoother> sm = dnode; sm.is_valid()) {
			Label *sm_lbl = memnew(Label);
			sm_lbl->set_text(vformat("atk %.0fms / rel %.0fms", sm->get_attack_ms(), sm->get_release_ms()));
			sm_lbl->set_modulate(Color(0.76f, 0.80f, 0.86f));
			gn->add_child(sm_lbl);
			make_scalar_badge(gn, nid);
		} else if (Object::cast_to<AudioStreamDynamicNodeMath>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeMathFunc>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeClamp>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeRemap>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeLerp>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeSelect>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeParamFloat>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeParamInt>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeLFO>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeADSR>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeGain>(dnode.ptr())) {
			make_scalar_badge(gn, nid);
		} else if (Object::cast_to<AudioStreamDynamicNodeCompare>(dnode.ptr()) ||
				Object::cast_to<AudioStreamDynamicNodeParamBool>(dnode.ptr())) {
			make_scalar_badge(gn, nid, true);
		}

		int max_v = 0;
		if (Ref<AudioStreamDynamicNodeWavePlayer> wp = dnode; wp.is_valid()) {
			max_v = wp->get_max_voices();
		} else if (Ref<AudioStreamDynamicNodeRandomContainer> rc = dnode; rc.is_valid()) {
			max_v = rc->get_max_voices();
		} else if (Ref<AudioStreamDynamicNodeSequenceContainer> sc = dnode; sc.is_valid()) {
			max_v = sc->get_max_voices();
		}
		if (max_v > 0) {
			Label *v_lbl = memnew(Label);
			v_lbl->set_text(vformat("Voices: 0 / %d", max_v));
			v_lbl->set_modulate(Color(0.72f, 0.78f, 0.84f));
			gn->add_child(v_lbl);
			voice_count_label_map.insert(nid, v_lbl);
		}

		graph_edit->add_child(gn);
		if (selected_ids.has(nid) || (inspected_obj && inspected_obj == dnode.ptr())) {
			gn->set_selected(true);
		}
		graph_node_map.insert(nid, gn);
	}

	for (int i = 0; i < conns.size(); i++) {
		const auto &c = conns[i];
		if (graph_node_map.has(c.from_node) && graph_node_map.has(c.to_node)) {
			graph_edit->connect_node(itos(c.from_node), c.from_port, itos(c.to_node), c.to_port);
		}
	}

	updating_graph = false;
	_update_toolbar_state();
}

void AudioStreamDynamicEditor::_rebuild_parameters() {
	if (!param_list_vbox) {
		return;
	}
	updating_params = true;
	param_game_value_labels.clear();
	for (int i = param_list_vbox->get_child_count() - 1; i >= 0; i--) {
		Node *child = param_list_vbox->get_child(i);
		param_list_vbox->remove_child(child);
		child->queue_free();
	}

	if (stream.is_null()) {
		updating_params = false;
		return;
	}

	PackedInt32Array all_ids = stream->get_node_ids();
	List<AudioStream::Parameter> plist;
	stream->get_parameter_list(&plist);

	for (const AudioStream::Parameter &p : plist) {
		const StringName pname = p.property.name;
		const int reg_idx = stream->find_parameter(pname);
		AudioStreamDynamic::ParamType ptype = AudioStreamDynamic::PARAM_FLOAT;
		float pmin = 0.0f, pmax = 1.0f;
		PackedStringArray popts;

		if (reg_idx >= 0) {
			ptype = stream->get_parameter_type(reg_idx);
			pmin = stream->get_parameter_min(reg_idx);
			pmax = stream->get_parameter_max(reg_idx);
			popts = stream->get_parameter_options(reg_idx);
		} else {
			// Read accurate min/max/options/type from matching graph parameter node!
			for (int i = 0; i < all_ids.size(); i++) {
				Ref<AudioStreamDynamicNode> n = stream->get_node(all_ids[i]);
				if (Ref<AudioStreamDynamicNodeParamFloat> pf = n; pf.is_valid() && pf->get_param_name() == pname) {
					ptype = AudioStreamDynamic::PARAM_FLOAT;
					pmin = pf->get_min_value();
					pmax = pf->get_max_value();
					break;
				} else if (Ref<AudioStreamDynamicNodeParamInt> pi = n; pi.is_valid() && pi->get_param_name() == pname) {
					ptype = AudioStreamDynamic::PARAM_INT;
					pmin = (float)pi->get_min_value();
					pmax = (float)pi->get_max_value();
					break;
				} else if (Ref<AudioStreamDynamicNodeParamBool> pb = n; pb.is_valid() && pb->get_param_name() == pname) {
					ptype = AudioStreamDynamic::PARAM_BOOL;
					break;
				} else if (Ref<AudioStreamDynamicNodeParamString> ps = n; ps.is_valid() && ps->get_param_name() == pname) {
					ptype = AudioStreamDynamic::PARAM_STRING;
					popts = ps->get_options();
					break;
				} else if (Ref<AudioStreamDynamicNodeTriggerInput> ti = n; ti.is_valid() && ti->get_param_name() == pname) {
					ptype = AudioStreamDynamic::PARAM_TRIGGER;
					break;
				}
			}
		}

		PanelContainer *card_panel = memnew(PanelContainer);
		param_list_vbox->add_child(card_panel);

		VBoxContainer *card = memnew(VBoxContainer);
		card_panel->add_child(card);

		HBoxContainer *top_row = memnew(HBoxContainer);
		top_row->add_theme_constant_override("separation", Math::round(4 * EDSCALE));
		card->add_child(top_row);

		AudioStreamDynamicNode::PortType dot_type = AudioStreamDynamicNode::PORT_TYPE_FLOAT;
		switch (ptype) {
			case AudioStreamDynamic::PARAM_INT:
				dot_type = AudioStreamDynamicNode::PORT_TYPE_INT;
				break;
			case AudioStreamDynamic::PARAM_BOOL:
				dot_type = AudioStreamDynamicNode::PORT_TYPE_BOOL;
				break;
			case AudioStreamDynamic::PARAM_STRING:
				dot_type = AudioStreamDynamicNode::PORT_TYPE_STRING;
				break;
			case AudioStreamDynamic::PARAM_TRIGGER:
				dot_type = AudioStreamDynamicNode::PORT_TYPE_TRIGGER;
				break;
			default:
				break;
		}
		ColorRect *dot = memnew(ColorRect);
		dot->set_custom_minimum_size(Size2(8, 8) * EDSCALE);
		dot->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
		dot->set_color(_get_port_color(dot_type));
		top_row->add_child(dot);

		Label *name_lbl = memnew(Label);
		name_lbl->set_text(String(pname));
		name_lbl->set_h_size_flags(SIZE_EXPAND_FILL);
		name_lbl->set_clip_text(true);
		name_lbl->set_tooltip_text(String(pname));
		top_row->add_child(name_lbl);

		if (ptype != AudioStreamDynamic::PARAM_TRIGGER) {
			Label *game_val_lbl = memnew(Label);
			game_val_lbl->set_text("");
			game_val_lbl->set_visible(false);
			game_val_lbl->set_modulate(Color(0.48f, 0.95f, 0.62f));
			game_val_lbl->add_theme_font_size_override("font_size", Math::round(10 * EDSCALE));
			top_row->add_child(game_val_lbl);
			param_game_value_labels.insert(pname, game_val_lbl);
		}

		Button *spawn_btn = memnew(Button);
		spawn_btn->set_text("+");
		spawn_btn->set_flat(true);
		spawn_btn->set_tooltip_text(TTR("Spawn parameter node in graph"));
		spawn_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_spawn_param_node_pressed).bind(pname, (int)ptype, pmin, pmax, popts, p.default_value));
		top_row->add_child(spawn_btn);

		if (reg_idx >= 0) {
			Button *param_del_btn = memnew(Button);
			param_del_btn->set_text("x");
			param_del_btn->set_flat(true);
			param_del_btn->set_tooltip_text(TTR("Remove parameter"));
			param_del_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_remove_param_pressed).bind(reg_idx));
			top_row->add_child(param_del_btn);
		}

		Variant cur_val = live_param_cache.has(pname) ? live_param_cache[pname] : p.default_value;

		switch (ptype) {
			case AudioStreamDynamic::PARAM_FLOAT: {
				HBoxContainer *ctrl_row = memnew(HBoxContainer);
				card->add_child(ctrl_row);

				HSlider *slider = memnew(HSlider);
				slider->set_min(pmin);
				slider->set_max(MAX(pmax, pmin + 0.001f));
				slider->set_step(0.001);
				slider->set_value(float(cur_val));
				slider->set_h_size_flags(SIZE_EXPAND_FILL);
				ctrl_row->add_child(slider);

				SpinBox *spin = memnew(SpinBox);
				spin->set_min(pmin);
				spin->set_max(MAX(pmax, pmin + 0.001f));
				spin->set_step(0.01);
				spin->set_allow_greater(true);
				spin->set_allow_lesser(true);
				spin->set_value(float(cur_val));
				ctrl_row->add_child(spin);

				slider->connect(SceneStringName(value_changed), callable_mp(static_cast<Range *>(spin), &Range::set_value_no_signal));
				spin->connect(SceneStringName(value_changed), callable_mp(static_cast<Range *>(slider), &Range::set_value_no_signal));
				slider->connect(SceneStringName(value_changed), callable_mp(this, &AudioStreamDynamicEditor::_set_live_param_float).bind(pname));
				spin->connect(SceneStringName(value_changed), callable_mp(this, &AudioStreamDynamicEditor::_set_live_param_float).bind(pname));
			} break;

			case AudioStreamDynamic::PARAM_INT: {
				SpinBox *spin = memnew(SpinBox);
				spin->set_min(pmin);
				spin->set_max(MAX(pmax, pmin + 1.0f));
				spin->set_step(1.0);
				spin->set_use_rounded_values(true);
				spin->set_allow_greater(true);
				spin->set_allow_lesser(true);
				spin->set_value(int(cur_val));
				spin->connect(SceneStringName(value_changed), callable_mp(this, &AudioStreamDynamicEditor::_set_live_param_int).bind(pname));
				card->add_child(spin);
			} break;

			case AudioStreamDynamic::PARAM_BOOL: {
				CheckButton *chk = memnew(CheckButton);
				chk->set_text(TTR("Active"));
				chk->set_pressed_no_signal(bool(cur_val));
				chk->connect(SceneStringName(toggled), callable_mp(this, &AudioStreamDynamicEditor::_set_live_param_bool).bind(pname));
				card->add_child(chk);
			} break;

			case AudioStreamDynamic::PARAM_STRING: {
				if (!popts.is_empty()) {
					OptionButton *opt = memnew(OptionButton);
					int sel = 0;
					for (int k = 0; k < popts.size(); k++) {
						opt->add_item(popts[k], k);
						if (popts[k] == String(cur_val)) {
							sel = k;
						}
					}
					opt->select(sel);
					opt->connect(SceneStringName(item_selected), callable_mp(this, &AudioStreamDynamicEditor::_set_live_param_string_opt).bind(popts, pname));
					card->add_child(opt);
				} else {
					LineEdit *le = memnew(LineEdit);
					le->set_text(String(cur_val));
					le->connect(SceneStringName(text_changed), callable_mp(this, &AudioStreamDynamicEditor::_set_live_param_string).bind(pname));
					card->add_child(le);
				}
			} break;

			case AudioStreamDynamic::PARAM_TRIGGER: {
				Button *trig_btn = memnew(Button);
				trig_btn->set_text(vformat("Trigger: %s", pname));
				trig_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_trigger_live_param).bind(pname));
				card->add_child(trig_btn);
			} break;
		}
	}

	updating_params = false;
}

// ---------------------------------------------------------------------------
// Inline Control Callbacks (No rebuild mid-drag)
// ---------------------------------------------------------------------------

void AudioStreamDynamicEditor::_on_inline_float_changed(double p_val, int p_node_id, const StringName &p_prop) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNode> dnode = stream->get_node(p_node_id);
	if (dnode.is_null()) {
		return;
	}
	updating_inline = true;
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(vformat(TTR("Edit %s"), p_prop), UndoRedo::MERGE_ENDS);
	ur->add_do_property(dnode.ptr(), p_prop, (float)p_val);
	ur->add_undo_property(dnode.ptr(), p_prop, dnode->get(p_prop));
	ur->commit_action();
	if (inspector && inspector->get_edited_object() == dnode.ptr()) {
		inspector->update_tree();
	}
	updating_inline = false;
}

void AudioStreamDynamicEditor::_on_inline_option_selected(int p_idx, int p_node_id, const StringName &p_prop) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNode> dnode = stream->get_node(p_node_id);
	if (dnode.is_null()) {
		return;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(vformat(TTR("Change %s"), p_prop));
	ur->add_do_property(dnode.ptr(), p_prop, p_idx);
	ur->add_undo_property(dnode.ptr(), p_prop, dnode->get(p_prop));
	ur->commit_action();
	if (inspector && inspector->get_edited_object() == dnode.ptr()) {
		inspector->update_tree();
	}
}

void AudioStreamDynamicEditor::_on_inline_bool_toggled(bool p_val, int p_node_id, const StringName &p_prop) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNode> dnode = stream->get_node(p_node_id);
	if (dnode.is_null()) {
		return;
	}
	updating_inline = true;
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(vformat(TTR("Toggle %s"), p_prop));
	ur->add_do_property(dnode.ptr(), p_prop, p_val);
	ur->add_undo_property(dnode.ptr(), p_prop, dnode->get(p_prop));
	ur->commit_action();
	if (inspector && inspector->get_edited_object() == dnode.ptr()) {
		inspector->update_tree();
	}
	updating_inline = false;
}

void AudioStreamDynamicEditor::_on_inline_int_changed(double p_val, int p_node_id, const StringName &p_prop) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNode> dnode = stream->get_node(p_node_id);
	if (dnode.is_null()) {
		return;
	}
	const int iv = (int)Math::round(p_val);
	if (int(dnode->get(p_prop)) == iv) {
		return;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(vformat(TTR("Edit %s"), p_prop));
	ur->add_do_property(dnode.ptr(), p_prop, iv);
	ur->add_undo_property(dnode.ptr(), p_prop, dnode->get(p_prop));
	ur->commit_action();
	if (inspector && inspector->get_edited_object() == dnode.ptr()) {
		inspector->update_tree();
	}
}

void AudioStreamDynamicEditor::_set_updating_inline(bool p_flag) {
	updating_inline = p_flag;
}

void AudioStreamDynamicEditor::_on_eq_preview_commit(int p_node_id, const PackedFloat32Array &p_old_divs, const PackedFloat32Array &p_old_gains, const PackedFloat32Array &p_new_divs, const PackedFloat32Array &p_new_gains) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNodeEqualizer> eq = stream->get_node(p_node_id);
	if (eq.is_null()) {
		return;
	}
	if (p_old_divs == p_new_divs && p_old_gains == p_new_gains) {
		return;
	}
	updating_inline = true;
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Edit Equalizer"));
	ur->add_do_property(eq.ptr(), SNAME("divider_frequencies"), p_new_divs);
	ur->add_undo_property(eq.ptr(), SNAME("divider_frequencies"), p_old_divs);
	ur->add_do_property(eq.ptr(), SNAME("band_gains_db"), p_new_gains);
	ur->add_undo_property(eq.ptr(), SNAME("band_gains_db"), p_old_gains);
	ur->commit_action();
	if (inspector && inspector->get_edited_object() == eq.ptr()) {
		inspector->update_tree();
	}
	updating_inline = false;
}

void AudioStreamDynamicEditor::_on_eq_reset_flat(int p_node_id) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNodeEqualizer> eq = stream->get_node(p_node_id);
	if (eq.is_null()) {
		return;
	}
	PackedFloat32Array zeros;
	zeros.resize(eq->get_band_count());
	for (int i = 0; i < zeros.size(); i++) {
		zeros.write[i] = 0.0f;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Reset Equalizer Flat"));
	ur->add_do_property(eq.ptr(), SNAME("band_gains_db"), zeros);
	ur->add_undo_property(eq.ptr(), SNAME("band_gains_db"), eq->get_band_gains_db());
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_eq_reset_dividers(int p_node_id) {
	if (stream.is_null()) {
		return;
	}
	Ref<AudioStreamDynamicNodeEqualizer> eq = stream->get_node(p_node_id);
	if (eq.is_null()) {
		return;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Reset Equalizer Dividers"));
	ur->add_do_property(eq.ptr(), SNAME("divider_frequencies"), AudioStreamDynamicNodeEqualizer::compute_default_dividers(eq->get_band_count()));
	ur->add_undo_property(eq.ptr(), SNAME("divider_frequencies"), eq->get_divider_frequencies());
	ur->commit_action();
}

// ---------------------------------------------------------------------------
// Selection, Framing & Clipboard (Ctrl+C / Ctrl+V / Ctrl+X / Ctrl+D)
// ---------------------------------------------------------------------------

Vector<int> AudioStreamDynamicEditor::_get_selected_node_ids(bool p_exclude_output) const {
	Vector<int> out;
	for (const KeyValue<int, GraphNode *> &kv : graph_node_map) {
		if (kv.value && kv.value->is_selected()) {
			if (p_exclude_output && kv.key == AudioStreamDynamic::NODE_ID_OUTPUT) {
				continue;
			}
			out.push_back(kv.key);
		}
	}
	return out;
}

void AudioStreamDynamicEditor::_select_node_ids_deferred(const PackedInt32Array &p_ids) {
	HashSet<int> want;
	for (int i = 0; i < p_ids.size(); i++) {
		want.insert(p_ids[i]);
	}
	for (KeyValue<int, GraphNode *> &kv : graph_node_map) {
		if (kv.value) {
			kv.value->set_selected(want.has(kv.key));
		}
	}
	if (p_ids.size() == 1 && stream.is_valid() && inspector) {
		Ref<AudioStreamDynamicNode> dnode = stream->get_node(p_ids[0]);
		if (dnode.is_valid()) {
			inspector->edit(dnode.ptr());
		}
	}
	_update_toolbar_state();
}

void AudioStreamDynamicEditor::_frame_nodes(bool p_selected_only) {
	if (!graph_edit || graph_node_map.is_empty()) {
		return;
	}
	bool has_bounds = false;
	Rect2 bounds;
	for (const KeyValue<int, GraphNode *> &kv : graph_node_map) {
		if (!kv.value) {
			continue;
		}
		if (p_selected_only && !kv.value->is_selected()) {
			continue;
		}
		Size2 sz = kv.value->get_size();
		if (sz.x < 10.0f) {
			sz = kv.value->get_combined_minimum_size();
		}
		Rect2 r(kv.value->get_position_offset(), sz);
		if (!has_bounds) {
			bounds = r;
			has_bounds = true;
		} else {
			bounds = bounds.merge(r);
		}
	}
	if (!has_bounds) {
		return;
	}
	const float pad = 80.0f * EDSCALE;
	bounds = bounds.grow(pad);
	const Size2 view_sz = graph_edit->get_size();
	if (view_sz.x <= 1.0f || view_sz.y <= 1.0f) {
		return;
	}
	const float zx = view_sz.x / MAX(1.0f, bounds.size.x);
	const float zy = view_sz.y / MAX(1.0f, bounds.size.y);
	const float zoom = CLAMP(MIN(zx, zy), graph_edit->get_zoom_min(), 1.25f);
	graph_edit->set_zoom(zoom);
	const Vector2 center = bounds.get_center();
	graph_edit->set_scroll_offset(center * zoom - view_sz * 0.5f);
}

void AudioStreamDynamicEditor::_copy_selected_nodes() {
	if (stream.is_null()) {
		return;
	}
	Vector<int> sel = _get_selected_node_ids(true);
	if (sel.is_empty()) {
		return;
	}
	clipboard.clear();
	paste_cascade_count = 0;

	HashMap<int, int> old_to_clip_idx;
	Vector2 centroid;
	for (int i = 0; i < sel.size(); i++) {
		const int nid = sel[i];
		Ref<AudioStreamDynamicNode> src = stream->get_node(nid);
		if (src.is_null()) {
			continue;
		}
		const Vector2 pos = stream->get_node_position(nid);
		centroid += pos;
		old_to_clip_idx.insert(nid, clipboard.nodes.size());
		clipboard.nodes.push_back({ _duplicate_dynamic_node(src), pos });
	}
	if (clipboard.nodes.is_empty()) {
		return;
	}
	centroid /= (float)clipboard.nodes.size();
	for (int i = 0; i < clipboard.nodes.size(); i++) {
		clipboard.nodes.write[i].rel_pos -= centroid;
	}

	const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
	for (int i = 0; i < conns.size(); i++) {
		const int *fi = old_to_clip_idx.getptr(conns[i].from_node);
		const int *ti = old_to_clip_idx.getptr(conns[i].to_node);
		if (fi && ti) {
			clipboard.connections.push_back({ *fi, conns[i].from_port, *ti, conns[i].to_port });
		}
	}
	_update_toolbar_state();
}

void AudioStreamDynamicEditor::_paste_nodes_at(const Vector2 &p_target_center) {
	if (stream.is_null() || clipboard.is_empty()) {
		return;
	}
	PackedInt32Array new_ids;
	new_ids.resize(clipboard.nodes.size());

	int next_id = 1;
	for (int i = 0; i < clipboard.nodes.size(); i++) {
		while (stream->has_node(next_id) || next_id == AudioStreamDynamic::NODE_ID_OUTPUT) {
			next_id++;
		}
		new_ids.write[i] = next_id++;
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Paste Dynamic Audio Nodes"));
	for (int i = 0; i < clipboard.nodes.size(); i++) {
		Ref<AudioStreamDynamicNode> cloned = _duplicate_dynamic_node(clipboard.nodes[i].node);
		Vector2 pos = p_target_center + clipboard.nodes[i].rel_pos;
		ur->add_do_method(stream.ptr(), "add_node", cloned, pos, new_ids[i]);
		ur->add_undo_method(stream.ptr(), "remove_node", new_ids[i]);
	}
	for (int i = 0; i < clipboard.connections.size(); i++) {
		const ClipboardConn &c = clipboard.connections[i];
		ur->add_do_method(stream.ptr(), "connect_nodes", new_ids[c.from_idx], c.from_port, new_ids[c.to_idx], c.to_port);
		ur->add_undo_method(stream.ptr(), "disconnect_nodes", new_ids[c.from_idx], c.from_port, new_ids[c.to_idx], c.to_port);
	}
	ur->commit_action();

	MessageQueue::get_singleton()->push_callable(callable_mp(this, &AudioStreamDynamicEditor::_select_node_ids_deferred).bind(new_ids));
}

void AudioStreamDynamicEditor::_on_copy_nodes_request() {
	_copy_selected_nodes();
}

void AudioStreamDynamicEditor::_on_cut_nodes_request() {
	if (stream.is_null()) {
		return;
	}
	Vector<int> sel = _get_selected_node_ids(true);
	if (sel.is_empty()) {
		return;
	}
	_copy_selected_nodes();
	TypedArray<StringName> arr;
	for (int i = 0; i < sel.size(); i++) {
		arr.push_back(StringName(itos(sel[i])));
	}
	_on_delete_nodes_request(arr);
}

void AudioStreamDynamicEditor::_on_paste_nodes_request() {
	if (stream.is_null() || clipboard.is_empty() || !graph_edit) {
		return;
	}
	Vector2 target;
	const Vector2 local_mouse = graph_edit->get_local_mouse_position();
	if (Rect2(Vector2(), graph_edit->get_size()).has_point(local_mouse)) {
		target = (local_mouse + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
	} else {
		target = (graph_edit->get_size() * 0.5f + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
		target += Vector2(32, 32) * (float)paste_cascade_count;
		paste_cascade_count++;
	}
	_paste_nodes_at(target);
}

void AudioStreamDynamicEditor::_on_duplicate_nodes_request() {
	if (stream.is_null()) {
		return;
	}
	Vector<int> sel = _get_selected_node_ids(true);
	if (sel.is_empty()) {
		return;
	}
	ClipboardData saved = clipboard;
	int saved_cascade = paste_cascade_count;

	_copy_selected_nodes();
	if (!clipboard.is_empty()) {
		Vector2 centroid;
		for (int i = 0; i < sel.size(); i++) {
			centroid += stream->get_node_position(sel[i]);
		}
		centroid /= (float)sel.size();
		_paste_nodes_at(centroid + Vector2(40, 40));
	}

	clipboard = saved;
	paste_cascade_count = saved_cascade;
	_update_toolbar_state();
}

void AudioStreamDynamicEditor::_on_delete_selected_pressed() {
	Vector<int> sel = _get_selected_node_ids(true);
	if (sel.is_empty()) {
		return;
	}
	TypedArray<StringName> arr;
	for (int i = 0; i < sel.size(); i++) {
		arr.push_back(StringName(itos(sel[i])));
	}
	_on_delete_nodes_request(arr);
}

void AudioStreamDynamicEditor::_on_disconnect_selected_nodes() {
	if (stream.is_null()) {
		return;
	}
	Vector<int> sel = _get_selected_node_ids(false);
	if (sel.is_empty()) {
		return;
	}
	HashSet<int> sel_set;
	for (int i = 0; i < sel.size(); i++) {
		sel_set.insert(sel[i]);
	}
	const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
	Vector<AudioStreamDynamic::Connection> to_remove;
	for (int i = 0; i < conns.size(); i++) {
		if (sel_set.has(conns[i].from_node) || sel_set.has(conns[i].to_node)) {
			to_remove.push_back(conns[i]);
		}
	}
	if (to_remove.is_empty()) {
		return;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Disconnect Selected Nodes"));
	for (int i = 0; i < to_remove.size(); i++) {
		const auto &c = to_remove[i];
		ur->add_do_method(stream.ptr(), "disconnect_nodes", c.from_node, c.from_port, c.to_node, c.to_port);
		ur->add_undo_method(stream.ptr(), "connect_nodes", c.from_node, c.from_port, c.to_node, c.to_port);
	}
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_context_menu_id_pressed(int p_id) {
	switch (p_id) {
		case CTX_ADD_NODE: {
			PendingWireContext ctx;
			_open_create_dialog(last_popup_screen_pos, last_popup_graph_pos, ctx);
		} break;
		case CTX_COPY:
			_on_copy_nodes_request();
			break;
		case CTX_CUT:
			_on_cut_nodes_request();
			break;
		case CTX_PASTE:
			_paste_nodes_at(last_popup_graph_pos);
			break;
		case CTX_DUPLICATE:
			_on_duplicate_nodes_request();
			break;
		case CTX_DELETE:
			_on_delete_selected_pressed();
			break;
		case CTX_DISCONNECT_SELECTED:
			_on_disconnect_selected_nodes();
			break;
		case CTX_FRAME_SELECTED:
			_frame_nodes(!_get_selected_node_ids(false).is_empty());
			break;
	}
}

void AudioStreamDynamicEditor::_on_toolbar_add_node() {
	if (stream.is_null() || !graph_edit) {
		return;
	}
	PendingWireContext ctx;
	Vector2 local_pos = graph_edit->get_local_mouse_position();
	if (!Rect2(Vector2(), graph_edit->get_size()).has_point(local_pos)) {
		local_pos = graph_edit->get_size() * 0.5f;
	}
	ctx.graph_pos = (local_pos + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
	_open_create_dialog(graph_edit->get_screen_position() + local_pos, ctx.graph_pos, ctx);
}

// ---------------------------------------------------------------------------
// Live Parameter Control
// ---------------------------------------------------------------------------

void AudioStreamDynamicEditor::_set_live_param(const StringName &p_name, const Variant &p_val) {
	live_param_cache[p_name] = p_val;
	if (audition_player && audition_player->has_stream_playback()) {
		Ref<AudioStreamPlayback> pb = audition_player->get_stream_playback();
		if (pb.is_valid()) {
			pb->set_parameter(p_name, p_val);
		}
	}
	if ((!audition_player || !audition_player->is_playing()) && _is_watching_remote_game()) {
		Array args;
		args.push_back(stream->get_path());
		args.push_back(selected_game_instance_id);
		args.push_back(p_name);
		args.push_back(p_val);
		debugger_plugin->send_message("audio_stream_dynamic:set_param", args);
	}
}

void AudioStreamDynamicEditor::_set_live_param_float(double p_val, const StringName &p_name) {
	_set_live_param(p_name, (float)p_val);
}

void AudioStreamDynamicEditor::_set_live_param_int(double p_val, const StringName &p_name) {
	_set_live_param(p_name, (int)Math::round(p_val));
}

void AudioStreamDynamicEditor::_set_live_param_bool(bool p_val, const StringName &p_name) {
	_set_live_param(p_name, p_val);
}

void AudioStreamDynamicEditor::_set_live_param_string(const String &p_val, const StringName &p_name) {
	_set_live_param(p_name, p_val);
}

void AudioStreamDynamicEditor::_set_live_param_string_opt(int p_idx, const PackedStringArray &p_opts, const StringName &p_name) {
	if (p_idx >= 0 && p_idx < p_opts.size()) {
		_set_live_param(p_name, p_opts[p_idx]);
	}
}

void AudioStreamDynamicEditor::_trigger_live_param(const StringName &p_name) {
	if ((!audition_player || !audition_player->is_playing()) && _is_watching_remote_game()) {
		Array args;
		args.push_back(stream->get_path());
		args.push_back(selected_game_instance_id);
		args.push_back(p_name);
		debugger_plugin->send_message("audio_stream_dynamic:trigger", args);
		return;
	}
	if (audition_player && !audition_player->is_playing()) {
		_on_play_pressed();
	}
	if (audition_player && audition_player->has_stream_playback()) {
		Ref<AudioStreamPlaybackDynamic> pb = audition_player->get_stream_playback();
		if (pb.is_valid()) {
			pb->trigger(p_name);
		}
	}
}

void AudioStreamDynamicEditor::_on_play_pressed() {
	if (stream.is_null() || !audition_player) {
		return;
	}
	reload_pending = false;
	// Force fresh compile so reimported audio/loop settings take effect immediately.
	stream->compile();

	audition_player->stop();
	audition_player->set_stream(stream);
	audition_player->play();

	Ref<AudioStreamPlayback> pb = audition_player->get_stream_playback();
	if (pb.is_valid()) {
		// Push all current effective parameters (live_param_cache overrides fresh defaults)
		// to overwrite any stale cached values inside AudioStreamPlayerInternal::playback_parameters.
		List<AudioStream::Parameter> params;
		stream->get_parameter_list(&params);
		for (const AudioStream::Parameter &p : params) {
			const StringName pname = p.property.name;
			const Variant val = live_param_cache.has(pname) ? live_param_cache[pname] : p.default_value;
			pb->set_parameter(pname, val);
		}
		for (const KeyValue<StringName, Variant> &kv : live_param_cache) {
			pb->set_parameter(kv.key, kv.value);
		}
	}
}

void AudioStreamDynamicEditor::_on_stop_pressed() {
	reload_pending = false;
	if (audition_player) {
		audition_player->stop();
	}
	if (graph_edit) {
		graph_edit->reset_all_connection_activity();
	}
	if (level_meter) {
		level_meter->set_peaks_linear(0.0f, 0.0f, 1.0f);
	}
}

void AudioStreamDynamicEditor::_on_add_param_pressed() {
	if (stream.is_null() || !new_param_name) {
		return;
	}
	String name_str = new_param_name->get_text().strip_edges();
	if (name_str.is_empty()) {
		return;
	}
	const AudioStreamDynamic::ParamType ptype = AudioStreamDynamic::ParamType(new_param_type->get_selected_id());
	Variant def_val;
	switch (ptype) {
		case AudioStreamDynamic::PARAM_FLOAT:
			def_val = 0.0f;
			break;
		case AudioStreamDynamic::PARAM_INT:
			def_val = 0;
			break;
		case AudioStreamDynamic::PARAM_BOOL:
			def_val = false;
			break;
		case AudioStreamDynamic::PARAM_STRING:
			def_val = String("default");
			break;
		case AudioStreamDynamic::PARAM_TRIGGER:
			def_val = false;
			break;
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Add Dynamic Audio Parameter"));
	ur->add_do_method(stream.ptr(), "add_parameter", StringName(name_str), (int)ptype, def_val, 0.0f, 1.0f, PackedStringArray());
	ur->add_undo_method(stream.ptr(), "remove_parameter", stream->get_parameter_count());
	ur->commit_action();

	new_param_name->clear();
}

void AudioStreamDynamicEditor::_on_remove_param_pressed(int p_idx) {
	if (stream.is_null() || p_idx < 0 || p_idx >= stream->get_parameter_count()) {
		return;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Remove Dynamic Audio Parameter"));
	ur->add_do_method(stream.ptr(), "remove_parameter", p_idx);
	ur->add_undo_method(stream.ptr(), "add_parameter",
			stream->get_parameter_name(p_idx),
			(int)stream->get_parameter_type(p_idx),
			stream->get_parameter_default(p_idx),
			stream->get_parameter_min(p_idx),
			stream->get_parameter_max(p_idx),
			stream->get_parameter_options(p_idx));
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_reset_params_pressed() {
	live_param_cache.clear();
	_rebuild_parameters();
	if (stream.is_valid() && audition_player && audition_player->has_stream_playback()) {
		Ref<AudioStreamPlayback> pb = audition_player->get_stream_playback();
		if (pb.is_valid()) {
			List<AudioStream::Parameter> plist;
			stream->get_parameter_list(&plist);
			for (const AudioStream::Parameter &p : plist) {
				pb->set_parameter(p.property.name, p.default_value);
			}
		}
	}
}

void AudioStreamDynamicEditor::_on_spawn_param_node_pressed(const StringName &p_name, int p_type, float p_min, float p_max, const PackedStringArray &p_opts, const Variant &p_def) {
	if (stream.is_null() || !graph_edit) {
		return;
	}
	Ref<AudioStreamDynamicNode> node;
	switch (AudioStreamDynamic::ParamType(p_type)) {
		case AudioStreamDynamic::PARAM_FLOAT: {
			Ref<AudioStreamDynamicNodeParamFloat> n;
			n.instantiate();
			n->set_param_name(p_name);
			n->set_min_value(p_min);
			n->set_max_value(p_max);
			n->set_default_value(float(p_def));
			node = n;
		} break;
		case AudioStreamDynamic::PARAM_INT: {
			Ref<AudioStreamDynamicNodeParamInt> n;
			n.instantiate();
			n->set_param_name(p_name);
			n->set_min_value((int)p_min);
			n->set_max_value((int)p_max);
			n->set_default_value(int(p_def));
			node = n;
		} break;
		case AudioStreamDynamic::PARAM_BOOL: {
			Ref<AudioStreamDynamicNodeParamBool> n;
			n.instantiate();
			n->set_param_name(p_name);
			n->set_default_value(bool(p_def));
			node = n;
		} break;
		case AudioStreamDynamic::PARAM_STRING: {
			Ref<AudioStreamDynamicNodeParamString> n;
			n.instantiate();
			n->set_param_name(p_name);
			n->set_default_value(String(p_def));
			n->set_options(p_opts);
			node = n;
		} break;
		case AudioStreamDynamic::PARAM_TRIGGER: {
			Ref<AudioStreamDynamicNodeTriggerInput> n;
			n.instantiate();
			n->set_param_name(p_name);
			node = n;
		} break;
	}
	if (node.is_null()) {
		return;
	}
	int new_id = 1;
	while (stream->has_node(new_id) || new_id == AudioStreamDynamic::NODE_ID_OUTPUT) {
		new_id++;
	}
	const Vector2 pos = (graph_edit->get_size() * 0.5f + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Spawn Parameter Node"));
	ur->add_do_method(stream.ptr(), "add_node", node, pos, new_id);
	ur->add_undo_method(stream.ptr(), "remove_node", new_id);
	ur->commit_action();

	PackedInt32Array sel;
	sel.push_back(new_id);
	MessageQueue::get_singleton()->push_callable(callable_mp(this, &AudioStreamDynamicEditor::_select_node_ids_deferred).bind(sel));
}

void AudioStreamDynamicEditor::_on_preset_selected(int p_id) {
	if (stream.is_null()) {
		return;
	}
	if (inspector) {
		inspector->edit(stream.ptr());
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Apply Dynamic Audio Preset"));
	ur->add_do_method(stream.ptr(), "apply_preset", p_id);
	ur->add_undo_property(stream.ptr(), "_parameters", stream->get("_parameters"));
	ur->add_undo_property(stream.ptr(), "_nodes", stream->get("_nodes"));
	ur->add_undo_property(stream.ptr(), "_connections", stream->get("_connections"));
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_arrange_pressed() {
	if (graph_edit) {
		graph_edit->arrange_nodes();
	}
}

void AudioStreamDynamicEditor::_on_frame_pressed() {
	_frame_nodes(!_get_selected_node_ids(false).is_empty());
}

// ---------------------------------------------------------------------------
// GraphEdit Signal Handlers
// ---------------------------------------------------------------------------

void AudioStreamDynamicEditor::_on_connection_request(const StringName &p_from, int p_from_port, const StringName &p_to, int p_to_port) {
	if (stream.is_null()) {
		return;
	}
	const int from_id = String(p_from).to_int();
	const int to_id = String(p_to).to_int();
	if (!stream->can_connect_nodes(from_id, p_from_port, to_id, p_to_port)) {
		return;
	}

	// Capture any existing non-trigger connection on the same input port so Undo restores it!
	Ref<AudioStreamDynamicNode> to_node = stream->get_node(to_id);
	Vector<AudioStreamDynamic::Connection> replaced;
	if (to_node.is_valid() && to_node->get_input_port_type(p_to_port) != AudioStreamDynamicNode::PORT_TYPE_TRIGGER) {
		const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
		for (int i = 0; i < conns.size(); i++) {
			if (conns[i].to_node == to_id && conns[i].to_port == p_to_port) {
				if (conns[i].from_node == from_id && conns[i].from_port == p_from_port) {
					return;
				}
				replaced.push_back(conns[i]);
			}
		}
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Connect Dynamic Audio Nodes"));
	ur->add_do_method(stream.ptr(), "connect_nodes", from_id, p_from_port, to_id, p_to_port);
	ur->add_undo_method(stream.ptr(), "disconnect_nodes", from_id, p_from_port, to_id, p_to_port);
	for (int i = 0; i < replaced.size(); i++) {
		ur->add_undo_method(stream.ptr(), "connect_nodes", replaced[i].from_node, replaced[i].from_port, replaced[i].to_node, replaced[i].to_port);
	}
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_disconnection_request(const StringName &p_from, int p_from_port, const StringName &p_to, int p_to_port) {
	if (stream.is_null()) {
		return;
	}
	const int from_id = String(p_from).to_int();
	const int to_id = String(p_to).to_int();
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Disconnect Dynamic Audio Nodes"));
	ur->add_do_method(stream.ptr(), "disconnect_nodes", from_id, p_from_port, to_id, p_to_port);
	ur->add_undo_method(stream.ptr(), "connect_nodes", from_id, p_from_port, to_id, p_to_port);
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_connection_to_empty(const StringName &p_from, int p_from_port, const Vector2 &p_release_pos) {
	if (stream.is_null()) {
		return;
	}
	const int nid = String(p_from).to_int();
	Ref<AudioStreamDynamicNode> node = stream->get_node(nid);
	if (node.is_null() || p_from_port < 0 || p_from_port >= node->get_output_port_count()) {
		return;
	}
	PendingWireContext ctx;
	ctx.active = true;
	ctx.from_output = true;
	ctx.node_id = nid;
	ctx.port = p_from_port;
	ctx.port_type = node->get_output_port_type(p_from_port);
	ctx.graph_pos = (p_release_pos + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
	_open_create_dialog(graph_edit->get_screen_position() + p_release_pos, ctx.graph_pos, ctx);
}

void AudioStreamDynamicEditor::_on_connection_from_empty(const StringName &p_to, int p_to_port, const Vector2 &p_release_pos) {
	if (stream.is_null()) {
		return;
	}
	const int nid = String(p_to).to_int();
	Ref<AudioStreamDynamicNode> node = stream->get_node(nid);
	if (node.is_null() || p_to_port < 0 || p_to_port >= node->get_input_port_count()) {
		return;
	}
	PendingWireContext ctx;
	ctx.active = true;
	ctx.from_output = false;
	ctx.node_id = nid;
	ctx.port = p_to_port;
	ctx.port_type = node->get_input_port_type(p_to_port);
	ctx.graph_pos = (p_release_pos + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
	_open_create_dialog(graph_edit->get_screen_position() + p_release_pos, ctx.graph_pos, ctx);
}

void AudioStreamDynamicEditor::_on_delete_nodes_request(const TypedArray<StringName> &p_nodes) {
	if (stream.is_null()) {
		return;
	}
	LocalVector<int> to_delete;
	for (int i = 0; i < p_nodes.size(); i++) {
		int nid = String(p_nodes[i]).to_int();
		if (nid != AudioStreamDynamic::NODE_ID_OUTPUT && stream->has_node(nid)) {
			to_delete.push_back(nid);
		}
	}
	if (to_delete.is_empty()) {
		return;
	}
	if (inspector) {
		inspector->edit(stream.ptr());
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Delete Dynamic Audio Nodes"));
	const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
	for (uint32_t i = 0; i < to_delete.size(); i++) {
		int nid = to_delete[i];
		ur->add_do_method(stream.ptr(), "remove_node", nid);
		ur->add_undo_method(stream.ptr(), "add_node", stream->get_node(nid), stream->get_node_position(nid), nid);
	}
	for (int c = 0; c < conns.size(); c++) {
		bool touches = false;
		for (uint32_t i = 0; i < to_delete.size(); i++) {
			if (conns[c].from_node == to_delete[i] || conns[c].to_node == to_delete[i]) {
				touches = true;
				break;
			}
		}
		if (touches) {
			ur->add_undo_method(stream.ptr(), "connect_nodes", conns[c].from_node, conns[c].from_port, conns[c].to_node, conns[c].to_port);
		}
	}
	ur->commit_action();
}

void AudioStreamDynamicEditor::_on_node_selected(Node *p_node) {
	_update_toolbar_state();
	if (stream.is_null() || !inspector) {
		return;
	}
	GraphNode *gn = Object::cast_to<GraphNode>(p_node);
	if (!gn) {
		return;
	}
	int nid = gn->get_meta("node_id", -1);
	Ref<AudioStreamDynamicNode> dnode = stream->get_node(nid);
	if (dnode.is_valid()) {
		inspector->edit(dnode.ptr());
	}
}

void AudioStreamDynamicEditor::_on_node_deselected(Node *p_node) {
	_update_toolbar_state();
	if (stream.is_valid() && inspector && _get_selected_node_ids(false).is_empty()) {
		inspector->edit(stream.ptr());
	}
}

void AudioStreamDynamicEditor::_on_begin_node_move() {
	if (stream.is_null()) {
		return;
	}
	drag_start_positions.clear();
	for (const KeyValue<int, GraphNode *> &kv : graph_node_map) {
		if (kv.value && kv.value->is_selected()) {
			drag_start_positions.insert(kv.key, kv.value->get_position_offset());
		}
	}
	moving_nodes = true;
}

void AudioStreamDynamicEditor::_on_end_node_move() {
	if (!moving_nodes || stream.is_null()) {
		moving_nodes = false;
		return;
	}
	moving_nodes = false;
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Move Dynamic Audio Nodes"));
	for (const KeyValue<int, Vector2> &kv : drag_start_positions) {
		if (GraphNode **gn_ptr = graph_node_map.getptr(kv.key)) {
			Vector2 new_pos = (*gn_ptr)->get_position_offset();
			if (new_pos != kv.value) {
				ur->add_do_method(stream.ptr(), "set_node_position", kv.key, new_pos);
				ur->add_undo_method(stream.ptr(), "set_node_position", kv.key, kv.value);
			}
		}
	}
	ur->commit_action();
	drag_start_positions.clear();
}

void AudioStreamDynamicEditor::_on_popup_request(const Vector2 &p_pos) {
	if (stream.is_null() || !graph_edit) {
		return;
	}
	Vector2 local_pos = p_pos == Vector2() ? (graph_edit->get_size() * 0.5f) : p_pos;
	last_popup_screen_pos = graph_edit->get_screen_position() + local_pos;
	last_popup_graph_pos = (local_pos + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);

	const bool has_sel = !_get_selected_node_ids(false).is_empty();
	const bool has_non_out_sel = !_get_selected_node_ids(true).is_empty();
	if ((has_sel || !clipboard.is_empty()) && context_menu) {
		context_menu->clear();
		context_menu->add_item(TTR("Add Node..."), CTX_ADD_NODE);
		context_menu->add_separator();
		context_menu->add_item(TTR("Copy (Ctrl+C)"), CTX_COPY);
		context_menu->set_item_disabled(context_menu->get_item_index(CTX_COPY), !has_non_out_sel);
		context_menu->add_item(TTR("Cut (Ctrl+X)"), CTX_CUT);
		context_menu->set_item_disabled(context_menu->get_item_index(CTX_CUT), !has_non_out_sel);
		context_menu->add_item(TTR("Paste Here (Ctrl+V)"), CTX_PASTE);
		context_menu->set_item_disabled(context_menu->get_item_index(CTX_PASTE), clipboard.is_empty());
		context_menu->add_item(TTR("Duplicate (Ctrl+D)"), CTX_DUPLICATE);
		context_menu->set_item_disabled(context_menu->get_item_index(CTX_DUPLICATE), !has_non_out_sel);
		context_menu->add_separator();
		context_menu->add_item(TTR("Disconnect Selected"), CTX_DISCONNECT_SELECTED);
		context_menu->set_item_disabled(context_menu->get_item_index(CTX_DISCONNECT_SELECTED), !has_sel);
		context_menu->add_item(TTR("Delete Selected"), CTX_DELETE);
		context_menu->set_item_disabled(context_menu->get_item_index(CTX_DELETE), !has_non_out_sel);
		context_menu->add_separator();
		context_menu->add_item(TTR("Frame Selected (F)"), CTX_FRAME_SELECTED);
		context_menu->set_position(last_popup_screen_pos);
		context_menu->reset_size();
		context_menu->popup();
		return;
	}

	PendingWireContext ctx;
	ctx.active = false;
	ctx.graph_pos = last_popup_graph_pos;
	_open_create_dialog(last_popup_screen_pos, ctx.graph_pos, ctx);
}

// ---------------------------------------------------------------------------
// Searchable Create Node Dialog (Cursor-anchored, Arrow/Enter navigation)
// ---------------------------------------------------------------------------

void AudioStreamDynamicEditor::_open_create_dialog(const Vector2 &p_screen_pos, const Vector2 &p_graph_pos, const PendingWireContext &p_wire) {
	pending_wire = p_wire;
	pending_wire.graph_pos = p_graph_pos;
	create_filter->clear();
	_update_create_tree();

	const Size2i dlg_sz = create_dialog->get_min_size();
	Rect2i usable = DisplayServer::get_singleton()->screen_get_usable_rect(DisplayServer::get_singleton()->window_get_current_screen());
	Point2i pos((int)p_screen_pos.x, (int)p_screen_pos.y);
	if (usable.size.x > 0 && usable.size.y > 0) {
		pos.x = CLAMP(pos.x, usable.position.x + 8, usable.position.x + MAX(8, usable.size.x - dlg_sz.x - 8));
		pos.y = CLAMP(pos.y, usable.position.y + 8, usable.position.y + MAX(8, usable.size.y - dlg_sz.y - 8));
	}
	create_dialog->set_position(pos);
	create_dialog->set_size(dlg_sz);
	create_dialog->popup();
	create_filter->grab_focus();
}

void AudioStreamDynamicEditor::_update_create_tree() {
	if (!create_tree) {
		return;
	}
	create_tree->clear();
	TreeItem *root = create_tree->create_item();
	String filter = create_filter ? create_filter->get_text().strip_edges().to_lower() : String();
	HashMap<String, TreeItem *> cat_items;
	TreeItem *first_leaf = nullptr;

	for (int i = 0; i < node_catalog.size(); i++) {
		const NodeDesc &nd = node_catalog[i];
		if (!filter.is_empty() &&
				nd.display_name.to_lower().find(filter) < 0 &&
				nd.category.to_lower().find(filter) < 0 &&
				nd.keywords.to_lower().find(filter) < 0) {
			continue;
		}
		if (pending_wire.active) {
			Object *obj = ClassDB::instantiate(nd.class_name);
			Ref<AudioStreamDynamicNode> probe = Ref<AudioStreamDynamicNode>(Object::cast_to<AudioStreamDynamicNode>(obj));
			if (probe.is_null()) {
				continue;
			}
			bool has_match = false;
			if (pending_wire.from_output) {
				for (int p = 0; p < probe->get_input_port_count(); p++) {
					if (_are_types_compatible(pending_wire.port_type, probe->get_input_port_type(p))) {
						has_match = true;
						break;
					}
				}
			} else {
				for (int p = 0; p < probe->get_output_port_count(); p++) {
					if (_are_types_compatible(probe->get_output_port_type(p), pending_wire.port_type)) {
						has_match = true;
						break;
					}
				}
			}
			if (!has_match) {
				continue;
			}
		}

		TreeItem *cat_item = nullptr;
		if (TreeItem **existing = cat_items.getptr(nd.category)) {
			cat_item = *existing;
		} else {
			cat_item = create_tree->create_item(root);
			cat_item->set_text(0, nd.category);
			cat_item->set_selectable(0, false);
			cat_item->set_custom_color(0, _get_category_color(nd.category).lightened(0.35f));
			cat_items.insert(nd.category, cat_item);
		}
		TreeItem *item = create_tree->create_item(cat_item);
		item->set_text(0, nd.display_name);
		item->set_metadata(0, i);
		if (!first_leaf) {
			first_leaf = item;
		}
	}

	if (first_leaf) {
		first_leaf->select(0);
		create_tree->scroll_to_item(first_leaf);
	}
}

void AudioStreamDynamicEditor::_on_create_filter_gui_input(const Ref<InputEvent> &p_event) {
	Ref<InputEventKey> k = p_event;
	if (k.is_null() || !k->is_pressed() || !create_tree) {
		return;
	}
	if (k->get_keycode() != Key::DOWN && k->get_keycode() != Key::UP) {
		return;
	}
	TreeItem *sel = create_tree->get_selected();
	TreeItem *next = nullptr;
	if (k->get_keycode() == Key::DOWN) {
		next = sel ? sel->get_next_visible(false) : nullptr;
		while (next && !next->is_selectable(0)) {
			next = next->get_next_visible(false);
		}
	} else {
		next = sel ? sel->get_prev_visible(false) : nullptr;
		while (next && !next->is_selectable(0)) {
			next = next->get_prev_visible(false);
		}
	}
	if (next && next->is_selectable(0)) {
		next->select(0);
		create_tree->scroll_to_item(next);
		create_filter->accept_event();
	}
}

void AudioStreamDynamicEditor::_confirm_create_node() {
	TreeItem *sel = create_tree ? create_tree->get_selected() : nullptr;
	if (!sel || sel->get_metadata(0).get_type() != Variant::INT) {
		return;
	}
	const int idx = int(sel->get_metadata(0));
	if (idx < 0 || idx >= node_catalog.size()) {
		return;
	}
	create_dialog->hide();
	_create_node_by_desc(node_catalog[idx], pending_wire.graph_pos, pending_wire);
	pending_wire.active = false;
}

void AudioStreamDynamicEditor::_create_node_by_desc(const NodeDesc &p_desc, const Vector2 &p_graph_pos, const PendingWireContext &p_wire) {
	if (stream.is_null()) {
		return;
	}
	Object *obj = ClassDB::instantiate(p_desc.class_name);
	Ref<AudioStreamDynamicNode> new_node = Ref<AudioStreamDynamicNode>(Object::cast_to<AudioStreamDynamicNode>(obj));
	if (new_node.is_null()) {
		return;
	}
	if (!p_desc.preset_prop.is_empty()) {
		new_node->set(StringName(p_desc.preset_prop), p_desc.preset_val);
	}

	int new_id = 1;
	while (stream->has_node(new_id) || new_id == AudioStreamDynamic::NODE_ID_OUTPUT) {
		new_id++;
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Add Dynamic Audio Node"));
	ur->add_do_method(stream.ptr(), "add_node", new_node, p_graph_pos, new_id);
	ur->add_undo_method(stream.ptr(), "remove_node", new_id);

	if (p_wire.active) {
		if (p_wire.from_output) {
			for (int p = 0; p < new_node->get_input_port_count(); p++) {
				if (_are_types_compatible(p_wire.port_type, new_node->get_input_port_type(p))) {
					ur->add_do_method(stream.ptr(), "connect_nodes", p_wire.node_id, p_wire.port, new_id, p);
					ur->add_undo_method(stream.ptr(), "disconnect_nodes", p_wire.node_id, p_wire.port, new_id, p);
					break;
				}
			}
		} else {
			for (int p = 0; p < new_node->get_output_port_count(); p++) {
				if (_are_types_compatible(new_node->get_output_port_type(p), p_wire.port_type)) {
					ur->add_do_method(stream.ptr(), "connect_nodes", new_id, p, p_wire.node_id, p_wire.port);
					ur->add_undo_method(stream.ptr(), "disconnect_nodes", new_id, p, p_wire.node_id, p_wire.port);
					break;
				}
			}
		}
	}
	ur->commit_action();

	PackedInt32Array sel;
	sel.push_back(new_id);
	MessageQueue::get_singleton()->push_callable(callable_mp(this, &AudioStreamDynamicEditor::_select_node_ids_deferred).bind(sel));
}

void AudioStreamDynamicEditor::_on_drop_audio_files(const PackedStringArray &p_files, const Vector2 &p_graph_pos) {
	if (stream.is_null() || p_files.is_empty()) {
		return;
	}
	TypedArray<AudioStream> loaded;
	bool any_import_loop = false;
	for (int i = 0; i < p_files.size(); i++) {
		Ref<AudioStream> as = ResourceLoader::load(p_files[i]);
		if (as.is_valid()) {
			loaded.push_back(as);
			if (_stream_has_import_loop(as)) {
				any_import_loop = true;
			}
		}
	}
	if (loaded.is_empty()) {
		return;
	}

	Ref<AudioStreamDynamicNode> new_node;
	if (loaded.size() == 1) {
		Ref<AudioStreamDynamicNodeWavePlayer> wp;
		wp.instantiate();
		wp->set_stream(loaded[0]);
		if (any_import_loop) {
			wp->set_loop(true);
			wp->set_respect_import_loop(true);
		}
		new_node = wp;
	} else {
		Ref<AudioStreamDynamicNodeRandomContainer> rc;
		rc.instantiate();
		rc->set_streams(loaded);
		if (any_import_loop) {
			rc->set_loop(true);
			rc->set_respect_import_loop(true);
		}
		new_node = rc;
	}

	int new_id = 1;
	while (stream->has_node(new_id) || new_id == AudioStreamDynamic::NODE_ID_OUTPUT) {
		new_id++;
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Drop Audio Files into Dynamic Graph"));
	ur->add_do_method(stream.ptr(), "add_node", new_node, p_graph_pos, new_id);
	ur->add_undo_method(stream.ptr(), "remove_node", new_id);
	ur->commit_action();
}

// ---------------------------------------------------------------------------
// Live Telemetry
// ---------------------------------------------------------------------------

static int _get_poly_node_max_voices(const Ref<AudioStreamDynamicNode> &p_node) {
	if (Ref<AudioStreamDynamicNodeWavePlayer> wp = p_node; wp.is_valid()) {
		return wp->get_max_voices();
	}
	if (Ref<AudioStreamDynamicNodeRandomContainer> rc = p_node; rc.is_valid()) {
		return rc->get_max_voices();
	}
	if (Ref<AudioStreamDynamicNodeSequenceContainer> sc = p_node; sc.is_valid()) {
		return sc->get_max_voices();
	}
	return 1;
}

void AudioStreamDynamicEditor::_clear_param_game_value_labels() {
	for (KeyValue<StringName, Label *> &kv : param_game_value_labels) {
		if (kv.value) {
			kv.value->set_visible(false);
		}
	}
}

bool AudioStreamDynamicEditor::_can_sync_remote_game() const {
	return debugger_plugin.is_valid() && debugger_plugin->has_active_session() && stream.is_valid() && !stream->get_path().is_empty();
}

bool AudioStreamDynamicEditor::_is_watching_remote_game() const {
	if (audition_player && audition_player->is_playing()) {
		return false;
	}
	return _can_sync_remote_game() && watch_game_chk && watch_game_chk->is_pressed();
}

void AudioStreamDynamicEditor::set_debugger_plugin(const Ref<AudioStreamDynamicDebuggerPlugin> &p_plugin) {
	debugger_plugin = p_plugin;
	_update_live_game_ui();
}

void AudioStreamDynamicEditor::on_debug_sessions_changed(bool p_connected) {
	if (!p_connected) {
		has_remote_telemetry = false;
		remote_telemetry.clear();
		selected_game_instance_id = 0;
		live_push_pending = false;
		_clear_param_game_value_labels();
	} else {
		remote_poll_timer = 0.0f;
	}
	_update_live_game_ui();
}

void AudioStreamDynamicEditor::_update_live_game_ui() {
	const bool connected = debugger_plugin.is_valid() && debugger_plugin->has_active_session();
	const bool can_sync = _can_sync_remote_game();
	if (push_now_btn) {
		push_now_btn->set_disabled(!can_sync);
	}
	if (!live_game_status) {
		return;
	}
	if (!connected) {
		live_game_status->set_text(TTR("Game: Off"));
		live_game_status->set_modulate(Color(0.68f, 0.72f, 0.78f));
		if (game_instance_opt) {
			game_instance_opt->set_visible(false);
		}
		return;
	}
	if (!can_sync) {
		live_game_status->set_text(TTR("Game: Unsaved"));
		live_game_status->set_modulate(Color(0.95f, 0.78f, 0.35f));
		if (game_instance_opt) {
			game_instance_opt->set_visible(false);
		}
		return;
	}
	if (!has_remote_telemetry) {
		live_game_status->set_text(TTR("Game: Connected"));
		live_game_status->set_modulate(Color(0.55f, 0.85f, 1.0f));
		if (game_instance_opt) {
			game_instance_opt->set_visible(false);
		}
		return;
	}
	Array instances = remote_telemetry.get("instances", Array());
	const bool any_playing = bool(remote_telemetry.get("playing", false));
	if (instances.is_empty()) {
		live_game_status->set_text(TTR("Game: Idle (0)"));
		live_game_status->set_modulate(Color(0.82f, 0.85f, 0.90f));
	} else if (any_playing) {
		live_game_status->set_text(vformat(TTR("Game: Live (%d)"), instances.size()));
		live_game_status->set_modulate(Color(0.45f, 0.95f, 0.58f));
	} else {
		live_game_status->set_text(vformat(TTR("Game: Ready (%d)"), instances.size()));
		live_game_status->set_modulate(Color(0.60f, 0.88f, 0.98f));
	}

	if (game_instance_opt) {
		if (instances.size() <= 1) {
			game_instance_opt->set_visible(false);
		} else {
			game_instance_opt->set_visible(true);
			int sel_idx = 0;
			game_instance_opt->clear();
			game_instance_opt->add_item(TTR("Auto (Loudest)"), 0);
			game_instance_opt->set_item_metadata(0, (int64_t)0);
			for (int i = 0; i < instances.size(); i++) {
				Dictionary idesc = instances[i];
				const int64_t pid = int64_t(idesc.get("id", 0));
				const bool pl = bool(idesc.get("playing", false));
				const String label = pl ? vformat("#%d (playing)", i + 1) : vformat("#%d (idle)", i + 1);
				const int item_idx = i + 1;
				game_instance_opt->add_item(label, item_idx);
				game_instance_opt->set_item_metadata(item_idx, pid);
				if (pid == selected_game_instance_id) {
					sel_idx = item_idx;
				}
			}
			game_instance_opt->select(sel_idx);
		}
	}
}

void AudioStreamDynamicEditor::_push_live_snapshot_to_game() {
	if (!_can_sync_remote_game()) {
		return;
	}
	Dictionary snap = stream->export_live_snapshot();
	Array args;
	args.push_back(stream->get_path());
	args.push_back(snap);
	debugger_plugin->send_message("audio_stream_dynamic:push_patch", args);
}

void AudioStreamDynamicEditor::_on_push_now_pressed() {
	live_push_pending = false;
	_push_live_snapshot_to_game();
}

void AudioStreamDynamicEditor::_on_game_instance_selected(int p_idx) {
	if (!game_instance_opt || p_idx < 0 || p_idx >= game_instance_opt->get_item_count()) {
		return;
	}
	selected_game_instance_id = int64_t(game_instance_opt->get_item_metadata(p_idx));
	last_trigger_counts.clear();
	remote_poll_timer = 0.0f;
}

void AudioStreamDynamicEditor::on_remote_telemetry(const Dictionary &p_data) {
	if (stream.is_null()) {
		return;
	}
	const String rp = String(p_data.get("res_path", ""));
	if (!rp.is_empty() && !stream->get_path().is_empty() && rp != stream->get_path()) {
		return;
	}
	remote_telemetry = p_data;
	has_remote_telemetry = true;
	_update_live_game_ui();
}

void AudioStreamDynamicEditor::_apply_remote_telemetry(float p_delta) {
	if (stream.is_null() || !has_remote_telemetry) {
		return;
	}
	const float pk_l = float(remote_telemetry.get("peak_l", 0.0f));
	const float pk_r = float(remote_telemetry.get("peak_r", 0.0f));
	if (level_meter) {
		level_meter->set_peaks_linear(pk_l, pk_r, p_delta);
	}

	Dictionary node_scalar = remote_telemetry.get("node_scalar", Dictionary());
	Dictionary node_rms = remote_telemetry.get("node_rms", Dictionary());
	Dictionary node_gain = remote_telemetry.get("node_gain", Dictionary());
	Dictionary node_trig = remote_telemetry.get("node_trig", Dictionary());
	Dictionary node_voices = remote_telemetry.get("node_voices", Dictionary());
	Dictionary params_dict = remote_telemetry.get("params", Dictionary());

	for (KeyValue<int, float> &kv : trigger_flash_decay) {
		kv.value = MAX(0.0f, kv.value - p_delta * 4.0f);
	}

	PackedInt32Array ids = stream->get_node_ids();
	for (int i = 0; i < ids.size(); i++) {
		int nid = ids[i];
		uint32_t cnt = node_trig.has(nid) ? (uint32_t)int64_t(node_trig[nid]) : 0u;
		uint32_t *prev = last_trigger_counts.getptr(nid);
		if (!prev) {
			last_trigger_counts.insert(nid, cnt);
			if (cnt > 0) {
				trigger_flash_decay[nid] = 1.0f;
			}
		} else if (cnt != *prev) {
			*prev = cnt;
			trigger_flash_decay[nid] = 1.0f;
		}
	}

	for (KeyValue<int, DynamicBlend1DPreview *> &kv : blend_preview_map) {
		float sv = node_scalar.has(kv.key) ? float(node_scalar[kv.key]) : 0.0f;
		kv.value->set_live_value(sv, true);
	}

	for (KeyValue<int, Label *> &kv : scalar_value_label_map) {
		const float v = node_scalar.has(kv.key) ? float(node_scalar[kv.key]) : 0.0f;
		const bool is_bool = scalar_value_is_bool_map.has(kv.key) && scalar_value_is_bool_map[kv.key];
		if (is_bool) {
			const bool b = v >= 0.5f;
			kv.value->set_text(b ? "live: true" : "live: false");
			kv.value->set_modulate(b ? Color(0.45f, 0.95f, 0.55f) : Color(0.95f, 0.45f, 0.45f));
		} else {
			kv.value->set_text(vformat("live: %.3f", v));
			kv.value->set_modulate(Color(0.68f, 0.92f, 0.72f));
		}
	}

	for (KeyValue<int, Label *> &kv : repeat_rate_label_map) {
		float hz = node_scalar.has(kv.key) ? float(node_scalar[kv.key]) : 0.0f;
		kv.value->set_text(vformat("%.2f Hz", hz));
	}
	for (KeyValue<int, ColorRect *> &kv : repeat_led_map) {
		float flash = trigger_flash_decay.has(kv.key) ? trigger_flash_decay[kv.key] : 0.0f;
		Color idle_c(0.25f, 0.28f, 0.32f, 1.0f);
		Color pulse_c(0.35f, 0.95f, 0.55f, 1.0f);
		kv.value->set_color(idle_c.lerp(pulse_c, CLAMP(flash, 0.0f, 1.0f)));
	}
	for (KeyValue<int, Label *> &kv : voice_count_label_map) {
		int active_v = node_voices.has(kv.key) ? int(node_voices[kv.key]) : 0;
		int max_v = _get_poly_node_max_voices(stream->get_node(kv.key));
		kv.value->set_text(vformat("Voices: %d / %d", active_v, max_v));
		if (active_v >= max_v && max_v > 0) {
			kv.value->set_modulate(Color(1.0f, 0.78f, 0.32f));
		} else if (active_v > 0) {
			kv.value->set_modulate(Color(0.55f, 0.95f, 0.68f));
		} else {
			kv.value->set_modulate(Color(0.72f, 0.78f, 0.84f));
		}
	}

	for (KeyValue<StringName, Label *> &kv : param_game_value_labels) {
		if (!kv.value) {
			continue;
		}
		const String key = String(kv.key);
		if (!params_dict.has(key)) {
			kv.value->set_visible(false);
			continue;
		}
		const Variant val = params_dict[key];
		String txt;
		if (val.get_type() == Variant::FLOAT) {
			txt = vformat("game: %.2f", float(val));
		} else if (val.get_type() == Variant::BOOL) {
			txt = bool(val) ? "game: true" : "game: false";
		} else {
			txt = vformat("game: %s", String(val));
		}
		kv.value->set_text(txt);
		kv.value->set_visible(true);
	}

	if (graph_edit) {
		const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
		for (int i = 0; i < conns.size(); i++) {
			const auto &c = conns[i];
			Ref<AudioStreamDynamicNode> src = stream->get_node(c.from_node);
			if (src.is_null() || c.from_port >= src->get_output_port_count()) {
				continue;
			}
			float activity = 0.0f;
			auto ptype = src->get_output_port_type(c.from_port);
			if (ptype == AudioStreamDynamicNode::PORT_TYPE_AUDIO) {
				float gain = node_gain.has(c.from_node) ? float(node_gain[c.from_node]) : 0.0f;
				float rms = node_rms.has(c.from_node) ? float(node_rms[c.from_node]) : 0.0f;
				activity = CLAMP(MAX(gain * 0.5f, rms * 1.5f), 0.0f, 1.0f);
			} else if (ptype == AudioStreamDynamicNode::PORT_TYPE_TRIGGER) {
				activity = trigger_flash_decay.has(c.from_node) ? trigger_flash_decay[c.from_node] : 0.0f;
			} else if (ptype == AudioStreamDynamicNode::PORT_TYPE_FLOAT || ptype == AudioStreamDynamicNode::PORT_TYPE_INT || ptype == AudioStreamDynamicNode::PORT_TYPE_BOOL) {
				float sv = node_scalar.has(c.from_node) ? std::abs(float(node_scalar[c.from_node])) : 0.0f;
				activity = CLAMP(sv, 0.0f, 1.0f) * 0.45f;
			}
			graph_edit->set_connection_activity(itos(c.from_node), c.from_port, itos(c.to_node), c.to_port, activity);
		}
	}
}

void AudioStreamDynamicEditor::_update_live_telemetry(float p_delta) {
	if (!audition_player || !audition_player->is_playing() || !audition_player->has_stream_playback() || stream.is_null()) {
		if (_is_watching_remote_game() && has_remote_telemetry) {
			_apply_remote_telemetry(p_delta);
			return;
		}
		_clear_param_game_value_labels();
		if (level_meter) {
			level_meter->set_peaks_linear(0.0f, 0.0f, p_delta);
		}
		for (KeyValue<int, DynamicBlend1DPreview *> &kv : blend_preview_map) {
			kv.value->set_live_value(0.0f, false);
		}
		for (KeyValue<int, Label *> &kv : repeat_rate_label_map) {
			kv.value->set_text("0.0 Hz");
		}
		for (KeyValue<int, ColorRect *> &kv : repeat_led_map) {
			kv.value->set_color(Color(0.25f, 0.28f, 0.32f, 1.0f));
		}
		for (KeyValue<int, Label *> &kv : voice_count_label_map) {
			int max_v = stream.is_valid() ? _get_poly_node_max_voices(stream->get_node(kv.key)) : 1;
			kv.value->set_text(vformat("Voices: 0 / %d", max_v));
			kv.value->set_modulate(Color(0.72f, 0.78f, 0.84f));
		}
		return;
	}

	_clear_param_game_value_labels();
	Ref<AudioStreamPlaybackDynamic> pb = audition_player->get_stream_playback();
	if (pb.is_null()) {
		return;
	}

	if (level_meter) {
		level_meter->set_peaks_linear(pb->get_peak_left(), pb->get_peak_right(), p_delta);
	}

	for (KeyValue<int, float> &kv : trigger_flash_decay) {
		kv.value = MAX(0.0f, kv.value - p_delta * 4.0f);
	}

	PackedInt32Array ids = stream->get_node_ids();
	for (int i = 0; i < ids.size(); i++) {
		int nid = ids[i];
		uint32_t cnt = pb->get_node_trigger_count(nid);
		uint32_t *prev = last_trigger_counts.getptr(nid);
		if (!prev) {
			last_trigger_counts.insert(nid, cnt);
			if (cnt > 0) {
				trigger_flash_decay[nid] = 1.0f;
			}
		} else if (cnt != *prev) {
			*prev = cnt;
			trigger_flash_decay[nid] = 1.0f;
		}
	}

	for (KeyValue<int, DynamicBlend1DPreview *> &kv : blend_preview_map) {
		kv.value->set_live_value(pb->get_node_scalar_value(kv.key), true);
	}

	for (KeyValue<int, Label *> &kv : scalar_value_label_map) {
		const float v = pb->get_node_scalar_value(kv.key);
		const bool is_bool = scalar_value_is_bool_map.has(kv.key) && scalar_value_is_bool_map[kv.key];
		if (is_bool) {
			const bool b = v >= 0.5f;
			kv.value->set_text(b ? "live: true" : "live: false");
			kv.value->set_modulate(b ? Color(0.45f, 0.95f, 0.55f) : Color(0.95f, 0.45f, 0.45f));
		} else {
			kv.value->set_text(vformat("live: %.3f", v));
			kv.value->set_modulate(Color(0.68f, 0.92f, 0.72f));
		}
	}

	for (KeyValue<int, Label *> &kv : repeat_rate_label_map) {
		float hz = pb->get_node_scalar_value(kv.key);
		kv.value->set_text(vformat("%.2f Hz", hz));
	}
	for (KeyValue<int, ColorRect *> &kv : repeat_led_map) {
		float flash = trigger_flash_decay.has(kv.key) ? trigger_flash_decay[kv.key] : 0.0f;
		Color idle_c(0.25f, 0.28f, 0.32f, 1.0f);
		Color pulse_c(0.35f, 0.95f, 0.55f, 1.0f);
		kv.value->set_color(idle_c.lerp(pulse_c, CLAMP(flash, 0.0f, 1.0f)));
	}
	for (KeyValue<int, Label *> &kv : voice_count_label_map) {
		int active_v = pb->get_node_active_voices(kv.key);
		int max_v = _get_poly_node_max_voices(stream->get_node(kv.key));
		kv.value->set_text(vformat("Voices: %d / %d", active_v, max_v));
		if (active_v >= max_v && max_v > 0) {
			kv.value->set_modulate(Color(1.0f, 0.78f, 0.32f));
		} else if (active_v > 0) {
			kv.value->set_modulate(Color(0.55f, 0.95f, 0.68f));
		} else {
			kv.value->set_modulate(Color(0.72f, 0.78f, 0.84f));
		}
	}

	if (graph_edit) {
		const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
		for (int i = 0; i < conns.size(); i++) {
			const auto &c = conns[i];
			Ref<AudioStreamDynamicNode> src = stream->get_node(c.from_node);
			if (src.is_null() || c.from_port >= src->get_output_port_count()) {
				continue;
			}
			float activity = 0.0f;
			auto ptype = src->get_output_port_type(c.from_port);
			if (ptype == AudioStreamDynamicNode::PORT_TYPE_AUDIO) {
				float gain = pb->get_node_effective_gain(c.from_node);
				float rms = pb->get_node_activity(c.from_node);
				activity = CLAMP(MAX(gain * 0.5f, rms * 1.5f), 0.0f, 1.0f);
			} else if (ptype == AudioStreamDynamicNode::PORT_TYPE_TRIGGER) {
				activity = trigger_flash_decay.has(c.from_node) ? trigger_flash_decay[c.from_node] : 0.0f;
			} else if (ptype == AudioStreamDynamicNode::PORT_TYPE_FLOAT || ptype == AudioStreamDynamicNode::PORT_TYPE_INT || ptype == AudioStreamDynamicNode::PORT_TYPE_BOOL) {
				float sv = std::abs(pb->get_node_scalar_value(c.from_node));
				activity = CLAMP(sv, 0.0f, 1.0f) * 0.45f;
			}
			graph_edit->set_connection_activity(itos(c.from_node), c.from_port, itos(c.to_node), c.to_port, activity);
		}
	}
}

void AudioStreamDynamicEditor::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_rebuild_all"), &AudioStreamDynamicEditor::_rebuild_all);
	ClassDB::bind_method(D_METHOD("_rebuild_graph"), &AudioStreamDynamicEditor::_rebuild_graph);
	ClassDB::bind_method(D_METHOD("_rebuild_parameters"), &AudioStreamDynamicEditor::_rebuild_parameters);
	ClassDB::bind_method(D_METHOD("_select_node_ids_deferred", "ids"), &AudioStreamDynamicEditor::_select_node_ids_deferred);
}

// ---------------------------------------------------------------------------
// AudioStreamDynamicDebuggerPlugin
// ---------------------------------------------------------------------------

bool AudioStreamDynamicDebuggerPlugin::has_capture(const String &p_capture) const {
	return p_capture == "audio_stream_dynamic";
}

bool AudioStreamDynamicDebuggerPlugin::capture(const String &p_message, const Array &p_data, int p_session) {
	if (p_message == "audio_stream_dynamic:telemetry" && owner_editor && p_data.size() >= 1) {
		owner_editor->on_remote_telemetry(p_data[0]);
		return true;
	}
	return false;
}

void AudioStreamDynamicDebuggerPlugin::setup_session(int p_session_id) {
	Ref<EditorDebuggerSession> sess = get_session(p_session_id);
	if (sess.is_null()) {
		return;
	}
	sess->connect("started", callable_mp(this, &AudioStreamDynamicDebuggerPlugin::_on_session_started).bind(p_session_id));
	sess->connect("stopped", callable_mp(this, &AudioStreamDynamicDebuggerPlugin::_on_session_stopped).bind(p_session_id));
	if (sess->is_active()) {
		_on_session_started(p_session_id);
	}
}

void AudioStreamDynamicDebuggerPlugin::_on_session_started(int p_session_id) {
	active_sessions.insert(p_session_id);
	if (owner_editor) {
		owner_editor->on_debug_sessions_changed(!active_sessions.is_empty());
	}
}

void AudioStreamDynamicDebuggerPlugin::_on_session_stopped(int p_session_id) {
	active_sessions.erase(p_session_id);
	if (owner_editor) {
		owner_editor->on_debug_sessions_changed(!active_sessions.is_empty());
	}
}

void AudioStreamDynamicDebuggerPlugin::send_message(const String &p_msg, const Array &p_data) {
	for (const int sid : active_sessions) {
		Ref<EditorDebuggerSession> sess = get_session(sid);
		if (sess.is_valid() && sess->is_active()) {
			sess->send_message(p_msg, p_data);
		}
	}
}

// ---------------------------------------------------------------------------
// AudioStreamDynamicEditorPlugin
// ---------------------------------------------------------------------------

void AudioStreamDynamicEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case Node::NOTIFICATION_ENTER_TREE: {
			if (debugger.is_valid()) {
				add_debugger_plugin(debugger);
			}
		} break;
		case Node::NOTIFICATION_EXIT_TREE: {
			if (debugger.is_valid()) {
				remove_debugger_plugin(debugger);
			}
		} break;
	}
}

bool AudioStreamDynamicEditorPlugin::handles(Object *p_object) const {
	return Object::cast_to<AudioStreamDynamic>(p_object) != nullptr;
}

void AudioStreamDynamicEditorPlugin::edit(Object *p_object) {
	AudioStreamDynamic *dyn = Object::cast_to<AudioStreamDynamic>(p_object);
	if (dyn) {
		editor->edit(Ref<AudioStreamDynamic>(dyn));
	}
}

void AudioStreamDynamicEditorPlugin::make_visible(bool p_visible) {
	if (p_visible) {
		editor->make_visible();
	} else {
		editor->close();
	}
	editor->set_process(p_visible);
}

AudioStreamDynamicEditorPlugin::AudioStreamDynamicEditorPlugin() {
	editor = memnew(AudioStreamDynamicEditor);
	editor->set_custom_minimum_size(Size2(0, 320) * EDSCALE);
	debugger.instantiate();
	debugger->set_editor(editor);
	editor->set_debugger_plugin(debugger);
	EditorDockManager::get_singleton()->add_dock(editor);
	editor->close();
}

AudioStreamDynamicEditorPlugin::~AudioStreamDynamicEditorPlugin() {
	if (debugger.is_valid()) {
		debugger->set_editor(nullptr);
	}
}

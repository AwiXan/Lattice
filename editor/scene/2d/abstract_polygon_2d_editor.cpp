/**************************************************************************/
/*  abstract_polygon_2d_editor.cpp                                        */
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

#include "abstract_polygon_2d_editor.h"

#include "core/math/geometry_2d.h"
#include "core/object/callable_mp.h"
#include "core/os/keyboard.h"
#include "core/templates/sort_array.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/editor_undo_redo_manager.h"
#include "editor/scene/canvas_item_editor_plugin.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/button.h"
#include "scene/gui/check_box.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/label.h"
#include "scene/gui/menu_button.h"
#include "scene/gui/option_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/separator.h"
#include "scene/gui/spin_box.h"
#include "scene/main/scene_tree.h"

bool AbstractPolygon2DEditor::Vertex::operator==(const AbstractPolygon2DEditor::Vertex &p_vertex) const {
	return polygon == p_vertex.polygon && vertex == p_vertex.vertex;
}

bool AbstractPolygon2DEditor::Vertex::operator!=(const AbstractPolygon2DEditor::Vertex &p_vertex) const {
	return !(*this == p_vertex);
}

bool AbstractPolygon2DEditor::Vertex::valid() const {
	return vertex >= 0;
}

bool AbstractPolygon2DEditor::_is_empty() const {
	if (!_get_node()) {
		return true;
	}

	const int n = _get_polygon_count();

	for (int i = 0; i < n; i++) {
		Vector<Vector2> vertices = _get_polygon(i);

		if (vertices.size() != 0) {
			return false;
		}
	}

	return true;
}

bool AbstractPolygon2DEditor::_is_line() const {
	return false;
}

bool AbstractPolygon2DEditor::_has_uv() const {
	return false;
}

int AbstractPolygon2DEditor::_get_polygon_count() const {
	return 1;
}

Variant AbstractPolygon2DEditor::_get_polygon(int p_idx) const {
	return _get_node()->get("polygon");
}

void AbstractPolygon2DEditor::_set_polygon(int p_idx, const Variant &p_polygon) const {
	_get_node()->set("polygon", p_polygon);
}

void AbstractPolygon2DEditor::_action_set_polygon(int p_idx, const Variant &p_previous, const Variant &p_polygon) {
	Node2D *node = _get_node();
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	undo_redo->add_do_method(node, "set_polygon", p_polygon);
	undo_redo->add_undo_method(node, "set_polygon", p_previous);
}

Vector2 AbstractPolygon2DEditor::_get_offset(int p_idx) const {
	return Vector2(0, 0);
}

void AbstractPolygon2DEditor::_commit_action() {
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	undo_redo->add_do_method(canvas_item_editor, "update_viewport");
	undo_redo->add_undo_method(canvas_item_editor, "update_viewport");
	undo_redo->commit_action();
}

void AbstractPolygon2DEditor::_action_add_polygon(const Variant &p_polygon) {
	_action_set_polygon(0, p_polygon);
}

void AbstractPolygon2DEditor::_action_remove_polygon(int p_idx) {
	_action_set_polygon(p_idx, _get_polygon(p_idx), Vector<Vector2>());
}

void AbstractPolygon2DEditor::_action_set_polygon(int p_idx, const Variant &p_polygon) {
	_action_set_polygon(p_idx, _get_polygon(p_idx), p_polygon);
}

bool AbstractPolygon2DEditor::_has_resource() const {
	return true;
}

void AbstractPolygon2DEditor::_create_resource() {
}

Vector2 AbstractPolygon2DEditor::_get_geometric_center() const {
	int n_polygons = _get_polygon_count();

	double cx = 0.0;
	double cy = 0.0;
	int n_subs = 0;
	for (int i = 0; i < n_polygons; i++) {
		const Vector<Vector2> &vertices = _get_polygon(i);
		Vector<Vector<Point2>> decomp = ::Geometry2D::decompose_polygon_in_convex(vertices);
		if (decomp.is_empty()) {
			continue;
		}
		for (const Vector<Vector2> &sub : decomp) {
			int sub_n_points = sub.size();
			double sub_area2x = 0.0;
			double sub_cx = 0.0;
			double sub_cy = 0.0;
			for (int n = 0; n < sub_n_points; n++) {
				int next = (n + 1 < sub_n_points) ? n + 1 : 0;
				sub_area2x += (sub[n].x * sub[next].y) - (sub[next].x * sub[n].y);
				sub_cx += (sub[n].x + sub[next].x) * (sub[n].x * sub[next].y - sub[next].x * sub[n].y);
				sub_cy += (sub[n].y + sub[next].y) * (sub[n].x * sub[next].y - sub[next].x * sub[n].y);
			}
			if (Math::abs(sub_area2x) < 1e-6) {
				continue;
			}
			sub_cx /= (sub_area2x * 3);
			sub_cy /= (sub_area2x * 3);

			cx += sub_cx;
			cy += sub_cy;
		}
		n_subs += decomp.size();
	}
	if (n_subs == 0) {
		return Vector2();
	}
	cx /= n_subs;
	cy /= n_subs;

	return Vector2(cx, cy);
}

void AbstractPolygon2DEditor::_sync_mode_buttons() {
	button_create->set_pressed_no_signal(mode == MODE_CREATE);
	button_edit->set_pressed_no_signal(mode == MODE_EDIT);
	button_transform->set_pressed_no_signal(mode == MODE_TRANSFORM);
	button_shape->set_pressed_no_signal(mode == MODE_SHAPE);
	button_delete->set_pressed_no_signal(mode == MODE_DELETE);
	shape_bar->set_visible(mode == MODE_SHAPE);
}

void AbstractPolygon2DEditor::_update_shape_bar_controls() {
	if (!shape_type_option) {
		return;
	}
	const ShapeType st = ShapeType(shape_type_option->get_selected_id());
	shape_sides_spin->set_visible(st == SHAPE_REGULAR_POLYGON || st == SHAPE_STAR);
	shape_param_spin->set_visible(st == SHAPE_ROUNDED_RECT || st == SHAPE_STAR || st == SHAPE_ARROW);
	if (st == SHAPE_ROUNDED_RECT) {
		shape_param_spin->set_tooltip_text(TTRC("Corner radius fraction (0.02 - 0.50)."));
	} else if (st == SHAPE_STAR) {
		shape_param_spin->set_tooltip_text(TTRC("Inner radius ratio (0.10 - 0.90)."));
	} else if (st == SHAPE_ARROW) {
		shape_param_spin->set_tooltip_text(TTRC("Shaft thickness ratio (0.15 - 0.80)."));
	}
}

void AbstractPolygon2DEditor::_validate_active_polygon() {
	const int n_poly = _get_polygon_count();
	if (n_poly <= 0) {
		active_polygon = 0;
		selected_vertices.clear();
		return;
	}
	if (active_polygon < 0 || active_polygon >= n_poly) {
		active_polygon = 0;
		selected_vertices.clear();
		return;
	}
	Vector<Vector2> verts = _get_polygon(active_polygon);
	LocalVector<int> invalid;
	for (int idx : selected_vertices) {
		if (idx < 0 || idx >= verts.size()) {
			invalid.push_back(idx);
		}
	}
	for (uint32_t i = 0; i < invalid.size(); i++) {
		selected_vertices.erase(invalid[i]);
	}
}

void AbstractPolygon2DEditor::_clear_vertex_selection() {
	selected_vertices.clear();
	selected_point = Vertex();
}

void AbstractPolygon2DEditor::_get_target_indices(const Vector<Vector2> &p_vertices, Vector<int> &r_indices) const {
	r_indices.clear();
	if (selected_vertices.size() >= 2) {
		for (int idx : selected_vertices) {
			if (idx >= 0 && idx < p_vertices.size()) {
				r_indices.push_back(idx);
			}
		}
		r_indices.sort();
	}
	if (r_indices.is_empty()) {
		r_indices.resize(p_vertices.size());
		for (int i = 0; i < p_vertices.size(); i++) {
			r_indices.write[i] = i;
		}
	}
}

Rect2 AbstractPolygon2DEditor::_compute_bbox_for_indices(const Vector<Vector2> &p_vertices, const Vector<int> &p_indices) const {
	if (p_indices.is_empty()) {
		return Rect2();
	}
	Vector2 vmin = p_vertices[p_indices[0]];
	Vector2 vmax = vmin;
	for (int i = 1; i < p_indices.size(); i++) {
		const Vector2 &p = p_vertices[p_indices[i]];
		vmin.x = MIN(vmin.x, p.x);
		vmin.y = MIN(vmin.y, p.y);
		vmax.x = MAX(vmax.x, p.x);
		vmax.y = MAX(vmax.y, p.y);
	}
	return Rect2(vmin, vmax - vmin);
}

Vector2 AbstractPolygon2DEditor::_get_handle_local_pos(TransformHandle p_handle, const Rect2 &p_bbox) const {
	const Vector2 p0 = p_bbox.position;
	const Vector2 p1 = p_bbox.position + p_bbox.size;
	const Vector2 pc = p0 + p_bbox.size * 0.5;
	switch (p_handle) {
		case HANDLE_TL:
			return Vector2(p0.x, p0.y);
		case HANDLE_T:
			return Vector2(pc.x, p0.y);
		case HANDLE_TR:
			return Vector2(p1.x, p0.y);
		case HANDLE_R:
			return Vector2(p1.x, pc.y);
		case HANDLE_BR:
			return Vector2(p1.x, p1.y);
		case HANDLE_B:
			return Vector2(pc.x, p1.y);
		case HANDLE_BL:
			return Vector2(p0.x, p1.y);
		case HANDLE_L:
			return Vector2(p0.x, pc.y);
		default:
			return pc;
	}
}

Vector2 AbstractPolygon2DEditor::_get_opposite_handle_local_pos(TransformHandle p_handle, const Rect2 &p_bbox) const {
	switch (p_handle) {
		case HANDLE_TL:
			return _get_handle_local_pos(HANDLE_BR, p_bbox);
		case HANDLE_T:
			return _get_handle_local_pos(HANDLE_B, p_bbox);
		case HANDLE_TR:
			return _get_handle_local_pos(HANDLE_BL, p_bbox);
		case HANDLE_R:
			return _get_handle_local_pos(HANDLE_L, p_bbox);
		case HANDLE_BR:
			return _get_handle_local_pos(HANDLE_TL, p_bbox);
		case HANDLE_B:
			return _get_handle_local_pos(HANDLE_T, p_bbox);
		case HANDLE_BL:
			return _get_handle_local_pos(HANDLE_TR, p_bbox);
		case HANDLE_L:
			return _get_handle_local_pos(HANDLE_R, p_bbox);
		default:
			return p_bbox.get_center();
	}
}

AbstractPolygon2DEditor::TransformHandle AbstractPolygon2DEditor::_hit_test_transform_handle(const Vector2 &p_screen_pos, const Transform2D &p_xform, const Rect2 &p_bbox, const Vector2 &p_offset) const {
	const real_t grab_r = MAX(real_t(10.0 * EDSCALE), real_t(EDITOR_GET("editors/polygon_editor/point_grab_radius")) * 0.9);
	const real_t grab_r2 = grab_r * grab_r;

	const Vector2 top_mid_s = p_xform.xform(_get_handle_local_pos(HANDLE_T, p_bbox) + p_offset);
	const Vector2 bot_mid_s = p_xform.xform(_get_handle_local_pos(HANDLE_B, p_bbox) + p_offset);
	Vector2 up_dir = (top_mid_s - bot_mid_s);
	if (up_dir.length_squared() < 1e-4) {
		up_dir = Vector2(0, -1);
	} else {
		up_dir = up_dir.normalized();
	}
	const Vector2 rot_handle_s = top_mid_s + up_dir * (28.0 * EDSCALE);
	if (p_screen_pos.distance_squared_to(rot_handle_s) <= grab_r2) {
		return HANDLE_ROTATE;
	}

	for (int h = HANDLE_TL; h <= HANDLE_L; h++) {
		const Vector2 hp = p_xform.xform(_get_handle_local_pos(TransformHandle(h), p_bbox) + p_offset);
		if (p_screen_pos.distance_squared_to(hp) <= grab_r2) {
			return TransformHandle(h);
		}
	}

	const Vector2 c0 = p_xform.xform(p_bbox.position + p_offset);
	const Vector2 c1 = p_xform.xform(Vector2(p_bbox.position.x + p_bbox.size.x, p_bbox.position.y) + p_offset);
	const Vector2 c2 = p_xform.xform(p_bbox.position + p_bbox.size + p_offset);
	const Vector2 c3 = p_xform.xform(Vector2(p_bbox.position.x, p_bbox.position.y + p_bbox.size.y) + p_offset);
	Vector<Vector2> quad;
	quad.push_back(c0);
	quad.push_back(c1);
	quad.push_back(c2);
	quad.push_back(c3);
	if (Geometry2D::is_point_in_polygon(p_screen_pos, quad)) {
		return HANDLE_MOVE;
	}

	return HANDLE_NONE;
}

Vector<Vector2> AbstractPolygon2DEditor::generate_shape_points(ShapeType p_type, const Rect2 &p_rect, int p_sides, real_t p_param) {
	Vector<Vector2> pts;
	const Rect2 r = p_rect.abs();
	if (r.size.x < 1e-3 || r.size.y < 1e-3) {
		return pts;
	}
	const Vector2 c = r.get_center();
	const Vector2 half = r.size * 0.5;

	switch (p_type) {
		case SHAPE_RECTANGLE: {
			pts.push_back(Vector2(r.position.x, r.position.y));
			pts.push_back(Vector2(r.position.x + r.size.x, r.position.y));
			pts.push_back(Vector2(r.position.x + r.size.x, r.position.y + r.size.y));
			pts.push_back(Vector2(r.position.x, r.position.y + r.size.y));
		} break;

		case SHAPE_ROUNDED_RECT: {
			const real_t max_rad = MIN(half.x, half.y);
			const real_t rad = CLAMP(p_param, real_t(0.02), real_t(0.5)) * (max_rad * 2.0);
			const real_t cr = MIN(rad, max_rad * 0.99);
			const int segs = 6;
			const Vector2 centers[4] = {
				Vector2(r.position.x + r.size.x - cr, r.position.y + cr),
				Vector2(r.position.x + r.size.x - cr, r.position.y + r.size.y - cr),
				Vector2(r.position.x + cr, r.position.y + r.size.y - cr),
				Vector2(r.position.x + cr, r.position.y + cr),
			};
			const real_t start_angles[4] = { -Math::PI * 0.5, 0.0, Math::PI * 0.5, Math::PI };
			for (int ci = 0; ci < 4; ci++) {
				for (int s = 0; s <= segs; s++) {
					const real_t a = start_angles[ci] + (Math::PI * 0.5) * (real_t(s) / real_t(segs));
					pts.push_back(centers[ci] + Vector2(Math::cos(a), Math::sin(a)) * cr);
				}
			}
		} break;

		case SHAPE_ELLIPSE: {
			const int segs = 32;
			pts.resize(segs);
			for (int i = 0; i < segs; i++) {
				const real_t a = Math::TAU * (real_t(i) / real_t(segs));
				pts.write[i] = c + Vector2(Math::cos(a) * half.x, Math::sin(a) * half.y);
			}
		} break;

		case SHAPE_REGULAR_POLYGON: {
			const int sides = CLAMP(p_sides, 3, 64);
			pts.resize(sides);
			for (int i = 0; i < sides; i++) {
				const real_t a = -Math::PI * 0.5 + Math::TAU * (real_t(i) / real_t(sides));
				pts.write[i] = c + Vector2(Math::cos(a) * half.x, Math::sin(a) * half.y);
			}
		} break;

		case SHAPE_STAR: {
			const int spikes = CLAMP(p_sides, 3, 32);
			const real_t inner_ratio = CLAMP(p_param, real_t(0.1), real_t(0.9));
			const int total = spikes * 2;
			pts.resize(total);
			for (int i = 0; i < total; i++) {
				const real_t a = -Math::PI * 0.5 + Math::TAU * (real_t(i) / real_t(total));
				const real_t scale = (i % 2 == 0) ? 1.0 : inner_ratio;
				pts.write[i] = c + Vector2(Math::cos(a) * half.x * scale, Math::sin(a) * half.y * scale);
			}
		} break;

		case SHAPE_CAPSULE: {
			const int segs = 12;
			if (r.size.x >= r.size.y) {
				const real_t rad = half.y;
				const real_t cx_l = r.position.x + rad;
				const real_t cx_r = r.position.x + r.size.x - rad;
				for (int s = 0; s <= segs; s++) {
					const real_t a = -Math::PI * 0.5 + Math::PI * (real_t(s) / real_t(segs));
					pts.push_back(Vector2(cx_r + Math::cos(a) * rad, c.y + Math::sin(a) * rad));
				}
				for (int s = 0; s <= segs; s++) {
					const real_t a = Math::PI * 0.5 + Math::PI * (real_t(s) / real_t(segs));
					pts.push_back(Vector2(cx_l + Math::cos(a) * rad, c.y + Math::sin(a) * rad));
				}
			} else {
				const real_t rad = half.x;
				const real_t cy_t = r.position.y + rad;
				const real_t cy_b = r.position.y + r.size.y - rad;
				for (int s = 0; s <= segs; s++) {
					const real_t a = Math::PI + Math::PI * (real_t(s) / real_t(segs));
					pts.push_back(Vector2(c.x + Math::cos(a) * rad, cy_t + Math::sin(a) * rad));
				}
				for (int s = 0; s <= segs; s++) {
					const real_t a = Math::PI * (real_t(s) / real_t(segs));
					pts.push_back(Vector2(c.x + Math::cos(a) * rad, cy_b + Math::sin(a) * rad));
				}
			}
		} break;

		case SHAPE_ARROW: {
			const real_t shaft_ratio = CLAMP(p_param, real_t(0.15), real_t(0.8));
			const real_t shaft_half_h = half.y * shaft_ratio;
			const real_t head_x = r.position.x + r.size.x * 0.58;
			pts.push_back(Vector2(r.position.x, c.y - shaft_half_h));
			pts.push_back(Vector2(head_x, c.y - shaft_half_h));
			pts.push_back(Vector2(head_x, r.position.y));
			pts.push_back(Vector2(r.position.x + r.size.x, c.y));
			pts.push_back(Vector2(head_x, r.position.y + r.size.y));
			pts.push_back(Vector2(head_x, c.y + shaft_half_h));
			pts.push_back(Vector2(r.position.x, c.y + shaft_half_h));
		} break;
	}

	return pts;
}

void AbstractPolygon2DEditor::_commit_shape_points(const Vector<Vector2> &p_points, const String &p_action_name) {
	if (p_points.size() < (_is_line() ? 2 : 3)) {
		return;
	}
	if (!_has_resource()) {
		_create_resource();
	}
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	undo_redo->create_action(p_action_name);

	const bool replace = !shape_replace_check || shape_replace_check->is_pressed() || _is_line() || _is_empty();
	if (replace) {
		_validate_active_polygon();
		_action_set_polygon(active_polygon, p_points);
		if (_has_uv() && active_polygon == 0) {
			undo_redo->add_do_method(_get_node(), "set_uv", Vector<Vector2>());
			undo_redo->add_undo_method(_get_node(), "set_uv", _get_node()->get("uv"));
		}
	} else {
		_action_add_polygon(p_points);
		active_polygon = MAX(0, _get_polygon_count() - 1);
	}
	_commit_action();
	_clear_vertex_selection();
	mode = MODE_TRANSFORM;
	_sync_mode_buttons();
	if (canvas_item_editor) {
		canvas_item_editor->update_viewport();
	}
}

void AbstractPolygon2DEditor::_apply_flip(bool p_horizontal) {
	if (!_get_node() || !_has_resource() || _is_empty()) {
		return;
	}
	_validate_active_polygon();
	Vector<Vector2> vertices = _get_polygon(active_polygon);
	if (vertices.is_empty()) {
		return;
	}
	Vector<int> indices;
	_get_target_indices(vertices, indices);
	const Rect2 bbox = _compute_bbox_for_indices(vertices, indices);
	const Vector2 center = bbox.get_center();

	Vector<Vector2> new_vertices = vertices;
	for (int i = 0; i < indices.size(); i++) {
		const int idx = indices[i];
		Vector2 p = new_vertices[idx];
		if (p_horizontal) {
			p.x = center.x * 2.0 - p.x;
		} else {
			p.y = center.y * 2.0 - p.y;
		}
		new_vertices.write[idx] = p;
	}
	if (!_is_line() && indices.size() == vertices.size()) {
		new_vertices.reverse();
	}

	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	undo_redo->create_action(p_horizontal ? TTR("Flip Polygon Horizontally") : TTR("Flip Polygon Vertically"));
	_action_set_polygon(active_polygon, vertices, new_vertices);
	_commit_action();
}

void AbstractPolygon2DEditor::_apply_rotate_90() {
	if (!_get_node() || !_has_resource() || _is_empty()) {
		return;
	}
	_validate_active_polygon();
	Vector<Vector2> vertices = _get_polygon(active_polygon);
	if (vertices.is_empty()) {
		return;
	}
	Vector<int> indices;
	_get_target_indices(vertices, indices);
	const Vector2 center = _compute_bbox_for_indices(vertices, indices).get_center();

	Vector<Vector2> new_vertices = vertices;
	for (int i = 0; i < indices.size(); i++) {
		const int idx = indices[i];
		const Vector2 d = new_vertices[idx] - center;
		new_vertices.write[idx] = center + Vector2(-d.y, d.x);
	}

	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	undo_redo->create_action(TTR("Rotate Polygon 90 Degrees"));
	_action_set_polygon(active_polygon, vertices, new_vertices);
	_commit_action();
}

void AbstractPolygon2DEditor::_apply_nudge(const Vector2 &p_delta) {
	if (!_get_node() || !_has_resource() || _is_empty()) {
		return;
	}
	_validate_active_polygon();
	Vector<Vector2> vertices = _get_polygon(active_polygon);
	if (vertices.is_empty()) {
		return;
	}
	Vector<int> indices;
	if (!selected_vertices.is_empty()) {
		for (int idx : selected_vertices) {
			if (idx >= 0 && idx < vertices.size()) {
				indices.push_back(idx);
			}
		}
	} else {
		_get_target_indices(vertices, indices);
	}
	Vector<Vector2> new_vertices = vertices;
	for (int i = 0; i < indices.size(); i++) {
		new_vertices.write[indices[i]] += p_delta;
	}
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	undo_redo->create_action(TTR("Nudge Polygon Vertices"), UndoRedo::MERGE_ENDS);
	_action_set_polygon(active_polygon, vertices, new_vertices);
	_commit_action();
}

void AbstractPolygon2DEditor::_delete_selected_vertices() {
	_validate_active_polygon();
	Vector<Vector2> vertices = _get_polygon(active_polygon);
	if (vertices.is_empty()) {
		return;
	}
	Vector<int> to_remove;
	for (int idx : selected_vertices) {
		if (idx >= 0 && idx < vertices.size()) {
			to_remove.push_back(idx);
		}
	}
	if (to_remove.is_empty()) {
		const Vertex ap = get_active_point();
		if (ap.valid()) {
			remove_point(ap);
		}
		return;
	}
	to_remove.sort();

	const int min_count = _is_line() ? 2 : 3;
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	if (vertices.size() - to_remove.size() < min_count) {
		undo_redo->create_action(TTR("Remove Polygon"));
		_action_remove_polygon(active_polygon);
		_commit_action();
	} else {
		Vector<Vector2> new_vertices = vertices;
		for (int i = to_remove.size() - 1; i >= 0; i--) {
			new_vertices.remove_at(to_remove[i]);
		}
		undo_redo->create_action(TTR("Delete Selected Vertices"));
		_action_set_polygon(active_polygon, vertices, new_vertices);
		_commit_action();
	}
	_clear_vertex_selection();
	hover_point = Vertex();
	if (_is_empty()) {
		_menu_option(MODE_CREATE);
	}
	if (canvas_item_editor) {
		canvas_item_editor->update_viewport();
	}
}

void AbstractPolygon2DEditor::_insert_default_shape(ShapeType p_type) {
	if (!_get_node()) {
		return;
	}
	const int sides = shape_sides_spin ? int(shape_sides_spin->get_value()) : 6;
	const real_t param = shape_param_spin ? real_t(shape_param_spin->get_value()) : (p_type == SHAPE_ROUNDED_RECT ? real_t(0.2) : real_t(0.45));
	Vector<Vector2> pts = generate_shape_points(p_type, Rect2(-64, -64, 128, 128), sides, param);
	_commit_shape_points(pts, TTR("Insert Polygon Shape"));
}

void AbstractPolygon2DEditor::_apply_tool_option(int p_option) {
	if (!_get_node()) {
		return;
	}
	if (p_option >= TOOL_INSERT_SHAPE_BASE) {
		_insert_default_shape(ShapeType(p_option - TOOL_INSERT_SHAPE_BASE));
		return;
	}
	if (p_option == TOOL_CENTER_ORIGIN) {
		_menu_option(CENTER_POLY);
		return;
	}
	if (!_has_resource() || _is_empty()) {
		return;
	}

	_validate_active_polygon();
	Vector<Vector2> vertices = _get_polygon(active_polygon);
	const int n = vertices.size();
	if (n == 0) {
		return;
	}
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();

	if (p_option == TOOL_SUBDIVIDE) {
		const bool closed = !_is_line();
		if (n < 2) {
			return;
		}
		Vector<Vector2> new_vertices;
		const int segs = closed ? n : (n - 1);
		for (int i = 0; i < segs; i++) {
			const Vector2 &a = vertices[i];
			const Vector2 &b = vertices[(i + 1) % n];
			new_vertices.push_back(a);
			new_vertices.push_back((a + b) * 0.5);
		}
		if (!closed) {
			new_vertices.push_back(vertices[n - 1]);
		}
		undo_redo->create_action(TTR("Subdivide Polygon Edges"));
		_action_set_polygon(active_polygon, vertices, new_vertices);
		_commit_action();
		_clear_vertex_selection();
		return;
	}

	if (p_option == TOOL_SMOOTH) {
		if (n < 3) {
			return;
		}
		const bool closed = !_is_line();
		Vector<Vector2> new_vertices = vertices;
		for (int i = 0; i < n; i++) {
			if (!closed && (i == 0 || i == n - 1)) {
				continue;
			}
			const Vector2 &prev = vertices[(i - 1 + n) % n];
			const Vector2 &next = vertices[(i + 1) % n];
			new_vertices.write[i] = vertices[i].lerp((prev + next) * 0.5, 0.5);
		}
		undo_redo->create_action(TTR("Smooth Polygon Vertices"));
		_action_set_polygon(active_polygon, vertices, new_vertices);
		_commit_action();
		return;
	}

	if (p_option == TOOL_REVERSE_WINDING) {
		Vector<Vector2> new_vertices = vertices;
		new_vertices.reverse();
		undo_redo->create_action(TTR("Reverse Polygon Winding"));
		_action_set_polygon(active_polygon, vertices, new_vertices);
		_commit_action();
		return;
	}

	if (p_option >= TOOL_ALIGN_LEFT && p_option <= TOOL_ALIGN_BOTTOM) {
		Vector<int> indices;
		_get_target_indices(vertices, indices);
		if (indices.size() < 2) {
			return;
		}
		const Rect2 bbox = _compute_bbox_for_indices(vertices, indices);
		const Vector2 center = bbox.get_center();
		Vector<Vector2> new_vertices = vertices;
		for (int i = 0; i < indices.size(); i++) {
			const int idx = indices[i];
			switch (p_option) {
				case TOOL_ALIGN_LEFT:
					new_vertices.write[idx].x = bbox.position.x;
					break;
				case TOOL_ALIGN_CENTER_H:
					new_vertices.write[idx].x = center.x;
					break;
				case TOOL_ALIGN_RIGHT:
					new_vertices.write[idx].x = bbox.position.x + bbox.size.x;
					break;
				case TOOL_ALIGN_TOP:
					new_vertices.write[idx].y = bbox.position.y;
					break;
				case TOOL_ALIGN_CENTER_V:
					new_vertices.write[idx].y = center.y;
					break;
				case TOOL_ALIGN_BOTTOM:
					new_vertices.write[idx].y = bbox.position.y + bbox.size.y;
					break;
			}
		}
		undo_redo->create_action(TTR("Align Polygon Vertices"));
		_action_set_polygon(active_polygon, vertices, new_vertices);
		_commit_action();
		return;
	}

	if (p_option == TOOL_DIST_H || p_option == TOOL_DIST_V) {
		Vector<int> indices;
		_get_target_indices(vertices, indices);
		if (indices.size() < 3) {
			return;
		}
		const bool horiz = (p_option == TOOL_DIST_H);
		// Bubble/insertion sort small index vector by coordinate
		for (int i = 1; i < indices.size(); i++) {
			const int key = indices[i];
			const real_t key_val = horiz ? vertices[key].x : vertices[key].y;
			int j = i - 1;
			while (j >= 0 && (horiz ? vertices[indices[j]].x : vertices[indices[j]].y) > key_val) {
				indices.write[j + 1] = indices[j];
				j--;
			}
			indices.write[j + 1] = key;
		}
		const real_t v_min = horiz ? vertices[indices[0]].x : vertices[indices[0]].y;
		const real_t v_max = horiz ? vertices[indices[indices.size() - 1]].x : vertices[indices[indices.size() - 1]].y;
		Vector<Vector2> new_vertices = vertices;
		for (int i = 1; i < indices.size() - 1; i++) {
			const real_t t = real_t(i) / real_t(indices.size() - 1);
			const real_t v = Math::lerp(v_min, v_max, t);
			if (horiz) {
				new_vertices.write[indices[i]].x = v;
			} else {
				new_vertices.write[indices[i]].y = v;
			}
		}
		undo_redo->create_action(horiz ? TTR("Distribute Vertices Horizontally") : TTR("Distribute Vertices Vertically"));
		_action_set_polygon(active_polygon, vertices, new_vertices);
		_commit_action();
	}
}

void AbstractPolygon2DEditor::_menu_option(int p_option) {
	switch (p_option) {
		case MODE_CREATE: {
			mode = MODE_CREATE;
			is_marquee_selecting = false;
			is_drawing_shape = false;
			active_handle = HANDLE_NONE;
			_sync_mode_buttons();
		} break;
		case MODE_EDIT: {
			_wip_close();
			mode = MODE_EDIT;
			is_drawing_shape = false;
			active_handle = HANDLE_NONE;
			_sync_mode_buttons();
		} break;
		case MODE_TRANSFORM: {
			_wip_close();
			mode = MODE_TRANSFORM;
			is_marquee_selecting = false;
			is_drawing_shape = false;
			active_handle = HANDLE_NONE;
			transform_hud_text = String();
			_sync_mode_buttons();
		} break;
		case MODE_SHAPE: {
			_wip_close();
			mode = MODE_SHAPE;
			is_marquee_selecting = false;
			active_handle = HANDLE_NONE;
			_update_shape_bar_controls();
			_sync_mode_buttons();
		} break;
		case MODE_DELETE: {
			_wip_close();
			mode = MODE_DELETE;
			is_marquee_selecting = false;
			is_drawing_shape = false;
			active_handle = HANDLE_NONE;
			_sync_mode_buttons();
		} break;
		case CENTER_POLY: {
			_wip_close();
			if (!_get_node() || !_has_resource() || _is_empty()) {
				return;
			}

			EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
			undo_redo->create_action(TTR("Move Origin to Geometric Center"));

			Vector2 center = _get_geometric_center();

			int n_polygons = _get_polygon_count();
			for (int i = 0; i < n_polygons; i++) {
				const Vector<Vector2> &vertices = _get_polygon(i);
				int n_points = vertices.size();

				Vector<Vector2> new_vertices;
				new_vertices.resize(n_points);
				for (int n = 0; n < n_points; n++) {
					new_vertices.write[n] = vertices[n] - center;
				}
				_action_set_polygon(i, vertices, new_vertices);
			}
			Node2D *node = _get_node();
			Vector2 node_pos = node->get_position();
			undo_redo->add_do_method(node, "set_position", node_pos + node->get_transform().basis_xform(center));
			undo_redo->add_undo_method(node, "set_position", node_pos);

			_commit_action();
		} break;
	}
	if (canvas_item_editor) {
		canvas_item_editor->update_viewport();
	}
}

void AbstractPolygon2DEditor::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_THEME_CHANGED: {
			button_create->set_button_icon(get_editor_theme_icon(SNAME("CurveCreate")));
			button_edit->set_button_icon(get_editor_theme_icon(SNAME("CurveEdit")));
			button_transform->set_button_icon(get_editor_theme_icon(SNAME("ToolScale")));
			button_shape->set_button_icon(get_editor_theme_icon(SNAME("Rectangle")));
			button_delete->set_button_icon(get_editor_theme_icon(SNAME("CurveDelete")));
			button_center->set_button_icon(get_editor_theme_icon(SNAME("CurveCenter")));
			button_flip_h->set_button_icon(get_editor_theme_icon(SNAME("MirrorX")));
			button_flip_v->set_button_icon(get_editor_theme_icon(SNAME("MirrorY")));
			button_rotate_90->set_button_icon(get_editor_theme_icon(SNAME("RotateRight")));
		} break;

		case NOTIFICATION_READY: {
			disable_polygon_editing(false, String());
			_sync_mode_buttons();
			_update_shape_bar_controls();

			get_tree()->connect("node_removed", callable_mp(this, &AbstractPolygon2DEditor::_node_removed));
			create_resource->connect(SceneStringName(confirmed), callable_mp(this, &AbstractPolygon2DEditor::_create_resource));
		} break;
	}
}

void AbstractPolygon2DEditor::_node_removed(Node *p_node) {
	if (p_node == _get_node()) {
		edit(nullptr);
		hide();

		if (canvas_item_editor) {
			canvas_item_editor->update_viewport();
		}
	}
}

void AbstractPolygon2DEditor::_wip_changed() {
	if (wip_active && _is_line()) {
		_set_polygon(0, wip);
	}
}

void AbstractPolygon2DEditor::_wip_cancel() {
	wip.clear();
	wip_active = false;

	edited_point = PosVertex();
	hover_point = Vertex();
	_clear_vertex_selection();
	center_drag = false;
	is_marquee_selecting = false;
	is_multi_dragging = false;
	is_drawing_shape = false;
	active_handle = HANDLE_NONE;

	if (canvas_item_editor) {
		canvas_item_editor->update_viewport();
	}
}

void AbstractPolygon2DEditor::_wip_close() {
	if (!wip_active) {
		return;
	}

	if (_is_line()) {
		_set_polygon(0, wip);
	} else if (wip.size() >= (_is_line() ? 2 : 3)) {
		EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
		undo_redo->create_action(TTR("Create Polygon"));
		_action_add_polygon(wip);
		if (_has_uv()) {
			undo_redo->add_do_method(_get_node(), "set_uv", Vector<Vector2>());
			undo_redo->add_undo_method(_get_node(), "set_uv", _get_node()->get("uv"));
		}
		_commit_action();
	} else {
		return;
	}

	mode = MODE_EDIT;
	_sync_mode_buttons();

	wip.clear();
	wip_active = false;

	edited_point = PosVertex();
	hover_point = Vertex();
	_clear_vertex_selection();
	center_drag = false;
}

void AbstractPolygon2DEditor::disable_polygon_editing(bool p_disable, const String &p_reason) {
	_polygon_editing_enabled = !p_disable;

	button_create->set_disabled(p_disable);
	button_edit->set_disabled(p_disable);
	button_transform->set_disabled(p_disable);
	button_shape->set_disabled(p_disable);
	button_delete->set_disabled(p_disable);
	button_center->set_disabled(p_disable);
	button_flip_h->set_disabled(p_disable);
	button_flip_v->set_disabled(p_disable);
	button_rotate_90->set_disabled(p_disable);
	tools_menu->set_disabled(p_disable);

	if (p_disable) {
		button_create->set_tooltip_text(p_reason);
		button_edit->set_tooltip_text(p_reason);
		button_transform->set_tooltip_text(p_reason);
		button_shape->set_tooltip_text(p_reason);
		button_delete->set_tooltip_text(p_reason);
		button_center->set_tooltip_text(p_reason);
	} else {
		button_create->set_tooltip_text(TTRC("Create points."));
		button_edit->set_tooltip_text(TTRC("Edit points.\nLMB: Move/Select Point, Drag Empty: Box Select\nShift+Click: Multi-select\nRMB: Erase Point\nArrows: Nudge (Shift=10px, Alt=0.25px)"));
		button_transform->set_tooltip_text(TTRC("Transform polygon or selected vertices.\nDrag Handles: Scale (Shift=Uniform, Alt=From Center)\nTop Handle: Rotate (Shift=15 deg Snap)\nDrag Inside: Move"));
		button_shape->set_tooltip_text(TTRC("Draw primitive shapes.\nDrag in viewport (Shift=1:1, Alt=From Center)."));
		button_delete->set_tooltip_text(TTRC("Erase points."));
		button_center->set_tooltip_text(TTRC("Move center of gravity to geometric center."));
		button_flip_h->set_tooltip_text(TTRC("Flip Horizontal."));
		button_flip_v->set_tooltip_text(TTRC("Flip Vertical."));
		button_rotate_90->set_tooltip_text(TTRC("Rotate 90 Degrees CW."));
	}
}

bool AbstractPolygon2DEditor::_commit_drag() {
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();

	center_drag = false;
	int n_polygons = _get_polygon_count();
	ERR_FAIL_COND_V(pre_center_move_edit.size() != n_polygons, false);
	undo_redo->create_action(TTR("Move Geometric Center"));
	for (int i = 0; i < n_polygons; i++) {
		_action_set_polygon(i, pre_center_move_edit[i], _get_polygon(i));
	}
	pre_center_move_edit.clear();
	_commit_action();
	return true;
}

bool AbstractPolygon2DEditor::forward_gui_input(const Ref<InputEvent> &p_event) {
	if (!_get_node() || !_polygon_editing_enabled) {
		return false;
	}

	if (!_get_node()->is_visible_in_tree()) {
		return false;
	}

	Viewport *vp = _get_node()->get_viewport();
	if (vp && !EditorNode::is_viewport_editable(vp)) {
		return false;
	}

	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	Ref<InputEventMouseButton> mb = p_event;

	if (!_has_resource()) {
		if (mode == MODE_SHAPE && mb.is_valid() && mb->get_button_index() == MouseButton::LEFT && mb->is_pressed()) {
			_create_resource();
		} else {
			if (mb.is_valid() && mb->get_button_index() == MouseButton::LEFT && mb->is_pressed()) {
				create_resource->set_text(String("No polygon resource on this node.\nCreate and assign one?"));
				create_resource->popup_centered();
			}
			return (mb.is_valid() && mb->get_button_index() == MouseButton::LEFT);
		}
	}

	CanvasItemEditor::Tool tool = CanvasItemEditor::get_singleton()->get_current_tool();
	if (tool != CanvasItemEditor::TOOL_SELECT) {
		return false;
	}

	if (mb.is_valid()) {
		Transform2D xform = canvas_item_editor->get_canvas_transform() * _get_node()->get_screen_transform();

		Vector2 gpoint = mb->get_position();
		Vector2 cpoint = canvas_item_editor->snap_point(canvas_item_editor->get_canvas_transform().affine_inverse().xform(gpoint));
		cpoint = _get_node()->get_screen_transform().affine_inverse().xform(cpoint);

		if (mode == MODE_TRANSFORM) {
			_validate_active_polygon();
			if (mb->get_button_index() == MouseButton::LEFT) {
				if (mb->is_pressed()) {
					if (!_is_empty()) {
						Vector<Vector2> verts = _get_polygon(active_polygon);
						Vector<int> indices;
						_get_target_indices(verts, indices);
						if (!indices.is_empty()) {
							const Rect2 bbox = _compute_bbox_for_indices(verts, indices);
							const Vector2 offset = _get_offset(active_polygon);
							const TransformHandle hit = _hit_test_transform_handle(gpoint, xform, bbox, offset);
							if (hit != HANDLE_NONE) {
								active_handle = hit;
								pre_transform_polygon = verts;
								transform_indices = indices;
								pre_transform_bbox = bbox;
								pre_transform_pivot = bbox.get_center();
								pre_transform_anchor = _get_opposite_handle_local_pos(hit, bbox);
								transform_drag_start_local = cpoint - offset;
								transform_drag_start_angle = (xform.affine_inverse().xform(gpoint) - offset - pre_transform_pivot).angle();
								transform_current_angle = 0.0;
								transform_current_scale = Vector2(1.0, 1.0);
								transform_hud_text = String();
								canvas_item_editor->update_viewport();
								return true;
							}
						}
					}
				} else if (active_handle != HANDLE_NONE) {
					Vector<Vector2> cur_verts = _get_polygon(active_polygon);
					if (cur_verts != pre_transform_polygon) {
						if (!_is_line() && active_handle >= HANDLE_TL && active_handle <= HANDLE_L &&
								transform_indices.size() == cur_verts.size() &&
								(transform_current_scale.x * transform_current_scale.y) < 0.0) {
							cur_verts.reverse();
						}
						String act = TTR("Transform Polygon");
						if (active_handle == HANDLE_MOVE) {
							act = TTR("Move Polygon");
						} else if (active_handle == HANDLE_ROTATE) {
							act = TTR("Rotate Polygon");
						} else {
							act = TTR("Scale Polygon");
						}
						undo_redo->create_action(act);
						_action_set_polygon(active_polygon, pre_transform_polygon, cur_verts);
						_commit_action();
					}
					active_handle = HANDLE_NONE;
					transform_hud_text = String();
					canvas_item_editor->update_viewport();
					return true;
				}
			} else if (mb->get_button_index() == MouseButton::RIGHT && mb->is_pressed() && active_handle != HANDLE_NONE) {
				_set_polygon(active_polygon, pre_transform_polygon);
				active_handle = HANDLE_NONE;
				transform_hud_text = String();
				canvas_item_editor->update_viewport();
				return true;
			}
			return false;
		}

		if (mode == MODE_SHAPE) {
			if (mb->get_button_index() == MouseButton::LEFT) {
				if (mb->is_pressed()) {
					is_drawing_shape = true;
					shape_drag_start_local = cpoint;
					shape_drag_end_local = cpoint;
					shape_preview_rect = Rect2(cpoint, Vector2());
					shape_preview_points.clear();
					transform_hud_text = String();
					canvas_item_editor->update_viewport();
					return true;
				} else if (is_drawing_shape) {
					is_drawing_shape = false;
					if (shape_preview_points.size() >= (_is_line() ? 2 : 3)) {
						_commit_shape_points(shape_preview_points, TTR("Draw Polygon Shape"));
					}
					shape_preview_points.clear();
					transform_hud_text = String();
					canvas_item_editor->update_viewport();
					return true;
				}
			} else if (mb->get_button_index() == MouseButton::RIGHT && mb->is_pressed() && is_drawing_shape) {
				is_drawing_shape = false;
				shape_preview_points.clear();
				transform_hud_text = String();
				canvas_item_editor->update_viewport();
				return true;
			}
			return false;
		}

		if (mode == MODE_EDIT || (_is_line() && mode == MODE_CREATE)) {
			if (mb->get_button_index() == MouseButton::LEFT) {
				if (mb->is_pressed()) {
					if (mb->is_meta_pressed() || mb->is_ctrl_pressed() || mb->is_alt_pressed()) {
						return false;
					}

					const PosVertex closest = closest_point(gpoint);
					if (closest.valid()) {
						if (mb->is_shift_pressed()) {
							if (active_polygon != closest.polygon) {
								active_polygon = closest.polygon;
								selected_vertices.clear();
							}
							if (selected_vertices.has(closest.vertex)) {
								selected_vertices.erase(closest.vertex);
							} else {
								selected_vertices.insert(closest.vertex);
							}
							selected_point = closest;
							canvas_item_editor->update_viewport();
							return true;
						}

						original_mouse_pos = gpoint;
						pre_move_edit = _get_polygon(closest.polygon);
						if (active_polygon != closest.polygon || !selected_vertices.has(closest.vertex)) {
							active_polygon = closest.polygon;
							selected_vertices.clear();
							selected_vertices.insert(closest.vertex);
						}
						is_multi_dragging = (selected_vertices.size() > 1);
						multi_drag_start_local = xform.affine_inverse().xform(closest.pos);
						edited_point = PosVertex(closest, xform.affine_inverse().xform(closest.pos));
						selected_point = closest;
						edge_point = PosVertex();
						canvas_item_editor->update_viewport();
						return true;
					} else {
						const PosVertex insert = closest_edge_point(gpoint);
						if (insert.valid() && !mb->is_shift_pressed()) {
							active_polygon = insert.polygon;
							Vector<Vector2> vertices = _get_polygon(insert.polygon);

							if (vertices.size() < (_is_line() ? 2 : 3)) {
								vertices.push_back(cpoint);
								undo_redo->create_action(TTR("Edit Polygon"));
								selected_point = Vertex(insert.polygon, vertices.size() - 1);
								selected_vertices.clear();
								selected_vertices.insert(selected_point.vertex);
								_action_set_polygon(insert.polygon, vertices);
								_commit_action();
								return true;
							} else {
								edited_point = PosVertex(insert.polygon, insert.vertex + 1, xform.affine_inverse().xform(insert.pos));
								vertices.insert(edited_point.vertex, edited_point.pos - _get_offset(insert.polygon));
								pre_move_edit = vertices;
								selected_point = Vertex(edited_point.polygon, edited_point.vertex);
								selected_vertices.clear();
								selected_vertices.insert(selected_point.vertex);
								edge_point = PosVertex();

								undo_redo->create_action(TTR("Insert Point"));
								_action_set_polygon(insert.polygon, vertices);
								_commit_action();
								return true;
							}
						}

						if (mode == MODE_EDIT) {
							is_marquee_selecting = true;
							marquee_start = gpoint;
							marquee_end = gpoint;
							if (!mb->is_shift_pressed()) {
								_clear_vertex_selection();
							}
							canvas_item_editor->update_viewport();
							return true;
						}
					}
				} else {
					if (is_marquee_selecting) {
						is_marquee_selecting = false;
						const Rect2 mrect(marquee_start, marquee_end - marquee_start);
						const Rect2 abs_rect = mrect.abs();
						if (abs_rect.size.x > 3.0 || abs_rect.size.y > 3.0) {
							_validate_active_polygon();
							if (!mb->is_shift_pressed()) {
								selected_vertices.clear();
							}
							// Try active polygon first, or fall back to whichever polygon has points inside
							bool found = false;
							const int n_poly = _get_polygon_count();
							for (int pass = 0; pass < 2 && !found; pass++) {
								for (int j = 0; j < n_poly; j++) {
									if (pass == 0 && j != active_polygon) {
										continue;
									}
									const Vector<Vector2> verts = _get_polygon(j);
									const Vector2 off = _get_offset(j);
									for (int i = 0; i < verts.size(); i++) {
										if (abs_rect.has_point(xform.xform(verts[i] + off))) {
											if (active_polygon != j) {
												active_polygon = j;
												selected_vertices.clear();
											}
											selected_vertices.insert(i);
											selected_point = Vertex(j, i);
											found = true;
										}
									}
									if (found) {
										break;
									}
								}
							}
						}
						canvas_item_editor->update_viewport();
						return true;
					}

					if (edited_point.valid()) {
						if (original_mouse_pos != gpoint) {
							Vector<Vector2> vertices = _get_polygon(edited_point.polygon);
							if (is_multi_dragging) {
								undo_redo->create_action(TTR("Move Polygon Vertices"));
								_action_set_polygon(edited_point.polygon, pre_move_edit, vertices);
								_commit_action();
							} else {
								ERR_FAIL_INDEX_V(edited_point.vertex, vertices.size(), false);
								vertices.write[edited_point.vertex] = edited_point.pos - _get_offset(edited_point.polygon);

								undo_redo->create_action(TTR("Edit Polygon"));
								_action_set_polygon(edited_point.polygon, pre_move_edit, vertices);
								_commit_action();
							}
						}

						is_multi_dragging = false;
						edited_point = PosVertex();
						return true;
					}
				}
			} else if (mb->get_button_index() == MouseButton::RIGHT && mb->is_pressed() && !edited_point.valid()) {
				const PosVertex closest = closest_point(gpoint);

				if (closest.valid()) {
					remove_point(closest);
					return true;
				}
			}
		} else if (mode == MODE_DELETE) {
			if (mb->get_button_index() == MouseButton::LEFT && mb->is_pressed()) {
				const PosVertex closest = closest_point(gpoint);

				if (closest.valid()) {
					remove_point(closest);
					return true;
				}
			}
		}

		if (mode == MODE_CREATE) {
			if (mb->get_button_index() == MouseButton::LEFT && mb->is_pressed()) {
				if (_is_line()) {
					Vector<Vector2> vertices = _get_polygon(0);
					vertices.push_back(cpoint);
					undo_redo->create_action(TTR("Insert Point"));
					_action_set_polygon(0, vertices);
					_commit_action();
					return true;
				} else if (!wip_active) {
					wip.clear();
					wip.push_back(cpoint);
					wip_active = true;
					_wip_changed();
					edited_point = PosVertex(-1, 1, cpoint);
					canvas_item_editor->update_viewport();
					hover_point = Vertex();
					selected_point = Vertex(0);
					edge_point = PosVertex();
					return true;
				} else {
					const real_t grab_threshold = EDITOR_GET("editors/polygon_editor/point_grab_radius");

					if (!_is_line() && wip.size() > 1 && xform.xform(wip[0]).distance_to(xform.xform(cpoint)) < grab_threshold) {
						_wip_close();
						return true;
					} else {
						wip.push_back(cpoint);
						_wip_changed();
						edited_point = PosVertex(-1, wip.size(), cpoint);
						selected_point = Vertex(wip.size() - 1);
						canvas_item_editor->update_viewport();
						return true;
					}
				}
			} else if (mb->get_button_index() == MouseButton::RIGHT && mb->is_pressed() && wip_active) {
				_wip_cancel();
			}
		}

		// Center drag.
		if (edit_origin_and_center) {
			real_t grab_threshold = EDITOR_GET("editors/polygon_editor/point_grab_radius");

			if (mb->get_button_index() == MouseButton::LEFT) {
				if (mb->is_meta_pressed() || mb->is_ctrl_pressed() || mb->is_shift_pressed() || mb->is_alt_pressed()) {
					return false;
				}
				if (mb->is_pressed() && !center_drag) {
					Vector2 center_point = xform.xform(_get_geometric_center());
					if ((gpoint - center_point).length() < grab_threshold) {
						pre_center_move_edit.clear();
						int n_polygons = _get_polygon_count();
						for (int i = 0; i < n_polygons; i++) {
							pre_center_move_edit.push_back(_get_polygon(i));
						}
						center_drag_origin = cpoint;
						center_drag = true;
						return true;
					}
				} else if (center_drag) {
					return _commit_drag();
				}
			} else if (mb->get_button_index() == MouseButton::RIGHT && center_drag) {
				_commit_drag();
			}
		}
	}

	Ref<InputEventMouseMotion> mm = p_event;

	if (mm.is_valid()) {
		Vector2 gpoint = mm->get_position();
		Transform2D xform = canvas_item_editor->get_canvas_transform() * _get_node()->get_screen_transform();

		if (mode == MODE_TRANSFORM) {
			if (active_handle != HANDLE_NONE && mm->get_button_mask().has_flag(MouseButtonMask::LEFT)) {
				const Vector2 offset = _get_offset(active_polygon);
				Vector2 cpoint = canvas_item_editor->snap_point(canvas_item_editor->get_canvas_transform().affine_inverse().xform(gpoint));
				cpoint = _get_node()->get_screen_transform().affine_inverse().xform(cpoint) - offset;
				const Vector2 raw_local = xform.affine_inverse().xform(gpoint) - offset;

				Vector<Vector2> new_verts = pre_transform_polygon;

				if (active_handle == HANDLE_MOVE) {
					Vector2 delta = cpoint - transform_drag_start_local;
					if (mm->is_shift_pressed()) {
						if (Math::abs(delta.x) > Math::abs(delta.y)) {
							delta.y = 0.0;
						} else {
							delta.x = 0.0;
						}
					}
					for (int i = 0; i < transform_indices.size(); i++) {
						new_verts.write[transform_indices[i]] = pre_transform_polygon[transform_indices[i]] + delta;
					}
					transform_hud_text = vformat("d: %.1f, %.1f", delta.x, delta.y);
				} else if (active_handle == HANDLE_ROTATE) {
					real_t angle = (raw_local - pre_transform_pivot).angle() - transform_drag_start_angle;
					if (mm->is_shift_pressed()) {
						const real_t snap_rad = Math::deg_to_rad(15.0);
						angle = Math::snapped(angle, snap_rad);
					}
					transform_current_angle = angle;
					const real_t cs = Math::cos(angle);
					const real_t sn = Math::sin(angle);
					for (int i = 0; i < transform_indices.size(); i++) {
						const int idx = transform_indices[i];
						const Vector2 d = pre_transform_polygon[idx] - pre_transform_pivot;
						new_verts.write[idx] = pre_transform_pivot + Vector2(d.x * cs - d.y * sn, d.x * sn + d.y * cs);
					}
					transform_hud_text = vformat("%.1f deg", Math::rad_to_deg(angle));
				} else {
					const bool from_center = mm->is_alt_pressed();
					const Vector2 pivot = from_center ? pre_transform_pivot : pre_transform_anchor;
					const Vector2 start_vec = _get_handle_local_pos(active_handle, pre_transform_bbox) - pivot;
					const Vector2 cur_vec = cpoint - pivot;
					Vector2 scale(1.0, 1.0);
					const bool affect_x = (active_handle == HANDLE_TL || active_handle == HANDLE_TR || active_handle == HANDLE_BR || active_handle == HANDLE_BL || active_handle == HANDLE_L || active_handle == HANDLE_R);
					const bool affect_y = (active_handle == HANDLE_TL || active_handle == HANDLE_TR || active_handle == HANDLE_BR || active_handle == HANDLE_BL || active_handle == HANDLE_T || active_handle == HANDLE_B);
					if (affect_x && Math::abs(start_vec.x) > 1e-4) {
						scale.x = cur_vec.x / start_vec.x;
					}
					if (affect_y && Math::abs(start_vec.y) > 1e-4) {
						scale.y = cur_vec.y / start_vec.y;
					}
					if (mm->is_shift_pressed()) {
						if (affect_x && affect_y) {
							const real_t m = (Math::abs(scale.x) > Math::abs(scale.y)) ? Math::abs(scale.x) : Math::abs(scale.y);
							scale.x = (scale.x < 0.0 ? -1.0 : 1.0) * m;
							scale.y = (scale.y < 0.0 ? -1.0 : 1.0) * m;
						} else if (affect_x) {
							scale.y = Math::abs(scale.x);
						} else if (affect_y) {
							scale.x = Math::abs(scale.y);
						}
					}
					transform_current_scale = scale;
					for (int i = 0; i < transform_indices.size(); i++) {
						const int idx = transform_indices[i];
						const Vector2 d = pre_transform_polygon[idx] - pivot;
						new_verts.write[idx] = pivot + Vector2(d.x * scale.x, d.y * scale.y);
					}
					const Vector2 new_sz = pre_transform_bbox.size * Vector2(Math::abs(scale.x), Math::abs(scale.y));
					transform_hud_text = vformat("%.0f x %.0f (%.0f%%, %.0f%%)", new_sz.x, new_sz.y, scale.x * 100.0, scale.y * 100.0);
				}

				_set_polygon(active_polygon, new_verts);
				canvas_item_editor->update_viewport();
				return true;
			} else if (!_is_empty()) {
				_validate_active_polygon();
				const Vector<Vector2> verts = _get_polygon(active_polygon);
				Vector<int> indices;
				_get_target_indices(verts, indices);
				const Rect2 bbox = _compute_bbox_for_indices(verts, indices);
				const TransformHandle nh = _hit_test_transform_handle(gpoint, xform, bbox, _get_offset(active_polygon));
				if (nh != hovered_handle) {
					hovered_handle = nh;
					canvas_item_editor->update_viewport();
				}
			}
			return false;
		}

		if (mode == MODE_SHAPE && is_drawing_shape) {
			Vector2 cpoint = canvas_item_editor->snap_point(canvas_item_editor->get_canvas_transform().affine_inverse().xform(gpoint));
			cpoint = _get_node()->get_screen_transform().affine_inverse().xform(cpoint);
			shape_drag_end_local = cpoint;

			Vector2 p0 = shape_drag_start_local;
			Vector2 p1 = shape_drag_end_local;
			Vector2 d = p1 - p0;
			if (mm->is_shift_pressed()) {
				const real_t s = MAX(Math::abs(d.x), Math::abs(d.y));
				d.x = (d.x < 0.0 ? -1.0 : 1.0) * s;
				d.y = (d.y < 0.0 ? -1.0 : 1.0) * s;
				p1 = p0 + d;
			}
			if (mm->is_alt_pressed()) {
				shape_preview_rect = Rect2(p0 - d, d * 2.0).abs();
			} else {
				shape_preview_rect = Rect2(p0, p1 - p0).abs();
			}
			const ShapeType st = ShapeType(shape_type_option->get_selected_id());
			const int sides = int(shape_sides_spin->get_value());
			const real_t param = real_t(shape_param_spin->get_value());
			shape_preview_points = generate_shape_points(st, shape_preview_rect, sides, param);
			transform_hud_text = vformat("%.0f x %.0f", shape_preview_rect.size.x, shape_preview_rect.size.y);
			canvas_item_editor->update_viewport();
			return true;
		}

		if (is_marquee_selecting) {
			marquee_end = gpoint;
			canvas_item_editor->update_viewport();
			return true;
		}

		if (center_drag) {
			Vector2 cpoint = canvas_item_editor->snap_point(canvas_item_editor->get_canvas_transform().affine_inverse().xform(gpoint));
			cpoint = _get_node()->get_screen_transform().affine_inverse().xform(cpoint);
			Vector2 delta = center_drag_origin - cpoint;

			int n_polygons = _get_polygon_count();
			for (int i = 0; i < n_polygons; i++) {
				const Vector<Vector2> &vertices = _get_polygon(i);
				int n_points = vertices.size();

				Vector<Vector2> new_vertices;
				new_vertices.resize(n_points);
				for (int n = 0; n < n_points; n++) {
					new_vertices.write[n] = vertices[n] - delta;
				}
				_set_polygon(i, new_vertices);
			}
			center_drag_origin = cpoint;
		} else if (edited_point.valid() && (wip_active || mm->get_button_mask().has_flag(MouseButtonMask::LEFT))) {
			Vector2 cpoint = canvas_item_editor->snap_point(canvas_item_editor->get_canvas_transform().affine_inverse().xform(gpoint));
			cpoint = _get_node()->get_screen_transform().affine_inverse().xform(cpoint);

			if (mode == MODE_EDIT && mm->is_shift_pressed() && selected_point.vertex >= 0 && selected_point.vertex < pre_move_edit.size()) {
				Vector2 old_point = pre_move_edit[selected_point.vertex] + _get_offset(edited_point.polygon);
				if (Math::abs(cpoint.x - old_point.x) > Math::abs(cpoint.y - old_point.y)) {
					cpoint.y = old_point.y;
				} else {
					cpoint.x = old_point.x;
				}
			}

			edited_point = PosVertex(edited_point, cpoint);

			if (!wip_active) {
				if (is_multi_dragging) {
					const Vector2 delta = cpoint - multi_drag_start_local;
					Vector<Vector2> vertices = pre_move_edit;
					for (int idx : selected_vertices) {
						if (idx >= 0 && idx < vertices.size()) {
							vertices.write[idx] = pre_move_edit[idx] + delta;
						}
					}
					_set_polygon(edited_point.polygon, vertices);
				} else {
					Vector<Vector2> vertices = _get_polygon(edited_point.polygon);
					ERR_FAIL_INDEX_V(edited_point.vertex, vertices.size(), false);
					vertices.write[edited_point.vertex] = cpoint - _get_offset(edited_point.polygon);
					_set_polygon(edited_point.polygon, vertices);
				}
			}

			canvas_item_editor->update_viewport();
		} else if (mode == MODE_EDIT || (_is_line() && mode == MODE_CREATE)) {
			const PosVertex new_hover_point = closest_point(gpoint);
			if (hover_point != new_hover_point) {
				hover_point = new_hover_point;
				canvas_item_editor->update_viewport();
			}

			bool edge_hover = false;
			if (!hover_point.valid()) {
				const PosVertex on_edge_vertex = closest_edge_point(gpoint);

				if (on_edge_vertex.valid()) {
					hover_point = Vertex();
					edge_point = on_edge_vertex;
					canvas_item_editor->update_viewport();
					edge_hover = true;
				}
			}

			if (!edge_hover && edge_point.valid()) {
				edge_point = PosVertex();
				canvas_item_editor->update_viewport();
			}
		}
	}

	Ref<InputEventKey> k = p_event;

	if (k.is_valid() && k->is_pressed()) {
		if (k->get_keycode() == Key::KEY_DELETE || k->get_keycode() == Key::BACKSPACE) {
			if (wip_active && selected_point.polygon == -1) {
				if (wip.size() > selected_point.vertex) {
					wip.remove_at(selected_point.vertex);
					_wip_changed();
					selected_point = wip.size() - 1;
					canvas_item_editor->update_viewport();
					return true;
				}
			} else if (!selected_vertices.is_empty()) {
				_delete_selected_vertices();
				return true;
			} else {
				const Vertex active_point = get_active_point();
				if (active_point.valid()) {
					remove_point(active_point);
					return true;
				}
			}
		} else if (wip_active && k->get_keycode() == Key::ENTER) {
			_wip_close();
			return true;
		} else if (k->get_keycode() == Key::ESCAPE) {
			if (wip_active) {
				_wip_cancel();
				return true;
			} else if (active_handle != HANDLE_NONE) {
				_set_polygon(active_polygon, pre_transform_polygon);
				active_handle = HANDLE_NONE;
				transform_hud_text = String();
				canvas_item_editor->update_viewport();
				return true;
			} else if (is_drawing_shape) {
				is_drawing_shape = false;
				shape_preview_points.clear();
				transform_hud_text = String();
				canvas_item_editor->update_viewport();
				return true;
			} else if (is_marquee_selecting) {
				is_marquee_selecting = false;
				canvas_item_editor->update_viewport();
				return true;
			} else if (!selected_vertices.is_empty()) {
				_clear_vertex_selection();
				canvas_item_editor->update_viewport();
				return true;
			}
		} else if (k->is_command_or_control_pressed() && k->get_keycode() == Key::A && (mode == MODE_EDIT || mode == MODE_TRANSFORM)) {
			_validate_active_polygon();
			const Vector<Vector2> verts = _get_polygon(active_polygon);
			selected_vertices.clear();
			for (int i = 0; i < verts.size(); i++) {
				selected_vertices.insert(i);
			}
			canvas_item_editor->update_viewport();
			return true;
		} else if ((mode == MODE_EDIT || mode == MODE_TRANSFORM) && !wip_active && !k->is_command_or_control_pressed()) {
			const real_t step = k->is_shift_pressed() ? 10.0 : (k->is_alt_pressed() ? 0.25 : 1.0);
			switch (k->get_keycode()) {
				case Key::LEFT:
					_apply_nudge(Vector2(-step, 0.0));
					return true;
				case Key::RIGHT:
					_apply_nudge(Vector2(step, 0.0));
					return true;
				case Key::UP:
					_apply_nudge(Vector2(0.0, -step));
					return true;
				case Key::DOWN:
					_apply_nudge(Vector2(0.0, step));
					return true;
				default:
					break;
			}
		}
	}

	return false;
}

void AbstractPolygon2DEditor::_draw_hud_label(Control *p_overlay, const Vector2 &p_pos, const String &p_text) const {
	if (p_text.is_empty()) {
		return;
	}
	Ref<Font> font = get_theme_font(SNAME("bold"), EditorStringName(EditorFonts));
	const int font_size = get_theme_font_size(SNAME("bold_size"), EditorStringName(EditorFonts));
	const Size2 sz = font->get_string_size(p_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size);
	const Rect2 bg(p_pos, sz + Size2(12, 6) * EDSCALE);
	p_overlay->draw_rect(bg, Color(0.08, 0.1, 0.13, 0.88), true);
	p_overlay->draw_rect(bg, Color(0.35, 0.85, 1.0, 0.8), false, 1.0);
	p_overlay->draw_string(font, bg.position + Vector2(6 * EDSCALE, 3 * EDSCALE + font->get_ascent(font_size)), p_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, Color(0.95, 0.98, 1.0));
}

void AbstractPolygon2DEditor::_draw_transform_gizmo(Control *p_overlay, const Transform2D &p_xform) const {
	if (_is_empty()) {
		return;
	}
	const Vector<Vector2> verts = _get_polygon(active_polygon);
	if (verts.is_empty()) {
		return;
	}
	Vector<int> indices;
	if (active_handle != HANDLE_NONE && !transform_indices.is_empty()) {
		indices = transform_indices;
	} else {
		_get_target_indices(verts, indices);
	}
	const Rect2 bbox = _compute_bbox_for_indices(verts, indices);
	const Vector2 offset = _get_offset(active_polygon);

	const Vector2 tl = p_xform.xform(bbox.position + offset);
	const Vector2 tr = p_xform.xform(Vector2(bbox.position.x + bbox.size.x, bbox.position.y) + offset);
	const Vector2 br = p_xform.xform(bbox.position + bbox.size + offset);
	const Vector2 bl = p_xform.xform(Vector2(bbox.position.x, bbox.position.y + bbox.size.y) + offset);
	const Vector2 center_s = p_xform.xform(bbox.get_center() + offset);

	const Color box_col(0.25, 0.78, 1.0, 0.95);
	const float line_w = Math::round(1.5 * EDSCALE);
	p_overlay->draw_line(tl, tr, box_col, line_w);
	p_overlay->draw_line(tr, br, box_col, line_w);
	p_overlay->draw_line(br, bl, box_col, line_w);
	p_overlay->draw_line(bl, tl, box_col, line_w);

	// Center pivot crosshair
	const real_t ch = 5.0 * EDSCALE;
	p_overlay->draw_line(center_s - Vector2(ch, 0), center_s + Vector2(ch, 0), Color(0.25, 0.78, 1.0, 0.75), 1.0);
	p_overlay->draw_line(center_s - Vector2(0, ch), center_s + Vector2(0, ch), Color(0.25, 0.78, 1.0, 0.75), 1.0);

	// Rotation lollipop handle
	const Vector2 top_mid_s = (tl + tr) * 0.5;
	const Vector2 bot_mid_s = (bl + br) * 0.5;
	Vector2 up_dir = top_mid_s - bot_mid_s;
	up_dir = (up_dir.length_squared() < 1e-4) ? Vector2(0, -1) : up_dir.normalized();
	const Vector2 rot_s = top_mid_s + up_dir * (28.0 * EDSCALE);
	p_overlay->draw_line(top_mid_s, rot_s, box_col, line_w);
	const bool rot_active = (active_handle == HANDLE_ROTATE || hovered_handle == HANDLE_ROTATE);
	p_overlay->draw_circle(rot_s, (rot_active ? 6.5 : 5.0) * EDSCALE, rot_active ? Color(1.0, 0.85, 0.3) : Color(1, 1, 1));
	p_overlay->draw_arc(rot_s, (rot_active ? 6.5 : 5.0) * EDSCALE, 0, Math::TAU, 16, box_col, line_w);

	// 8 resize handles
	for (int h = HANDLE_TL; h <= HANDLE_L; h++) {
		const Vector2 hp = p_xform.xform(_get_handle_local_pos(TransformHandle(h), bbox) + offset);
		const bool h_active = (active_handle == h || hovered_handle == h);
		const real_t hs = (h_active ? 5.5 : 4.2) * EDSCALE;
		const Rect2 hr(hp - Vector2(hs, hs), Vector2(hs * 2, hs * 2));
		p_overlay->draw_rect(hr, h_active ? Color(1.0, 0.85, 0.3) : Color(1, 1, 1), true);
		p_overlay->draw_rect(hr, box_col, false, line_w);
	}

	if (!transform_hud_text.is_empty()) {
		_draw_hud_label(p_overlay, br + Vector2(10, 10) * EDSCALE, transform_hud_text);
	}
}

void AbstractPolygon2DEditor::forward_canvas_draw_over_viewport(Control *p_overlay) {
	if (!_get_node()) {
		return;
	}

	if (!_get_node()->is_visible_in_tree()) {
		return;
	}

	Viewport *vp = _get_node()->get_viewport();
	if (vp && !EditorNode::is_viewport_editable(vp)) {
		return;
	}

	Transform2D xform = canvas_item_editor->get_canvas_transform() * _get_node()->get_screen_transform();
	const Ref<Texture2D> handle = get_editor_theme_icon(SNAME("EditorPathSharpHandle"));
	const Ref<Texture2D> nhandle = get_editor_theme_icon(SNAME("EditorPathNullHandle"));

	Ref<Font> font = get_theme_font(SNAME("bold"), EditorStringName(EditorFonts));
	int font_size = 1.3 * get_theme_font_size(SNAME("bold_size"), EditorStringName(EditorFonts));
	const float outline_size = 4 * EDSCALE;
	Color font_color = get_theme_color(SceneStringName(font_color), EditorStringName(Editor));
	Color outline_color = font_color.inverted();

	const Vertex active_point = get_active_point();
	const int n_polygons = _get_polygon_count();
	const bool is_closed = !_is_line();

	if (edit_origin_and_center) {
		const Vector2 &center = _get_geometric_center();
		if (!center.is_zero_approx()) {
			const Vector2 point = xform.xform(center);
			p_overlay->draw_texture(nhandle, point - nhandle->get_size() * 0.5, Color(1, 1, 0.4));
			Size2 lbl_size = font->get_string_size("c", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size);
			p_overlay->draw_string_outline(font, point - lbl_size * 0.5, "c", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, outline_size, outline_color);
			p_overlay->draw_string(font, point - lbl_size * 0.5, "c", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, font_color);
		}
		{
			const Vector2 point = xform.xform(Vector2());
			p_overlay->draw_texture(nhandle, point - nhandle->get_size() * 0.5, center.is_equal_approx(Vector2()) ? Color(1, 1, 0.4) : Color(1, 0.4, 1));
			Size2 lbl_size = font->get_string_size("o", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size);
			p_overlay->draw_string_outline(font, point - lbl_size * 0.5, "o", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, outline_size, outline_color);
			p_overlay->draw_string(font, point - lbl_size * 0.5, "o", HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, font_color);
		}
	}

	for (int j = -1; j < n_polygons; j++) {
		if (wip_active && wip_destructive && j != -1) {
			continue;
		}

		Vector<Vector2> points;
		Vector2 offset;

		if (wip_active && j == edited_point.polygon) {
			points = Variant(wip);
			offset = Vector2(0, 0);
		} else {
			if (j == -1) {
				continue;
			}
			points = _get_polygon(j);
			offset = _get_offset(j);
		}

		if (!wip_active && j == edited_point.polygon && EDITOR_GET("editors/polygon_editor/show_previous_outline")) {
			const Color col = Color(0.5, 0.5, 0.5);
			const int n = pre_move_edit.size();
			for (int i = 0; i < n - (is_closed ? 0 : 1); i++) {
				Vector2 p = pre_move_edit[i] + offset;
				Vector2 p2 = pre_move_edit[(i + 1) % n] + offset;
				p_overlay->draw_line(xform.xform(p), xform.xform(p2), col, Math::round(2 * EDSCALE));
			}
		}

		const int n_points = points.size();
		const Color col = Color(1, 0.3, 0.1, 0.8);

		for (int i = 0; i < n_points; i++) {
			const Vertex vertex(j, i);
			const Vector2 p = (!is_multi_dragging && vertex == edited_point) ? edited_point.pos : (points[i] + offset);
			const Vector2 point = xform.xform(p);

			if (is_closed || i < n_points - 1) {
				Vector2 p2;
				if (!is_multi_dragging && j == edited_point.polygon &&
						((wip_active && i == n_points - 1) || (((i + 1) % n_points) == edited_point.vertex))) {
					p2 = edited_point.pos;
				} else {
					p2 = points[(i + 1) % n_points] + offset;
				}
				p_overlay->draw_line(point, xform.xform(p2), col, Math::round(2 * EDSCALE));
			}
		}

		for (int i = 0; i < n_points; i++) {
			const Vertex vertex(j, i);
			const Vector2 p = (!is_multi_dragging && vertex == edited_point) ? edited_point.pos : (points[i] + offset);
			const Vector2 point = xform.xform(p);

			const bool is_multi_sel = (j == active_polygon && selected_vertices.has(i));
			const Color overlay_modulate = (vertex == active_point || is_multi_sel) ? Color(0.35, 0.95, 1.0) : Color(1, 1, 1);
			p_overlay->draw_texture(handle, point - handle->get_size() * 0.5, overlay_modulate);

			if (vertex == hover_point) {
				String num = String::num_int64(vertex.vertex);
				Size2 num_size = font->get_string_size(num, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size);
				p_overlay->draw_string_outline(font, point - num_size * 0.5, num, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, outline_size, outline_color);
				p_overlay->draw_string(font, point - num_size * 0.5, num, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, font_color);
			}
		}
	}

	if (edge_point.valid()) {
		Ref<Texture2D> add_handle = get_editor_theme_icon(SNAME("EditorHandleAdd"));
		p_overlay->draw_texture(add_handle, edge_point.pos - add_handle->get_size() * 0.5);
	}

	if (is_marquee_selecting) {
		const Rect2 mrect = Rect2(marquee_start, marquee_end - marquee_start).abs();
		p_overlay->draw_rect(mrect, Color(0.25, 0.78, 1.0, 0.16), true);
		p_overlay->draw_rect(mrect, Color(0.25, 0.78, 1.0, 0.9), false, 1.0 * EDSCALE);
	}

	if (mode == MODE_TRANSFORM) {
		_draw_transform_gizmo(p_overlay, xform);
	}

	if (mode == MODE_SHAPE && is_drawing_shape && shape_preview_points.size() >= 2) {
		const Color fill_col(0.25, 0.78, 1.0, 0.18);
		const Color line_col(0.25, 0.78, 1.0, 0.95);
		Vector<Vector2> screen_pts;
		screen_pts.resize(shape_preview_points.size());
		for (int i = 0; i < shape_preview_points.size(); i++) {
			screen_pts.write[i] = xform.xform(shape_preview_points[i]);
		}
		if (screen_pts.size() >= 3) {
			p_overlay->draw_colored_polygon(screen_pts, fill_col);
		}
		for (int i = 0; i < screen_pts.size(); i++) {
			p_overlay->draw_line(screen_pts[i], screen_pts[(i + 1) % screen_pts.size()], line_col, Math::round(2 * EDSCALE));
		}
		const Vector2 br = xform.xform(shape_preview_rect.position + shape_preview_rect.size);
		_draw_hud_label(p_overlay, br + Vector2(10, 10) * EDSCALE, transform_hud_text);
	}
}

void AbstractPolygon2DEditor::set_edit_origin_and_center(bool p_enabled) {
	edit_origin_and_center = p_enabled;
	if (button_center) {
		button_center->set_visible(edit_origin_and_center);
	}
}

void AbstractPolygon2DEditor::edit(Node *p_polygon) {
	if (!canvas_item_editor) {
		canvas_item_editor = CanvasItemEditor::get_singleton();
	}

	if (p_polygon) {
		_set_node(p_polygon);
		active_polygon = 0;
		_clear_vertex_selection();

		if (_is_empty()) {
			_menu_option(MODE_CREATE);
		} else {
			_menu_option(MODE_EDIT);
		}

		wip.clear();
		wip_active = false;
		edited_point = PosVertex();
		hover_point = Vertex();
		center_drag = false;
		is_marquee_selecting = false;
		is_multi_dragging = false;
		is_drawing_shape = false;
		active_handle = HANDLE_NONE;
		transform_hud_text = String();
	} else {
		_set_node(nullptr);
	}

	if (canvas_item_editor) {
		canvas_item_editor->update_viewport();
	}
}

void AbstractPolygon2DEditor::remove_point(const Vertex &p_vertex) {
	EditorUndoRedoManager *undo_redo = EditorUndoRedoManager::get_singleton();
	Vector<Vector2> vertices = _get_polygon(p_vertex.polygon);

	if (vertices.size() > (_is_line() ? 2 : 3)) {
		vertices.remove_at(p_vertex.vertex);

		undo_redo->create_action(TTR("Edit Polygon (Remove Point)"));
		_action_set_polygon(p_vertex.polygon, vertices);
		_commit_action();
	} else {
		undo_redo->create_action(TTR("Remove Polygon And Point"));
		_action_remove_polygon(p_vertex.polygon);
		_commit_action();
	}

	if (_is_empty()) {
		_menu_option(MODE_CREATE);
	}

	hover_point = Vertex();
	if (selected_point == p_vertex) {
		selected_point = Vertex();
	}
	if (active_polygon == p_vertex.polygon) {
		selected_vertices.erase(p_vertex.vertex);
	}
}

AbstractPolygon2DEditor::Vertex AbstractPolygon2DEditor::get_active_point() const {
	return hover_point.valid() ? hover_point : selected_point;
}

AbstractPolygon2DEditor::PosVertex AbstractPolygon2DEditor::closest_point(const Vector2 &p_pos) const {
	const real_t grab_threshold = EDITOR_GET("editors/polygon_editor/point_grab_radius");

	const int n_polygons = _get_polygon_count();
	const Transform2D xform = canvas_item_editor->get_canvas_transform() * _get_node()->get_screen_transform();

	PosVertex closest;
	real_t closest_dist = 1e10;

	for (int j = 0; j < n_polygons; j++) {
		Vector<Vector2> points = _get_polygon(j);
		const Vector2 offset = _get_offset(j);
		const int n_points = points.size();

		for (int i = 0; i < n_points; i++) {
			Vector2 cp = xform.xform(points[i] + offset);

			real_t d = cp.distance_to(p_pos);
			if (d < closest_dist && d < grab_threshold) {
				closest_dist = d;
				closest = PosVertex(j, i, cp);
			}
		}
	}

	return closest;
}

AbstractPolygon2DEditor::PosVertex AbstractPolygon2DEditor::closest_edge_point(const Vector2 &p_pos) const {
	const real_t grab_threshold = EDITOR_GET("editors/polygon_editor/point_grab_radius");
	const real_t eps = grab_threshold * 2;
	const real_t eps2 = eps * eps;

	const int n_polygons = _get_polygon_count();
	const Transform2D xform = canvas_item_editor->get_canvas_transform() * _get_node()->get_screen_transform();

	PosVertex closest;
	real_t closest_dist = 1e10;

	for (int j = 0; j < n_polygons; j++) {
		Vector<Vector2> points = _get_polygon(j);
		const Vector2 offset = _get_offset(j);
		const int n_points = points.size();
		const int n_segments = n_points - (_is_line() ? 1 : 0);

		for (int i = 0; i < n_segments; i++) {
			const Vector2 segment_a = xform.xform(points[i] + offset);
			const Vector2 segment_b = xform.xform(points[(i + 1) % n_points] + offset);

			Vector2 cp = Geometry2D::get_closest_point_to_segment(p_pos, segment_a, segment_b);

			if (cp.distance_squared_to(segment_a) < eps2 || cp.distance_squared_to(segment_b) < eps2) {
				continue;
			}

			real_t d = cp.distance_to(p_pos);
			if (d < closest_dist && d < grab_threshold) {
				closest_dist = d;
				closest = PosVertex(j, i, cp);
			}
		}
	}

	return closest;
}

AbstractPolygon2DEditor::AbstractPolygon2DEditor(bool p_wip_destructive) {
	edited_point = PosVertex();
	center_drag = false;
	wip_destructive = p_wip_destructive;

	hover_point = Vertex();
	selected_point = Vertex();
	edge_point = PosVertex();

	button_create = memnew(Button);
	button_create->set_theme_type_variation(SceneStringName(FlatButton));
	button_create->set_accessibility_name(TTRC("Create Polygon Points"));
	add_child(button_create);
	button_create->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_menu_option).bind(MODE_CREATE));
	button_create->set_toggle_mode(true);

	button_edit = memnew(Button);
	button_edit->set_theme_type_variation(SceneStringName(FlatButton));
	button_edit->set_accessibility_name(TTRC("Edit Polygon Points"));
	add_child(button_edit);
	button_edit->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_menu_option).bind(MODE_EDIT));
	button_edit->set_toggle_mode(true);

	button_transform = memnew(Button);
	button_transform->set_theme_type_variation(SceneStringName(FlatButton));
	button_transform->set_accessibility_name(TTRC("Transform Polygon"));
	add_child(button_transform);
	button_transform->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_menu_option).bind(MODE_TRANSFORM));
	button_transform->set_toggle_mode(true);

	button_shape = memnew(Button);
	button_shape->set_theme_type_variation(SceneStringName(FlatButton));
	button_shape->set_accessibility_name(TTRC("Draw Polygon Shape"));
	add_child(button_shape);
	button_shape->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_menu_option).bind(MODE_SHAPE));
	button_shape->set_toggle_mode(true);

	button_delete = memnew(Button);
	button_delete->set_theme_type_variation(SceneStringName(FlatButton));
	button_delete->set_accessibility_name(TTRC("Delete Polygon Points"));
	add_child(button_delete);
	button_delete->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_menu_option).bind(MODE_DELETE));
	button_delete->set_toggle_mode(true);

	button_center = memnew(Button);
	button_center->set_theme_type_variation(SceneStringName(FlatButton));
	add_child(button_center);
	button_center->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_menu_option).bind(CENTER_POLY));
	button_center->set_visible(edit_origin_and_center);

	add_child(memnew(VSeparator));

	button_flip_h = memnew(Button);
	button_flip_h->set_theme_type_variation(SceneStringName(FlatButton));
	add_child(button_flip_h);
	button_flip_h->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_flip).bind(true));

	button_flip_v = memnew(Button);
	button_flip_v->set_theme_type_variation(SceneStringName(FlatButton));
	add_child(button_flip_v);
	button_flip_v->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_flip).bind(false));

	button_rotate_90 = memnew(Button);
	button_rotate_90->set_theme_type_variation(SceneStringName(FlatButton));
	add_child(button_rotate_90);
	button_rotate_90->connect(SceneStringName(pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_rotate_90));

	tools_menu = memnew(MenuButton);
	tools_menu->set_text(TTRC("Tools"));
	tools_menu->set_flat(true);
	add_child(tools_menu);

	PopupMenu *tp = tools_menu->get_popup();
	tp->add_item(TTRC("Subdivide Edges"), TOOL_SUBDIVIDE);
	tp->add_item(TTRC("Smooth Vertices"), TOOL_SMOOTH);
	tp->add_item(TTRC("Reverse Winding"), TOOL_REVERSE_WINDING);
	tp->add_item(TTRC("Center on Origin"), TOOL_CENTER_ORIGIN);
	tp->add_separator();

	tools_align_popup = memnew(PopupMenu);
	tools_align_popup->add_item(TTRC("Left"), TOOL_ALIGN_LEFT);
	tools_align_popup->add_item(TTRC("Center H"), TOOL_ALIGN_CENTER_H);
	tools_align_popup->add_item(TTRC("Right"), TOOL_ALIGN_RIGHT);
	tools_align_popup->add_separator();
	tools_align_popup->add_item(TTRC("Top"), TOOL_ALIGN_TOP);
	tools_align_popup->add_item(TTRC("Center V"), TOOL_ALIGN_CENTER_V);
	tools_align_popup->add_item(TTRC("Bottom"), TOOL_ALIGN_BOTTOM);
	tools_align_popup->connect(SceneStringName(id_pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_tool_option));
	tp->add_submenu_node_item(TTRC("Align"), tools_align_popup);

	tools_dist_popup = memnew(PopupMenu);
	tools_dist_popup->add_item(TTRC("Horizontally"), TOOL_DIST_H);
	tools_dist_popup->add_item(TTRC("Vertically"), TOOL_DIST_V);
	tools_dist_popup->connect(SceneStringName(id_pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_tool_option));
	tp->add_submenu_node_item(TTRC("Distribute"), tools_dist_popup);

	tools_shapes_popup = memnew(PopupMenu);
	tools_shapes_popup->add_item(TTRC("Rectangle"), TOOL_INSERT_SHAPE_BASE + SHAPE_RECTANGLE);
	tools_shapes_popup->add_item(TTRC("Rounded Rect"), TOOL_INSERT_SHAPE_BASE + SHAPE_ROUNDED_RECT);
	tools_shapes_popup->add_item(TTRC("Ellipse"), TOOL_INSERT_SHAPE_BASE + SHAPE_ELLIPSE);
	tools_shapes_popup->add_item(TTRC("Regular Polygon"), TOOL_INSERT_SHAPE_BASE + SHAPE_REGULAR_POLYGON);
	tools_shapes_popup->add_item(TTRC("Star"), TOOL_INSERT_SHAPE_BASE + SHAPE_STAR);
	tools_shapes_popup->add_item(TTRC("Capsule"), TOOL_INSERT_SHAPE_BASE + SHAPE_CAPSULE);
	tools_shapes_popup->add_item(TTRC("Arrow"), TOOL_INSERT_SHAPE_BASE + SHAPE_ARROW);
	tools_shapes_popup->connect(SceneStringName(id_pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_tool_option));
	tp->add_submenu_node_item(TTRC("Insert Shape"), tools_shapes_popup);

	tp->connect(SceneStringName(id_pressed), callable_mp(this, &AbstractPolygon2DEditor::_apply_tool_option));

	shape_bar = memnew(HBoxContainer);
	shape_bar->add_theme_constant_override("separation", Math::round(4 * EDSCALE));
	shape_bar->set_visible(false);
	add_child(shape_bar);

	shape_bar->add_child(memnew(VSeparator));

	shape_type_option = memnew(OptionButton);
	shape_type_option->add_item(TTRC("Rect"), SHAPE_RECTANGLE);
	shape_type_option->add_item(TTRC("Round Rect"), SHAPE_ROUNDED_RECT);
	shape_type_option->add_item(TTRC("Ellipse"), SHAPE_ELLIPSE);
	shape_type_option->add_item(TTRC("Polygon"), SHAPE_REGULAR_POLYGON);
	shape_type_option->add_item(TTRC("Star"), SHAPE_STAR);
	shape_type_option->add_item(TTRC("Capsule"), SHAPE_CAPSULE);
	shape_type_option->add_item(TTRC("Arrow"), SHAPE_ARROW);
	shape_type_option->connect(SceneStringName(item_selected), callable_mp(this, &AbstractPolygon2DEditor::_update_shape_bar_controls).unbind(1));
	shape_bar->add_child(shape_type_option);

	shape_sides_spin = memnew(SpinBox);
	shape_sides_spin->set_min(3);
	shape_sides_spin->set_max(64);
	shape_sides_spin->set_step(1);
	shape_sides_spin->set_value(6);
	shape_sides_spin->set_tooltip_text(TTRC("Number of sides / star points."));
	shape_sides_spin->set_custom_minimum_size(Size2(58 * EDSCALE, 0));
	shape_bar->add_child(shape_sides_spin);

	shape_param_spin = memnew(SpinBox);
	shape_param_spin->set_min(0.05);
	shape_param_spin->set_max(0.95);
	shape_param_spin->set_step(0.05);
	shape_param_spin->set_value(0.25);
	shape_param_spin->set_custom_minimum_size(Size2(64 * EDSCALE, 0));
	shape_bar->add_child(shape_param_spin);

	shape_replace_check = memnew(CheckBox);
	shape_replace_check->set_text(TTRC("Replace"));
	shape_replace_check->set_pressed(true);
	shape_replace_check->set_tooltip_text(TTRC("Replace active polygon instead of adding a new polygon (on multi-polygon nodes)."));
	shape_bar->add_child(shape_replace_check);

	create_resource = memnew(ConfirmationDialog);
	add_child(create_resource);
	create_resource->set_ok_button_text(TTR("Create"));
}

void AbstractPolygon2DEditorPlugin::edit(Object *p_object) {
	Node *polygon_node = Object::cast_to<Node>(p_object);
	polygon_editor->edit(polygon_node);
	make_visible(polygon_node != nullptr);
}

bool AbstractPolygon2DEditorPlugin::handles(Object *p_object) const {
	return p_object->is_class(klass);
}

void AbstractPolygon2DEditorPlugin::make_visible(bool p_visible) {
	if (p_visible) {
		polygon_editor->show();
	} else {
		polygon_editor->hide();
		polygon_editor->edit(nullptr);
	}
}

AbstractPolygon2DEditorPlugin::AbstractPolygon2DEditorPlugin(AbstractPolygon2DEditor *p_polygon_editor, const String &p_class) :
		polygon_editor(p_polygon_editor),
		klass(p_class) {
	CanvasItemEditor::get_singleton()->add_control_to_menu_panel(polygon_editor);
	polygon_editor->hide();
}

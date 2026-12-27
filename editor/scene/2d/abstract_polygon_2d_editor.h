/**************************************************************************/
/*  abstract_polygon_2d_editor.h                                          */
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

#include "core/templates/hash_set.h"
#include "editor/plugins/editor_plugin.h"
#include "scene/2d/node_2d.h"
#include "scene/gui/box_container.h"

class Button;
class CanvasItemEditor;
class CheckBox;
class ConfirmationDialog;
class MenuButton;
class OptionButton;
class PopupMenu;
class SpinBox;

class AbstractPolygon2DEditor : public HBoxContainer {
	GDCLASS(AbstractPolygon2DEditor, HBoxContainer);

	Button *button_create = nullptr;
	Button *button_edit = nullptr;
	Button *button_transform = nullptr;
	Button *button_shape = nullptr;
	Button *button_delete = nullptr;
	Button *button_center = nullptr;

	Button *button_flip_h = nullptr;
	Button *button_flip_v = nullptr;
	Button *button_rotate_90 = nullptr;
	MenuButton *tools_menu = nullptr;
	PopupMenu *tools_align_popup = nullptr;
	PopupMenu *tools_dist_popup = nullptr;
	PopupMenu *tools_shapes_popup = nullptr;

	HBoxContainer *shape_bar = nullptr;
	OptionButton *shape_type_option = nullptr;
	SpinBox *shape_sides_spin = nullptr;
	SpinBox *shape_param_spin = nullptr;
	CheckBox *shape_replace_check = nullptr;

	struct Vertex {
		Vertex() {}
		Vertex(int p_vertex) :
				vertex(p_vertex) {}
		Vertex(int p_polygon, int p_vertex) :
				polygon(p_polygon),
				vertex(p_vertex) {}

		bool operator==(const Vertex &p_vertex) const;
		bool operator!=(const Vertex &p_vertex) const;

		bool valid() const;

		int polygon = -1;
		int vertex = -1;
	};

	struct PosVertex : public Vertex {
		PosVertex() {}
		PosVertex(const Vertex &p_vertex, const Vector2 &p_pos) :
				Vertex(p_vertex.polygon, p_vertex.vertex),
				pos(p_pos) {}
		PosVertex(int p_polygon, int p_vertex, const Vector2 &p_pos) :
				Vertex(p_polygon, p_vertex),
				pos(p_pos) {}

		Vector2 pos;
	};

	enum ToolsMenuOption {
		TOOL_SUBDIVIDE = 100,
		TOOL_SMOOTH,
		TOOL_REVERSE_WINDING,
		TOOL_CENTER_ORIGIN,
		TOOL_ALIGN_LEFT = 200,
		TOOL_ALIGN_CENTER_H,
		TOOL_ALIGN_RIGHT,
		TOOL_ALIGN_TOP,
		TOOL_ALIGN_CENTER_V,
		TOOL_ALIGN_BOTTOM,
		TOOL_DIST_H = 300,
		TOOL_DIST_V,
		TOOL_INSERT_SHAPE_BASE = 400,
	};

protected:
	enum TransformHandle {
		HANDLE_NONE = -1,
		HANDLE_TL = 0,
		HANDLE_T,
		HANDLE_TR,
		HANDLE_R,
		HANDLE_BR,
		HANDLE_B,
		HANDLE_BL,
		HANDLE_L,
		HANDLE_ROTATE,
		HANDLE_MOVE,
	};

	enum ShapeType {
		SHAPE_RECTANGLE = 0,
		SHAPE_ROUNDED_RECT = 1,
		SHAPE_ELLIPSE = 2,
		SHAPE_REGULAR_POLYGON = 3,
		SHAPE_STAR = 4,
		SHAPE_CAPSULE = 5,
		SHAPE_ARROW = 6,
	};

	static Vector<Vector2> generate_shape_points(ShapeType p_type, const Rect2 &p_rect, int p_sides, real_t p_param);

private:

	PosVertex edited_point;
	Vertex hover_point; // point under mouse cursor
	Vertex selected_point; // currently selected
	PosVertex edge_point; // adding an edge point?
	Vector2 original_mouse_pos;

	int active_polygon = 0;
	HashSet<int> selected_vertices;
	bool is_marquee_selecting = false;
	Vector2 marquee_start;
	Vector2 marquee_end;
	bool is_multi_dragging = false;
	Vector2 multi_drag_start_local;

	// Transform gizmo state
	TransformHandle active_handle = HANDLE_NONE;
	TransformHandle hovered_handle = HANDLE_NONE;
	Vector<Vector2> pre_transform_polygon;
	Vector<int> transform_indices;
	Rect2 pre_transform_bbox;
	Vector2 pre_transform_pivot;
	Vector2 pre_transform_anchor;
	Vector2 transform_drag_start_local;
	real_t transform_drag_start_angle = 0.0;
	real_t transform_current_angle = 0.0;
	Vector2 transform_current_scale = Vector2(1.0, 1.0);
	String transform_hud_text;

	// Interactive shape creation state
	bool is_drawing_shape = false;
	Vector2 shape_drag_start_local;
	Vector2 shape_drag_end_local;
	Rect2 shape_preview_rect;
	Vector<Vector2> shape_preview_points;

	Vector<Vector2> pre_move_edit;
	Vector<Vector2> wip;
	bool wip_active = false;
	bool wip_destructive = false;

	Vector<Vector<Vector2>> pre_center_move_edit;
	bool center_drag = false;
	Vector2 center_drag_origin;
	bool edit_origin_and_center = false;

	bool _polygon_editing_enabled = false;

	CanvasItemEditor *canvas_item_editor = nullptr;
	Panel *panel = nullptr;
	ConfirmationDialog *create_resource = nullptr;

	void _sync_mode_buttons();
	void _update_shape_bar_controls();
	void _validate_active_polygon();
	void _clear_vertex_selection();
	void _get_target_indices(const Vector<Vector2> &p_vertices, Vector<int> &r_indices) const;
	Rect2 _compute_bbox_for_indices(const Vector<Vector2> &p_vertices, const Vector<int> &p_indices) const;
	TransformHandle _hit_test_transform_handle(const Vector2 &p_screen_pos, const Transform2D &p_xform, const Rect2 &p_bbox, const Vector2 &p_offset) const;
	Vector2 _get_handle_local_pos(TransformHandle p_handle, const Rect2 &p_bbox) const;
	Vector2 _get_opposite_handle_local_pos(TransformHandle p_handle, const Rect2 &p_bbox) const;
	void _commit_shape_points(const Vector<Vector2> &p_points, const String &p_action_name);
	void _apply_flip(bool p_horizontal);
	void _apply_rotate_90();
	void _apply_nudge(const Vector2 &p_delta);
	void _delete_selected_vertices();
	void _apply_tool_option(int p_option);
	void _insert_default_shape(ShapeType p_type);
	void _draw_hud_label(Control *p_overlay, const Vector2 &p_pos, const String &p_text) const;
	void _draw_transform_gizmo(Control *p_overlay, const Transform2D &p_xform) const;

protected:
	enum {
		MODE_CREATE,
		MODE_EDIT,
		MODE_TRANSFORM,
		MODE_SHAPE,
		MODE_DELETE,
		MODE_CONT,
		CENTER_POLY,
	};

	int mode = MODE_EDIT;

	virtual void _menu_option(int p_option);
	void _wip_changed();
	void _wip_close();
	void _wip_cancel();

	void _notification(int p_what);
	void _node_removed(Node *p_node);

	bool _commit_drag();

	void remove_point(const Vertex &p_vertex);
	Vertex get_active_point() const;
	PosVertex closest_point(const Vector2 &p_pos) const;
	PosVertex closest_edge_point(const Vector2 &p_pos) const;

	bool _is_empty() const;

	virtual Node2D *_get_node() const = 0;
	virtual void _set_node(Node *p_polygon) = 0;

	virtual bool _is_line() const;
	virtual bool _has_uv() const;
	virtual int _get_polygon_count() const;
	virtual Vector2 _get_offset(int p_idx) const;
	virtual Variant _get_polygon(int p_idx) const;
	virtual void _set_polygon(int p_idx, const Variant &p_polygon) const;

	virtual void _action_add_polygon(const Variant &p_polygon);
	virtual void _action_remove_polygon(int p_idx);
	virtual void _action_set_polygon(int p_idx, const Variant &p_polygon);
	virtual void _action_set_polygon(int p_idx, const Variant &p_previous, const Variant &p_polygon);
	virtual void _commit_action();

	virtual Vector2 _get_geometric_center() const;

	virtual bool _has_resource() const;
	virtual void _create_resource();

public:
	void disable_polygon_editing(bool p_disable, const String &p_reason);

	bool forward_gui_input(const Ref<InputEvent> &p_event);
	void forward_canvas_draw_over_viewport(Control *p_overlay);
	void set_edit_origin_and_center(bool p_enabled);

	void edit(Node *p_polygon);
	AbstractPolygon2DEditor(bool p_wip_destructive = true);
};

class AbstractPolygon2DEditorPlugin : public EditorPlugin {
	GDCLASS(AbstractPolygon2DEditorPlugin, EditorPlugin);

	AbstractPolygon2DEditor *polygon_editor = nullptr;
	String klass;

public:
	virtual bool forward_canvas_gui_input(const Ref<InputEvent> &p_event) override { return polygon_editor->forward_gui_input(p_event); }
	virtual void forward_canvas_draw_over_viewport(Control *p_overlay) override { polygon_editor->forward_canvas_draw_over_viewport(p_overlay); }

	virtual String get_plugin_name() const override { return klass; }
	virtual void edit(Object *p_object) override;
	virtual bool handles(Object *p_object) const override;
	virtual void make_visible(bool p_visible) override;

	AbstractPolygon2DEditorPlugin(AbstractPolygon2DEditor *p_polygon_editor, const String &p_class);
};

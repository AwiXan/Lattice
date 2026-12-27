#pragma once

#include "../audio_stream_dynamic.h"
#include "../audio_stream_playback_dynamic.h"

#include "editor/debugger/editor_debugger_plugin.h"
#include "editor/docks/editor_dock.h"
#include "editor/plugins/editor_plugin.h"
#include "scene/gui/graph_edit.h"

class AudioStreamPlayer;
class Button;
class CheckButton;
class ColorRect;
class ConfirmationDialog;
class EditorInspector;
class GraphNode;
class HBoxContainer;
class HSlider;
class Label;
class LineEdit;
class MenuButton;
class OptionButton;
class PopupMenu;
class ScrollContainer;
class SpinBox;
class StyleBoxFlat;
class Tree;
class VBoxContainer;

class AudioStreamDynamicGraphEdit : public GraphEdit {
	GDCLASS(AudioStreamDynamicGraphEdit, GraphEdit);

	Callable drop_files_callback;

public:
	void set_drop_files_callback(const Callable &p_cb) { drop_files_callback = p_cb; }
	virtual bool can_drop_data(const Point2 &p_point, const Variant &p_data) const override;
	virtual void drop_data(const Point2 &p_point, const Variant &p_data) override;
};

class DynamicBlend1DPreview : public Control {
	GDCLASS(DynamicBlend1DPreview, Control);

	Ref<AudioStreamDynamicNodeBlend1D> blend_node;
	float live_value = 0.0f;
	bool has_live = false;

protected:
	void _notification(int p_what);

public:
	void set_blend_node(const Ref<AudioStreamDynamicNodeBlend1D> &p_node) {
		blend_node = p_node;
		queue_redraw();
	}
	void set_live_value(float p_val, bool p_active) {
		if (has_live != p_active || !Math::is_equal_approx(live_value, p_val)) {
			live_value = p_val;
			has_live = p_active;
			queue_redraw();
		}
	}
};

class DynamicLevelMeter : public Control {
	GDCLASS(DynamicLevelMeter, Control);

	float peak_l_db = -60.0f;
	float peak_r_db = -60.0f;

protected:
	void _notification(int p_what);

public:
	void set_peaks_linear(float p_l, float p_r, float p_delta);
};

class DynamicEQPreview : public Control {
	GDCLASS(DynamicEQPreview, Control);

	Ref<AudioStreamDynamicNodeEqualizer> eq_node;
	int eq_node_id = -1;
	Callable set_inline_cb;
	Callable commit_cb;

	enum DragKind {
		DRAG_NONE = 0,
		DRAG_DIVIDER = 1,
		DRAG_BAND = 2,
	};
	DragKind drag_kind = DRAG_NONE;
	int drag_idx = -1;
	int hover_divider = -1;
	int hover_band = -1;
	PackedFloat32Array drag_start_divs;
	PackedFloat32Array drag_start_gains;

	static float _freq_to_norm(float p_hz);
	static float _norm_to_freq(float p_norm);
	static float _db_to_y(float p_db, float p_top, float p_h);
	static float _y_to_db(float p_y, float p_top, float p_h);
	static float _eval_eq_response_db(const Ref<AudioStreamDynamicNodeEqualizer> &p_eq, float p_hz);

protected:
	void _notification(int p_what);
	virtual void gui_input(const Ref<InputEvent> &p_event) override;

public:
	void setup(const Ref<AudioStreamDynamicNodeEqualizer> &p_node, int p_node_id, const Callable &p_set_inline_cb, const Callable &p_commit_cb);
};

class AudioStreamDynamicEditor;

class AudioStreamDynamicDebuggerPlugin : public EditorDebuggerPlugin {
	GDCLASS(AudioStreamDynamicDebuggerPlugin, EditorDebuggerPlugin);

	HashSet<int> active_sessions;
	AudioStreamDynamicEditor *owner_editor = nullptr;

	void _on_session_started(int p_session_id);
	void _on_session_stopped(int p_session_id);

public:
	void set_editor(AudioStreamDynamicEditor *p_editor) { owner_editor = p_editor; }
	bool has_active_session() const { return !active_sessions.is_empty(); }
	void send_message(const String &p_msg, const Array &p_data);

	virtual bool has_capture(const String &p_capture) const override;
	virtual bool capture(const String &p_message, const Array &p_data, int p_session) override;
	virtual void setup_session(int p_session_id) override;
};

class AudioStreamDynamicEditor : public EditorDock {
	GDCLASS(AudioStreamDynamicEditor, EditorDock);

	struct NodeDesc {
		String class_name;
		String display_name;
		String category;
		String keywords;
		String preset_prop;
		Variant preset_val;
	};

	struct PendingWireContext {
		bool active = false;
		bool from_output = true;
		int node_id = -1;
		int port = 0;
		AudioStreamDynamicNode::PortType port_type = AudioStreamDynamicNode::PORT_TYPE_AUDIO;
		Vector2 graph_pos;
	};

	struct ClipboardNode {
		Ref<AudioStreamDynamicNode> node;
		Vector2 rel_pos;
	};

	struct ClipboardConn {
		int from_idx = 0;
		int from_port = 0;
		int to_idx = 0;
		int to_port = 0;
	};

	struct ClipboardData {
		Vector<ClipboardNode> nodes;
		Vector<ClipboardConn> connections;
		bool is_empty() const { return nodes.is_empty(); }
		void clear() {
			nodes.clear();
			connections.clear();
		}
	};

	enum ContextMenuItem {
		CTX_ADD_NODE = 1,
		CTX_COPY = 2,
		CTX_CUT = 3,
		CTX_PASTE = 4,
		CTX_DUPLICATE = 5,
		CTX_DELETE = 6,
		CTX_DISCONNECT_SELECTED = 7,
		CTX_FRAME_SELECTED = 8,
	};

	Ref<AudioStreamDynamic> stream;
	bool updating_graph = false;
	bool updating_params = false;
	bool updating_inline = false;
	bool reload_pending = false;
	float reload_timer = 0.0f;

	// Clipboard
	ClipboardData clipboard;
	int paste_cascade_count = 0;

	// Top toolbar
	Button *add_node_btn = nullptr;
	MenuButton *presets_menu = nullptr;
	Button *copy_btn = nullptr;
	Button *paste_btn = nullptr;
	Button *dup_btn = nullptr;
	Button *del_btn = nullptr;
	Button *arrange_btn = nullptr;
	Button *frame_btn = nullptr;
	Label *live_game_status = nullptr;
	CheckButton *live_sync_chk = nullptr;
	Button *push_now_btn = nullptr;
	CheckButton *watch_game_chk = nullptr;
	OptionButton *game_instance_opt = nullptr;
	Label *status_label = nullptr;

	// Left panel: Audition + Parameters
	Button *play_btn = nullptr;
	Button *stop_btn = nullptr;
	CheckButton *auto_reload_chk = nullptr;
	AudioStreamPlayer *audition_player = nullptr;
	LineEdit *new_param_name = nullptr;
	OptionButton *new_param_type = nullptr;
	Button *add_param_btn = nullptr;
	Button *reset_params_btn = nullptr;
	VBoxContainer *param_list_vbox = nullptr;

	// Center panel: GraphEdit
	AudioStreamDynamicGraphEdit *graph_edit = nullptr;
	PopupMenu *context_menu = nullptr;
	Vector2 last_popup_graph_pos;
	Vector2 last_popup_screen_pos;
	HashMap<int, GraphNode *> graph_node_map;
	HashMap<int, DynamicBlend1DPreview *> blend_preview_map;
	HashMap<int, Label *> repeat_rate_label_map;
	HashMap<int, ColorRect *> repeat_led_map;
	HashMap<int, Label *> voice_count_label_map;
	HashMap<int, Label *> scalar_value_label_map;
	HashMap<int, bool> scalar_value_is_bool_map;
	HashMap<int, Vector2> drag_start_positions;
	bool moving_nodes = false;

	// Right panel: Inspector + Level Meter
	EditorInspector *inspector = nullptr;
	DynamicLevelMeter *level_meter = nullptr;

	// Node creation dialog (Drop-to-Create & Add Node)
	ConfirmationDialog *create_dialog = nullptr;
	LineEdit *create_filter = nullptr;
	Tree *create_tree = nullptr;
	Vector<NodeDesc> node_catalog;
	PendingWireContext pending_wire;

	// Live telemetry state
	HashMap<int, uint32_t> last_trigger_counts;
	HashMap<int, float> trigger_flash_decay;
	HashMap<StringName, Variant> live_param_cache;

	// Remote game live sync & telemetry state
	Ref<AudioStreamDynamicDebuggerPlugin> debugger_plugin;
	bool live_push_pending = false;
	float live_push_timer = 0.0f;
	float remote_poll_timer = 0.0f;
	int64_t selected_game_instance_id = 0;
	bool has_remote_telemetry = false;
	Dictionary remote_telemetry;
	HashMap<StringName, Label *> param_game_value_labels;

	static Color _get_port_color(AudioStreamDynamicNode::PortType p_type);
	static Color _get_category_color(const String &p_category);
	static bool _are_types_compatible(AudioStreamDynamicNode::PortType p_from, AudioStreamDynamicNode::PortType p_to);
	static Ref<AudioStreamDynamicNode> _duplicate_dynamic_node(const Ref<AudioStreamDynamicNode> &p_src);
	static String _format_wave_loop_badge(const Ref<AudioStream> &p_stream, bool p_loop, bool p_respect_import);

	void _apply_node_category_style(GraphNode *p_gn, const String &p_category);
	void _update_toolbar_state();
	void _init_node_catalog();
	void _rebuild_all();
	void _rebuild_graph();
	void _rebuild_parameters();
	void _update_create_tree();
	void _on_create_filter_gui_input(const Ref<InputEvent> &p_event);
	void _open_create_dialog(const Vector2 &p_screen_pos, const Vector2 &p_graph_pos, const PendingWireContext &p_wire);
	void _confirm_create_node();
	void _create_node_by_desc(const NodeDesc &p_desc, const Vector2 &p_graph_pos, const PendingWireContext &p_wire);
	void _on_drop_audio_files(const PackedStringArray &p_files, const Vector2 &p_graph_pos);

	void _select_node_ids_deferred(const PackedInt32Array &p_ids);
	void _frame_nodes(bool p_selected_only);
	Vector<int> _get_selected_node_ids(bool p_exclude_output) const;
	void _copy_selected_nodes();
	void _paste_nodes_at(const Vector2 &p_target_center);
	void _on_copy_nodes_request();
	void _on_cut_nodes_request();
	void _on_paste_nodes_request();
	void _on_duplicate_nodes_request();
	void _on_delete_selected_pressed();
	void _on_disconnect_selected_nodes();
	void _on_context_menu_id_pressed(int p_id);
	void _on_toolbar_add_node();

	void _on_inline_float_changed(double p_val, int p_node_id, const StringName &p_prop);
	void _on_inline_int_changed(double p_val, int p_node_id, const StringName &p_prop);
	void _on_inline_option_selected(int p_idx, int p_node_id, const StringName &p_prop);
	void _on_inline_bool_toggled(bool p_val, int p_node_id, const StringName &p_prop);
	void _set_updating_inline(bool p_flag);
	void _on_eq_preview_commit(int p_node_id, const PackedFloat32Array &p_old_divs, const PackedFloat32Array &p_old_gains, const PackedFloat32Array &p_new_divs, const PackedFloat32Array &p_new_gains);
	void _on_eq_reset_flat(int p_node_id);
	void _on_eq_reset_dividers(int p_node_id);

	void _on_stream_changed();
	void _on_connection_request(const StringName &p_from, int p_from_port, const StringName &p_to, int p_to_port);
	void _on_disconnection_request(const StringName &p_from, int p_from_port, const StringName &p_to, int p_to_port);
	void _on_connection_to_empty(const StringName &p_from, int p_from_port, const Vector2 &p_release_pos);
	void _on_connection_from_empty(const StringName &p_to, int p_to_port, const Vector2 &p_release_pos);
	void _on_delete_nodes_request(const TypedArray<StringName> &p_nodes);
	void _on_node_selected(Node *p_node);
	void _on_node_deselected(Node *p_node);
	void _on_begin_node_move();
	void _on_end_node_move();
	void _on_popup_request(const Vector2 &p_pos);

	void _on_play_pressed();
	void _on_stop_pressed();
	void _on_add_param_pressed();
	void _on_remove_param_pressed(int p_idx);
	void _on_reset_params_pressed();
	void _on_spawn_param_node_pressed(const StringName &p_name, int p_type, float p_min, float p_max, const PackedStringArray &p_opts, const Variant &p_def);
	void _on_preset_selected(int p_id);
	void _on_arrange_pressed();
	void _on_frame_pressed();

	void _set_live_param(const StringName &p_name, const Variant &p_val);
	void _set_live_param_float(double p_val, const StringName &p_name);
	void _set_live_param_int(double p_val, const StringName &p_name);
	void _set_live_param_bool(bool p_val, const StringName &p_name);
	void _set_live_param_string(const String &p_val, const StringName &p_name);
	void _set_live_param_string_opt(int p_idx, const PackedStringArray &p_opts, const StringName &p_name);
	void _trigger_live_param(const StringName &p_name);
	void _update_live_telemetry(float p_delta);
	void _apply_remote_telemetry(float p_delta);
	void _push_live_snapshot_to_game();
	void _on_push_now_pressed();
	void _on_game_instance_selected(int p_idx);
	void _update_live_game_ui();
	bool _is_watching_remote_game() const;
	bool _can_sync_remote_game() const;
	void _clear_param_game_value_labels();

protected:
	void _notification(int p_what);
	static void _bind_methods();
	virtual void shortcut_input(const Ref<InputEvent> &p_event) override;

public:
	void edit(const Ref<AudioStreamDynamic> &p_stream);
	Ref<AudioStreamDynamic> get_edited_stream() const { return stream; }
	void set_debugger_plugin(const Ref<AudioStreamDynamicDebuggerPlugin> &p_plugin);
	void on_debug_sessions_changed(bool p_connected);
	void on_remote_telemetry(const Dictionary &p_data);

	AudioStreamDynamicEditor();
	~AudioStreamDynamicEditor();
};

class AudioStreamDynamicEditorPlugin : public EditorPlugin {
	GDCLASS(AudioStreamDynamicEditorPlugin, EditorPlugin);

	AudioStreamDynamicEditor *editor = nullptr;
	Ref<AudioStreamDynamicDebuggerPlugin> debugger;

protected:
	void _notification(int p_what);

public:
	virtual String get_plugin_name() const override { return "AudioStreamDynamic"; }
	virtual bool handles(Object *p_object) const override;
	virtual void edit(Object *p_object) override;
	virtual void make_visible(bool p_visible) override;

	AudioStreamDynamicEditorPlugin();
	~AudioStreamDynamicEditorPlugin();
};

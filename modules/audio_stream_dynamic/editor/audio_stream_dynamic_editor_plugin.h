#pragma once

#include "../audio_stream_dynamic.h"
#include "../audio_stream_playback_dynamic.h"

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
class ScrollContainer;
class SpinBox;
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

class AudioStreamDynamicEditor : public EditorDock {
	GDCLASS(AudioStreamDynamicEditor, EditorDock);

	struct NodeDesc {
		String class_name;
		String display_name;
		String category;
	};

	struct PendingWireContext {
		bool active = false;
		bool from_output = true;
		int node_id = -1;
		int port = 0;
		AudioStreamDynamicNode::PortType port_type = AudioStreamDynamicNode::PORT_TYPE_AUDIO;
		Vector2 graph_pos;
	};

	Ref<AudioStreamDynamic> stream;
	bool updating_graph = false;
	bool updating_params = false;

	// Top toolbar
	Button *add_node_btn = nullptr;
	MenuButton *presets_menu = nullptr;
	Button *arrange_btn = nullptr;

	// Left panel: Audition + Parameters
	Button *play_btn = nullptr;
	Button *stop_btn = nullptr;
	AudioStreamPlayer *audition_player = nullptr;
	LineEdit *new_param_name = nullptr;
	OptionButton *new_param_type = nullptr;
	Button *add_param_btn = nullptr;
	VBoxContainer *param_list_vbox = nullptr;

	// Center panel: GraphEdit
	AudioStreamDynamicGraphEdit *graph_edit = nullptr;
	HashMap<int, GraphNode *> graph_node_map;
	HashMap<int, DynamicBlend1DPreview *> blend_preview_map;
	HashMap<int, Label *> repeat_rate_label_map;
	HashMap<int, ColorRect *> repeat_led_map;
	HashMap<int, Label *> voice_count_label_map;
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

	static Color _get_port_color(AudioStreamDynamicNode::PortType p_type);
	static bool _are_types_compatible(AudioStreamDynamicNode::PortType p_from, AudioStreamDynamicNode::PortType p_to);

	void _init_node_catalog();
	void _rebuild_all();
	void _rebuild_graph();
	void _rebuild_parameters();
	void _update_create_tree();
	void _open_create_dialog(const Vector2 &p_screen_pos, const Vector2 &p_graph_pos, const PendingWireContext &p_wire);
	void _confirm_create_node();
	void _create_node_by_class(const String &p_class_name, const Vector2 &p_graph_pos, const PendingWireContext &p_wire);
	void _on_drop_audio_files(const PackedStringArray &p_files, const Vector2 &p_graph_pos);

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
	void _on_preset_selected(int p_id);
	void _on_arrange_pressed();

	void _set_live_param(const StringName &p_name, const Variant &p_val);
	void _set_live_param_float(double p_val, const StringName &p_name);
	void _set_live_param_int(double p_val, const StringName &p_name);
	void _set_live_param_bool(bool p_val, const StringName &p_name);
	void _set_live_param_string(const String &p_val, const StringName &p_name);
	void _set_live_param_string_opt(int p_idx, const PackedStringArray &p_opts, const StringName &p_name);
	void _trigger_live_param(const StringName &p_name);
	void _update_live_telemetry(float p_delta);

protected:
	void _notification(int p_what);
	static void _bind_methods();
	virtual void shortcut_input(const Ref<InputEvent> &p_event) override;

public:
	void edit(const Ref<AudioStreamDynamic> &p_stream);
	Ref<AudioStreamDynamic> get_edited_stream() const { return stream; }

	AudioStreamDynamicEditor();
	~AudioStreamDynamicEditor();
};

class AudioStreamDynamicEditorPlugin : public EditorPlugin {
	GDCLASS(AudioStreamDynamicEditorPlugin, EditorPlugin);

	AudioStreamDynamicEditor *editor = nullptr;

public:
	virtual String get_plugin_name() const override { return "AudioStreamDynamic"; }
	virtual bool handles(Object *p_object) const override;
	virtual void edit(Object *p_object) override;
	virtual void make_visible(bool p_visible) override;

	AudioStreamDynamicEditorPlugin();
	~AudioStreamDynamicEditorPlugin();
};

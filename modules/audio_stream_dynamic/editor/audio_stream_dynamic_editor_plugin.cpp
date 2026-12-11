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
#include "scene/gui/check_button.h"
#include "scene/gui/color_rect.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/graph_node.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/menu_button.h"
#include "scene/gui/option_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/scroll_container.h"
#include "scene/gui/separator.h"
#include "scene/gui/slider.h"
#include "scene/gui/spin_box.h"
#include "scene/gui/split_container.h"
#include "scene/gui/text_edit.h"
#include "scene/gui/tree.h"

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
// AudioStreamDynamicEditor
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

void AudioStreamDynamicEditor::_init_node_catalog() {
	node_catalog.clear();
	auto add_entry = [&](const char *p_cls, const char *p_disp, const char *p_cat) {
		node_catalog.push_back({ p_cls, p_disp, p_cat });
	};
	add_entry("AudioStreamDynamicNodeParamFloat", "Param Float", "Input");
	add_entry("AudioStreamDynamicNodeParamInt", "Param Int", "Input");
	add_entry("AudioStreamDynamicNodeParamBool", "Param Bool", "Input");
	add_entry("AudioStreamDynamicNodeParamString", "Param String", "Input");
	add_entry("AudioStreamDynamicNodeTriggerInput", "Trigger Input", "Input");

	add_entry("AudioStreamDynamicNodeWavePlayer", "Wave Player", "Generator");
	add_entry("AudioStreamDynamicNodeRandomContainer", "Random Container", "Generator");
	add_entry("AudioStreamDynamicNodeSequenceContainer", "Sequence Container", "Generator");
	add_entry("AudioStreamDynamicNodeStitchPlayer", "Stitch Player", "Generator");
	add_entry("AudioStreamDynamicNodeOscillator", "Oscillator", "Generator");
	add_entry("AudioStreamDynamicNodeNoiseGenerator", "Noise Generator", "Generator");

	add_entry("AudioStreamDynamicNodeBlend1D", "Blend 1D", "Routing");
	add_entry("AudioStreamDynamicNodeBlend2D", "Blend 2D", "Routing");
	add_entry("AudioStreamDynamicNodeSwitch", "Switch", "Routing");
	add_entry("AudioStreamDynamicNodeMixer", "Mixer", "Routing");

	add_entry("AudioStreamDynamicNodeParamSmoother", "Param Smoother", "Modulation");
	add_entry("AudioStreamDynamicNodeMapRangeCurve", "Map Range Curve", "Modulation");
	add_entry("AudioStreamDynamicNodeADSR", "ADSR", "Modulation");
	add_entry("AudioStreamDynamicNodeLFO", "LFO", "Modulation");

	add_entry("AudioStreamDynamicNodeBiquadFilter", "Biquad Filter", "DSP");
	add_entry("AudioStreamDynamicNodeDistortion", "Distortion", "DSP");

	add_entry("AudioStreamDynamicNodeTriggerDelay", "Trigger Delay", "Triggers");
	add_entry("AudioStreamDynamicNodeTriggerChance", "Trigger Chance", "Triggers");
	add_entry("AudioStreamDynamicNodeTriggerCooldown", "Trigger Cooldown", "Triggers");
	add_entry("AudioStreamDynamicNodeTriggerRepeat", "Trigger Repeat", "Triggers");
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
	root_vbox->add_child(toolbar);

	add_node_btn = memnew(Button);
	add_node_btn->set_text(TTR("Add Node..."));
	add_node_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_popup_request).bind(Vector2()));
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

	arrange_btn = memnew(Button);
	arrange_btn->set_text(TTR("Arrange"));
	arrange_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_arrange_pressed));
	toolbar->add_child(arrange_btn);

	root_vbox->add_child(memnew(HSeparator));

	// 3-Zone Main Split
	HSplitContainer *main_split = memnew(HSplitContainer);
	main_split->set_v_size_flags(SIZE_EXPAND_FILL);
	main_split->set_h_size_flags(SIZE_EXPAND_FILL);
	root_vbox->add_child(main_split);

	// Zone 1: Left (Audition & Parameters)
	VBoxContainer *left_panel = memnew(VBoxContainer);
	left_panel->set_custom_minimum_size(Size2(250, 0) * EDSCALE);
	main_split->add_child(left_panel);

	HBoxContainer *transport_hbox = memnew(HBoxContainer);
	left_panel->add_child(transport_hbox);

	play_btn = memnew(Button);
	play_btn->set_text(TTR("Play"));
	play_btn->set_h_size_flags(SIZE_EXPAND_FILL);
	play_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_play_pressed));
	transport_hbox->add_child(play_btn);

	stop_btn = memnew(Button);
	stop_btn->set_text(TTR("Stop"));
	stop_btn->set_h_size_flags(SIZE_EXPAND_FILL);
	stop_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_stop_pressed));
	transport_hbox->add_child(stop_btn);

	audition_player = memnew(AudioStreamPlayer);
	left_panel->add_child(audition_player);

	left_panel->add_child(memnew(HSeparator));

	Label *params_hdr = memnew(Label);
	params_hdr->set_text(TTR("Parameters"));
	left_panel->add_child(params_hdr);

	HBoxContainer *add_param_hbox = memnew(HBoxContainer);
	left_panel->add_child(add_param_hbox);

	new_param_name = memnew(LineEdit);
	new_param_name->set_placeholder(TTR("param_name"));
	new_param_name->set_h_size_flags(SIZE_EXPAND_FILL);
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
	add_param_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_add_param_pressed));
	add_param_hbox->add_child(add_param_btn);

	ScrollContainer *param_scroll = memnew(ScrollContainer);
	param_scroll->set_v_size_flags(SIZE_EXPAND_FILL);
	param_scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	left_panel->add_child(param_scroll);

	param_list_vbox = memnew(VBoxContainer);
	param_list_vbox->set_h_size_flags(SIZE_EXPAND_FILL);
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
	graph_edit->connect("node_selected", callable_mp(this, &AudioStreamDynamicEditor::_on_node_selected));
	graph_edit->connect("node_deselected", callable_mp(this, &AudioStreamDynamicEditor::_on_node_deselected));
	graph_edit->connect("begin_node_move", callable_mp(this, &AudioStreamDynamicEditor::_on_begin_node_move));
	graph_edit->connect("end_node_move", callable_mp(this, &AudioStreamDynamicEditor::_on_end_node_move));
	graph_edit->connect("popup_request", callable_mp(this, &AudioStreamDynamicEditor::_on_popup_request));

	// Zone 3: Right (Inspector & Telemetry)
	VBoxContainer *right_panel = memnew(VBoxContainer);
	right_panel->set_custom_minimum_size(Size2(260, 0) * EDSCALE);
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
	create_dialog->set_min_size(Size2(340, 420) * EDSCALE);
	add_child(create_dialog);

	VBoxContainer *dlg_vbox = memnew(VBoxContainer);
	create_dialog->add_child(dlg_vbox);

	create_filter = memnew(LineEdit);
	create_filter->set_placeholder(TTR("Search nodes..."));
	create_filter->connect(SceneStringName(text_changed), callable_mp(this, &AudioStreamDynamicEditor::_update_create_tree).unbind(1));
	dlg_vbox->add_child(create_filter);

	create_tree = memnew(Tree);
	create_tree->set_hide_root(true);
	create_tree->set_v_size_flags(SIZE_EXPAND_FILL);
	create_tree->connect("item_activated", callable_mp(this, &AudioStreamDynamicEditor::_confirm_create_node));
	dlg_vbox->add_child(create_tree);

	create_dialog->connect(SceneStringName(confirmed), callable_mp(this, &AudioStreamDynamicEditor::_confirm_create_node));
}

AudioStreamDynamicEditor::~AudioStreamDynamicEditor() {
	if (inspector) {
		inspector->edit(nullptr);
	}
	if (stream.is_valid()) {
		stream->disconnect_changed(callable_mp(this, &AudioStreamDynamicEditor::_on_stream_changed));
	}
}

void AudioStreamDynamicEditor::_notification(int p_what) {
	if (p_what == NOTIFICATION_PROCESS) {
		_update_live_telemetry((float)get_process_delta_time());
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		if (inspector) {
			inspector->edit(nullptr);
		}
		if (audition_player) {
			audition_player->stop();
		}
	}
}

void AudioStreamDynamicEditor::shortcut_input(const Ref<InputEvent> &p_event) {
	if (!is_visible_in_tree() || stream.is_null()) {
		return;
	}
	Ref<InputEventKey> k = p_event;
	if (k.is_valid() && k->get_keycode() == Key::SPACE && k->is_pressed() && !k->is_echo()) {
		Control *focus = get_viewport() ? get_viewport()->gui_get_focus_owner() : nullptr;
		if (focus && (Object::cast_to<LineEdit>(focus) || Object::cast_to<TextEdit>(focus))) {
			return;
		}
		if (audition_player && audition_player->is_playing()) {
			_on_stop_pressed();
		} else {
			_on_play_pressed();
		}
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

	if (stream.is_valid()) {
		stream->connect_changed(callable_mp(this, &AudioStreamDynamicEditor::_on_stream_changed));
		if (inspector) {
			inspector->edit(stream.ptr());
		}
	}
	_rebuild_all();
}

void AudioStreamDynamicEditor::_on_stream_changed() {
	if (updating_graph || updating_params) {
		return;
	}
	MessageQueue::get_singleton()->push_callable(callable_mp(this, &AudioStreamDynamicEditor::_rebuild_all));
}

void AudioStreamDynamicEditor::_rebuild_all() {
	_rebuild_graph();
	_rebuild_parameters();
}

void AudioStreamDynamicEditor::_rebuild_graph() {
	if (!graph_edit) {
		return;
	}
	updating_graph = true;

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

	if (stream.is_null()) {
		updating_graph = false;
		return;
	}

	PackedInt32Array ids = stream->get_node_ids();
	for (int i = 0; i < ids.size(); i++) {
		int nid = ids[i];
		Ref<AudioStreamDynamicNode> dnode = stream->get_node(nid);
		if (dnode.is_null()) {
			continue;
		}

		GraphNode *gn = memnew(GraphNode);
		gn->set_name(itos(nid));
		gn->set_title(vformat("%s (#%d)", dnode->get_caption(), nid));
		gn->set_position_offset(stream->get_node_position(nid));
		gn->set_meta("node_id", nid);

		const int in_cnt = dnode->get_input_port_count();
		const int out_cnt = dnode->get_output_port_count();
		const int rows = MAX(in_cnt, out_cnt);

		for (int r = 0; r < rows; r++) {
			HBoxContainer *row_hb = memnew(HBoxContainer);
			gn->add_child(row_hb);

			bool en_l = r < in_cnt;
			int type_l = en_l ? (int)dnode->get_input_port_type(r) : 0;
			Color col_l = en_l ? _get_port_color(dnode->get_input_port_type(r)) : Color(1, 1, 1);

			if (en_l) {
				Label *lbl = memnew(Label);
				lbl->set_text(dnode->get_input_port_name(r));
				lbl->set_h_size_flags(SIZE_EXPAND_FILL);
				row_hb->add_child(lbl);
			} else {
				Control *spacer = memnew(Control);
				spacer->set_h_size_flags(SIZE_EXPAND_FILL);
				row_hb->add_child(spacer);
			}

			bool en_r = r < out_cnt;
			int type_r = en_r ? (int)dnode->get_output_port_type(r) : 0;
			Color col_r = en_r ? _get_port_color(dnode->get_output_port_type(r)) : Color(1, 1, 1);

			if (en_r) {
				Label *lbl = memnew(Label);
				lbl->set_text(dnode->get_output_port_name(r));
				lbl->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
				row_hb->add_child(lbl);
			}

			gn->set_slot(r, en_l, type_l, col_l, en_r, type_r, col_r);
		}

		// Live parameter cursor preview inside Blend1D GraphNode
		if (Ref<AudioStreamDynamicNodeBlend1D> b1 = dnode; b1.is_valid()) {
			DynamicBlend1DPreview *prev = memnew(DynamicBlend1DPreview);
			prev->set_custom_minimum_size(Size2(160, 26) * EDSCALE);
			prev->set_blend_node(b1);
			gn->add_child(prev);
			blend_preview_map.insert(nid, prev);
		}

		// Live rate & trigger LED footer on TriggerRepeat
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

		// Live active voice counter on polyphonic source nodes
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
		if (inspected_obj && inspected_obj == dnode.ptr()) {
			gn->set_selected(true);
		}
		graph_node_map.insert(nid, gn);
	}

	const Vector<AudioStreamDynamic::Connection> &conns = stream->get_connections_raw();
	for (int i = 0; i < conns.size(); i++) {
		const auto &c = conns[i];
		if (graph_node_map.has(c.from_node) && graph_node_map.has(c.to_node)) {
			graph_edit->connect_node(itos(c.from_node), c.from_port, itos(c.to_node), c.to_port);
		}
	}

	updating_graph = false;
}

void AudioStreamDynamicEditor::_rebuild_parameters() {
	if (!param_list_vbox) {
		return;
	}
	updating_params = true;
	for (int i = param_list_vbox->get_child_count() - 1; i >= 0; i--) {
		Node *child = param_list_vbox->get_child(i);
		param_list_vbox->remove_child(child);
		child->queue_free();
	}

	if (stream.is_null()) {
		updating_params = false;
		return;
	}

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
		} else if (p.property.type == Variant::INT) {
			ptype = AudioStreamDynamic::PARAM_INT;
		} else if (p.property.type == Variant::BOOL) {
			ptype = AudioStreamDynamic::PARAM_BOOL;
		} else if (p.property.type == Variant::STRING) {
			ptype = AudioStreamDynamic::PARAM_STRING;
		}

		// Detect TriggerInput nodes that aren't in explicit registry
		if (reg_idx < 0) {
			PackedInt32Array ids = stream->get_node_ids();
			for (int i = 0; i < ids.size(); i++) {
				Ref<AudioStreamDynamicNodeTriggerInput> ti = stream->get_node(ids[i]);
				if (ti.is_valid() && ti->get_param_name() == pname) {
					ptype = AudioStreamDynamic::PARAM_TRIGGER;
					break;
				}
			}
		}

		VBoxContainer *card = memnew(VBoxContainer);
		param_list_vbox->add_child(card);

		HBoxContainer *top_row = memnew(HBoxContainer);
		card->add_child(top_row);

		Label *name_lbl = memnew(Label);
		name_lbl->set_text(String(pname));
		name_lbl->set_h_size_flags(SIZE_EXPAND_FILL);
		top_row->add_child(name_lbl);

		if (reg_idx >= 0) {
			Button *del_btn = memnew(Button);
			del_btn->set_text("x");
			del_btn->connect(SceneStringName(pressed), callable_mp(this, &AudioStreamDynamicEditor::_on_remove_param_pressed).bind(reg_idx));
			top_row->add_child(del_btn);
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
				chk->set_pressed(bool(cur_val));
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

void AudioStreamDynamicEditor::_set_live_param(const StringName &p_name, const Variant &p_val) {
	live_param_cache[p_name] = p_val;
	if (audition_player && audition_player->has_stream_playback()) {
		Ref<AudioStreamPlayback> pb = audition_player->get_stream_playback();
		if (pb.is_valid()) {
			pb->set_parameter(p_name, p_val);
		}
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
	audition_player->stop();
	audition_player->set_stream(stream);
	audition_player->play();

	Ref<AudioStreamPlayback> pb = audition_player->get_stream_playback();
	if (pb.is_valid()) {
		for (const KeyValue<StringName, Variant> &kv : live_param_cache) {
			pb->set_parameter(kv.key, kv.value);
		}
	}
}

void AudioStreamDynamicEditor::_on_stop_pressed() {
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

void AudioStreamDynamicEditor::_on_connection_request(const StringName &p_from, int p_from_port, const StringName &p_to, int p_to_port) {
	if (stream.is_null()) {
		return;
	}
	const int from_id = String(p_from).to_int();
	const int to_id = String(p_to).to_int();
	if (!stream->can_connect_nodes(from_id, p_from_port, to_id, p_to_port)) {
		return;
	}
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	ur->create_action(TTR("Connect Dynamic Audio Nodes"));
	ur->add_do_method(stream.ptr(), "connect_nodes", from_id, p_from_port, to_id, p_to_port);
	ur->add_undo_method(stream.ptr(), "disconnect_nodes", from_id, p_from_port, to_id, p_to_port);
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
	if (stream.is_valid() && inspector) {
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
	PendingWireContext ctx;
	ctx.active = false;
	Vector2 local_pos = p_pos == Vector2() ? (graph_edit->get_size() * 0.5f) : p_pos;
	ctx.graph_pos = (local_pos + graph_edit->get_scroll_offset()) / MAX(graph_edit->get_zoom(), 0.01f);
	_open_create_dialog(graph_edit->get_screen_position() + local_pos, ctx.graph_pos, ctx);
}

void AudioStreamDynamicEditor::_open_create_dialog(const Vector2 &p_screen_pos, const Vector2 &p_graph_pos, const PendingWireContext &p_wire) {
	pending_wire = p_wire;
	pending_wire.graph_pos = p_graph_pos;
	create_filter->clear();
	_update_create_tree();
	create_dialog->popup_centered();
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

	for (int i = 0; i < node_catalog.size(); i++) {
		const NodeDesc &nd = node_catalog[i];
		if (!filter.is_empty() && nd.display_name.to_lower().find(filter) < 0 && nd.category.to_lower().find(filter) < 0) {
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
			cat_items.insert(nd.category, cat_item);
		}
		TreeItem *item = create_tree->create_item(cat_item);
		item->set_text(0, nd.display_name);
		item->set_metadata(0, nd.class_name);
	}
}

void AudioStreamDynamicEditor::_confirm_create_node() {
	TreeItem *sel = create_tree ? create_tree->get_selected() : nullptr;
	if (!sel || sel->get_metadata(0).get_type() != Variant::STRING) {
		return;
	}
	String cls = sel->get_metadata(0);
	create_dialog->hide();
	_create_node_by_class(cls, pending_wire.graph_pos, pending_wire);
	pending_wire.active = false;
}

void AudioStreamDynamicEditor::_create_node_by_class(const String &p_class_name, const Vector2 &p_graph_pos, const PendingWireContext &p_wire) {
	if (stream.is_null()) {
		return;
	}
	Object *obj = ClassDB::instantiate(p_class_name);
	Ref<AudioStreamDynamicNode> new_node = Ref<AudioStreamDynamicNode>(Object::cast_to<AudioStreamDynamicNode>(obj));
	if (new_node.is_null()) {
		return;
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
}

void AudioStreamDynamicEditor::_on_drop_audio_files(const PackedStringArray &p_files, const Vector2 &p_graph_pos) {
	if (stream.is_null() || p_files.is_empty()) {
		return;
	}
	TypedArray<AudioStream> loaded;
	for (int i = 0; i < p_files.size(); i++) {
		Ref<AudioStream> as = ResourceLoader::load(p_files[i]);
		if (as.is_valid()) {
			loaded.push_back(as);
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
		new_node = wp;
	} else {
		Ref<AudioStreamDynamicNodeRandomContainer> rc;
		rc.instantiate();
		rc->set_streams(loaded);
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

void AudioStreamDynamicEditor::_update_live_telemetry(float p_delta) {
	if (!audition_player || !audition_player->is_playing() || !audition_player->has_stream_playback() || stream.is_null()) {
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

	Ref<AudioStreamPlaybackDynamic> pb = audition_player->get_stream_playback();
	if (pb.is_null()) {
		return;
	}

	if (level_meter) {
		level_meter->set_peaks_linear(pb->get_peak_left(), pb->get_peak_right(), p_delta);
	}

	// Decay trigger pulse flashes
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
			}
			graph_edit->set_connection_activity(itos(c.from_node), c.from_port, itos(c.to_node), c.to_port, activity);
		}
	}
}

// Small typed forwarders for parameter controls
void AudioStreamDynamicEditor::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_rebuild_all"), &AudioStreamDynamicEditor::_rebuild_all);
	ClassDB::bind_method(D_METHOD("_rebuild_graph"), &AudioStreamDynamicEditor::_rebuild_graph);
	ClassDB::bind_method(D_METHOD("_rebuild_parameters"), &AudioStreamDynamicEditor::_rebuild_parameters);
}

// ---------------------------------------------------------------------------
// AudioStreamDynamicEditorPlugin
// ---------------------------------------------------------------------------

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
	EditorDockManager::get_singleton()->add_dock(editor);
	editor->close();
}

AudioStreamDynamicEditorPlugin::~AudioStreamDynamicEditorPlugin() {
}

/**************************************************************************/
/*  editor_properties_array_dict.cpp                                      */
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

#include "editor_properties_array_dict.h"

#include "core/input/input.h"
#include "core/io/marshalls.h"
#include "core/io/resource_loader.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/variant/container_type_validate.h"
#include "editor/docks/inspector_dock.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/file_system/editor_file_system.h"
#include "editor/gui/editor_spin_slider.h"
#include "editor/gui/editor_toaster.h"
#include "editor/gui/editor_variant_type_selectors.h"
#include "editor/inspector/editor_properties.h"
#include "editor/inspector/editor_properties_vector.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/button.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/margin_container.h"
#include "scene/gui/menu_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/main/scene_tree.h"
#include "scene/resources/style_box.h"

bool EditorPropertyArrayObject::_set(const StringName &p_name, const Variant &p_value) {
	String name = p_name;

	if (!name.begins_with("indices")) {
		return false;
	}

	int index;
	if (name.begins_with("metadata/")) {
		index = name.get_slicec('/', 2).to_int();
	} else {
		index = name.get_slicec('/', 1).to_int();
	}

	array.set(index, p_value);
	return true;
}

bool EditorPropertyArrayObject::_get(const StringName &p_name, Variant &r_ret) const {
	String name = p_name;

	if (!name.begins_with("indices")) {
		return false;
	}

	int index;
	if (name.begins_with("metadata/")) {
		index = name.get_slicec('/', 2).to_int();
	} else {
		index = name.get_slicec('/', 1).to_int();
	}

	bool valid;
	r_ret = array.get(index, &valid);

	if (r_ret.get_type() == Variant::OBJECT && Object::cast_to<EncodedObjectAsID>(r_ret)) {
		r_ret = Object::cast_to<EncodedObjectAsID>(r_ret)->get_object_id();
	}

	return valid;
}

void EditorPropertyArrayObject::set_array(const Variant &p_array) {
	array = p_array;
}

Variant EditorPropertyArrayObject::get_array() {
	return array;
}

///////////////////

bool EditorPropertyDictionaryObject::_set(const StringName &p_name, const Variant &p_value) {
	String name = p_name;

	if (name == "new_item_key") {
		new_item_key = p_value;
		return true;
	}

	if (name == "new_item_value") {
		new_item_value = p_value;
		return true;
	}

	if (name.begins_with("indices")) {
		dict = dict.duplicate();
		int index = name.get_slicec('/', 1).to_int();
		Variant key = dict.get_key_at_index(index);
		dict[key] = p_value;
		return true;
	}

	return false;
}

bool EditorPropertyDictionaryObject::_get(const StringName &p_name, Variant &r_ret) const {
	if (!get_by_property_name(p_name, r_ret)) {
		return false;
	}
	if (r_ret.get_type() == Variant::OBJECT && Object::cast_to<EncodedObjectAsID>(r_ret)) {
		r_ret = Object::cast_to<EncodedObjectAsID>(r_ret)->get_object_id();
	}
	return true;
}

bool EditorPropertyDictionaryObject::get_by_property_name(const String &p_name, Variant &r_ret) const {
	String name = p_name;

	if (name == "new_item_key") {
		r_ret = new_item_key;
		return true;
	}

	if (name == "new_item_value") {
		r_ret = new_item_value;
		return true;
	}

	if (name == "new_item_key_name") {
		r_ret = TTR("New Key:");
		return true;
	}

	if (name == "new_item_value_name") {
		r_ret = TTR("New Value:");
		return true;
	}

	if (name.begins_with("indices")) {
		int index = name.get_slicec('/', 1).to_int();
		Variant key = dict.get_key_at_index(index);
		r_ret = dict[key];
		return true;
	}

	if (name.begins_with("keys")) {
		int index = name.get_slicec('/', 1).to_int();
		Variant key = dict.get_key_at_index(index);
		r_ret = key;
		return true;
	}

	return false;
}

void EditorPropertyDictionaryObject::set_dict(const Dictionary &p_dict) {
	dict = p_dict;
}

Dictionary EditorPropertyDictionaryObject::get_dict() {
	return dict;
}

void EditorPropertyDictionaryObject::set_new_item_key(const Variant &p_new_item) {
	new_item_key = p_new_item;
}

Variant EditorPropertyDictionaryObject::get_new_item_key() {
	return new_item_key;
}

void EditorPropertyDictionaryObject::set_new_item_value(const Variant &p_new_item) {
	new_item_value = p_new_item;
}

Variant EditorPropertyDictionaryObject::get_new_item_value() {
	return new_item_value;
}

String EditorPropertyDictionaryObject::get_property_name_for_index(int p_index) {
	switch (p_index) {
		case NEW_KEY_INDEX:
			return "new_item_key";
		case NEW_VALUE_INDEX:
			return "new_item_value";
		default:
			return "indices/" + itos(p_index);
	}
}

String EditorPropertyDictionaryObject::get_key_name_for_index(int p_index) {
	switch (p_index) {
		case NEW_KEY_INDEX:
			return "new_item_key_name";
		case NEW_VALUE_INDEX:
			return "new_item_value_name";
		default:
			return "keys/" + itos(p_index);
	}
}

String EditorPropertyDictionaryObject::get_label_for_index(int p_index) {
	switch (p_index) {
		case NEW_KEY_INDEX:
			return TTR("New Key:");
			break;
		case NEW_VALUE_INDEX:
			return TTR("New Value:");
			break;
		default:
			return dict.get_key_at_index(p_index).get_construct_string();
			break;
	}
}

///////////////////// ARRAY ///////////////////////////

// Forward-declared hint helpers shared by EditorPropertyArray and EditorPropertyDictionary.
static void _consume_hint_type(const String &p_str, int &r_pos) {
	int len = p_str.length();
	int start = r_pos;
	while (r_pos < len && p_str[r_pos] != '/' && p_str[r_pos] != ':' && p_str[r_pos] != ';') {
		r_pos++;
	}
	String type_str = p_str.substr(start, r_pos - start);
	Variant::Type type = Variant::NIL;
	if (type_str.is_valid_int()) {
		int id = type_str.to_int();
		if (id >= 0 && id < Variant::VARIANT_MAX) {
			type = Variant::Type(id);
		}
	} else {
		Variant::Type named = Variant::get_type_by_name(type_str);
		if (named != Variant::VARIANT_MAX) {
			type = named;
		}
	}

	PropertyHint hint = PROPERTY_HINT_NONE;
	if (r_pos < len && p_str[r_pos] == '/') {
		r_pos++;
		int hint_start = r_pos;
		while (r_pos < len && p_str[r_pos] != ':' && p_str[r_pos] != ';') {
			r_pos++;
		}
		hint = PropertyHint(p_str.substr(hint_start, r_pos - hint_start).to_int());
	}

	if (r_pos < len && p_str[r_pos] == ':') {
		r_pos++;
		if (type == Variant::DICTIONARY && hint == PROPERTY_HINT_TYPE_STRING) {
			_consume_hint_type(p_str, r_pos);
			if (r_pos < len && p_str[r_pos] == ';') {
				r_pos++;
				_consume_hint_type(p_str, r_pos);
			}
		} else if (type == Variant::ARRAY && hint == PROPERTY_HINT_TYPE_STRING) {
			_consume_hint_type(p_str, r_pos);
		} else {
			while (r_pos < len && p_str[r_pos] != ';') {
				r_pos++;
			}
		}
	}
}

static void _split_dict_hint_string(const String &p_hint_string, String &r_key_hint, String &r_value_hint) {
	int pos = 0;
	_consume_hint_type(p_hint_string, pos);
	r_key_hint = p_hint_string.substr(0, pos);
	if (pos < p_hint_string.length() && p_hint_string[pos] == ';') {
		r_value_hint = p_hint_string.substr(pos + 1);
	} else {
		r_value_hint = String();
	}
}

static void _parse_single_type_hint(const String &p_str, Variant::Type &r_type, PropertyHint &r_hint, String &r_hint_string) {
	r_type = Variant::NIL;
	r_hint = PROPERTY_HINT_NONE;
	r_hint_string = String();
	if (p_str.is_empty() || p_str == "Variant") {
		return;
	}

	int colon_pos = p_str.find_char(':');
	if (colon_pos >= 0) {
		String type_str = p_str.substr(0, colon_pos);
		int slash_pos = type_str.find_char('/');
		if (slash_pos >= 0) {
			r_hint = PropertyHint(type_str.substr(slash_pos + 1).to_int());
			type_str = type_str.substr(0, slash_pos);
		}
		r_hint_string = p_str.substr(colon_pos + 1);
		if (type_str.is_valid_int()) {
			int id = type_str.to_int();
			if (id >= 0 && id < Variant::VARIANT_MAX) {
				r_type = Variant::Type(id);
			}
		} else {
			Variant::Type named = Variant::get_type_by_name(type_str);
			if (named != Variant::VARIANT_MAX) {
				r_type = named;
			}
		}
		return;
	}

	Variant::Type named = Variant::get_type_by_name(p_str);
	if (named != Variant::VARIANT_MAX) {
		r_type = named;
		return;
	}

	if (p_str.is_valid_int()) {
		int numeric_type = p_str.to_int();
		if (numeric_type >= 0 && numeric_type < Variant::VARIANT_MAX) {
			r_type = Variant::Type(numeric_type);
			return;
		}
	}

	r_type = Variant::OBJECT;
	r_hint = PROPERTY_HINT_RESOURCE_TYPE;
	r_hint_string = p_str;
}

static ContainerType _container_type_from_hint(Variant::Type p_type, PropertyHint p_hint, const String &p_hint_string, int p_depth = 0) {
	ContainerType ct;
	ct.builtin_type = p_type;

	if (p_depth > MAX_CONTAINER_NESTING_DEPTH || p_type == Variant::NIL) {
		return ct;
	}

	if (p_type == Variant::OBJECT && !p_hint_string.is_empty()) {
		if (ClassDB::class_exists(p_hint_string)) {
			ct.class_name = p_hint_string;
		} else if (ScriptServer::is_global_class(p_hint_string)) {
			String path = ScriptServer::get_global_class_path(p_hint_string);
			if (!path.is_empty()) {
				Ref<Script> scr = ResourceLoader::load(path, "Script");
				if (scr.is_valid()) {
					ct.script = scr;
					ct.class_name = scr->get_instance_base_type();
				}
			}
		}
	} else if (p_type == Variant::ARRAY && p_hint == PROPERTY_HINT_TYPE_STRING && !p_hint_string.is_empty()) {
		Variant::Type elem_type;
		PropertyHint elem_hint;
		String elem_hint_str;
		_parse_single_type_hint(p_hint_string, elem_type, elem_hint, elem_hint_str);
		ContainerType inner = _container_type_from_hint(elem_type, elem_hint, elem_hint_str, p_depth + 1);
		if (inner.builtin_type != Variant::NIL) {
			ct.nested_types.push_back(inner);
		}
	} else if (p_type == Variant::DICTIONARY && p_hint == PROPERTY_HINT_TYPE_STRING && !p_hint_string.is_empty()) {
		String key_str;
		String val_str;
		_split_dict_hint_string(p_hint_string, key_str, val_str);

		Variant::Type k_type;
		PropertyHint k_hint;
		String k_hint_str;
		_parse_single_type_hint(key_str, k_type, k_hint, k_hint_str);

		Variant::Type v_type;
		PropertyHint v_hint;
		String v_hint_str;
		_parse_single_type_hint(val_str, v_type, v_hint, v_hint_str);

		ContainerType k_ct = _container_type_from_hint(k_type, k_hint, k_hint_str, p_depth + 1);
		ContainerType v_ct = _container_type_from_hint(v_type, v_hint, v_hint_str, p_depth + 1);
		if (k_ct.builtin_type != Variant::NIL || v_ct.builtin_type != Variant::NIL) {
			ct.nested_types.push_back(k_ct);
			ct.nested_types.push_back(v_ct);
		}
	}

	return ct;
}

static Variant _create_default_for_hint(Variant::Type p_type, PropertyHint p_hint, const String &p_hint_string) {
	if (p_type == Variant::NIL) {
		return Variant();
	}
	if (p_type == Variant::ARRAY) {
		Array arr;
		ContainerType ct = _container_type_from_hint(p_type, p_hint, p_hint_string);
		if (!ct.nested_types.is_empty()) {
			arr.set_typed(ct.nested_types[0]);
		}
		return arr;
	}
	if (p_type == Variant::DICTIONARY) {
		Dictionary dict;
		ContainerType ct = _container_type_from_hint(p_type, p_hint, p_hint_string);
		if (ct.nested_types.size() >= 2) {
			dict.set_typed(ct.nested_types[0], ct.nested_types[1]);
		}
		return dict;
	}
	Variant val;
	VariantInternal::initialize(&val, p_type);
	return val;
}

static String _format_type_name_from_hint(Variant::Type p_type, PropertyHint p_hint, const String &p_hint_string, int p_depth = 0) {
	if (p_type == Variant::NIL) {
		return "Variant";
	}
	if (p_depth > MAX_CONTAINER_NESTING_DEPTH) {
		return Variant::get_type_name(p_type);
	}
	if (p_type == Variant::OBJECT && (p_hint == PROPERTY_HINT_RESOURCE_TYPE || p_hint == PROPERTY_HINT_NODE_TYPE) && !p_hint_string.is_empty()) {
		return p_hint_string;
	}
	if (p_type == Variant::ARRAY && p_hint == PROPERTY_HINT_TYPE_STRING && !p_hint_string.is_empty()) {
		Variant::Type elem_type;
		PropertyHint elem_hint;
		String elem_hint_str;
		_parse_single_type_hint(p_hint_string, elem_type, elem_hint, elem_hint_str);
		return vformat("Array[%s]", _format_type_name_from_hint(elem_type, elem_hint, elem_hint_str, p_depth + 1));
	}
	if (p_type == Variant::DICTIONARY && p_hint == PROPERTY_HINT_TYPE_STRING && !p_hint_string.is_empty()) {
		String key_str;
		String val_str;
		_split_dict_hint_string(p_hint_string, key_str, val_str);

		Variant::Type k_type;
		PropertyHint k_hint;
		String k_hint_str;
		_parse_single_type_hint(key_str, k_type, k_hint, k_hint_str);

		Variant::Type v_type;
		PropertyHint v_hint;
		String v_hint_str;
		_parse_single_type_hint(val_str, v_type, v_hint, v_hint_str);

		return vformat("Dictionary[%s, %s]",
				_format_type_name_from_hint(k_type, k_hint, k_hint_str, p_depth + 1),
				_format_type_name_from_hint(v_type, v_hint, v_hint_str, p_depth + 1));
	}
	return Variant::get_type_name(p_type);
}

void EditorPropertyArray::initialize_array(Variant &p_array) {
	if (array_type == Variant::ARRAY && subtype != Variant::NIL) {
		Array array;
		array.set_typed(_container_type_from_hint(subtype, subtype_hint, subtype_hint_string));
		p_array = array;
	} else {
		VariantInternal::initialize(&p_array, array_type);
	}
}

void EditorPropertyArray::_update_slots_size() {
	float name_size = 0;
	for (Slot &slot : slots) {
		if (name_size == 0) {
			int max_index = (page_index + 1) * page_length - 1;
			const String ms = String("M").repeat(itos(max_index).length());

			Ref<Font> font = theme_cache.font;
			int font_size = theme_cache.font_size;
			int half_padding = theme_cache.padding / 2;
			name_size = slots[0].reorder_button->get_minimum_size().x + theme_cache.horizontal_separation + half_padding + font->get_string_size(ms, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x;
		}
		slot.prop->set_name_fixed_size(name_size);
	}
}

void EditorPropertyArray::_property_changed(const String &p_property, Variant p_value, const String &p_name, bool p_changing) {
	if (!p_property.begins_with("indices")) {
		return;
	}

	if (p_value.get_type() == Variant::OBJECT && p_value.is_null()) {
		p_value = Variant(); // `EditorResourcePicker` resets to `Ref<Resource>()`. See GH-82716.
	}

	int index = p_property.get_slicec('/', 1).to_int();

	Variant array = object->get_array().duplicate();
	array.set(index, p_value);
	emit_changed(get_edited_property(), array, p_name, p_changing);
	if (p_changing) {
		object->set_array(array);
	}
}

void EditorPropertyArray::_change_type(Object *p_button, int p_slot_index) {
	Button *button = Object::cast_to<Button>(p_button);
	changing_type_index = p_slot_index;
	Rect2 rect = button->get_screen_rect();
	change_type->reset_size();
	change_type->set_position(rect.get_end() - Vector2(change_type->get_contents_minimum_size().x, 0));
	change_type->popup();
}

void EditorPropertyArray::_change_type_menu(int p_index) {
	if (p_index == Variant::VARIANT_MAX) {
		_remove_pressed(changing_type_index);
		return;
	}

	ERR_FAIL_COND_MSG(
			changing_type_index == EditorPropertyArrayObject::NOT_CHANGING_TYPE,
			"Tried to change type of an array item, but no item was selected.");

	Variant value;
	VariantInternal::initialize(&value, Variant::Type(p_index));

	Variant array = object->get_array().duplicate();
	array.set(slots[changing_type_index].index, value);

	emit_changed(get_edited_property(), array);
}

void EditorPropertyArray::_object_id_selected(const StringName &p_property, ObjectID p_id) {
	emit_signal(SNAME("object_id_selected"), p_property, p_id);
}

void EditorPropertyArray::_resource_selected(const String &p_path, Ref<Resource> p_resource) {
	emit_signal(SNAME("resource_selected"), get_edited_property(), p_resource);
}

void EditorPropertyArray::_create_new_property_slot() {
	int idx = slots.size();
	HBoxContainer *hbox = memnew(HBoxContainer);

	EditorProperty *prop = memnew(EditorPropertyNil);

	Button *reorder_button = memnew(Button);
	reorder_button->set_accessibility_name(TTRC("Reorder"));
	reorder_button->set_button_icon(get_editor_theme_icon(SNAME("TripleBar")));
	reorder_button->set_default_cursor_shape(Control::CURSOR_MOVE);
	reorder_button->set_disabled(is_read_only());
	reorder_button->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
	reorder_button->connect(SceneStringName(gui_input), callable_mp(this, &EditorPropertyArray::_reorder_button_gui_input));
	reorder_button->connect(SNAME("button_up"), callable_mp(this, &EditorPropertyArray::_reorder_button_up));
	reorder_button->connect(SNAME("button_down"), callable_mp(this, &EditorPropertyArray::_reorder_button_down).bind(idx));

	hbox->add_child(prop);
	prop->add_inline_control(reorder_button, INLINE_CONTROL_LEFT);

	bool is_untyped_array = object->get_array().get_type() == Variant::ARRAY && subtype == Variant::NIL;

	Button *edit_btn = nullptr;
	Button *remove_btn = nullptr;
	if (is_untyped_array) {
		edit_btn = memnew(Button);
		edit_btn->set_accessibility_name(TTRC("Edit"));
		edit_btn->set_button_icon(get_editor_theme_icon(SNAME("Edit")));
		edit_btn->set_disabled(is_read_only());
		edit_btn->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
		edit_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyArray::_change_type).bind(edit_btn, idx));
		prop->add_inline_control(edit_btn, INLINE_CONTROL_RIGHT);
	} else {
		remove_btn = memnew(Button);
		remove_btn->set_accessibility_name(TTRC("Remove"));
		remove_btn->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
		remove_btn->set_disabled(is_read_only());
		remove_btn->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
		remove_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyArray::_remove_pressed).bind(idx));
		prop->add_inline_control(remove_btn, INLINE_CONTROL_RIGHT);
	}
	property_vbox->add_child(hbox);

	Slot slot;
	slot.prop = prop;
	slot.object = object;
	slot.container = hbox;
	slot.reorder_button = reorder_button;
	slot.edit_button = edit_btn;
	slot.remove_button = remove_btn;
	slot.set_index(idx + page_index * page_length);
	slots.push_back(slot);
}

void EditorPropertyArray::set_preview_value(bool p_preview_value) {
	preview_value = p_preview_value;
}

void EditorPropertyArray::make_passthrough(bool p_passthrough) {
	edit->set_mouse_filter(p_passthrough ? MOUSE_FILTER_PASS : MOUSE_FILTER_STOP);
}

void EditorPropertyArray::update_property() {
	Variant array = get_edited_property_value();

	String array_type_name = Variant::get_type_name(array_type);
	String array_sub_type_name;
	if (array_type == Variant::ARRAY && subtype != Variant::NIL) {
		String type_name = _format_type_name_from_hint(subtype, subtype_hint, subtype_hint_string);

		if (preview_value) {
			array_sub_type_name = vformat("[%s] ", type_name);
		} else {
			array_type_name = vformat("%s[%s]", array_type_name, type_name);
		}
	}

	if (!array.is_array()) {
		if (preview_value) {
			edit->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
			edit->set_button_icon(get_editor_theme_icon(SNAME("Nil")));
			edit->set_text(array_type_name);
		} else {
			edit->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			edit->set_button_icon(Ref<Texture2D>());
			edit->set_text(vformat(TTR("(Nil) %s"), array_type_name));
		}
		edit->set_pressed(false);
		if (container) {
			set_bottom_editor(nullptr);
			memdelete(container);
			button_add_item = nullptr;
			container = nullptr;
			slots.clear();
		}
		return;
	}

	object->set_array(array);

	int size = array.call("size");
	int max_page = MAX(0, size - 1) / page_length;
	if (page_index > max_page) {
		_page_changed(max_page);
	}

	if (preview_value) {
		String ctr_str = array.get_construct_string().trim_prefix(array_type_name + "(").trim_suffix(")").remove_char('\n');
		if (array_type == Variant::ARRAY && subtype != Variant::NIL) {
			int type_end = ctr_str.find("](");
			if (type_end > 0) {
				ctr_str = ctr_str.substr(type_end + 2);
			}
		}

		edit->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
		edit->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
		edit->set_button_icon(get_editor_theme_icon(array_type_name));
		edit->set_text(vformat("%s%s", array_sub_type_name, ctr_str));
		edit->set_tooltip_text(vformat(TTR("%s%s (size %d)"), array_type_name, array_sub_type_name, size));
	} else {
		edit->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		edit->set_button_icon(Ref<Texture2D>());
		edit->set_text(vformat(TTR("%s (size %d)"), array_type_name, size));
	}

	bool unfolded = get_edited_object()->editor_is_section_unfolded(get_edited_property());
	if (edit->is_pressed() != unfolded) {
		edit->set_pressed(unfolded);
	}

	if (unfolded) {
		updating = true;

		if (!container) {
			container = memnew(PanelContainer);
			add_child(container);
			set_bottom_editor(container);

			VBoxContainer *vbox = memnew(VBoxContainer);
			vbox->set_theme_type_variation(SNAME("EditorPropertyContainer"));
			container->add_child(vbox);

			HBoxContainer *hbox = memnew(HBoxContainer);
			vbox->add_child(hbox);

			Label *size_label = memnew(Label(TTR("Size:")));
			size_label->set_h_size_flags(SIZE_EXPAND_FILL);
			hbox->add_child(size_label);

			size_slider = memnew(EditorSpinSlider);
			size_slider->set_step(1);
			size_slider->set_max(INT32_MAX);
			size_slider->set_editing_integer(true);
			size_slider->set_h_size_flags(SIZE_EXPAND_FILL);
			size_slider->set_read_only(is_read_only());
			size_slider->set_accessibility_name(TTRC("Size"));
			size_slider->connect(SceneStringName(value_changed), callable_mp(this, &EditorPropertyArray::_length_changed));
			hbox->add_child(size_slider);

			property_vbox = memnew(VBoxContainer);
			property_vbox->set_theme_type_variation(SNAME("EditorPropertyContainer"));
			property_vbox->set_h_size_flags(SIZE_EXPAND_FILL);
			vbox->add_child(property_vbox);

			button_add_item = memnew(EditorInspectorActionButton(TTRC("Add Element"), SNAME("Add")));
			button_add_item->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyArray::_add_element));
			button_add_item->connect(SceneStringName(draw), callable_mp(this, &EditorPropertyArray::_button_add_item_draw));
			SET_DRAG_FORWARDING_CD(button_add_item, EditorPropertyArray);
			button_add_item->set_disabled(is_read_only());
			button_add_item->set_accessibility_name(TTRC("Add"));
			vbox->add_child(button_add_item);

			paginator = memnew(EditorPaginator);
			paginator->connect("page_changed", callable_mp(this, &EditorPropertyArray::_page_changed));
			vbox->add_child(paginator);

			for (int i = 0; i < page_length; i++) {
				_create_new_property_slot();
			}
		}

		size_slider->set_value(size);
		property_vbox->set_visible(size > 0);
		button_add_item->set_visible(page_index == max_page);
		paginator->update(page_index, max_page);
		paginator->set_visible(max_page > 0);

		for (Slot &slot : slots) {
			bool slot_visible = &slot != &reorder_slot && slot.index < size;
			slot.container->set_visible(slot_visible);
			// If not visible no need to update it
			if (!slot_visible) {
				continue;
			}

			int idx = slot.index;
			Variant::Type value_type = subtype;

			if (value_type == Variant::NIL) {
				value_type = array.get(idx).get_type();
			}

			// Check if the editor property needs to be updated.
			bool value_as_id = Object::cast_to<EncodedObjectAsID>(array.get(idx));
			if (value_type != slot.type || (value_type == Variant::OBJECT && (value_as_id != slot.as_id))) {
				slot.as_id = value_as_id;
				slot.type = value_type;
				EditorProperty *new_prop = nullptr;
				if (value_type == Variant::OBJECT && value_as_id) {
					EditorPropertyObjectID *editor = memnew(EditorPropertyObjectID);
					editor->setup("Object");
					new_prop = editor;
				} else {
					new_prop = EditorInspector::instantiate_property_editor(this, value_type, "", subtype_hint, subtype_hint_string, PROPERTY_USAGE_NONE);
				}
				new_prop->set_selectable(false);
				new_prop->set_use_folding(is_using_folding());
				new_prop->set_name_split_ratio(0.0);
				new_prop->connect(SNAME("property_changed"), callable_mp(this, &EditorPropertyArray::_property_changed));
				new_prop->connect(SNAME("object_id_selected"), callable_mp(this, &EditorPropertyArray::_object_id_selected));
				if (value_type == Variant::OBJECT) {
					new_prop->connect("resource_selected", callable_mp(this, &EditorPropertyArray::_resource_selected), CONNECT_DEFERRED);
				}
				new_prop->set_h_size_flags(SIZE_EXPAND_FILL);
				new_prop->set_read_only(is_read_only());

				if (slot.reorder_button) {
					new_prop->add_inline_control(slot.reorder_button, INLINE_CONTROL_LEFT);
					slot.reorder_button->get_parent()->move_child(slot.reorder_button, 0);
				}
				if (slot.edit_button) {
					new_prop->add_inline_control(slot.edit_button, INLINE_CONTROL_RIGHT);
				} else if (slot.remove_button) {
					new_prop->add_inline_control(slot.remove_button, INLINE_CONTROL_RIGHT);
				}

				slot.prop->add_sibling(new_prop, false);
				slot.prop->queue_free();
				slot.prop = new_prop;
				slot.set_index(idx);
			}
			if (slot.index == changing_type_index) {
				callable_mp(slot.prop, &EditorProperty::grab_focus).call_deferred(0);
				changing_type_index = EditorPropertyArrayObject::NOT_CHANGING_TYPE;
			}
			slot.prop->update_property();
		}
		if (is_inside_tree()) {
			_update_slots_size();
		}

		updating = false;

	} else {
		if (container) {
			set_bottom_editor(nullptr);
			memdelete(container);
			button_add_item = nullptr;
			container = nullptr;
			slots.clear();
		}
	}
}

void EditorPropertyArray::_remove_pressed(int p_slot_index) {
	Variant array = object->get_array().duplicate();
	array.call("remove_at", slots[p_slot_index].index);

	emit_changed(get_edited_property(), array);
}

void EditorPropertyArray::_button_draw() {
	if (dropping) {
		Color color = get_theme_color(SNAME("accent_color"), EditorStringName(Editor));
		edit->draw_rect(Rect2(Point2(), edit->get_size()), color, false);
	}
}

void EditorPropertyArray::_button_add_item_draw() {
	if (dropping) {
		Color color = get_theme_color(SNAME("accent_color"), EditorStringName(Editor));
		button_add_item->draw_rect(Rect2(Point2(), button_add_item->get_size()), color, false);
	}
}

bool EditorPropertyArray::_is_drop_valid(const Dictionary &p_drag_data) const {
	if (is_read_only()) {
		return false;
	}

	String allowed_type = Variant::get_type_name(subtype);

	// When the subtype is of type Object, an additional subtype may be specified in the hint string
	// (e.g. Resource, Texture2D, ShaderMaterial, etc). We want the allowed type to be that, not just "Object".
	if (subtype == Variant::OBJECT && !subtype_hint_string.is_empty()) {
		allowed_type = subtype_hint_string;
	}

	Dictionary drag_data = p_drag_data;
	const String drop_type = drag_data.get("type", "");

	if (drop_type == "files") {
		PackedStringArray files = drag_data["files"];

		for (const String &file : files) {
			int idx_in_dir;
			EditorFileSystemDirectory const *dir = EditorFileSystem::get_singleton()->find_file(file, &idx_in_dir);
			if (!dir) {
				return false;
			}
			StringName ftype = dir->get_file_type(idx_in_dir);
			String script_class = dir->get_file_resource_script_class(idx_in_dir);

			for (String at : allowed_type.split(",", false)) {
				at = at.strip_edges();
				// Fail if one of the files is not of allowed type.
				if (!ClassDB::is_parent_class(ftype, at) && !EditorNode::get_editor_data().script_class_is_parent(script_class, at)) {
					return false;
				}
			}
		}

		// If no files fail, drop is valid.
		return true;
	}

	if (drop_type == "resource") {
		Ref<Resource> res = drag_data["resource"];
		if (res.is_null()) {
			return false;
		}

		String res_type = res->get_class();
		StringName script_class;
		if (res->get_script()) {
			script_class = EditorNode::get_singleton()->get_object_custom_type_name(res->get_script());
		}

		for (String at : allowed_type.split(",", false)) {
			at = at.strip_edges();
			if (ClassDB::is_parent_class(res_type, at) || EditorNode::get_editor_data().script_class_is_parent(script_class, at)) {
				return true;
			}
		}

		return false;
	}

	if (drop_type == "nodes") {
		Array node_paths = drag_data["nodes"];

		PackedStringArray allowed_subtype_array;
		if (allowed_type == "NodePath") {
			if (subtype_hint_string == "NodePath") {
				return true;
			} else {
				for (String ast : subtype_hint_string.split(",", false)) {
					ast = ast.strip_edges();
					allowed_subtype_array.append(ast);
				}
			}
		}

		bool is_drop_allowed = true;

		for (int i = 0; i < node_paths.size(); i++) {
			const Node *dropped_node = get_node_or_null(node_paths[i]);
			ERR_FAIL_NULL_V_MSG(dropped_node, false, "Could not get the dropped node by its path.");

			if (allowed_type != "NodePath") {
				if (!ClassDB::is_parent_class(dropped_node->get_class_name(), allowed_type) &&
						!EditorNode::get_singleton()->is_object_of_custom_type(dropped_node, allowed_type)) {
					// Fail if one of the nodes is not of allowed type.
					return false;
				}
			}

			// The array of NodePaths is restricted to specific types using @export_node_path().
			if (allowed_type == "NodePath" && subtype_hint_string != "NodePath") {
				if (!allowed_subtype_array.has(dropped_node->get_class_name())) {
					// The dropped node type was not found in the allowed subtype array, we must check if it inherits one of them.
					for (const String &ast : allowed_subtype_array) {
						if (ClassDB::is_parent_class(dropped_node->get_class_name(), ast) ||
								EditorNode::get_singleton()->is_object_of_custom_type(dropped_node, ast)) {
							is_drop_allowed = true;
							break;
						} else {
							is_drop_allowed = false;
						}
					}
					if (!is_drop_allowed) {
						break;
					}
				}
			}
		}

		return is_drop_allowed;
	}

	return false;
}

bool EditorPropertyArray::can_drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) const {
	return _is_drop_valid(p_data);
}

void EditorPropertyArray::drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) {
	Dictionary drag_data = p_data;
	const String drop_type = drag_data.get("type", "");
	Variant array = object->get_array();

	// Handle the case where array is not initialized yet.
	if (!array.is_array()) {
		initialize_array(array);
	} else {
		array = array.duplicate();
	}

	if (drop_type == "files") {
		PackedStringArray files = drag_data["files"];

		// Loop the file array and add to existing array.
		for (int i = 0; i < files.size(); i++) {
			const String &file = files[i];

			Ref<Resource> res = ResourceLoader::load(file);
			if (res.is_valid()) {
				array.call("push_back", res);
			}
		}

		emit_changed(get_edited_property(), array);
	}

	if (drop_type == "resource") {
		Ref<Resource> res = drag_data["resource"];

		if (res.is_valid()) {
			array.call("push_back", res);

			emit_changed(get_edited_property(), array);
		}
	}

	if (drop_type == "nodes") {
		Array node_paths = drag_data["nodes"];
		Node *base_node = get_base_node();

		for (int i = 0; i < node_paths.size(); i++) {
			const NodePath &path = node_paths[i];

			if (subtype == Variant::OBJECT) {
				array.call("push_back", get_node(path));
			} else if (subtype == Variant::NODE_PATH) {
				array.call("push_back", base_node->get_path().rel_path_to(path));
			}
		}

		emit_changed(get_edited_property(), array);
	}
}

Node *EditorPropertyArray::get_base_node() {
	Node *base_node = Object::cast_to<Node>(InspectorDock::get_inspector_singleton()->get_edited_object());

	if (!base_node) {
		base_node = get_tree()->get_edited_scene_root();
	}

	return base_node;
}

void EditorPropertyArray::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_THEME_CHANGED: {
			for (Slot &slot : slots) {
				if (slot.edit_button) {
					slot.edit_button->set_button_icon(get_editor_theme_icon(SNAME("Edit")));
				}
				if (slot.reorder_button) {
					slot.reorder_button->set_button_icon(get_editor_theme_icon(SNAME("TripleBar")));
				}
				if (slot.remove_button) {
					slot.remove_button->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
				}
			}
			_update_slots_size();
		} break;
		case NOTIFICATION_DRAG_BEGIN: {
			if (is_visible_in_tree()) {
				if (_is_drop_valid(get_viewport()->gui_get_drag_data())) {
					dropping = true;
					edit->queue_redraw();
					if (button_add_item) {
						button_add_item->queue_redraw();
					}
				}
			}
		} break;

		case NOTIFICATION_DRAG_END: {
			if (dropping) {
				dropping = false;
				edit->queue_redraw();
				if (button_add_item) {
					button_add_item->queue_redraw();
				}
			}
		} break;
	}
}

void EditorPropertyArray::_edit_pressed() {
	Variant array = get_edited_property_value();
	if (!array.is_array() && edit->is_pressed()) {
		initialize_array(array);
		emit_changed(get_edited_property(), array);
	}

	get_edited_object()->editor_set_section_unfold(get_edited_property(), edit->is_pressed());
	update_property();
}

void EditorPropertyArray::_page_changed(int p_page) {
	if (updating) {
		return;
	}
	page_index = p_page;
	int i = p_page * page_length;

	if (reorder_slot.index < 0) {
		for (Slot &slot : slots) {
			slot.set_index(i);
			i++;
		}
	} else {
		int reorder_from_page = reorder_slot.index / page_length;
		if (reorder_from_page < p_page) {
			i++;
		}
		for (Slot &slot : slots) {
			if (slot.index != reorder_slot.index) {
				slot.set_index(i);
				i++;
			} else if (i == reorder_slot.index) {
				i++;
			}
		}
	}
	update_property();
}

void EditorPropertyArray::_length_changed(double p_page) {
	if (updating) {
		return;
	}

	Variant array = object->get_array().duplicate();
	array.call("resize", int(p_page));

	emit_changed(get_edited_property(), array);
}

void EditorPropertyArray::_add_element() {
	_length_changed(double(object->get_array().call("size")) + 1.0);
}

void EditorPropertyArray::setup(Variant::Type p_array_type, const String &p_hint_string) {
	array_type = p_array_type;

	if (!p_hint_string.is_empty()) {
		_parse_single_type_hint(p_hint_string, subtype, subtype_hint, subtype_hint_string);
	}
}

void EditorPropertyArray::_reorder_button_gui_input(const Ref<InputEvent> &p_event) {
	if (reorder_slot.index < 0 || is_read_only()) {
		return;
	}

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		Variant array = object->get_array();
		int size = array.call("size");

		// Cumulate the mouse delta, many small changes (dragging slowly) should result in reordering at some point.
		reorder_mouse_y_delta += mm->get_relative().y;

		// Reordering is done by moving the dragged element by +1/-1 index at a time based on the cumulated mouse delta so if
		// already at the array bounds make sure to ignore the remaining out of bounds drag (by resetting the cumulated delta).
		if ((reorder_to_index == 0 && reorder_mouse_y_delta < 0.0f) || (reorder_to_index == size - 1 && reorder_mouse_y_delta > 0.0f)) {
			reorder_mouse_y_delta = 0.0f;
			return;
		}

		float required_y_distance = 20.0f * EDSCALE;
		if (Math::abs(reorder_mouse_y_delta) > required_y_distance) {
			int direction = reorder_mouse_y_delta > 0.0f ? 1 : -1;
			reorder_mouse_y_delta -= required_y_distance * direction;

			reorder_to_index += direction;

			property_vbox->move_child(reorder_slot.container, reorder_to_index % page_length);

			if ((direction < 0 && reorder_to_index % page_length == page_length - 1) || (direction > 0 && reorder_to_index % page_length == 0)) {
				// Automatically move to the next/previous page.
				_page_changed(page_index + direction);
			}
			// Ensure the moving element is visible in the root inspector.
			EditorInspector *parent_inspector = get_parent_inspector();
			if (parent_inspector) {
				// Defer to prevent moving elements from not displaying properly, especially near borders.
				callable_mp((ScrollContainer *)parent_inspector->get_root_inspector(), &ScrollContainer::ensure_control_visible).call_deferred(reorder_slot.container);
			}
		}
	}
}

void EditorPropertyArray::_reorder_button_down(int p_slot_index) {
	if (is_read_only()) {
		return;
	}
	reorder_slot = slots[p_slot_index];
	reorder_to_index = reorder_slot.index;
	// Ideally it'd to be able to show the mouse but I had issues with
	// Control's `mouse_exit()`/`mouse_entered()` signals not getting called.
	Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_CAPTURED);
}

void EditorPropertyArray::_reorder_button_up() {
	if (is_read_only()) {
		return;
	}

	if (reorder_slot.index != reorder_to_index) {
		// Move the element.
		Variant array = object->get_array().duplicate();

		property_vbox->move_child(reorder_slot.container, reorder_slot.index % page_length);
		Variant value_to_move = array.get(reorder_slot.index);
		array.call("remove_at", reorder_slot.index);
		array.call("insert", reorder_to_index, value_to_move);

		slots[reorder_to_index % page_length].reorder_button->grab_focus();
		emit_changed(get_edited_property(), array);
	}

	Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_VISIBLE);

	ERR_FAIL_NULL(reorder_slot.reorder_button);
	reorder_slot.reorder_button->warp_mouse(reorder_slot.reorder_button->get_size() / 2.0f);
	reorder_to_index = -1;
	reorder_mouse_y_delta = 0.0f;
	reorder_slot = Slot();
	_page_changed(page_index);
}

bool EditorPropertyArray::is_colored(ColorationMode p_mode) {
	return p_mode == COLORATION_CONTAINER_RESOURCE;
}

EditorPropertyArray::EditorPropertyArray() {
	object.instantiate();
	page_length = int(EDITOR_GET("interface/inspector/max_array_dictionary_items_per_page"));

	edit = memnew(Button);
	edit->set_accessibility_name(TTRC("Edit"));
	edit->set_h_size_flags(SIZE_EXPAND_FILL);
	edit->set_clip_text(true);
	edit->set_theme_type_variation(SNAME("EditorInspectorButton"));
	edit->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyArray::_edit_pressed));
	edit->set_toggle_mode(true);
	SET_DRAG_FORWARDING_CD(edit, EditorPropertyArray);
	edit->connect(SceneStringName(draw), callable_mp(this, &EditorPropertyArray::_button_draw));
	add_child(edit);
	add_focusable(edit);

	change_type = memnew(EditorVariantTypePopupMenu(true));
	add_child(change_type);
	change_type->connect(SceneStringName(id_pressed), callable_mp(this, &EditorPropertyArray::_change_type_menu));
	changing_type_index = -1;

	subtype = Variant::NIL;
	subtype_hint = PROPERTY_HINT_NONE;
	subtype_hint_string = "";
	has_borders = true;
}

///////////////////// DICTIONARY ///////////////////////////

namespace {
struct CopiedDictionaryEntry {
	bool valid = false;
	Variant key;
	Variant value;
};
static CopiedDictionaryEntry s_copied_dict_entry;
static Variant::Type s_last_untyped_key_type = Variant::STRING;
static Variant::Type s_last_untyped_value_type = Variant::STRING;

static Dictionary _create_typed_like(const Dictionary &p_source) {
	Dictionary result;
	if (p_source.is_typed()) {
		result.set_typed(p_source.get_key_type(), p_source.get_value_type());
	}
	return result;
}

static bool _compare_variants_natural(const Variant &p_a, const Variant &p_b) {
	if (p_a.is_num() && p_b.is_num()) {
		double da = p_a.operator double();
		double db = p_b.operator double();
		if (da != db) {
			return da < db;
		}
		return p_a.get_type() < p_b.get_type();
	}
	if ((p_a.get_type() == Variant::STRING || p_a.get_type() == Variant::STRING_NAME || p_a.get_type() == Variant::NODE_PATH) &&
			(p_b.get_type() == Variant::STRING || p_b.get_type() == Variant::STRING_NAME || p_b.get_type() == Variant::NODE_PATH)) {
		String sa = String(p_a);
		String sb = String(p_b);
		int cmp = sa.naturalnocasecmp_to(sb);
		if (cmp != 0) {
			return cmp < 0;
		}
		if (sa != sb) {
			return sa < sb;
		}
		return p_a.get_type() < p_b.get_type();
	}
	return StringLikeVariantOrder()(p_a, p_b);
}

static Variant _convert_or_default(const Variant &p_old, Variant::Type p_new_type) {
	if (p_old.get_type() == p_new_type) {
		return p_old;
	}
	if (p_new_type == Variant::NIL) {
		return Variant();
	}
	if (p_new_type == Variant::STRING) {
		if (p_old.get_type() == Variant::NIL || p_old.get_type() == Variant::OBJECT) {
			return Variant(String());
		}
		return Variant(String(p_old));
	}
	if (p_new_type == Variant::INT && p_old.get_type() == Variant::STRING) {
		String s = p_old;
		if (s.is_valid_int()) {
			return Variant(s.to_int());
		}
	}
	if (p_new_type == Variant::FLOAT && p_old.get_type() == Variant::STRING) {
		String s = p_old;
		if (s.is_valid_float()) {
			return Variant(s.to_float());
		}
	}
	if (Variant::can_convert_strict(p_old.get_type(), p_new_type)) {
		Variant res;
		const Variant *arg = &p_old;
		Callable::CallError ce;
		Variant::construct(p_new_type, res, &arg, 1, ce);
		if (ce.error == Callable::CallError::CALL_OK) {
			return res;
		}
	}
	Variant res;
	VariantInternal::initialize(&res, p_new_type);
	return res;
}

static bool _generate_unique_key(const Dictionary &p_dict, Variant::Type p_key_type, PropertyHint p_hint, const String &p_hint_string, Variant &r_key) {
	switch (p_key_type) {
		case Variant::BOOL: {
			if (!p_dict.has(false)) {
				r_key = false;
				return true;
			}
			if (!p_dict.has(true)) {
				r_key = true;
				return true;
			}
			return false;
		}
		case Variant::INT: {
			int64_t candidate = 0;
			bool has_int = false;
			int64_t max_int = 0;
			for (const KeyValue<Variant, Variant> &kv : p_dict) {
				if (kv.key.get_type() == Variant::INT) {
					int64_t v = kv.key.operator int64_t();
					if (!has_int || v > max_int) {
						max_int = v;
						has_int = true;
					}
				}
			}
			if (has_int && max_int < INT64_MAX) {
				candidate = max_int + 1;
			}
			while (p_dict.has(candidate)) {
				candidate++;
			}
			r_key = candidate;
			return true;
		}
		case Variant::FLOAT: {
			double candidate = 0.0;
			bool has_num = false;
			double max_num = 0.0;
			for (const KeyValue<Variant, Variant> &kv : p_dict) {
				if (kv.key.is_num()) {
					double v = kv.key.operator double();
					if (!has_num || v > max_num) {
						max_num = v;
						has_num = true;
					}
				}
			}
			if (has_num && Math::is_finite(max_num)) {
				candidate = Math::floor(max_num) + 1.0;
			}
			while (p_dict.has(candidate)) {
				candidate += 1.0;
			}
			r_key = candidate;
			return true;
		}
		case Variant::STRING: {
			if (!p_dict.has(String())) {
				r_key = String();
				return true;
			}
			for (int i = 1; i < 100000; i++) {
				String candidate = vformat("key_%d", i);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::STRING_NAME: {
			if (!p_dict.has(StringName())) {
				r_key = StringName();
				return true;
			}
			for (int i = 1; i < 100000; i++) {
				StringName candidate = StringName(vformat("key_%d", i));
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::NODE_PATH: {
			if (!p_dict.has(NodePath())) {
				r_key = NodePath();
				return true;
			}
			for (int i = 1; i < 100000; i++) {
				NodePath candidate = NodePath(vformat("node_%d", i));
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::VECTOR2: {
			for (int i = 0; i < 100000; i++) {
				Vector2 candidate(i, 0);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::VECTOR2I: {
			for (int i = 0; i < 100000; i++) {
				Vector2i candidate(i, 0);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::VECTOR3: {
			for (int i = 0; i < 100000; i++) {
				Vector3 candidate(i, 0, 0);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::VECTOR3I: {
			for (int i = 0; i < 100000; i++) {
				Vector3i candidate(i, 0, 0);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::VECTOR4: {
			for (int i = 0; i < 100000; i++) {
				Vector4 candidate(i, 0, 0, 0);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::VECTOR4I: {
			for (int i = 0; i < 100000; i++) {
				Vector4i candidate(i, 0, 0, 0);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		case Variant::COLOR: {
			Color zero(0, 0, 0, 1);
			if (!p_dict.has(zero)) {
				r_key = zero;
				return true;
			}
			for (int i = 1; i < 1000; i++) {
				Color candidate = Color::from_hsv(Math::fmod(i * 0.137f, 1.0f), 0.8f, 0.9f, 1.0f);
				if (!p_dict.has(candidate)) {
					r_key = candidate;
					return true;
				}
			}
			return false;
		}
		default: {
			Variant candidate = _create_default_for_hint(p_key_type, p_hint, p_hint_string);
			if (!p_dict.has(candidate)) {
				r_key = candidate;
				return true;
			}
			return false;
		}
	}
}
} // namespace

void EditorPropertyDictionary::initialize_dictionary(Variant &p_dictionary) {
	if (key_subtype != Variant::NIL || value_subtype != Variant::NIL) {
		Dictionary dict;
		dict.set_typed(
				_container_type_from_hint(key_subtype, key_subtype_hint, key_subtype_hint_string),
				_container_type_from_hint(value_subtype, value_subtype_hint, value_subtype_hint_string));
		p_dictionary = dict;
	} else {
		VariantInternal::initialize(&p_dictionary, Variant::DICTIONARY);
	}
}

bool EditorPropertyDictionary::_is_nested_in_container() const {
	Node *p = get_parent();
	while (p) {
		if (Object::cast_to<EditorPropertyDictionary>(p) || Object::cast_to<EditorPropertyArray>(p)) {
			return true;
		}
		p = p->get_parent();
	}
	return false;
}

void EditorPropertyDictionary::_update_nested_container_style() {
	if (!container || !is_inside_tree()) {
		return;
	}
	if (_is_nested_in_container()) {
		Ref<StyleBox> sb = container->get_theme_stylebox(SceneStringName(panel));
		if (sb.is_valid()) {
			Ref<StyleBox> compact = sb->duplicate();
			compact->set_content_margin(SIDE_LEFT, 4.0f * EDSCALE);
			compact->set_content_margin(SIDE_RIGHT, 2.0f * EDSCALE);
			compact->set_content_margin(SIDE_TOP, 3.0f * EDSCALE);
			compact->set_content_margin(SIDE_BOTTOM, 3.0f * EDSCALE);
			container->add_theme_style_override(SceneStringName(panel), compact);
		}
	}
}

void EditorPropertyDictionary::_update_slot_layout(Slot &p_slot, bool p_stacked) {
	if (p_slot.stacked_layout == p_stacked && p_slot.val_holder->get_parent() != nullptr) {
		return;
	}
	p_slot.stacked_layout = p_stacked;

	if (p_slot.val_holder->get_parent()) {
		p_slot.val_holder->get_parent()->remove_child(p_slot.val_holder);
	}

	if (p_stacked) {
		p_slot.key_holder->set_stretch_ratio(1.0f);
		p_slot.val_holder->set_stretch_ratio(1.0f);
		p_slot.bottom_row->add_child(p_slot.val_holder);
		p_slot.bottom_row->set_visible(true);
	} else {
		p_slot.key_holder->set_stretch_ratio(0.42f);
		p_slot.val_holder->set_stretch_ratio(0.58f);
		p_slot.top_row->add_child(p_slot.val_holder);
		// Order in top_row: reorder_button (0), key_holder (1), val_holder (2), menu_button (3), remove_button (4)
		p_slot.top_row->move_child(p_slot.val_holder, 2);
		p_slot.bottom_row->set_visible(false);
	}
}

void EditorPropertyDictionary::_update_filtered_indices(const Dictionary &p_dict) {
	filtered_indices.clear();
	int total = p_dict.size();
	if (filter_text.is_empty()) {
		filtered_indices.resize(total);
		int *w = filtered_indices.ptrw();
		for (int i = 0; i < total; i++) {
			w[i] = i;
		}
		return;
	}

	String needle = filter_text.to_lower();
	int i = 0;
	for (const KeyValue<Variant, Variant> &kv : p_dict) {
		String key_str = kv.key.get_type() == Variant::OBJECT ? kv.key.get_construct_string() : String(kv.key);
		String key_cs = kv.key.get_construct_string();
		String val_str = kv.value.get_type() == Variant::OBJECT ? kv.value.get_construct_string() : String(kv.value);
		String val_cs = kv.value.get_construct_string();
		if (key_str.to_lower().contains(needle) || key_cs.to_lower().contains(needle) ||
				val_str.to_lower().contains(needle) || val_cs.to_lower().contains(needle)) {
			filtered_indices.push_back(i);
		}
		i++;
	}
}

void EditorPropertyDictionary::_update_add_type_defaults(const Dictionary &p_dict) {
	if (add_key_type_option) {
		Variant::Type target_type = s_last_untyped_key_type;
		if (!p_dict.is_empty()) {
			Variant last_k = p_dict.get_key_at_index(p_dict.size() - 1);
			if (last_k.get_type() != Variant::NIL) {
				target_type = last_k.get_type();
			}
		}
		int idx = add_key_type_option->get_item_index(target_type);
		if (idx >= 0) {
			add_key_type_option->select(idx);
		}
	}
	if (add_value_type_option) {
		Variant::Type target_type = s_last_untyped_value_type;
		if (!p_dict.is_empty()) {
			Variant last_v = p_dict.get_value_at_index(p_dict.size() - 1);
			target_type = last_v.get_type();
		}
		int idx = add_value_type_option->get_item_index(target_type);
		if (idx >= 0) {
			add_value_type_option->select(idx);
		}
	}
}

void EditorPropertyDictionary::_update_toolbar_state() {
	if (!toolbar_hbox) {
		return;
	}
	bool ro = is_read_only();
	if (sort_button) {
		sort_button->set_disabled(ro || object->get_dict().size() <= 1);
	}
	if (paste_button) {
		paste_button->set_disabled(ro || !s_copied_dict_entry.valid);
		if (s_copied_dict_entry.valid) {
			paste_button->set_tooltip_text(vformat(TTR("Paste Entry (%s: %s)"),
					s_copied_dict_entry.key.get_construct_string().left(32),
					s_copied_dict_entry.value.get_construct_string().left(32)));
		} else {
			paste_button->set_tooltip_text(TTR("Paste Copied Entry (Clipboard Empty)"));
		}
	}
}

void EditorPropertyDictionary::_property_changed(const String &p_property, Variant p_value, const String &p_name, bool p_changing) {
	if (p_value.get_type() == Variant::OBJECT && p_value.is_null()) {
		p_value = Variant(); // `EditorResourcePicker` resets to `Ref<Resource>()`. See GH-82716.
	}

	if (p_property.begins_with("keys/")) {
		int index = p_property.get_slicec('/', 1).to_int();
		Dictionary dict = object->get_dict();
		if (index < 0 || index >= dict.size()) {
			return;
		}
		Variant old_key = dict.get_key_at_index(index);
		if (p_value == old_key) {
			return;
		}
		if (p_value.get_type() == Variant::NIL) {
			if (!p_changing) {
				EditorToaster::get_singleton()->popup_str(TTR("Dictionary keys cannot be Nil."), EditorToaster::SEVERITY_WARNING);
				update_property();
			}
			return;
		}
		if (dict.has(p_value)) {
			if (!p_changing) {
				EditorToaster::get_singleton()->popup_str(TTR("Key already exists in Dictionary."), EditorToaster::SEVERITY_WARNING);
				update_property();
			}
			return;
		}

		Dictionary new_dict = _create_typed_like(dict);
		int i = 0;
		for (const KeyValue<Variant, Variant> &kv : dict) {
			if (i == index) {
				new_dict[p_value] = kv.value;
			} else {
				new_dict[kv.key] = kv.value;
			}
			i++;
		}
		if (!new_dict.has(p_value)) {
			if (!p_changing) {
				EditorToaster::get_singleton()->popup_str(TTR("Invalid key for this Dictionary."), EditorToaster::SEVERITY_WARNING);
				update_property();
			}
			return;
		}
		object->set_dict(new_dict);
		emit_changed(get_edited_property(), new_dict, "", p_changing);
		return;
	}

	object->set(p_property, p_value);
	emit_changed(get_edited_property(), object->get_dict(), p_name, p_changing);
}

void EditorPropertyDictionary::_search_text_changed(const String &p_text) {
	filter_text = p_text;
	page_index = 0;
	update_property();
}

void EditorPropertyDictionary::_sort_menu_selected(int p_id) {
	if (is_read_only()) {
		return;
	}
	Dictionary dict = object->get_dict();
	if (dict.size() <= 1) {
		return;
	}

	struct Entry {
		Variant key;
		Variant value;
	};
	Vector<Entry> entries;
	entries.resize(dict.size());
	int idx = 0;
	for (const KeyValue<Variant, Variant> &kv : dict) {
		entries.write[idx].key = kv.key;
		entries.write[idx].value = kv.value;
		idx++;
	}

	bool descending = (p_id == SORT_KEY_DESC || p_id == SORT_VALUE_DESC);
	bool by_value = (p_id == SORT_VALUE_ASC || p_id == SORT_VALUE_DESC);

	struct EntryComparator {
		bool by_value = false;
		bool descending = false;
		bool operator()(const Entry &p_a, const Entry &p_b) const {
			const Variant &va = by_value ? p_a.value : p_a.key;
			const Variant &vb = by_value ? p_b.value : p_b.key;
			if (va == vb) {
				return by_value ? _compare_variants_natural(p_a.key, p_b.key) : false;
			}
			bool less = _compare_variants_natural(va, vb);
			return descending ? !less : less;
		}
	} cmp{ by_value, descending };

	entries.sort_custom<EntryComparator>(cmp);

	Dictionary new_dict = _create_typed_like(dict);
	for (const Entry &e : entries) {
		new_dict[e.key] = e.value;
	}

	object->set_dict(new_dict);
	emit_changed(get_edited_property(), new_dict);
}

void EditorPropertyDictionary::_open_entry_menu(Object *p_button, int p_slot_pos) {
	Button *button = Object::cast_to<Button>(p_button);
	if (!button || p_slot_pos < 0 || p_slot_pos >= (int)slots.size()) {
		return;
	}
	int index = slots[p_slot_pos].index;
	Dictionary dict = object->get_dict();
	if (index < 0 || index >= dict.size()) {
		return;
	}
	menu_target_index = index;
	bool ro = is_read_only();
	bool can_reorder = !ro && filter_text.is_empty() && dict.size() > 1;

	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_PASTE), ro || !s_copied_dict_entry.valid);
	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_DUPLICATE), ro);
	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_SUBMENU_KEY_TYPE), ro || key_subtype != Variant::NIL);
	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_SUBMENU_VALUE_TYPE), ro || value_subtype != Variant::NIL);
	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_MOVE_UP), !can_reorder || index == 0);
	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_MOVE_DOWN), !can_reorder || index >= dict.size() - 1);
	entry_menu->set_item_disabled(entry_menu->get_item_index(ENTRY_REMOVE), ro);

	Rect2 rect = button->get_screen_rect();
	entry_menu->reset_size();
	entry_menu->set_position(rect.get_end() - Vector2(entry_menu->get_contents_minimum_size().x, 0));
	entry_menu->popup();
}

void EditorPropertyDictionary::_entry_menu_selected(int p_id) {
	Dictionary dict = object->get_dict();
	if (menu_target_index < 0 || menu_target_index >= dict.size()) {
		return;
	}

	switch (p_id) {
		case ENTRY_COPY: {
			s_copied_dict_entry.key = dict.get_key_at_index(menu_target_index).duplicate(true);
			s_copied_dict_entry.value = dict.get_value_at_index(menu_target_index).duplicate(true);
			s_copied_dict_entry.valid = true;
			_update_toolbar_state();
			EditorToaster::get_singleton()->popup_str(TTR("Copied Dictionary entry."), EditorToaster::SEVERITY_INFO);
		} break;
		case ENTRY_PASTE: {
			_paste_entry_pressed(menu_target_index);
		} break;
		case ENTRY_DUPLICATE: {
			if (is_read_only()) {
				return;
			}
			Variant src_key = dict.get_key_at_index(menu_target_index);
			Variant src_val = dict.get_value_at_index(menu_target_index);
			Variant::Type k_type = key_subtype != Variant::NIL ? key_subtype : src_key.get_type();
			Variant new_key;
			if (k_type == Variant::STRING || k_type == Variant::STRING_NAME || k_type == Variant::NODE_PATH) {
				String base = String(src_key);
				bool found = false;
				for (int n = 1; n < 10000; n++) {
					String cand_str = base.is_empty() ? vformat("key_%d", n) : vformat("%s_%d", base, n);
					Variant cand = (k_type == Variant::STRING_NAME) ? Variant(StringName(cand_str)) : (k_type == Variant::NODE_PATH ? Variant(NodePath(cand_str)) : Variant(cand_str));
					if (!dict.has(cand)) {
						new_key = cand;
						found = true;
						break;
					}
				}
				if (!found) {
					return;
				}
			} else if (!_generate_unique_key(dict, k_type, key_subtype_hint, key_subtype_hint_string, new_key)) {
				EditorToaster::get_singleton()->popup_str(TTR("Could not generate a unique key for duplicate."), EditorToaster::SEVERITY_WARNING);
				return;
			}

			Dictionary new_dict = _create_typed_like(dict);
			int i = 0;
			for (const KeyValue<Variant, Variant> &kv : dict) {
				new_dict[kv.key] = kv.value;
				if (i == menu_target_index) {
					new_dict[new_key] = src_val.duplicate(true);
				}
				i++;
			}
			object->set_dict(new_dict);
			emit_changed(get_edited_property(), new_dict);
		} break;
		case ENTRY_MOVE_UP:
		case ENTRY_MOVE_DOWN: {
			if (is_read_only()) {
				return;
			}
			int target = menu_target_index + (p_id == ENTRY_MOVE_UP ? -1 : 1);
			if (target < 0 || target >= dict.size()) {
				return;
			}
			Vector<Variant> keys;
			Vector<Variant> vals;
			keys.resize(dict.size());
			vals.resize(dict.size());
			int i = 0;
			for (const KeyValue<Variant, Variant> &kv : dict) {
				keys.write[i] = kv.key;
				vals.write[i] = kv.value;
				i++;
			}
			SWAP(keys.write[menu_target_index], keys.write[target]);
			SWAP(vals.write[menu_target_index], vals.write[target]);

			Dictionary new_dict = _create_typed_like(dict);
			for (int j = 0; j < keys.size(); j++) {
				new_dict[keys[j]] = vals[j];
			}
			object->set_dict(new_dict);
			emit_changed(get_edited_property(), new_dict);
		} break;
		case ENTRY_REMOVE: {
			if (is_read_only()) {
				return;
			}
			Dictionary new_dict = dict.duplicate();
			new_dict.erase(dict.get_key_at_index(menu_target_index));
			object->set_dict(new_dict);
			emit_changed(get_edited_property(), new_dict);
		} break;
	}
}

void EditorPropertyDictionary::_change_key_type_menu(int p_type) {
	if (is_read_only() || key_subtype != Variant::NIL) {
		return;
	}
	Dictionary dict = object->get_dict();
	if (menu_target_index < 0 || menu_target_index >= dict.size()) {
		return;
	}

	Variant::Type target_type = Variant::Type(p_type);
	if (target_type == Variant::NIL) {
		EditorToaster::get_singleton()->popup_str(TTR("Dictionary keys cannot be Nil."), EditorToaster::SEVERITY_WARNING);
		return;
	}

	Variant old_key = dict.get_key_at_index(menu_target_index);
	Variant new_key = _convert_or_default(old_key, target_type);
	if (new_key != old_key && dict.has(new_key)) {
		if (!_generate_unique_key(dict, target_type, key_subtype_hint, key_subtype_hint_string, new_key)) {
			EditorToaster::get_singleton()->popup_str(TTR("Key already exists for the target type."), EditorToaster::SEVERITY_WARNING);
			return;
		}
		EditorToaster::get_singleton()->popup_str(TTR("Converted key collided; assigned a unique key."), EditorToaster::SEVERITY_INFO);
	}

	Dictionary new_dict = _create_typed_like(dict);
	int i = 0;
	for (const KeyValue<Variant, Variant> &kv : dict) {
		if (i == menu_target_index) {
			new_dict[new_key] = kv.value;
		} else {
			new_dict[kv.key] = kv.value;
		}
		i++;
	}
	s_last_untyped_key_type = target_type;
	object->set_dict(new_dict);
	emit_changed(get_edited_property(), new_dict);
}

void EditorPropertyDictionary::_change_value_type_menu(int p_type) {
	if (is_read_only() || value_subtype != Variant::NIL) {
		return;
	}
	Dictionary dict = object->get_dict();
	if (menu_target_index < 0 || menu_target_index >= dict.size()) {
		return;
	}

	Variant::Type target_type = Variant::Type(p_type);
	Dictionary new_dict = dict.duplicate();
	Variant key = new_dict.get_key_at_index(menu_target_index);
	new_dict[key] = _convert_or_default(new_dict[key], target_type);

	s_last_untyped_value_type = target_type;
	object->set_dict(new_dict);
	emit_changed(get_edited_property(), new_dict);
}

void EditorPropertyDictionary::_add_element_pressed() {
	if (is_read_only()) {
		return;
	}
	Dictionary dict = object->get_dict().duplicate();

	Variant::Type k_type = key_subtype;
	if (k_type == Variant::NIL) {
		k_type = add_key_type_option ? add_key_type_option->get_selected_type() : s_last_untyped_key_type;
		if (k_type == Variant::NIL) {
			k_type = Variant::STRING;
		}
		s_last_untyped_key_type = k_type;
	}

	Variant::Type v_type = value_subtype;
	if (v_type == Variant::NIL) {
		v_type = add_value_type_option ? add_value_type_option->get_selected_type() : s_last_untyped_value_type;
		s_last_untyped_value_type = v_type;
	}

	Variant new_key;
	if (!_generate_unique_key(dict, k_type, key_subtype_hint, key_subtype_hint_string, new_key)) {
		EditorToaster::get_singleton()->popup_str(TTR("Edit or remove existing default key before adding another."), EditorToaster::SEVERITY_WARNING);
		return;
	}

	Variant new_value = _create_default_for_hint(v_type, value_subtype_hint, value_subtype_hint_string);
	dict[new_key] = new_value;

	if (!filter_text.is_empty()) {
		filter_text = String();
		if (search_box) {
			search_box->set_text(String());
		}
	}
	page_index = MAX(0, dict.size() - 1) / page_length;
	object->set_dict(dict);
	emit_changed(get_edited_property(), dict);
}

void EditorPropertyDictionary::_paste_entry_pressed(int p_insert_after_index) {
	if (is_read_only() || !s_copied_dict_entry.valid) {
		return;
	}
	Dictionary dict = object->get_dict();

	Variant pasted_key = s_copied_dict_entry.key.duplicate(true);
	Variant pasted_val = s_copied_dict_entry.value.duplicate(true);

	if (dict.is_typed_key()) {
		const ContainerTypeValidate &kv = dict.get_key_validator();
		if (!kv.validate(pasted_key, "paste")) {
			Variant converted = _convert_or_default(pasted_key, kv.type);
			if (!kv.validate(converted, "paste")) {
				EditorToaster::get_singleton()->popup_str(TTR("Copied key type is incompatible with this Dictionary."), EditorToaster::SEVERITY_WARNING);
				return;
			}
			pasted_key = converted;
		}
	}

	if (dict.is_typed_value()) {
		const ContainerTypeValidate &vv = dict.get_value_validator();
		if (!vv.validate(pasted_val, "paste")) {
			Variant converted = _convert_or_default(pasted_val, vv.type);
			if (!vv.validate(converted, "paste")) {
				EditorToaster::get_singleton()->popup_str(TTR("Copied value type is incompatible with this Dictionary."), EditorToaster::SEVERITY_WARNING);
				return;
			}
			pasted_val = converted;
		}
	}

	if (dict.has(pasted_key)) {
		Variant::Type k_type = key_subtype != Variant::NIL ? key_subtype : pasted_key.get_type();
		Variant unique_key;
		if (k_type == Variant::STRING || k_type == Variant::STRING_NAME || k_type == Variant::NODE_PATH) {
			String base = String(pasted_key);
			bool found = false;
			for (int n = 1; n < 10000; n++) {
				String cand_str = base.is_empty() ? vformat("key_%d", n) : vformat("%s_%d", base, n);
				Variant cand = (k_type == Variant::STRING_NAME) ? Variant(StringName(cand_str)) : (k_type == Variant::NODE_PATH ? Variant(NodePath(cand_str)) : Variant(cand_str));
				if (!dict.has(cand)) {
					unique_key = cand;
					found = true;
					break;
				}
			}
			if (!found) {
				EditorToaster::get_singleton()->popup_str(TTR("Pasted key already exists in Dictionary."), EditorToaster::SEVERITY_WARNING);
				return;
			}
		} else if (!_generate_unique_key(dict, k_type, key_subtype_hint, key_subtype_hint_string, unique_key)) {
			EditorToaster::get_singleton()->popup_str(TTR("Pasted key already exists in Dictionary."), EditorToaster::SEVERITY_WARNING);
			return;
		}
		pasted_key = unique_key;
		EditorToaster::get_singleton()->popup_str(TTR("Pasted key collided; assigned a unique key."), EditorToaster::SEVERITY_INFO);
	}

	Dictionary new_dict;
	if (p_insert_after_index >= 0 && p_insert_after_index < dict.size()) {
		new_dict = _create_typed_like(dict);
		int i = 0;
		for (const KeyValue<Variant, Variant> &kv : dict) {
			new_dict[kv.key] = kv.value;
			if (i == p_insert_after_index) {
				new_dict[pasted_key] = pasted_val;
			}
			i++;
		}
	} else {
		new_dict = dict.duplicate();
		new_dict[pasted_key] = pasted_val;
		page_index = MAX(0, new_dict.size() - 1) / page_length;
	}

	object->set_dict(new_dict);
	emit_changed(get_edited_property(), new_dict);
}

void EditorPropertyDictionary::_reorder_button_down(int p_slot_pos) {
	if (is_read_only() || !filter_text.is_empty() || p_slot_pos < 0 || p_slot_pos >= (int)slots.size()) {
		return;
	}
	int dict_idx = slots[p_slot_pos].index;
	if (dict_idx < 0 || object->get_dict().size() <= 1) {
		return;
	}
	reorder_slot_pos = p_slot_pos;
	reorder_from_index = dict_idx;
	reorder_to_index = dict_idx;
	reorder_mouse_y_delta = 0.0f;
	Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_CAPTURED);
}

void EditorPropertyDictionary::_reorder_button_gui_input(const Ref<InputEvent> &p_event) {
	if (reorder_from_index < 0 || is_read_only()) {
		return;
	}

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		int size = object->get_dict().size();
		int min_idx = page_index * page_length;
		int max_idx = MIN(size - 1, (page_index + 1) * page_length - 1);
		reorder_mouse_y_delta += mm->get_relative().y;

		if ((reorder_to_index <= min_idx && reorder_mouse_y_delta < 0.0f) || (reorder_to_index >= max_idx && reorder_mouse_y_delta > 0.0f)) {
			reorder_mouse_y_delta = 0.0f;
			return;
		}

		float required_y_distance = 20.0f * EDSCALE;
		if (Math::abs(reorder_mouse_y_delta) > required_y_distance) {
			int direction = reorder_mouse_y_delta > 0.0f ? 1 : -1;
			reorder_mouse_y_delta -= required_y_distance * direction;

			reorder_to_index = CLAMP(reorder_to_index + direction, min_idx, max_idx);

			property_vbox->move_child(slots[reorder_slot_pos].container, reorder_to_index - min_idx);

			EditorInspector *parent_inspector = get_parent_inspector();
			if (parent_inspector) {
				callable_mp((ScrollContainer *)parent_inspector->get_root_inspector(), &ScrollContainer::ensure_control_visible).call_deferred(slots[reorder_slot_pos].container);
			}
		}
	}
}

void EditorPropertyDictionary::_reorder_button_up() {
	if (reorder_from_index < 0) {
		return;
	}

	Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_VISIBLE);
	if (reorder_slot_pos >= 0 && reorder_slot_pos < (int)slots.size() && slots[reorder_slot_pos].reorder_button) {
		Button *rb = slots[reorder_slot_pos].reorder_button;
		rb->warp_mouse(rb->get_size() / 2.0f);
		property_vbox->move_child(slots[reorder_slot_pos].container, reorder_slot_pos);
	}

	int from_idx = reorder_from_index;
	int to_idx = reorder_to_index;
	reorder_slot_pos = -1;
	reorder_from_index = -1;
	reorder_to_index = -1;
	reorder_mouse_y_delta = 0.0f;

	if (!is_read_only() && from_idx != to_idx) {
		Dictionary dict = object->get_dict();
		if (from_idx >= 0 && from_idx < dict.size() && to_idx >= 0 && to_idx < dict.size()) {
			Vector<Variant> keys;
			Vector<Variant> vals;
			keys.resize(dict.size());
			vals.resize(dict.size());
			int i = 0;
			for (const KeyValue<Variant, Variant> &kv : dict) {
				keys.write[i] = kv.key;
				vals.write[i] = kv.value;
				i++;
			}
			Variant moved_k = keys[from_idx];
			Variant moved_v = vals[from_idx];
			keys.remove_at(from_idx);
			vals.remove_at(from_idx);
			keys.insert(to_idx, moved_k);
			vals.insert(to_idx, moved_v);

			Dictionary new_dict = _create_typed_like(dict);
			for (int j = 0; j < keys.size(); j++) {
				new_dict[keys[j]] = vals[j];
			}
			object->set_dict(new_dict);
			emit_changed(get_edited_property(), new_dict);
			return;
		}
	}

	update_property();
}

void EditorPropertyDictionary::_create_new_property_slot(int p_slot_pos) {
	VBoxContainer *slot_vbox = memnew(VBoxContainer);
	slot_vbox->add_theme_constant_override("separation", 2);

	HBoxContainer *top_row = memnew(HBoxContainer);
	top_row->add_theme_constant_override("separation", 2);
	slot_vbox->add_child(top_row);

	Button *reorder_button = memnew(Button);
	reorder_button->set_accessibility_name(TTRC("Reorder"));
	reorder_button->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
	reorder_button->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	reorder_button->set_tooltip_text(TTR("Drag to reorder entry"));
	reorder_button->connect(SceneStringName(gui_input), callable_mp(this, &EditorPropertyDictionary::_reorder_button_gui_input));
	reorder_button->connect(SNAME("button_down"), callable_mp(this, &EditorPropertyDictionary::_reorder_button_down).bind(p_slot_pos));
	reorder_button->connect(SNAME("button_up"), callable_mp(this, &EditorPropertyDictionary::_reorder_button_up));
	top_row->add_child(reorder_button);

	HBoxContainer *key_holder = memnew(HBoxContainer);
	key_holder->set_h_size_flags(SIZE_EXPAND_FILL);
	key_holder->set_stretch_ratio(0.42f);
	top_row->add_child(key_holder);

	EditorProperty *prop_key = memnew(EditorPropertyNil);
	prop_key->set_h_size_flags(SIZE_EXPAND_FILL);
	key_holder->add_child(prop_key);

	HBoxContainer *val_holder = memnew(HBoxContainer);
	val_holder->set_h_size_flags(SIZE_EXPAND_FILL);
	val_holder->set_stretch_ratio(0.58f);
	top_row->add_child(val_holder);

	EditorProperty *prop = memnew(EditorPropertyNil);
	prop->set_h_size_flags(SIZE_EXPAND_FILL);
	val_holder->add_child(prop);

	Button *menu_btn = memnew(Button);
	menu_btn->set_accessibility_name(TTRC("Entry Options"));
	menu_btn->set_tooltip_text(TTR("Entry Options (Copy, Paste, Duplicate, Change Type, Move)"));
	menu_btn->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
	menu_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyDictionary::_open_entry_menu).bind(menu_btn, p_slot_pos));
	top_row->add_child(menu_btn);

	Button *remove_btn = memnew(Button);
	remove_btn->set_accessibility_name(TTRC("Remove"));
	remove_btn->set_tooltip_text(TTR("Remove Entry"));
	remove_btn->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
	remove_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyDictionary::_remove_pressed).bind(p_slot_pos));
	top_row->add_child(remove_btn);

	HBoxContainer *bottom_row = memnew(HBoxContainer);
	bottom_row->add_theme_constant_override("separation", 2);
	bottom_row->set_visible(false);
	slot_vbox->add_child(bottom_row);

	Control *bottom_indent = memnew(Control);
	bottom_indent->set_custom_minimum_size(Size2(10.0f * EDSCALE, 0));
	bottom_row->add_child(bottom_indent);

	if (is_inside_tree()) {
		reorder_button->set_button_icon(get_editor_theme_icon(SNAME("TripleBar")));
		menu_btn->set_button_icon(get_editor_theme_icon(SNAME("GuiTabMenuHl")));
		remove_btn->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
	}

	property_vbox->add_child(slot_vbox);

	Slot slot;
	slot.object = object;
	slot.container = slot_vbox;
	slot.top_row = top_row;
	slot.bottom_row = bottom_row;
	slot.bottom_indent = bottom_indent;
	slot.key_holder = key_holder;
	slot.val_holder = val_holder;
	slot.prop = prop;
	slot.prop_key = prop_key;
	slot.reorder_button = reorder_button;
	slot.menu_button = menu_btn;
	slot.remove_button = remove_btn;
	slot.set_index(-1);
	slots.push_back(slot);
}

void EditorPropertyDictionary::setup(PropertyHint p_hint, const String &p_hint_string) {
	if (p_hint_string.is_empty()) {
		return;
	}

	String key_str;
	String value_str;
	_split_dict_hint_string(p_hint_string, key_str, value_str);

	if (!key_str.is_empty()) {
		_parse_single_type_hint(key_str, key_subtype, key_subtype_hint, key_subtype_hint_string);
	}
	if (!value_str.is_empty()) {
		_parse_single_type_hint(value_str, value_subtype, value_subtype_hint, value_subtype_hint_string);
	}
}

void EditorPropertyDictionary::set_preview_value(bool p_preview_value) {
	preview_value = p_preview_value;
}

void EditorPropertyDictionary::make_passthrough(bool p_passthrough) {
	edit->set_mouse_filter(p_passthrough ? Control::MOUSE_FILTER_PASS : Control::MOUSE_FILTER_STOP);
}

void EditorPropertyDictionary::update_property() {
	Variant updated_val = get_edited_property_value();

	String dict_type_name = "Dictionary";
	String dict_sub_type_name;
	if (key_subtype != Variant::NIL || value_subtype != Variant::NIL) {
		String key_subtype_name = _format_type_name_from_hint(key_subtype, key_subtype_hint, key_subtype_hint_string);
		String value_subtype_name = _format_type_name_from_hint(value_subtype, value_subtype_hint, value_subtype_hint_string);
		if (preview_value) {
			dict_sub_type_name = vformat("[%s, %s] ", key_subtype_name, value_subtype_name);
		} else {
			dict_type_name += vformat("[%s, %s]", key_subtype_name, value_subtype_name);
		}
	}

	if (updated_val.get_type() != Variant::DICTIONARY) {
		if (preview_value) {
			edit->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
			edit->set_button_icon(get_editor_theme_icon(SNAME("Nil")));
			edit->set_text(dict_type_name);
		} else {
			edit->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			edit->set_button_icon(Ref<Texture2D>());
			edit->set_text(vformat(TTR("(Nil) %s"), dict_type_name));
		}
		edit->set_pressed(false);
		if (container) {
			set_bottom_editor(nullptr);
			memdelete(container);
			container = nullptr;
			property_vbox = nullptr;
			toolbar_hbox = nullptr;
			search_box = nullptr;
			sort_button = nullptr;
			paste_button = nullptr;
			add_hbox = nullptr;
			add_key_type_option = nullptr;
			add_value_type_option = nullptr;
			button_add_item = nullptr;
			paginator = nullptr;
			slots.clear();
		}
		return;
	}

	Dictionary dict = updated_val;
	object->set_dict(updated_val);

	if (preview_value) {
		String ctr_str = updated_val.get_construct_string().remove_char('\n');
		if (key_subtype != Variant::NIL || value_subtype != Variant::NIL) {
			int type_end = ctr_str.find("](");
			if (type_end > 0) {
				ctr_str = ctr_str.substr(type_end + 2).trim_suffix(")");
			}
		}

		edit->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
		edit->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
		edit->set_button_icon(get_editor_theme_icon(dict_type_name));
		edit->set_text(vformat("%s%s", dict_sub_type_name, ctr_str));
		edit->set_tooltip_text(vformat(TTR("%s%s (size %d)"), dict_type_name, dict_sub_type_name, dict.size()));
	} else {
		edit->set_text_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		edit->set_button_icon(Ref<Texture2D>());
		edit->set_text(vformat(TTR("%s (size %d)"), dict_type_name, dict.size()));
	}

	bool unfolded = get_edited_object()->editor_is_section_unfolded(get_edited_property());
	if (edit->is_pressed() != unfolded) {
		edit->set_pressed(unfolded);
	}

	if (unfolded) {
		updating = true;

		if (!container) {
			container = memnew(PanelContainer);
			add_child(container);
			set_bottom_editor(container);

			VBoxContainer *vbox = memnew(VBoxContainer);
			vbox->set_theme_type_variation(SNAME("EditorPropertyContainer"));
			container->add_child(vbox);

			// Top toolbar: Search filter, Sort menu, Paste entry button.
			toolbar_hbox = memnew(HBoxContainer);
			toolbar_hbox->add_theme_constant_override("separation", 2);
			vbox->add_child(toolbar_hbox);

			search_box = memnew(LineEdit);
			search_box->set_placeholder(TTR("Filter..."));
			search_box->set_clear_button_enabled(true);
			search_box->set_h_size_flags(SIZE_EXPAND_FILL);
			search_box->set_text(filter_text);
			search_box->connect(SceneStringName(text_changed), callable_mp(this, &EditorPropertyDictionary::_search_text_changed));
			toolbar_hbox->add_child(search_box);

			sort_button = memnew(MenuButton);
			sort_button->set_tooltip_text(TTR("Sort Dictionary"));
			sort_button->set_flat(true);
			PopupMenu *sort_popup = sort_button->get_popup();
			sort_popup->add_item(TTRC("Sort by Key (A-Z)"), SORT_KEY_ASC);
			sort_popup->add_item(TTRC("Sort by Key (Z-A)"), SORT_KEY_DESC);
			sort_popup->add_item(TTRC("Sort by Value (A-Z)"), SORT_VALUE_ASC);
			sort_popup->add_item(TTRC("Sort by Value (Z-A)"), SORT_VALUE_DESC);
			sort_popup->connect(SceneStringName(id_pressed), callable_mp(this, &EditorPropertyDictionary::_sort_menu_selected));
			toolbar_hbox->add_child(sort_button);

			paste_button = memnew(Button);
			paste_button->set_theme_type_variation(SNAME("EditorInspectorFlatButton"));
			paste_button->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyDictionary::_paste_entry_pressed).bind(-1));
			toolbar_hbox->add_child(paste_button);

			property_vbox = memnew(VBoxContainer);
			property_vbox->set_theme_type_variation(SNAME("EditorPropertyContainer"));
			property_vbox->set_h_size_flags(SIZE_EXPAND_FILL);
			vbox->add_child(property_vbox);

			paginator = memnew(EditorPaginator);
			paginator->connect("page_changed", callable_mp(this, &EditorPropertyDictionary::_page_changed));
			vbox->add_child(paginator);

			for (int i = 0; i < page_length; i++) {
				_create_new_property_slot(i);
			}

			// Streamlined 1-click Add Bar.
			add_hbox = memnew(HBoxContainer);
			add_hbox->add_theme_constant_override("separation", 4);
			vbox->add_child(add_hbox);

			if (key_subtype == Variant::NIL) {
				add_key_type_option = memnew(EditorVariantTypeOptionButton);
				add_key_type_option->populate({ Variant::NIL });
				add_key_type_option->set_tooltip_text(TTR("Default Key Type for New Entries"));
				add_key_type_option->set_fit_to_longest_item(false);
				add_key_type_option->set_custom_minimum_size(Size2(72.0f * EDSCALE, 0));
				add_hbox->add_child(add_key_type_option);
			}

			if (value_subtype == Variant::NIL) {
				add_value_type_option = memnew(EditorVariantTypeOptionButton);
				add_value_type_option->populate({});
				add_value_type_option->set_tooltip_text(TTR("Default Value Type for New Entries"));
				add_value_type_option->set_fit_to_longest_item(false);
				add_value_type_option->set_custom_minimum_size(Size2(72.0f * EDSCALE, 0));
				add_hbox->add_child(add_value_type_option);
			}

			button_add_item = memnew(EditorInspectorActionButton(TTRC("Add Element"), SNAME("Add")));
			button_add_item->set_h_size_flags(SIZE_EXPAND_FILL);
			button_add_item->set_disabled(is_read_only());
			button_add_item->set_accessibility_name(TTRC("Add Element"));
			button_add_item->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyDictionary::_add_element_pressed));
			add_hbox->add_child(button_add_item);

			_update_add_type_defaults(dict);

			if (is_inside_tree()) {
				search_box->set_right_icon(get_editor_theme_icon(SNAME("Search")));
				sort_button->set_button_icon(get_editor_theme_icon(SNAME("Sort")));
				paste_button->set_button_icon(get_editor_theme_icon(SNAME("ActionPaste")));
				callable_mp(this, &EditorPropertyDictionary::_update_nested_container_style).call_deferred();
			}
		}

		_update_filtered_indices(dict);
		_update_toolbar_state();

		int visible_count = filtered_indices.size();
		int max_page = MAX(0, visible_count - 1) / page_length;
		if (page_index > max_page) {
			page_index = max_page;
		}

		paginator->update(page_index, max_page);
		paginator->set_visible(max_page > 0);
		if (add_hbox) {
			add_hbox->set_visible(page_index == max_page);
		}
		if (button_add_item) {
			button_add_item->set_disabled(is_read_only());
		}

		bool nested_container = _is_nested_in_container();
		bool allow_reorder = !is_read_only() && filter_text.is_empty() && dict.size() > 1;
		int offset = page_index * page_length;

		for (int slot_pos = 0; slot_pos < (int)slots.size(); slot_pos++) {
			Slot &slot = slots[slot_pos];
			int filtered_pos = offset + slot_pos;
			bool slot_visible = filtered_pos < visible_count;
			slot.container->set_visible(slot_visible);
			if (!slot_visible) {
				slot.set_index(-1);
				continue;
			}

			int dict_idx = filtered_indices[filtered_pos];
			slot.set_index(dict_idx);

			slot.reorder_button->set_disabled(!allow_reorder);
			slot.remove_button->set_disabled(is_read_only());

			// Key editor property.
			Variant key;
			object->get_by_property_name(slot.key_name, key);
			Variant::Type key_type = key.get_type();
			bool key_as_id = Object::cast_to<EncodedObjectAsID>(key);
			if (key_type != slot.key_type || (key_type == Variant::OBJECT && key_as_id != slot.key_as_id)) {
				slot.key_as_id = key_as_id;
				slot.key_type = key_type;
				EditorProperty *new_key_prop = nullptr;
				if (key_type == Variant::OBJECT && key_as_id) {
					EditorPropertyObjectID *editor = memnew(EditorPropertyObjectID);
					editor->setup("Object");
					new_key_prop = editor;
				} else {
					new_key_prop = EditorInspector::instantiate_property_editor(this, key_type, "", key_subtype_hint, key_subtype_hint_string, PROPERTY_USAGE_NONE);
				}
				new_key_prop->set_read_only(is_read_only() || (key_type == Variant::OBJECT && key_as_id));
				new_key_prop->set_selectable(false);
				new_key_prop->connect(SNAME("property_changed"), callable_mp(this, &EditorPropertyDictionary::_property_changed));
				new_key_prop->connect(SNAME("object_id_selected"), callable_mp(this, &EditorPropertyDictionary::_object_id_selected));
				if (key_type == Variant::OBJECT) {
					new_key_prop->connect("resource_selected", callable_mp(this, &EditorPropertyDictionary::_resource_selected), CONNECT_DEFERRED);
				}
				new_key_prop->set_draw_background(false);
				new_key_prop->set_use_folding(is_using_folding());
				new_key_prop->set_h_size_flags(SIZE_EXPAND_FILL);
				new_key_prop->set_draw_label(false);
				EditorPropertyArray *arr_prop = Object::cast_to<EditorPropertyArray>(new_key_prop);
				if (arr_prop) {
					arr_prop->set_preview_value(true);
				}
				EditorPropertyDictionary *dict_prop = Object::cast_to<EditorPropertyDictionary>(new_key_prop);
				if (dict_prop) {
					dict_prop->set_preview_value(true);
				}
				slot.set_key_prop(new_key_prop);
			}

			// Value editor property.
			Variant value;
			object->get_by_property_name(slot.prop_name, value);
			Variant::Type value_type = (dict.is_typed_value() && value_subtype != Variant::NIL) ? value_subtype : value.get_type();
			bool value_as_id = Object::cast_to<EncodedObjectAsID>(value);
			if (value_type != slot.type || (value_type == Variant::OBJECT && value_as_id != slot.as_id)) {
				slot.as_id = value_as_id;
				slot.type = value_type;
				EditorProperty *new_prop = nullptr;
				if (value_type == Variant::OBJECT && value_as_id) {
					EditorPropertyObjectID *editor = memnew(EditorPropertyObjectID);
					editor->setup("Object");
					new_prop = editor;
				} else {
					new_prop = EditorInspector::instantiate_property_editor(this, value_type, "", value_subtype_hint, value_subtype_hint_string, PROPERTY_USAGE_NONE);
				}
				new_prop->set_selectable(false);
				new_prop->set_use_folding(is_using_folding());
				new_prop->connect(SNAME("property_changed"), callable_mp(this, &EditorPropertyDictionary::_property_changed));
				new_prop->connect(SNAME("object_id_selected"), callable_mp(this, &EditorPropertyDictionary::_object_id_selected));
				if (value_type == Variant::OBJECT) {
					new_prop->connect("resource_selected", callable_mp(this, &EditorPropertyDictionary::_resource_selected), CONNECT_DEFERRED);
				}
				new_prop->set_h_size_flags(SIZE_EXPAND_FILL);
				new_prop->set_draw_label(false);
				new_prop->set_read_only(is_read_only());
				slot.set_prop(new_prop);
			}

			bool should_stack = nested_container ||
					value_type == Variant::DICTIONARY || value_type == Variant::ARRAY ||
					key_type == Variant::DICTIONARY || key_type == Variant::ARRAY ||
					key_type == Variant::NODE_PATH || key_type == Variant::OBJECT;
			_update_slot_layout(slot, should_stack);

			String cs = key.get_construct_string();
			slot.prop->set_tooltip_text(cs);
			slot.prop_key->set_tooltip_text(cs);

			slot.prop_key->update_property();
			slot.prop->update_property();
		}
		updating = false;

	} else {
		if (container) {
			set_bottom_editor(nullptr);
			memdelete(container);
			container = nullptr;
			property_vbox = nullptr;
			toolbar_hbox = nullptr;
			search_box = nullptr;
			sort_button = nullptr;
			paste_button = nullptr;
			add_hbox = nullptr;
			add_key_type_option = nullptr;
			add_value_type_option = nullptr;
			button_add_item = nullptr;
			paginator = nullptr;
			slots.clear();
		}
	}
}

void EditorPropertyDictionary::_remove_pressed(int p_slot_pos) {
	if (is_read_only() || p_slot_pos < 0 || p_slot_pos >= (int)slots.size()) {
		return;
	}
	Dictionary dict = object->get_dict().duplicate();
	int index = slots[p_slot_pos].index;
	if (index < 0 || index >= dict.size()) {
		return;
	}
	dict.erase(dict.get_key_at_index(index));
	object->set_dict(dict);
	emit_changed(get_edited_property(), dict);
}

void EditorPropertyDictionary::_object_id_selected(const StringName &p_property, ObjectID p_id) {
	emit_signal(SNAME("object_id_selected"), p_property, p_id);
}

void EditorPropertyDictionary::_resource_selected(const String &p_path, Ref<Resource> p_resource) {
	emit_signal(SNAME("resource_selected"), get_edited_property(), p_resource);
}

void EditorPropertyDictionary::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			callable_mp(this, &EditorPropertyDictionary::_update_nested_container_style).call_deferred();
		} break;

		case NOTIFICATION_THEME_CHANGED: {
			for (Slot &slot : slots) {
				if (slot.reorder_button) {
					slot.reorder_button->set_button_icon(get_editor_theme_icon(SNAME("TripleBar")));
				}
				if (slot.menu_button) {
					slot.menu_button->set_button_icon(get_editor_theme_icon(SNAME("GuiTabMenuHl")));
				}
				if (slot.remove_button) {
					slot.remove_button->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
				}
			}

			if (search_box) {
				search_box->set_right_icon(get_editor_theme_icon(SNAME("Search")));
			}
			if (sort_button) {
				sort_button->set_button_icon(get_editor_theme_icon(SNAME("Sort")));
			}
			if (paste_button) {
				paste_button->set_button_icon(get_editor_theme_icon(SNAME("ActionPaste")));
			}
			if (entry_menu) {
				entry_menu->set_item_icon(entry_menu->get_item_index(ENTRY_COPY), get_editor_theme_icon(SNAME("ActionCopy")));
				entry_menu->set_item_icon(entry_menu->get_item_index(ENTRY_PASTE), get_editor_theme_icon(SNAME("ActionPaste")));
				entry_menu->set_item_icon(entry_menu->get_item_index(ENTRY_DUPLICATE), get_editor_theme_icon(SNAME("Duplicate")));
				entry_menu->set_item_icon(entry_menu->get_item_index(ENTRY_MOVE_UP), get_editor_theme_icon(SNAME("MoveUp")));
				entry_menu->set_item_icon(entry_menu->get_item_index(ENTRY_MOVE_DOWN), get_editor_theme_icon(SNAME("MoveDown")));
				entry_menu->set_item_icon(entry_menu->get_item_index(ENTRY_REMOVE), get_editor_theme_icon(SNAME("Remove")));
			}
			callable_mp(this, &EditorPropertyDictionary::_update_nested_container_style).call_deferred();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			if (reorder_from_index >= 0) {
				Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_VISIBLE);
				reorder_slot_pos = -1;
				reorder_from_index = -1;
				reorder_to_index = -1;
				reorder_mouse_y_delta = 0.0f;
			}
		} break;
	}
}

void EditorPropertyDictionary::_edit_pressed() {
	Variant prop_val = get_edited_property_value();
	if (prop_val.get_type() == Variant::NIL && edit->is_pressed()) {
		initialize_dictionary(prop_val);
		emit_changed(get_edited_property(), prop_val);
	}

	get_edited_object()->editor_set_section_unfold(get_edited_property(), edit->is_pressed());
	update_property();
}

void EditorPropertyDictionary::_page_changed(int p_page) {
	page_index = p_page;
	if (updating) {
		return;
	}
	update_property();
}

bool EditorPropertyDictionary::is_colored(ColorationMode p_mode) {
	return p_mode == COLORATION_CONTAINER_RESOURCE;
}

EditorPropertyDictionary::EditorPropertyDictionary() {
	object.instantiate();
	page_length = int(EDITOR_GET("interface/inspector/max_array_dictionary_items_per_page"));

	edit = memnew(Button);
	edit->set_accessibility_name(TTRC("Edit"));
	edit->set_h_size_flags(SIZE_EXPAND_FILL);
	edit->set_clip_text(true);
	edit->set_theme_type_variation(SNAME("EditorInspectorButton"));
	edit->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyDictionary::_edit_pressed));
	edit->set_toggle_mode(true);
	add_child(edit);
	add_focusable(edit);

	entry_menu = memnew(PopupMenu);
	add_child(entry_menu);

	change_key_type_menu = memnew(EditorVariantTypePopupMenu(false));
	change_key_type_menu->set_name("ChangeKeyType");
	int nil_idx = change_key_type_menu->get_item_index(Variant::NIL);
	if (nil_idx >= 0) {
		change_key_type_menu->set_item_disabled(nil_idx, true);
	}
	change_key_type_menu->connect(SceneStringName(id_pressed), callable_mp(this, &EditorPropertyDictionary::_change_key_type_menu));
	entry_menu->add_child(change_key_type_menu);

	change_value_type_menu = memnew(EditorVariantTypePopupMenu(false));
	change_value_type_menu->set_name("ChangeValueType");
	change_value_type_menu->connect(SceneStringName(id_pressed), callable_mp(this, &EditorPropertyDictionary::_change_value_type_menu));
	entry_menu->add_child(change_value_type_menu);

	entry_menu->add_item(TTRC("Copy Entry"), ENTRY_COPY);
	entry_menu->add_item(TTRC("Paste Entry"), ENTRY_PASTE);
	entry_menu->add_item(TTRC("Duplicate Entry"), ENTRY_DUPLICATE);
	entry_menu->add_separator();
	entry_menu->add_submenu_node_item(TTRC("Change Key Type"), change_key_type_menu, ENTRY_SUBMENU_KEY_TYPE);
	entry_menu->add_submenu_node_item(TTRC("Change Value Type"), change_value_type_menu, ENTRY_SUBMENU_VALUE_TYPE);
	entry_menu->add_separator();
	entry_menu->add_item(TTRC("Move Up"), ENTRY_MOVE_UP);
	entry_menu->add_item(TTRC("Move Down"), ENTRY_MOVE_DOWN);
	entry_menu->add_separator();
	entry_menu->add_item(TTRC("Remove Entry"), ENTRY_REMOVE);
	entry_menu->connect(SceneStringName(id_pressed), callable_mp(this, &EditorPropertyDictionary::_entry_menu_selected));

	has_borders = true;

	key_subtype = Variant::NIL;
	key_subtype_hint = PROPERTY_HINT_NONE;
	key_subtype_hint_string = "";

	value_subtype = Variant::NIL;
	value_subtype_hint = PROPERTY_HINT_NONE;
	value_subtype_hint_string = "";
}

///////////////////// LOCALIZABLE STRING ///////////////////////////

void EditorPropertyLocalizableString::_property_changed(const String &p_property, const Variant &p_value, const String &p_name, bool p_changing) {
	if (p_property.begins_with("indices")) {
		int index = p_property.get_slicec('/', 1).to_int();

		Dictionary dict = object->get_dict().duplicate();
		Variant key = dict.get_key_at_index(index);
		dict[key] = p_value;

		object->set_dict(dict);
		emit_changed(get_edited_property(), dict, "", true);
	}
}

void EditorPropertyLocalizableString::_add_locale_popup() {
	locale_select->popup_locale_dialog();
}

void EditorPropertyLocalizableString::_add_locale(const String &p_locale) {
	Dictionary dict = object->get_dict().duplicate();
	object->set_new_item_key(p_locale);
	object->set_new_item_value(String());
	dict[object->get_new_item_key()] = object->get_new_item_value();

	emit_changed(get_edited_property(), dict, "", false);
	update_property();
}

void EditorPropertyLocalizableString::_remove_item(Object *p_button, int p_index) {
	Dictionary dict = object->get_dict().duplicate();

	Variant key = dict.get_key_at_index(p_index);
	dict.erase(key);

	emit_changed(get_edited_property(), dict, "", false);
	update_property();
}

void EditorPropertyLocalizableString::update_property() {
	Variant updated_val = get_edited_property_value();

	if (updated_val.get_type() == Variant::NIL) {
		edit->set_text(TTR("Localizable String (Nil)")); // This provides symmetry with the array property.
		edit->set_pressed(false);
		if (container) {
			set_bottom_editor(nullptr);
			memdelete(container);
			button_add_item = nullptr;
			container = nullptr;
		}
		return;
	}

	Dictionary dict = updated_val;
	object->set_dict(dict);

	edit->set_text(vformat(TTR("Localizable String (size %d)"), dict.size()));

	bool unfolded = get_edited_object()->editor_is_section_unfolded(get_edited_property());
	if (edit->is_pressed() != unfolded) {
		edit->set_pressed(unfolded);
	}

	if (unfolded) {
		updating = true;

		if (!container) {
			container = memnew(MarginContainer);
			container->set_theme_type_variation("MarginContainer4px");
			add_child(container);
			set_bottom_editor(container);

			VBoxContainer *vbox = memnew(VBoxContainer);
			vbox->set_theme_type_variation(SNAME("EditorPropertyContainer"));
			container->add_child(vbox);

			property_vbox = memnew(VBoxContainer);
			property_vbox->set_theme_type_variation(SNAME("EditorPropertyContainer"));
			property_vbox->set_h_size_flags(SIZE_EXPAND_FILL);
			vbox->add_child(property_vbox);

			paginator = memnew(EditorPaginator);
			paginator->connect("page_changed", callable_mp(this, &EditorPropertyLocalizableString::_page_changed));
			vbox->add_child(paginator);
		} else {
			// Queue children for deletion, deleting immediately might cause errors.
			for (int i = property_vbox->get_child_count() - 1; i >= 0; i--) {
				property_vbox->get_child(i)->queue_free();
			}
		}

		int size = dict.size();

		int max_page = MAX(0, size - 1) / page_length;
		page_index = MIN(page_index, max_page);

		paginator->update(page_index, max_page);
		paginator->set_visible(max_page > 0);

		int offset = page_index * page_length;

		int amount = MIN(size - offset, page_length);

		for (int i = 0; i < amount; i++) {
			String prop_name;
			Variant key;
			Variant value;

			prop_name = "indices/" + itos(i + offset);
			key = dict.get_key_at_index(i + offset);
			value = dict.get_value_at_index(i + offset);

			EditorProperty *prop = memnew(EditorPropertyText);

			prop->set_object_and_property(object.ptr(), prop_name);
			int remove_index = 0;

			String cs = key.get_construct_string();
			prop->set_label(cs);
			prop->set_tooltip_text(cs);
			remove_index = i + offset;

			prop->set_selectable(false);
			prop->connect("property_changed", callable_mp(this, &EditorPropertyLocalizableString::_property_changed));
			prop->connect("object_id_selected", callable_mp(this, &EditorPropertyLocalizableString::_object_id_selected));

			HBoxContainer *hbox = memnew(HBoxContainer);
			property_vbox->add_child(hbox);
			hbox->add_child(prop);
			prop->set_h_size_flags(SIZE_EXPAND_FILL);
			Button *edit_btn = memnew(Button);
			edit_btn->set_accessibility_name(TTRC("Remove Translation"));
			edit_btn->set_button_icon(get_editor_theme_icon(SNAME("Remove")));
			hbox->add_child(edit_btn);
			edit_btn->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyLocalizableString::_remove_item).bind(edit_btn, remove_index));

			prop->update_property();
		}

		if (page_index == max_page) {
			button_add_item = memnew(EditorInspectorActionButton(TTRC("Add Translation"), SNAME("Add")));
			button_add_item->set_accessibility_name(TTRC("Add Translation"));
			button_add_item->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyLocalizableString::_add_locale_popup));
			property_vbox->add_child(button_add_item);
		}

		updating = false;

	} else {
		if (container) {
			set_bottom_editor(nullptr);
			memdelete(container);
			button_add_item = nullptr;
			container = nullptr;
		}
	}
}

void EditorPropertyLocalizableString::_object_id_selected(const StringName &p_property, ObjectID p_id) {
	emit_signal(SNAME("object_id_selected"), p_property, p_id);
}

void EditorPropertyLocalizableString::_edit_pressed() {
	Variant prop_val = get_edited_property_value();
	if (prop_val.get_type() == Variant::NIL && edit->is_pressed()) {
		VariantInternal::initialize(&prop_val, Variant::DICTIONARY);
		get_edited_object()->set(get_edited_property(), prop_val);
	}

	get_edited_object()->editor_set_section_unfold(get_edited_property(), edit->is_pressed());
	update_property();
}

void EditorPropertyLocalizableString::_page_changed(int p_page) {
	if (updating) {
		return;
	}
	page_index = p_page;
	update_property();
}

EditorPropertyLocalizableString::EditorPropertyLocalizableString() {
	object.instantiate();
	page_length = int(EDITOR_GET("interface/inspector/max_array_dictionary_items_per_page"));

	edit = memnew(Button);
	edit->set_accessibility_name(TTRC("Edit"));
	edit->set_h_size_flags(SIZE_EXPAND_FILL);
	edit->set_clip_text(true);
	edit->set_theme_type_variation(SNAME("EditorInspectorButton"));
	edit->connect(SceneStringName(pressed), callable_mp(this, &EditorPropertyLocalizableString::_edit_pressed));
	edit->set_toggle_mode(true);
	add_child(edit);
	add_focusable(edit);

	container = nullptr;
	button_add_item = nullptr;
	paginator = nullptr;
	updating = false;

	locale_select = memnew(EditorLocaleDialog);
	locale_select->connect("locale_selected", callable_mp(this, &EditorPropertyLocalizableString::_add_locale));
	add_child(locale_select);
}

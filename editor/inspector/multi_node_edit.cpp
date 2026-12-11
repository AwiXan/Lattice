/**************************************************************************/
/*  multi_node_edit.cpp                                                   */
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

#include "multi_node_edit.h"

#include "core/math/math_fieldwise.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "editor/editor_node.h"
#include "editor/editor_undo_redo_manager.h"
#include "scene/gui/control.h"
#include "scene/property_utils.h"

String MultiNodeEdit::_normalize_property_name(const StringName &p_name) {
	String name = p_name;
	if (name == "scripts") { // Script set is intercepted at object level (check Variant Object::get()), so use a different name.
		name = "script";
	} else if (name.begins_with("Metadata/")) {
		name = name.replace_first("Metadata/", "metadata/");
	}
	return name;
}

void MultiNodeEdit::set_edited_scene_root(const Node *p_root) {
	scene_root_id = p_root ? p_root->get_instance_id() : ObjectID();
}

Node *MultiNodeEdit::get_scene_root() const {
	if (scene_root_id.is_valid()) {
		return ObjectDB::get_instance<Node>(scene_root_id);
	}
	return EditorNode::get_singleton() ? EditorNode::get_singleton()->get_edited_scene() : nullptr;
}

Vector<Node *> MultiNodeEdit::get_resolved_nodes() const {
	Vector<Node *> result;
	Node *es = get_scene_root();
	if (!es) {
		return result;
	}
	result.reserve(nodes.size());
	for (const NodePath &E : nodes) {
		Node *n = es->get_node_or_null(E);
		if (n) {
			result.push_back(n);
		}
	}
	return result;
}

void MultiNodeEdit::_emit_property_changed(const String &p_property) {
	emit_signal(SNAME("multi_property_changed"), this, p_property);
}

static void _record_multi_node_undo(
		EditorUndoRedoManager *p_ur,
		Node *p_node,
		const String &p_prop_name,
		const Variant &p_old_value,
		const Variant &p_new_value,
		bool p_valid_old) {
	if (p_valid_old) {
		if (Object::cast_to<Control>(p_node) && (p_prop_name == "anchors_preset" || p_prop_name == "layout_mode")) {
			p_ur->add_undo_method(p_node, "_edit_set_state", Object::cast_to<Control>(p_node)->_edit_get_state());
		} else {
			p_ur->add_undo_property(p_node, p_prop_name, p_old_value);
		}
		Variant::Type type = p_old_value.get_type();
		bool double_counting = Object::cast_to<Node>(p_new_value) == p_node || Object::cast_to<Node>(p_old_value) == p_node;
		if (!double_counting && (type == Variant::OBJECT || type == Variant::ARRAY || type == Variant::DICTIONARY) && p_old_value != p_new_value) {
			p_ur->add_do_method(EditorNode::get_singleton(), "update_node_reference", p_old_value, p_node, true);
			p_ur->add_do_method(EditorNode::get_singleton(), "update_node_reference", p_new_value, p_node, false);
			p_ur->add_undo_method(EditorNode::get_singleton(), "update_node_reference", p_new_value, p_node, true);
			p_ur->add_undo_method(EditorNode::get_singleton(), "update_node_reference", p_old_value, p_node, false);
		}
	}

	List<StringName> linked_properties;
	ClassDB::get_linked_properties_info(p_node->get_class_name(), p_prop_name, &linked_properties);
	for (const StringName &linked_prop : linked_properties) {
		bool linked_valid = false;
		Variant undo_value = p_node->get(linked_prop, &linked_valid);
		if (linked_valid) {
			p_ur->add_undo_property(p_node, linked_prop, undo_value);
		}
	}

	PackedStringArray linked_properties_dynamic = p_node->call("_get_linked_undo_properties", p_prop_name, p_new_value);
	for (int i = 0; i < linked_properties_dynamic.size(); i++) {
		bool linked_valid = false;
		Variant undo_value = p_node->get(linked_properties_dynamic[i], &linked_valid);
		if (linked_valid) {
			p_ur->add_undo_property(p_node, linked_properties_dynamic[i], undo_value);
		}
	}

	Variant v_undo_redo = p_ur;
	Variant v_object = p_node;
	Variant v_name = p_prop_name;
	const Vector<Callable> &callbacks = EditorNode::get_editor_data().get_undo_redo_inspector_hook_callback();
	for (int i = 0; i < callbacks.size(); i++) {
		const Variant *p_arguments[] = { &v_undo_redo, &v_object, &v_name, &p_new_value };
		Variant return_value;
		Callable::CallError call_error;
		callbacks[i].callp(p_arguments, 4, return_value, call_error);
		if (call_error.error != Callable::CallError::CALL_OK) {
			ERR_PRINT("Invalid UndoRedo callback.");
		}
	}
}

bool MultiNodeEdit::_set(const StringName &p_name, const Variant &p_value) {
	return _set_impl(p_name, p_value, "");
}

bool MultiNodeEdit::_set_impl(const StringName &p_name, const Variant &p_value, const String &p_field, bool p_undo_redo) {
	Node *es = get_scene_root();
	if (!es) {
		return false;
	}

	String name = _normalize_property_name(p_name);

	Node *node_path_target = nullptr;
	if (p_value.get_type() == Variant::NODE_PATH && p_value != NodePath()) {
		node_path_target = es->get_node_or_null(p_value);
	}

	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();

	if (p_undo_redo) {
		ur->create_action(vformat(TTR("Set %s on %d nodes"), name, get_node_count()), UndoRedo::MERGE_ENDS);
	}

	const Vector<Node *> resolved = get_resolved_nodes();
	for (Node *n : resolved) {
		bool valid_old = false;
		Variant old_value = n->get(name, &valid_old);

		Variant new_value;
		if (p_value.get_type() == Variant::NODE_PATH) {
			NodePath path;
			if (node_path_target) {
				path = n->get_path_to(node_path_target);
			}
			new_value = path;
		} else if (p_field.is_empty()) {
			new_value = p_value;
		} else {
			new_value = fieldwise_assign(old_value, p_value, p_field);
		}

		if (p_undo_redo) {
			ur->add_do_property(n, name, new_value);
			_record_multi_node_undo(ur, n, name, old_value, new_value, valid_old);
		} else {
			n->set(name, new_value);
		}
	}

	if (p_undo_redo) {
		String refresh_prop = (name == "anchors_preset" || name == "layout_mode") ? String() : String(p_name);
		ur->add_do_method(this, "_emit_property_changed", refresh_prop);
		ur->add_undo_method(this, "_emit_property_changed", refresh_prop);
		ur->commit_action();
	}
	return true;
}

bool MultiNodeEdit::_get(const StringName &p_name, Variant &r_ret) const {
	String name = _normalize_property_name(p_name);
	for (const Node *n : get_resolved_nodes()) {
		bool found = false;
		r_ret = n->get(name, &found);
		if (found) {
			return true;
		}
	}

	return false;
}

void MultiNodeEdit::_get_property_list(List<PropertyInfo> *p_list) const {
	HashMap<String, PLData> usage;
	int nc = 0;
	List<PLData *> data_list;

	for (Node *n : get_resolved_nodes()) {
		List<PropertyInfo> plist;
		n->get_property_list(&plist, true);

		for (PropertyInfo F : plist) {
			if (F.name == "script") {
				continue; // Added later manually, since this is intercepted before being set (check Variant Object::get()).
			} else if (F.name.begins_with("metadata/")) {
				F.name = F.name.replace_first("metadata/", "Metadata/"); // Trick to not get actual metadata edited from MultiNodeEdit.
			}

			String key = F.name;
			if (F.usage & PROPERTY_USAGE_CATEGORY) {
				key = "__cat__/" + F.name;
			} else if (F.usage & PROPERTY_USAGE_GROUP) {
				key = "__grp__/" + F.name;
			} else if (F.usage & PROPERTY_USAGE_SUBGROUP) {
				key = "__sub__/" + F.name;
			}

			PLData *usage_data = usage.getptr(key);
			if (!usage_data) {
				PLData pld;
				pld.uses = 0;
				pld.info = F;
				pld.info.name = F.name;
				HashMap<String, MultiNodeEdit::PLData>::Iterator I = usage.insert(key, pld);
				usage_data = &I->value;
				data_list.push_back(usage_data);
			}

			// Make sure only properties with matching PropertyInfo data will appear.
			if (usage_data->info.name == F.name &&
					usage_data->info.type == F.type &&
					usage_data->info.class_name == F.class_name &&
					usage_data->info.hint == F.hint &&
					usage_data->info.hint_string == F.hint_string) {
				if (usage_data->info.usage != F.usage) {
					// Checkable properties (mostly theme items) need special treatment.
					if ((usage_data->info.usage & PROPERTY_USAGE_CHECKABLE) && (F.usage & PROPERTY_USAGE_CHECKABLE)) {
						if (usage_data->info.usage & PROPERTY_USAGE_CHECKED) {
							F.usage |= PROPERTY_USAGE_STORAGE | PROPERTY_USAGE_CHECKED;
						} else {
							F.usage &= ~(PROPERTY_USAGE_STORAGE | PROPERTY_USAGE_CHECKED);
						}

						if (usage_data->info.usage != F.usage) {
							continue;
						}
					} else if ((usage_data->info.usage ^ F.usage) & ~(PROPERTY_USAGE_READ_ONLY)) {
						continue;
					} else {
						usage_data->info.usage |= (F.usage & PROPERTY_USAGE_READ_ONLY);
					}
				}

				usage_data->uses++;
			}
		}

		nc++;
	}

	if (nc > 0) {
		for (const PLData *E : data_list) {
			if (nc == E->uses) {
				p_list->push_back(E->info);
			}
		}
	}

	p_list->push_back(PropertyInfo(Variant::OBJECT, "scripts", PROPERTY_HINT_RESOURCE_TYPE, Script::get_class_static()));
}

String MultiNodeEdit::_get_editor_name() const {
	return vformat(TTR("%s (%d Selected)"), get_edited_class_name(), get_node_count());
}

bool MultiNodeEdit::_property_can_revert(const StringName &p_name) const {
	String name = _normalize_property_name(p_name);
	const Vector<Node *> resolved = get_resolved_nodes();
	if (resolved.is_empty()) {
		return false;
	}

	if (ClassDB::has_property(get_edited_class_name(), name)) {
		return true;
	}

	for (Node *node : resolved) {
		if (node->property_can_revert(name)) {
			return true;
		}
		bool is_valid = false;
		PropertyUtils::get_property_default_value(node, name, &is_valid);
		if (is_valid) {
			return true;
		}
	}

	return false;
}

bool MultiNodeEdit::_property_get_revert(const StringName &p_name, Variant &r_property) const {
	String name = _normalize_property_name(p_name);
	for (Node *node : get_resolved_nodes()) {
		// Check if property can revert before using class default.
		if (node->property_can_revert(name)) {
			r_property = node->property_get_revert(name);
			return true;
		}
		bool is_valid = false;
		r_property = PropertyUtils::get_property_default_value(node, name, &is_valid);
		if (!is_valid) {
			bool has_default = false;
			r_property = ClassDB::class_get_default_property_value(node->get_class_name(), name, &has_default);
			is_valid = has_default;
		}
		if (is_valid) {
			return true;
		}
	}

	return false;
}

bool MultiNodeEdit::any_node_can_revert(const StringName &p_name) const {
	String name = _normalize_property_name(p_name);
	for (Node *node : get_resolved_nodes()) {
		if (node->property_can_revert(name)) {
			return true;
		}
		bool is_valid_default = false;
		Variant def_val = PropertyUtils::get_property_default_value(node, name, &is_valid_default);
		if (!is_valid_default) {
			def_val = ClassDB::class_get_default_property_value(node->get_class_name(), name, &is_valid_default);
		}
		if (is_valid_default) {
			bool valid_cur = false;
			Variant cur_val = node->get(name, &valid_cur);
			if (valid_cur && PropertyUtils::is_property_value_different(node, cur_val, def_val)) {
				return true;
			}
		}
	}
	return false;
}

bool MultiNodeEdit::revert_property(const StringName &p_name) {
	const Vector<Node *> resolved = get_resolved_nodes();
	if (resolved.is_empty()) {
		return false;
	}

	String name = _normalize_property_name(p_name);
	EditorUndoRedoManager *ur = EditorUndoRedoManager::get_singleton();
	bool created = false;

	for (Node *n : resolved) {
		bool is_valid_default = false;
		Variant def_val;
		if (n->property_can_revert(name)) {
			def_val = n->property_get_revert(name);
			is_valid_default = true;
		} else {
			def_val = PropertyUtils::get_property_default_value(n, name, &is_valid_default);
			if (!is_valid_default) {
				def_val = ClassDB::class_get_default_property_value(n->get_class_name(), name, &is_valid_default);
			}
		}
		if (!is_valid_default) {
			continue;
		}

		bool valid_old = false;
		Variant old_value = n->get(name, &valid_old);
		if (valid_old && !PropertyUtils::is_property_value_different(n, old_value, def_val)) {
			continue;
		}

		if (!created) {
			ur->create_action(vformat(TTR("Revert %s on %d nodes"), name, resolved.size()));
			created = true;
		}
		ur->add_do_property(n, name, def_val);
		_record_multi_node_undo(ur, n, name, old_value, def_val, valid_old);
	}

	if (created) {
		ur->add_do_method(this, "_emit_property_changed", String(p_name));
		ur->add_undo_method(this, "_emit_property_changed", String(p_name));
		ur->commit_action();
	}
	return created;
}

bool MultiNodeEdit::is_property_mixed(const StringName &p_name) const {
	const Vector<Node *> resolved = get_resolved_nodes();
	if (resolved.size() <= 1) {
		return false;
	}
	String name = _normalize_property_name(p_name);
	bool has_first = false;
	Variant first_val;
	for (Node *n : resolved) {
		bool found = false;
		Variant val = n->get(name, &found);
		if (!found) {
			continue;
		}
		if (!has_first) {
			first_val = val;
			has_first = true;
		} else if (PropertyUtils::is_property_value_different(n, first_val, val)) {
			return true;
		}
	}
	return false;
}

bool MultiNodeEdit::has_distinct_subresources(const StringName &p_name) const {
	const Vector<Node *> resolved = get_resolved_nodes();
	if (resolved.size() <= 1) {
		return false;
	}
	String name = _normalize_property_name(p_name);
	ObjectID first_id;
	for (Node *n : resolved) {
		Ref<Resource> res = n->get(name);
		if (res.is_null()) {
			continue;
		}
		if (first_id.is_null()) {
			first_id = res->get_instance_id();
		} else if (res->get_instance_id() != first_id) {
			return true;
		}
	}
	return false;
}

Ref<Script> MultiNodeEdit::get_common_script() const {
	const Vector<Node *> resolved = get_resolved_nodes();
	if (resolved.is_empty()) {
		return Ref<Script>();
	}
	Ref<Script> first_scr = resolved[0]->get_script();
	if (first_scr.is_null()) {
		return Ref<Script>();
	}
	for (int i = 1; i < resolved.size(); i++) {
		Ref<Script> cur_scr = resolved[i]->get_script();
		if (cur_scr != first_scr) {
			return Ref<Script>();
		}
	}
	return first_scr;
}

Vector<Variant> MultiNodeEdit::capture_property_values(const StringName &p_name) const {
	const Vector<Node *> resolved = get_resolved_nodes();
	Vector<Variant> out;
	out.resize(resolved.size());
	String name = _normalize_property_name(p_name);
	for (int i = 0; i < resolved.size(); i++) {
		out.write[i] = resolved[i]->get(name);
	}
	return out;
}

void MultiNodeEdit::restore_property_values(const StringName &p_name, const Vector<Variant> &p_values) {
	const Vector<Node *> resolved = get_resolved_nodes();
	String name = _normalize_property_name(p_name);
	const int count = MIN(resolved.size(), p_values.size());
	for (int i = 0; i < count; i++) {
		resolved[i]->set(name, p_values[i]);
	}
}

void MultiNodeEdit::apply_subresource_property_undo(
		EditorUndoRedoManager *p_ur,
		const StringName &p_parent_prop,
		Object *p_primary_subres,
		const StringName &p_subprop,
		const Variant &p_value,
		const String &p_field) {
	ERR_FAIL_NULL(p_ur);
	ERR_FAIL_NULL(p_primary_subres);
	String parent_name = _normalize_property_name(p_parent_prop);
	HashSet<ObjectID> visited;
	visited.insert(p_primary_subres->get_instance_id());

	for (Node *n : get_resolved_nodes()) {
		Ref<Resource> other_res = n->get(parent_name);
		if (other_res.is_null() || visited.has(other_res->get_instance_id())) {
			continue;
		}
		visited.insert(other_res->get_instance_id());
		if (!other_res->is_class(p_primary_subres->get_class())) {
			continue;
		}
		bool valid = false;
		Variant old_val = other_res->get(p_subprop, &valid);
		if (!valid) {
			continue;
		}
		Variant new_val = p_field.is_empty() ? p_value : fieldwise_assign(old_val, p_value, p_field);
		p_ur->add_do_property(other_res.ptr(), p_subprop, new_val);
		p_ur->add_undo_property(other_res.ptr(), p_subprop, old_val);
	}
}

void MultiNodeEdit::_queue_notify_property_list_changed() {
	if (notify_property_list_changed_pending) {
		return;
	}
	notify_property_list_changed_pending = true;
	callable_mp(this, &MultiNodeEdit::_notify_property_list_changed).call_deferred();
}

void MultiNodeEdit::_notify_property_list_changed() {
	notify_property_list_changed_pending = false;
	notify_property_list_changed();
}

void MultiNodeEdit::add_node(const NodePath &p_node) {
	nodes.push_back(p_node);

	Node *es = get_scene_root();
	if (es) {
		Node *node = es->get_node_or_null(p_node);
		if (node) {
			node->connect(CoreStringName(property_list_changed), callable_mp(this, &MultiNodeEdit::_queue_notify_property_list_changed));
		}
	}
}

int MultiNodeEdit::get_node_count() const {
	return nodes.size();
}

NodePath MultiNodeEdit::get_node(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, get_node_count(), NodePath());
	return nodes[p_index];
}

StringName MultiNodeEdit::get_edited_class_name() const {
	const Vector<Node *> resolved = get_resolved_nodes();
	if (resolved.is_empty()) {
		return SNAME("Node");
	}

	StringName class_name = resolved[0]->get_class_name();
	if (class_name == StringName()) {
		return SNAME("Node");
	}

	bool check_again = true;
	while (check_again) {
		check_again = false;

		if (class_name == SNAME("Node") || class_name == StringName()) {
			// All nodes inherit from Node, so no need to continue checking.
			return SNAME("Node");
		}

		// Check that all nodes inherit from class_name.
		for (const Node *node : resolved) {
			const StringName node_class_name = node->get_class_name();
			if (class_name == node_class_name || ClassDB::is_parent_class(node_class_name, class_name)) {
				continue;
			}

			class_name = ClassDB::get_parent_class(class_name);
			check_again = true;
			break;
		}
	}

	return class_name;
}

void MultiNodeEdit::set_property_field(const StringName &p_property, const Variant &p_value, const String &p_field) {
	// Ignore the field with arrays and dictionaries, as they are passed whole when edited.
	Variant::Type type = p_value.get_type();
	if (type == Variant::ARRAY || type == Variant::DICTIONARY) {
		_set_impl(p_property, p_value, "");
	} else {
		_set_impl(p_property, p_value, p_field);
	}
}

void MultiNodeEdit::_bind_methods() {
	ClassDB::bind_method("_hide_script_from_inspector", &MultiNodeEdit::_hide_script_from_inspector);
	ClassDB::bind_method("_hide_metadata_from_inspector", &MultiNodeEdit::_hide_metadata_from_inspector);
	ClassDB::bind_method("_get_editor_name", &MultiNodeEdit::_get_editor_name);
	ClassDB::bind_method("_emit_property_changed", &MultiNodeEdit::_emit_property_changed);
	ADD_SIGNAL(MethodInfo("multi_property_changed", PropertyInfo(Variant::OBJECT, "object"), PropertyInfo(Variant::STRING, "property")));
}

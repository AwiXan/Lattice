#include "audio_stream_dynamic.h"
#include "audio_stream_playback_dynamic.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"

AudioStreamDynamic::AudioStreamDynamic() {
	_ensure_output_node();
}

AudioStreamDynamic::~AudioStreamDynamic() {
	for (KeyValue<int, GraphNodeEntry> &kv : graph_nodes) {
		if (kv.value.node.is_valid()) {
			kv.value.node->disconnect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
		}
	}
}

void AudioStreamDynamic::_ensure_output_node() {
	if (!graph_nodes.has(NODE_ID_OUTPUT)) {
		Ref<AudioStreamDynamicNodeOutput> out;
		out.instantiate();
		out->connect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
		GraphNodeEntry entry;
		entry.node = out;
		entry.position = Vector2(520.0f, 140.0f);
		graph_nodes.insert(NODE_ID_OUTPUT, entry);
	}
}

void AudioStreamDynamic::_mark_dirty() {
	{
		MutexLock lock(compile_mutex);
		patch_dirty = true;
	}
	emit_changed();
}

void AudioStreamDynamic::_on_node_changed() {
	// Prune connections to ports that may have vanished (e.g. Blend1D/Mixer/Switch input_count reduced).
	bool pruned = false;
	for (int i = connections.size() - 1; i >= 0; i--) {
		const Connection &c = connections[i];
		const GraphNodeEntry *from_e = graph_nodes.getptr(c.from_node);
		const GraphNodeEntry *to_e = graph_nodes.getptr(c.to_node);
		if (!from_e || !to_e || from_e->node.is_null() || to_e->node.is_null() ||
				c.from_port < 0 || c.from_port >= from_e->node->get_output_port_count() ||
				c.to_port < 0 || c.to_port >= to_e->node->get_input_port_count() ||
				!_are_port_types_compatible(from_e->node->get_output_port_type(c.from_port), to_e->node->get_input_port_type(c.to_port))) {
			connections.remove_at(i);
			pruned = true;
		}
	}
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
	if (pruned) {
		notify_property_list_changed();
	}
}

bool AudioStreamDynamic::_are_port_types_compatible(AudioStreamDynamicNode::PortType p_from, AudioStreamDynamicNode::PortType p_to) {
	if (p_from == p_to) {
		return true;
	}
	if (p_to == AudioStreamDynamicNode::PORT_TYPE_FLOAT &&
			(p_from == AudioStreamDynamicNode::PORT_TYPE_INT || p_from == AudioStreamDynamicNode::PORT_TYPE_BOOL)) {
		return true;
	}
	return false;
}

bool AudioStreamDynamic::_creates_cycle(int p_from_node, int p_to_node) const {
	if (p_from_node == p_to_node) {
		return true;
	}
	// BFS from p_to_node following existing forward connections; if p_from_node is reachable, adding p_from -> p_to creates a cycle.
	LocalVector<int> stack;
	HashSet<int> visited;
	stack.push_back(p_to_node);
	visited.insert(p_to_node);

	while (!stack.is_empty()) {
		int cur = stack[stack.size() - 1];
		stack.remove_at(stack.size() - 1);
		if (cur == p_from_node) {
			return true;
		}
		for (int i = 0; i < connections.size(); i++) {
			if (connections[i].from_node == cur && !visited.has(connections[i].to_node)) {
				visited.insert(connections[i].to_node);
				stack.push_back(connections[i].to_node);
			}
		}
	}
	return false;
}

int AudioStreamDynamic::add_node(const Ref<AudioStreamDynamicNode> &p_node, const Vector2 &p_position, int p_id) {
	ERR_FAIL_COND_V(p_node.is_null(), -1);
	int id = p_id;
	if (id < 0) {
		while (graph_nodes.has(next_node_id) || next_node_id == NODE_ID_OUTPUT) {
			next_node_id++;
		}
		id = next_node_id++;
	} else {
		if (id >= next_node_id) {
			next_node_id = id + 1;
		}
	}

	if (GraphNodeEntry *old = graph_nodes.getptr(id)) {
		if (old->node.is_valid()) {
			old->node->disconnect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
		}
	}

	p_node->connect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
	GraphNodeEntry entry;
	entry.node = p_node;
	entry.position = p_position;
	graph_nodes.insert(id, entry);

	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
	return id;
}

void AudioStreamDynamic::remove_node(int p_id) {
	ERR_FAIL_COND_MSG(p_id == NODE_ID_OUTPUT, "Cannot remove Output node (id 0).");
	GraphNodeEntry *entry = graph_nodes.getptr(p_id);
	if (!entry) {
		return;
	}
	if (entry->node.is_valid()) {
		entry->node->disconnect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
	}
	graph_nodes.erase(p_id);

	for (int i = connections.size() - 1; i >= 0; i--) {
		if (connections[i].from_node == p_id || connections[i].to_node == p_id) {
			connections.remove_at(i);
		}
	}
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
}

bool AudioStreamDynamic::has_node(int p_id) const {
	return graph_nodes.has(p_id);
}

Ref<AudioStreamDynamicNode> AudioStreamDynamic::get_node(int p_id) const {
	const GraphNodeEntry *entry = graph_nodes.getptr(p_id);
	return entry ? entry->node : Ref<AudioStreamDynamicNode>();
}

PackedInt32Array AudioStreamDynamic::get_node_ids() const {
	PackedInt32Array ids;
	ids.resize(graph_nodes.size());
	int idx = 0;
	for (const KeyValue<int, GraphNodeEntry> &kv : graph_nodes) {
		ids.write[idx++] = kv.key;
	}
	ids.sort();
	return ids;
}

void AudioStreamDynamic::set_node_position(int p_id, const Vector2 &p_pos) {
	GraphNodeEntry *entry = graph_nodes.getptr(p_id);
	if (entry) {
		entry->position = p_pos;
		emit_changed();
	}
}

Vector2 AudioStreamDynamic::get_node_position(int p_id) const {
	const GraphNodeEntry *entry = graph_nodes.getptr(p_id);
	return entry ? entry->position : Vector2();
}

bool AudioStreamDynamic::can_connect_nodes(int p_from_node, int p_from_port, int p_to_node, int p_to_port) const {
	const GraphNodeEntry *from_e = graph_nodes.getptr(p_from_node);
	const GraphNodeEntry *to_e = graph_nodes.getptr(p_to_node);
	if (!from_e || !to_e || from_e->node.is_null() || to_e->node.is_null()) {
		return false;
	}
	if (p_from_port < 0 || p_from_port >= from_e->node->get_output_port_count()) {
		return false;
	}
	if (p_to_port < 0 || p_to_port >= to_e->node->get_input_port_count()) {
		return false;
	}
	if (_creates_cycle(p_from_node, p_to_node)) {
		return false;
	}
	return _are_port_types_compatible(
			from_e->node->get_output_port_type(p_from_port),
			to_e->node->get_input_port_type(p_to_port));
}

Error AudioStreamDynamic::connect_nodes(int p_from_node, int p_from_port, int p_to_node, int p_to_port) {
	if (!can_connect_nodes(p_from_node, p_from_port, p_to_node, p_to_port)) {
		return ERR_INVALID_PARAMETER;
	}

	const AudioStreamDynamicNode::PortType to_type = graph_nodes[p_to_node].node->get_input_port_type(p_to_port);
	Connection conn{ p_from_node, p_from_port, p_to_node, p_to_port };

	for (int i = 0; i < connections.size(); i++) {
		if (connections[i] == conn) {
			return OK;
		}
	}

	// Non-trigger inputs allow a single upstream connection: replace existing one on the same port.
	if (to_type != AudioStreamDynamicNode::PORT_TYPE_TRIGGER) {
		for (int i = connections.size() - 1; i >= 0; i--) {
			if (connections[i].to_node == p_to_node && connections[i].to_port == p_to_port) {
				connections.remove_at(i);
			}
		}
	}

	connections.push_back(conn);
	_mark_dirty();
	return OK;
}

void AudioStreamDynamic::disconnect_nodes(int p_from_node, int p_from_port, int p_to_node, int p_to_port) {
	Connection conn{ p_from_node, p_from_port, p_to_node, p_to_port };
	for (int i = connections.size() - 1; i >= 0; i--) {
		if (connections[i] == conn) {
			connections.remove_at(i);
			_mark_dirty();
			return;
		}
	}
}

TypedArray<Dictionary> AudioStreamDynamic::get_connections() const {
	TypedArray<Dictionary> arr;
	arr.resize(connections.size());
	for (int i = 0; i < connections.size(); i++) {
		Dictionary d;
		d["from_node"] = connections[i].from_node;
		d["from_port"] = connections[i].from_port;
		d["to_node"] = connections[i].to_node;
		d["to_port"] = connections[i].to_port;
		arr[i] = d;
	}
	return arr;
}

int AudioStreamDynamic::add_parameter(const StringName &p_name, ParamType p_type, const Variant &p_default, float p_min, float p_max, const PackedStringArray &p_options) {
	ERR_FAIL_COND_V(p_name.is_empty(), -1);
	int existing = find_parameter(p_name);
	if (existing >= 0) {
		set_parameter_def(existing, p_name, p_type, p_default, p_min, p_max, p_options);
		return existing;
	}

	ParameterDef def;
	def.name = p_name;
	def.type = p_type;
	def.min_value = p_min;
	def.max_value = p_max;
	def.options = p_options;

	switch (p_type) {
		case PARAM_FLOAT:
			def.default_value = p_default.get_type() == Variant::NIL ? Variant(0.0f) : Variant(float(p_default));
			break;
		case PARAM_INT:
			def.default_value = p_default.get_type() == Variant::NIL ? Variant(0) : Variant(int(p_default));
			break;
		case PARAM_BOOL:
			def.default_value = p_default.get_type() == Variant::NIL ? Variant(false) : Variant(bool(p_default));
			break;
		case PARAM_STRING:
			def.default_value = p_default.get_type() == Variant::NIL ? Variant(String()) : Variant(String(p_default));
			break;
		case PARAM_TRIGGER:
			def.default_value = false;
			break;
	}

	parameters.push_back(def);
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
	return parameters.size() - 1;
}

void AudioStreamDynamic::remove_parameter(int p_index) {
	ERR_FAIL_INDEX(p_index, parameters.size());
	parameters.remove_at(p_index);
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
}

void AudioStreamDynamic::set_parameter_def(int p_index, const StringName &p_name, ParamType p_type, const Variant &p_default, float p_min, float p_max, const PackedStringArray &p_options) {
	ERR_FAIL_INDEX(p_index, parameters.size());
	ParameterDef &def = parameters.write[p_index];
	def.name = p_name;
	def.type = p_type;
	def.default_value = p_default;
	def.min_value = p_min;
	def.max_value = p_max;
	def.options = p_options;
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
}

int AudioStreamDynamic::get_parameter_count() const {
	return parameters.size();
}

StringName AudioStreamDynamic::get_parameter_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, parameters.size(), StringName());
	return parameters[p_index].name;
}

AudioStreamDynamic::ParamType AudioStreamDynamic::get_parameter_type(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, parameters.size(), PARAM_FLOAT);
	return parameters[p_index].type;
}

Variant AudioStreamDynamic::get_parameter_default(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, parameters.size(), Variant());
	return parameters[p_index].default_value;
}

float AudioStreamDynamic::get_parameter_min(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, parameters.size(), 0.0f);
	return parameters[p_index].min_value;
}

float AudioStreamDynamic::get_parameter_max(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, parameters.size(), 1.0f);
	return parameters[p_index].max_value;
}

PackedStringArray AudioStreamDynamic::get_parameter_options(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, parameters.size(), PackedStringArray());
	return parameters[p_index].options;
}

int AudioStreamDynamic::find_parameter(const StringName &p_name) const {
	for (int i = 0; i < parameters.size(); i++) {
		if (parameters[i].name == p_name) {
			return i;
		}
	}
	return -1;
}

void AudioStreamDynamic::set_max_polyphony(int p_polyphony) {
	max_polyphony = CLAMP(p_polyphony, 1, 64);
	_mark_dirty();
}

void AudioStreamDynamic::set_auto_stop_when_silent(bool p_enable) {
	auto_stop_when_silent = p_enable;
	_mark_dirty();
}

void AudioStreamDynamic::set_silence_threshold_db(float p_db) {
	silence_threshold_db = CLAMP(p_db, -120.0f, -6.0f);
	_mark_dirty();
}

void AudioStreamDynamic::_collect_effective_parameters(Vector<ParameterDef> &r_out) const {
	r_out = parameters;
	HashSet<StringName> seen;
	for (int i = 0; i < r_out.size(); i++) {
		seen.insert(r_out[i].name);
	}

	PackedInt32Array ids = get_node_ids();
	for (int idx = 0; idx < ids.size(); idx++) {
		Ref<AudioStreamDynamicNode> node = get_node(ids[idx]);
		if (node.is_null()) {
			continue;
		}
		if (const auto *pf = Object::cast_to<AudioStreamDynamicNodeParamFloat>(node.ptr())) {
			if (!pf->get_param_name().is_empty() && !seen.has(pf->get_param_name())) {
				seen.insert(pf->get_param_name());
				r_out.push_back({ pf->get_param_name(), PARAM_FLOAT, pf->get_default_value(), pf->get_min_value(), pf->get_max_value(), PackedStringArray() });
			}
		} else if (const auto *pi = Object::cast_to<AudioStreamDynamicNodeParamInt>(node.ptr())) {
			if (!pi->get_param_name().is_empty() && !seen.has(pi->get_param_name())) {
				seen.insert(pi->get_param_name());
				r_out.push_back({ pi->get_param_name(), PARAM_INT, pi->get_default_value(), (float)pi->get_min_value(), (float)pi->get_max_value(), PackedStringArray() });
			}
		} else if (const auto *pb = Object::cast_to<AudioStreamDynamicNodeParamBool>(node.ptr())) {
			if (!pb->get_param_name().is_empty() && !seen.has(pb->get_param_name())) {
				seen.insert(pb->get_param_name());
				r_out.push_back({ pb->get_param_name(), PARAM_BOOL, pb->get_default_value(), 0.0f, 1.0f, PackedStringArray() });
			}
		} else if (const auto *ps = Object::cast_to<AudioStreamDynamicNodeParamString>(node.ptr())) {
			if (!ps->get_param_name().is_empty() && !seen.has(ps->get_param_name())) {
				seen.insert(ps->get_param_name());
				r_out.push_back({ ps->get_param_name(), PARAM_STRING, ps->get_default_value(), 0.0f, 1.0f, ps->get_options() });
			}
		} else if (const auto *pt = Object::cast_to<AudioStreamDynamicNodeTriggerInput>(node.ptr())) {
			if (!pt->get_param_name().is_empty() && !seen.has(pt->get_param_name())) {
				seen.insert(pt->get_param_name());
				r_out.push_back({ pt->get_param_name(), PARAM_TRIGGER, false, 0.0f, 1.0f, PackedStringArray() });
			}
		}
	}
}

void AudioStreamDynamic::get_parameter_list(List<Parameter> *r_parameters) {
	Vector<ParameterDef> effective;
	_collect_effective_parameters(effective);

	for (int i = 0; i < effective.size(); i++) {
		const ParameterDef &p = effective[i];
		switch (p.type) {
			case PARAM_FLOAT: {
				String hint = vformat("%s,%s,0.001,or_less,or_greater", p.min_value, p.max_value);
				r_parameters->push_back(Parameter(PropertyInfo(Variant::FLOAT, p.name, PROPERTY_HINT_RANGE, hint), p.default_value));
			} break;
			case PARAM_INT: {
				String hint = vformat("%d,%d,1,or_less,or_greater", (int)p.min_value, (int)p.max_value);
				r_parameters->push_back(Parameter(PropertyInfo(Variant::INT, p.name, PROPERTY_HINT_RANGE, hint), p.default_value));
			} break;
			case PARAM_BOOL: {
				r_parameters->push_back(Parameter(PropertyInfo(Variant::BOOL, p.name), p.default_value));
			} break;
			case PARAM_STRING: {
				if (!p.options.is_empty()) {
					String hint = String(",").join(p.options);
					r_parameters->push_back(Parameter(PropertyInfo(Variant::STRING, p.name, PROPERTY_HINT_ENUM, hint), p.default_value));
				} else {
					r_parameters->push_back(Parameter(PropertyInfo(Variant::STRING, p.name), p.default_value));
				}
			} break;
			case PARAM_TRIGGER: {
				r_parameters->push_back(Parameter(PropertyInfo(Variant::BOOL, p.name), false));
			} break;
		}
	}
}

TypedArray<Dictionary> AudioStreamDynamic::get_parameter_info_list() {
	List<Parameter> params;
	get_parameter_list(&params);
	TypedArray<Dictionary> arr;
	for (const Parameter &p : params) {
		Dictionary d = Dictionary(p.property);
		d["default_value"] = p.default_value;
		arr.push_back(d);
	}
	return arr;
}

static void _bake_curve_lut(const Ref<Curve> &p_curve, float *p_dst, int p_count) {
	if (p_curve.is_null()) {
		for (int i = 0; i < p_count; i++) {
			p_dst[i] = (float)i / (float)(p_count - 1);
		}
		return;
	}
	p_curve->bake();
	const float domain_min = p_curve->get_min_domain();
	const float domain_range = p_curve->get_domain_range();
	for (int i = 0; i < p_count; i++) {
		float t = (float)i / (float)(p_count - 1);
		float x = domain_min + t * domain_range;
		p_dst[i] = p_curve->sample_baked(x);
	}
}

void AudioStreamDynamic::compile() {
	Ref<CompiledPatch> patch;
	patch.instantiate();

	// 1. Parameters table
	Vector<ParameterDef> effective_params;
	_collect_effective_parameters(effective_params);
	patch->params.resize(effective_params.size());
	for (int i = 0; i < effective_params.size(); i++) {
		CompiledParam &cp = patch->params[i];
		cp.name = effective_params[i].name;
		cp.type = effective_params[i].type;
		switch (cp.type) {
			case PARAM_FLOAT:
				cp.f_default = float(effective_params[i].default_value);
				cp.i_default = (int32_t)cp.f_default;
				break;
			case PARAM_INT:
				cp.i_default = int32_t(effective_params[i].default_value);
				cp.f_default = (float)cp.i_default;
				break;
			case PARAM_BOOL:
				cp.i_default = bool(effective_params[i].default_value) ? 1 : 0;
				cp.f_default = (float)cp.i_default;
				break;
			case PARAM_STRING: {
				String s = String(effective_params[i].default_value);
				cp.str_hash_default = s.is_empty() ? 0u : s.hash();
			} break;
			case PARAM_TRIGGER:
				cp.i_default = 0;
				break;
		}
		patch->param_lookup.insert(cp.name, (uint16_t)i);
	}

	// 2. Topological sort (Kahn's algorithm)
	PackedInt32Array all_ids = get_node_ids();
	HashMap<int, int> in_degree;
	for (int i = 0; i < all_ids.size(); i++) {
		in_degree.insert(all_ids[i], 0);
	}
	for (int i = 0; i < connections.size(); i++) {
		const Connection &c = connections[i];
		if (graph_nodes.has(c.from_node) && graph_nodes.has(c.to_node) && c.from_node != c.to_node) {
			in_degree[c.to_node] += 1;
		}
	}

	LocalVector<int> queue;
	for (int i = 0; i < all_ids.size(); i++) {
		if (in_degree[all_ids[i]] == 0) {
			queue.push_back(all_ids[i]);
		}
	}

	LocalVector<int> topo_ids;
	topo_ids.reserve(all_ids.size());
	uint32_t q_head = 0;
	while (q_head < queue.size()) {
		int cur = queue[q_head++];
		topo_ids.push_back(cur);
		for (int i = 0; i < connections.size(); i++) {
			const Connection &c = connections[i];
			if (c.from_node == cur && in_degree.has(c.to_node)) {
				int &deg = in_degree[c.to_node];
				deg--;
				if (deg == 0) {
					queue.push_back(c.to_node);
				}
			}
		}
	}

	// Append any remaining nodes (safety in case of malformed cycle data).
	if (topo_ids.size() < (uint32_t)all_ids.size()) {
		HashSet<int> emitted;
		for (uint32_t i = 0; i < topo_ids.size(); i++) {
			emitted.insert(topo_ids[i]);
		}
		for (int i = 0; i < all_ids.size(); i++) {
			if (!emitted.has(all_ids[i])) {
				topo_ids.push_back(all_ids[i]);
			}
		}
	}

	// 3. Allocate output slots and compile each node
	patch->nodes.resize(topo_ids.size());
	for (uint32_t exec_idx = 0; exec_idx < topo_ids.size(); exec_idx++) {
		int nid = topo_ids[exec_idx];
		patch->node_id_to_exec_idx.insert(nid, (int32_t)exec_idx);
		CompiledNode &cn = patch->nodes[exec_idx];
		cn.node_id = nid;
		Ref<AudioStreamDynamicNode> node = get_node(nid);

		// Allocate output slots matching node output port types
		int out_count = node.is_valid() ? node->get_output_port_count() : 0;
		for (int p = 0; p < out_count; p++) {
			switch (node->get_output_port_type(p)) {
				case AudioStreamDynamicNode::PORT_TYPE_AUDIO:
					cn.out_audio_buf = (int16_t)patch->num_audio_bufs++;
					break;
				case AudioStreamDynamicNode::PORT_TYPE_FLOAT:
					cn.out_float_slot = (int16_t)patch->num_float_slots++;
					break;
				case AudioStreamDynamicNode::PORT_TYPE_INT:
					cn.out_int_slot = (int16_t)patch->num_int_slots++;
					break;
				case AudioStreamDynamicNode::PORT_TYPE_BOOL:
					cn.out_bool_slot = (int16_t)patch->num_bool_slots++;
					break;
				case AudioStreamDynamicNode::PORT_TYPE_STRING:
					cn.out_str_hash_slot = (int16_t)patch->num_str_slots++;
					break;
				case AudioStreamDynamicNode::PORT_TYPE_TRIGGER:
					cn.out_trigger_slot = (int16_t)patch->num_trigger_slots++;
					break;
				default:
					break;
			}
		}

		if (const auto *n_out = Object::cast_to<AudioStreamDynamicNodeOutput>(node.ptr())) {
			cn.kind = KIND_OUTPUT;
			cn.fparams[0] = n_out->get_gain();
			patch->output_exec_idx = (int32_t)exec_idx;
		} else if (const auto *n_pf = Object::cast_to<AudioStreamDynamicNodeParamFloat>(node.ptr())) {
			cn.kind = KIND_PARAM_FLOAT;
			const uint16_t *pidx = patch->param_lookup.getptr(n_pf->get_param_name());
			cn.param_idx = pidx ? *pidx : UINT16_MAX;
			cn.fparams[0] = n_pf->get_default_value();
		} else if (const auto *n_pi = Object::cast_to<AudioStreamDynamicNodeParamInt>(node.ptr())) {
			cn.kind = KIND_PARAM_INT;
			const uint16_t *pidx = patch->param_lookup.getptr(n_pi->get_param_name());
			cn.param_idx = pidx ? *pidx : UINT16_MAX;
			cn.int_param = n_pi->get_default_value();
		} else if (const auto *n_pb = Object::cast_to<AudioStreamDynamicNodeParamBool>(node.ptr())) {
			cn.kind = KIND_PARAM_BOOL;
			const uint16_t *pidx = patch->param_lookup.getptr(n_pb->get_param_name());
			cn.param_idx = pidx ? *pidx : UINT16_MAX;
			cn.flag0 = n_pb->get_default_value();
		} else if (const auto *n_ps = Object::cast_to<AudioStreamDynamicNodeParamString>(node.ptr())) {
			cn.kind = KIND_PARAM_STRING;
			const uint16_t *pidx = patch->param_lookup.getptr(n_ps->get_param_name());
			cn.param_idx = pidx ? *pidx : UINT16_MAX;
			const String def_s = n_ps->get_default_value();
			cn.case_hashes[0] = def_s.is_empty() ? 0u : def_s.hash();
		} else if (const auto *n_ti = Object::cast_to<AudioStreamDynamicNodeTriggerInput>(node.ptr())) {
			cn.kind = KIND_TRIGGER_INPUT;
			const uint16_t *pidx = patch->param_lookup.getptr(n_ti->get_param_name());
			cn.param_idx = pidx ? *pidx : UINT16_MAX;
		} else if (const auto *n_wp = Object::cast_to<AudioStreamDynamicNodeWavePlayer>(node.ptr())) {
			cn.kind = KIND_WAVE_PLAYER;
			patch->has_finite_voice_nodes = true;
			cn.flag0 = n_wp->get_loop();
			cn.flag1 = n_wp->get_play_on_start();
			cn.mode = n_wp->get_cubic_interpolation() ? 1 : 0;
			const Vector2 pr = n_wp->get_pitch_range();
			const Vector2 gr = n_wp->get_gain_range();
			cn.fparams[0] = pr.x;
			cn.fparams[1] = pr.y;
			cn.fparams[2] = gr.x;
			cn.fparams[3] = gr.y;
			cn.fparams[4] = n_wp->get_pitch_scale();
			cn.fparams[5] = n_wp->get_gain();
			cn.fparams[6] = n_wp->get_start_offset();
			cn.fparams[7] = n_wp->get_start_offset_jitter_sec();
			cn.max_voices = (uint8_t)CLAMP(n_wp->get_max_voices(), 1, 16);
			cn.voice_steal_mode = (uint8_t)n_wp->get_voice_steal_mode();
			cn.steal_fade_ms = n_wp->get_steal_fade_ms();
			cn.voice_pool_offset = patch->num_voice_slots;
			patch->num_voice_slots += cn.max_voices;
			cn.assets.push_back(DynamicPcmCache::get_or_decode(n_wp->get_stream()));
		} else if (const auto *n_rc = Object::cast_to<AudioStreamDynamicNodeRandomContainer>(node.ptr())) {
			cn.kind = KIND_RANDOM_CONTAINER;
			patch->has_finite_voice_nodes = true;
			cn.flag0 = n_rc->get_loop();
			cn.flag1 = n_rc->get_play_on_start();
			cn.int_param = n_rc->get_avoid_recent_count();
			const Vector2 pr = n_rc->get_pitch_range();
			const Vector2 gr = n_rc->get_gain_range();
			cn.fparams[0] = pr.x;
			cn.fparams[1] = pr.y;
			cn.fparams[2] = gr.x;
			cn.fparams[3] = gr.y;
			cn.fparams[4] = 1.0f;
			cn.fparams[5] = 1.0f;
			cn.fparams[6] = 0.0f;
			cn.fparams[7] = n_rc->get_start_offset_jitter_sec();
			cn.max_voices = (uint8_t)CLAMP(n_rc->get_max_voices(), 1, 16);
			cn.voice_steal_mode = (uint8_t)n_rc->get_voice_steal_mode();
			cn.steal_fade_ms = n_rc->get_steal_fade_ms();
			cn.voice_pool_offset = patch->num_voice_slots;
			patch->num_voice_slots += cn.max_voices;
			TypedArray<AudioStream> st = n_rc->get_streams();
			PackedFloat32Array w = n_rc->get_weights();
			cn.assets.resize(st.size());
			for (int s = 0; s < st.size(); s++) {
				cn.assets[s] = DynamicPcmCache::get_or_decode(st[s]);
				if (s < CompiledNode::MAX_AUDIO_INPUTS) {
					cn.array_floats[s] = (s < w.size() && w[s] > 0.0f) ? w[s] : 1.0f;
				}
			}
		} else if (const auto *n_sc = Object::cast_to<AudioStreamDynamicNodeSequenceContainer>(node.ptr())) {
			cn.kind = KIND_SEQUENCE_CONTAINER;
			patch->has_finite_voice_nodes = true;
			cn.mode = (int32_t)n_sc->get_mode();
			cn.flag1 = n_sc->get_play_on_start();
			const Vector2 pr = n_sc->get_pitch_range();
			const Vector2 gr = n_sc->get_gain_range();
			cn.fparams[0] = pr.x;
			cn.fparams[1] = pr.y;
			cn.fparams[2] = gr.x;
			cn.fparams[3] = gr.y;
			cn.fparams[4] = n_sc->get_pitch_scale();
			cn.fparams[5] = n_sc->get_gain();
			cn.fparams[6] = 0.0f;
			cn.fparams[7] = n_sc->get_start_offset_jitter_sec();
			cn.extra_param = n_sc->get_reset_timeout();
			cn.max_voices = (uint8_t)CLAMP(n_sc->get_max_voices(), 1, 16);
			cn.voice_steal_mode = (uint8_t)n_sc->get_voice_steal_mode();
			cn.steal_fade_ms = n_sc->get_steal_fade_ms();
			cn.voice_pool_offset = patch->num_voice_slots;
			patch->num_voice_slots += cn.max_voices;
			TypedArray<AudioStream> st = n_sc->get_streams();
			cn.assets.resize(st.size());
			for (int s = 0; s < st.size(); s++) {
				cn.assets[s] = DynamicPcmCache::get_or_decode(st[s]);
			}
		} else if (const auto *n_sp = Object::cast_to<AudioStreamDynamicNodeStitchPlayer>(node.ptr())) {
			cn.kind = KIND_STITCH_PLAYER;
			patch->has_finite_voice_nodes = true;
			cn.flag1 = n_sp->get_play_on_start();
			cn.fparams[0] = n_sp->get_pitch_scale();
			cn.fparams[1] = n_sp->get_gain();
			cn.fparams[2] = n_sp->get_crossfade_ms();
			cn.assets.resize(3);
			cn.assets[0] = DynamicPcmCache::get_or_decode(n_sp->get_intro_stream());
			cn.assets[1] = DynamicPcmCache::get_or_decode(n_sp->get_loop_stream());
			cn.assets[2] = DynamicPcmCache::get_or_decode(n_sp->get_outro_stream());
		} else if (const auto *n_osc = Object::cast_to<AudioStreamDynamicNodeOscillator>(node.ptr())) {
			cn.kind = KIND_OSCILLATOR;
			cn.mode = (int32_t)n_osc->get_waveform();
			cn.fparams[0] = n_osc->get_frequency();
			cn.fparams[1] = n_osc->get_gain();
		} else if (const auto *n_ng = Object::cast_to<AudioStreamDynamicNodeNoiseGenerator>(node.ptr())) {
			cn.kind = KIND_NOISE_GENERATOR;
			cn.mode = (int32_t)n_ng->get_noise_type();
			cn.fparams[0] = n_ng->get_gain();
		} else if (const auto *n_b1 = Object::cast_to<AudioStreamDynamicNodeBlend1D>(node.ptr())) {
			cn.kind = KIND_BLEND_1D;
			cn.int_param = n_b1->get_input_count();
			cn.flag0 = n_b1->get_equal_power();
			PackedFloat32Array thr = n_b1->get_thresholds();
			TypedArray<Curve> wcurves = n_b1->get_weight_curves();
			for (int k = 0; k < cn.int_param; k++) {
				cn.array_floats[k] = k < thr.size() ? thr[k] : (float)k;
				if (k < wcurves.size()) {
					Ref<Curve> wc = wcurves[k];
					if (wc.is_valid()) {
						cn.weight_curve_mask |= (1u << k);
						_bake_curve_lut(wc, cn.weight_curve_luts[k], 128);
					}
				}
			}
		} else if (const auto *n_b2 = Object::cast_to<AudioStreamDynamicNodeBlend2D>(node.ptr())) {
			cn.kind = KIND_BLEND_2D;
			cn.int_param = n_b2->get_input_count();
			cn.flag0 = n_b2->get_equal_power();
			cn.fparams[0] = n_b2->get_falloff();
			PackedVector2Array pts = n_b2->get_points();
			for (int k = 0; k < cn.int_param; k++) {
				cn.blend2d_points[k] = k < pts.size() ? pts[k] : Vector2((float)k, 0.0f);
			}
		} else if (const auto *n_sw = Object::cast_to<AudioStreamDynamicNodeSwitch>(node.ptr())) {
			cn.kind = KIND_SWITCH;
			cn.mode = (int32_t)n_sw->get_switch_mode();
			cn.int_param = n_sw->get_input_count();
			cn.fparams[0] = n_sw->get_crossfade_ms();
			PackedStringArray cs = n_sw->get_cases();
			for (int k = 0; k < cn.int_param; k++) {
				String s = k < cs.size() ? cs[k] : String();
				cn.case_hashes[k] = s.is_empty() ? 0u : s.hash();
			}
		} else if (const auto *n_mx = Object::cast_to<AudioStreamDynamicNodeMixer>(node.ptr())) {
			cn.kind = KIND_MIXER;
			cn.int_param = n_mx->get_input_count();
			PackedFloat32Array gs = n_mx->get_gains();
			for (int k = 0; k < cn.int_param; k++) {
				cn.array_floats[k] = k < gs.size() ? gs[k] : 1.0f;
			}
		} else if (const auto *n_sm = Object::cast_to<AudioStreamDynamicNodeParamSmoother>(node.ptr())) {
			cn.kind = KIND_PARAM_SMOOTHER;
			cn.fparams[0] = n_sm->get_attack_ms();
			cn.fparams[1] = n_sm->get_release_ms();
		} else if (const auto *n_mr = Object::cast_to<AudioStreamDynamicNodeMapRangeCurve>(node.ptr())) {
			cn.kind = KIND_MAP_RANGE_CURVE;
			cn.fparams[0] = n_mr->get_in_min();
			cn.fparams[1] = n_mr->get_in_max();
			cn.fparams[2] = n_mr->get_out_min();
			cn.fparams[3] = n_mr->get_out_max();
			cn.flag0 = n_mr->get_clamp();
			if (n_mr->get_curve().is_valid()) {
				cn.has_curve = true;
				_bake_curve_lut(n_mr->get_curve(), cn.curve_lut, 256);
			}
		} else if (const auto *n_adsr = Object::cast_to<AudioStreamDynamicNodeADSR>(node.ptr())) {
			cn.kind = KIND_ADSR;
			patch->has_finite_voice_nodes = true;
			cn.fparams[0] = n_adsr->get_attack_ms();
			cn.fparams[1] = n_adsr->get_decay_ms();
			cn.fparams[2] = n_adsr->get_sustain();
			cn.fparams[3] = n_adsr->get_release_ms();
			cn.flag0 = n_adsr->get_auto_trigger();
		} else if (const auto *n_lfo = Object::cast_to<AudioStreamDynamicNodeLFO>(node.ptr())) {
			cn.kind = KIND_LFO;
			cn.mode = (int32_t)n_lfo->get_waveform();
			cn.fparams[0] = n_lfo->get_frequency();
			cn.fparams[1] = n_lfo->get_min_value();
			cn.fparams[2] = n_lfo->get_max_value();
		} else if (const auto *n_bq = Object::cast_to<AudioStreamDynamicNodeBiquadFilter>(node.ptr())) {
			cn.kind = KIND_BIQUAD_FILTER;
			cn.mode = (int32_t)n_bq->get_filter_mode();
			cn.fparams[0] = n_bq->get_cutoff_hz();
			cn.fparams[1] = n_bq->get_resonance_q();
		} else if (const auto *n_ds = Object::cast_to<AudioStreamDynamicNodeDistortion>(node.ptr())) {
			cn.kind = KIND_DISTORTION;
			cn.mode = (int32_t)n_ds->get_drive_mode();
			cn.fparams[0] = n_ds->get_drive();
			cn.fparams[1] = n_ds->get_mix();
			cn.fparams[2] = n_ds->get_output_gain();
		} else if (const auto *n_td = Object::cast_to<AudioStreamDynamicNodeTriggerDelay>(node.ptr())) {
			cn.kind = KIND_TRIGGER_DELAY;
			cn.fparams[0] = n_td->get_delay_ms();
			cn.fparams[1] = n_td->get_random_delay_ms();
		} else if (const auto *n_tc = Object::cast_to<AudioStreamDynamicNodeTriggerChance>(node.ptr())) {
			cn.kind = KIND_TRIGGER_CHANCE;
			cn.fparams[0] = n_tc->get_probability();
		} else if (const auto *n_tcd = Object::cast_to<AudioStreamDynamicNodeTriggerCooldown>(node.ptr())) {
			cn.kind = KIND_TRIGGER_COOLDOWN;
			cn.fparams[0] = n_tcd->get_cooldown_ms();
		} else if (const auto *n_tr = Object::cast_to<AudioStreamDynamicNodeTriggerRepeat>(node.ptr())) {
			cn.kind = KIND_TRIGGER_REPEAT;
			cn.mode = (int32_t)n_tr->get_mode();
			cn.flag0 = n_tr->get_fire_on_enable();
			switch (n_tr->get_mode()) {
				case AudioStreamDynamicNodeTriggerRepeat::MODE_PERIOD_SEC:
					cn.fparams[0] = n_tr->get_period_sec();
					break;
				case AudioStreamDynamicNodeTriggerRepeat::MODE_STEP_DISTANCE:
					cn.fparams[0] = n_tr->get_speed();
					break;
				default:
					cn.fparams[0] = n_tr->get_rate_hz();
					break;
			}
			cn.fparams[1] = n_tr->get_step_distance();
			cn.fparams[2] = n_tr->get_min_rate_hz();
			cn.fparams[3] = n_tr->get_max_rate_hz();
			cn.fparams[4] = n_tr->get_interval_jitter();
		}
	}

	// 4. Resolve input connections to compiled source slots
	for (int i = 0; i < connections.size(); i++) {
		const Connection &c = connections[i];
		const int32_t *from_exec_ptr = patch->node_id_to_exec_idx.getptr(c.from_node);
		const int32_t *to_exec_ptr = patch->node_id_to_exec_idx.getptr(c.to_node);
		if (!from_exec_ptr || !to_exec_ptr) {
			continue;
		}
		const CompiledNode &src = patch->nodes[*from_exec_ptr];
		CompiledNode &dst = patch->nodes[*to_exec_ptr];
		Ref<AudioStreamDynamicNode> src_node = get_node(c.from_node);
		Ref<AudioStreamDynamicNode> dst_node = get_node(c.to_node);
		if (src_node.is_null() || dst_node.is_null()) {
			continue;
		}
		if (c.from_port < 0 || c.from_port >= src_node->get_output_port_count() ||
				c.to_port < 0 || c.to_port >= dst_node->get_input_port_count()) {
			continue;
		}

		const AudioStreamDynamicNode::PortType src_type = src_node->get_output_port_type(c.from_port);
		const AudioStreamDynamicNode::PortType dst_type = dst_node->get_input_port_type(c.to_port);

		if (dst_type == AudioStreamDynamicNode::PORT_TYPE_AUDIO && src_type == AudioStreamDynamicNode::PORT_TYPE_AUDIO) {
			int audio_idx = -1;
			switch (dst.kind) {
				case KIND_OUTPUT:
				case KIND_BIQUAD_FILTER:
				case KIND_DISTORTION:
					audio_idx = (c.to_port == 0) ? 0 : -1;
					break;
				case KIND_BLEND_1D:
				case KIND_SWITCH:
					audio_idx = c.to_port - 1;
					break;
				case KIND_BLEND_2D:
					audio_idx = c.to_port - 2;
					break;
				case KIND_MIXER:
					audio_idx = c.to_port;
					break;
				default:
					break;
			}
			if (audio_idx >= 0 && audio_idx < CompiledNode::MAX_AUDIO_INPUTS) {
				dst.in_audio_bufs[audio_idx] = src.out_audio_buf;
				dst.in_audio_src_exec[audio_idx] = *from_exec_ptr;
				dst.in_audio_count = MAX(dst.in_audio_count, (uint8_t)(audio_idx + 1));
			}
		} else if (dst_type == AudioStreamDynamicNode::PORT_TYPE_TRIGGER && src_type == AudioStreamDynamicNode::PORT_TYPE_TRIGGER) {
			int trig_idx = -1;
			if (dst.kind == KIND_WAVE_PLAYER || dst.kind == KIND_RANDOM_CONTAINER || dst.kind == KIND_SEQUENCE_CONTAINER || dst.kind == KIND_STITCH_PLAYER || dst.kind == KIND_ADSR) {
				trig_idx = (c.to_port == 0 || c.to_port == 1) ? c.to_port : -1;
			} else if (dst.kind == KIND_TRIGGER_DELAY || dst.kind == KIND_TRIGGER_CHANCE || dst.kind == KIND_TRIGGER_COOLDOWN) {
				trig_idx = (c.to_port == 0) ? 0 : -1;
			} else if (dst.kind == KIND_TRIGGER_REPEAT) {
				trig_idx = (c.to_port == 2) ? 0 : -1;
			}
			if (trig_idx >= 0 && trig_idx < CompiledNode::MAX_TRIG_INPUTS && src.out_trigger_slot >= 0) {
				uint8_t &cnt = dst.in_trig_counts[trig_idx];
				if (cnt < CompiledNode::MAX_TRIG_FANIN) {
					dst.in_trig_slots[trig_idx][cnt++] = src.out_trigger_slot;
				}
			}
		} else {
			int scalar_idx = -1;
			switch (dst.kind) {
				case KIND_OUTPUT:
					scalar_idx = (c.to_port == 1) ? 0 : -1;
					break;
				case KIND_WAVE_PLAYER:
				case KIND_RANDOM_CONTAINER:
				case KIND_SEQUENCE_CONTAINER:
				case KIND_STITCH_PLAYER:
					scalar_idx = (c.to_port == 2) ? 0 : (c.to_port == 3 ? 1 : -1);
					break;
				case KIND_OSCILLATOR:
				case KIND_BIQUAD_FILTER:
				case KIND_DISTORTION:
					scalar_idx = (c.to_port == 1) ? 0 : (c.to_port == 2 ? 1 : -1);
					break;
				case KIND_NOISE_GENERATOR:
				case KIND_PARAM_SMOOTHER:
				case KIND_MAP_RANGE_CURVE:
				case KIND_LFO:
					scalar_idx = (c.to_port == 0) ? 0 : -1;
					break;
				case KIND_BLEND_1D:
				case KIND_SWITCH:
					scalar_idx = (c.to_port == 0) ? 0 : -1;
					break;
				case KIND_BLEND_2D:
					scalar_idx = (c.to_port == 0 || c.to_port == 1) ? c.to_port : -1;
					break;
				case KIND_TRIGGER_DELAY:
				case KIND_TRIGGER_CHANCE:
				case KIND_TRIGGER_COOLDOWN:
					scalar_idx = (c.to_port == 1) ? 0 : -1;
					break;
				case KIND_TRIGGER_REPEAT:
					scalar_idx = (c.to_port == 0 || c.to_port == 1) ? c.to_port : -1;
					break;
				default:
					break;
			}
			if (scalar_idx >= 0 && scalar_idx < CompiledNode::MAX_SCALAR_INPUTS) {
				int16_t src_slot = -1;
				switch (src_type) {
					case AudioStreamDynamicNode::PORT_TYPE_FLOAT:
						src_slot = src.out_float_slot;
						break;
					case AudioStreamDynamicNode::PORT_TYPE_INT:
						src_slot = src.out_int_slot;
						break;
					case AudioStreamDynamicNode::PORT_TYPE_BOOL:
						src_slot = src.out_bool_slot;
						break;
					case AudioStreamDynamicNode::PORT_TYPE_STRING:
						src_slot = src.out_str_hash_slot;
						break;
					default:
						break;
				}
				dst.in_scalars[scalar_idx].slot = src_slot;
				dst.in_scalars[scalar_idx].src_type = (uint8_t)src_type;
			}
		}
	}

	patch->auto_stop_when_silent = auto_stop_when_silent;
	patch->silence_threshold_linear = Math::db_to_linear(silence_threshold_db);
	patch->max_polyphony = max_polyphony;

	MutexLock lock(compile_mutex);
	patch_version++;
	patch->version = patch_version;
	compiled_patch = patch;
	patch_dirty = false;
}

Ref<AudioStreamDynamic::CompiledPatch> AudioStreamDynamic::get_compiled_patch() {
	bool needs_compile = false;
	{
		MutexLock lock(compile_mutex);
		needs_compile = patch_dirty || compiled_patch.is_null();
	}
	if (needs_compile) {
		compile();
	}
	MutexLock lock(compile_mutex);
	return compiled_patch;
}

Ref<AudioStreamPlayback> AudioStreamDynamic::instantiate_playback() {
	Ref<CompiledPatch> patch = get_compiled_patch();
	Ref<AudioStreamPlaybackDynamic> pb;
	pb.instantiate();
	pb->setup(patch);
	return pb;
}

void AudioStreamDynamic::clear_graph() {
	for (KeyValue<int, GraphNodeEntry> &kv : graph_nodes) {
		if (kv.value.node.is_valid()) {
			kv.value.node->disconnect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
		}
	}
	graph_nodes.clear();
	connections.clear();
	parameters.clear();
	next_node_id = 1;
	_ensure_output_node();
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
}

void AudioStreamDynamic::apply_preset(PresetType p_preset) {
	clear_graph();
	switch (p_preset) {
		case PRESET_ONE_SHOT_VARIATIONS: {
			add_parameter(SNAME("on_impact"), PARAM_TRIGGER, false);
			Ref<AudioStreamDynamicNodeTriggerInput> trig;
			trig.instantiate();
			trig->set_param_name(SNAME("on_impact"));
			int id_trig = add_node(trig, Vector2(-180, 140));

			Ref<AudioStreamDynamicNodeRandomContainer> rnd;
			rnd.instantiate();
			rnd->set_play_on_start(true);
			rnd->set_pitch_min(0.92f);
			rnd->set_pitch_max(1.08f);
			rnd->set_gain_min_db(-2.0f);
			rnd->set_gain_max_db(0.0f);
			int id_rnd = add_node(rnd, Vector2(140, 140));

			connect_nodes(id_trig, 0, id_rnd, 0);
			connect_nodes(id_rnd, 0, NODE_ID_OUTPUT, 0);
		} break;

		case PRESET_CONTINUOUS_SPEED_BLEND: {
			add_parameter(SNAME("speed"), PARAM_FLOAT, 0.0f, 0.0f, 1.0f);
			Ref<AudioStreamDynamicNodeParamFloat> pf;
			pf.instantiate();
			pf->set_param_name(SNAME("speed"));
			pf->set_min_value(0.0f);
			pf->set_max_value(1.0f);
			int id_pf = add_node(pf, Vector2(-280, 80));

			Ref<AudioStreamDynamicNodeParamSmoother> sm;
			sm.instantiate();
			sm->set_attack_ms(40.0f);
			sm->set_release_ms(100.0f);
			int id_sm = add_node(sm, Vector2(-60, 80));

			Ref<AudioStreamDynamicNodeWavePlayer> w_low;
			w_low.instantiate();
			w_low->set_loop(true);
			int id_w0 = add_node(w_low, Vector2(-60, 220));

			Ref<AudioStreamDynamicNodeWavePlayer> w_high;
			w_high.instantiate();
			w_high->set_loop(true);
			int id_w1 = add_node(w_high, Vector2(-60, 420));

			Ref<AudioStreamDynamicNodeBlend1D> b1;
			b1.instantiate();
			b1->set_equal_power(true);
			int id_b1 = add_node(b1, Vector2(240, 140));

			connect_nodes(id_pf, 0, id_sm, 0);
			connect_nodes(id_sm, 0, id_b1, 0);
			connect_nodes(id_w0, 0, id_b1, 1);
			connect_nodes(id_w1, 0, id_b1, 2);
			connect_nodes(id_b1, 0, NODE_ID_OUTPUT, 0);
		} break;

		case PRESET_INTRO_LOOP_OUTRO: {
			add_parameter(SNAME("on_stop"), PARAM_TRIGGER, false);
			Ref<AudioStreamDynamicNodeTriggerInput> trig_stop;
			trig_stop.instantiate();
			trig_stop->set_param_name(SNAME("on_stop"));
			int id_stop = add_node(trig_stop, Vector2(-140, 200));

			Ref<AudioStreamDynamicNodeStitchPlayer> st;
			st.instantiate();
			st->set_play_on_start(true);
			int id_st = add_node(st, Vector2(180, 140));

			connect_nodes(id_stop, 0, id_st, 1);
			connect_nodes(id_st, 0, NODE_ID_OUTPUT, 0);
		} break;

		case PRESET_SURFACE_SWITCH: {
			PackedStringArray opts;
			opts.push_back("concrete");
			opts.push_back("metal");
			opts.push_back("grass");
			add_parameter(SNAME("material"), PARAM_STRING, "concrete", 0.0f, 1.0f, opts);

			Ref<AudioStreamDynamicNodeParamString> ps;
			ps.instantiate();
			ps->set_param_name(SNAME("material"));
			ps->set_default_value("concrete");
			ps->set_options(opts);
			int id_ps = add_node(ps, Vector2(-220, 80));

			Ref<AudioStreamDynamicNodeWavePlayer> w0;
			w0.instantiate();
			int id_w0 = add_node(w0, Vector2(-220, 210));
			Ref<AudioStreamDynamicNodeWavePlayer> w1;
			w1.instantiate();
			int id_w1 = add_node(w1, Vector2(-220, 380));
			Ref<AudioStreamDynamicNodeWavePlayer> w2;
			w2.instantiate();
			int id_w2 = add_node(w2, Vector2(-220, 550));

			Ref<AudioStreamDynamicNodeSwitch> sw;
			sw.instantiate();
			sw->set_switch_mode(AudioStreamDynamicNodeSwitch::SWITCH_STRING);
			sw->set_input_count(3);
			sw->set_cases(opts);
			int id_sw = add_node(sw, Vector2(180, 140));

			connect_nodes(id_ps, 0, id_sw, 0);
			connect_nodes(id_w0, 0, id_sw, 1);
			connect_nodes(id_w1, 0, id_sw, 2);
			connect_nodes(id_w2, 0, id_sw, 3);
			connect_nodes(id_sw, 0, NODE_ID_OUTPUT, 0);
		} break;
	}
}

void AudioStreamDynamic::_set_parameters_data(const TypedArray<Dictionary> &p_data) {
	parameters.clear();
	for (int i = 0; i < p_data.size(); i++) {
		Dictionary d = p_data[i];
		ParameterDef def;
		def.name = d.get("name", StringName());
		def.type = ParamType(int(d.get("type", 0)));
		def.default_value = d.get("default", Variant());
		def.min_value = float(d.get("min", 0.0f));
		def.max_value = float(d.get("max", 1.0f));
		def.options = d.get("options", PackedStringArray());
		if (!def.name.is_empty()) {
			parameters.push_back(def);
		}
	}
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
}

TypedArray<Dictionary> AudioStreamDynamic::_get_parameters_data() const {
	TypedArray<Dictionary> arr;
	arr.resize(parameters.size());
	for (int i = 0; i < parameters.size(); i++) {
		const ParameterDef &p = parameters[i];
		Dictionary d;
		d["name"] = p.name;
		d["type"] = (int)p.type;
		d["default"] = p.default_value;
		d["min"] = p.min_value;
		d["max"] = p.max_value;
		d["options"] = p.options;
		arr[i] = d;
	}
	return arr;
}

void AudioStreamDynamic::_set_nodes_data(const TypedArray<Dictionary> &p_data) {
	for (KeyValue<int, GraphNodeEntry> &kv : graph_nodes) {
		if (kv.value.node.is_valid()) {
			kv.value.node->disconnect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
		}
	}
	graph_nodes.clear();
	next_node_id = 1;

	for (int i = 0; i < p_data.size(); i++) {
		Dictionary d = p_data[i];
		int id = int(d.get("id", -1));
		Vector2 pos = d.get("pos", Vector2());
		Ref<AudioStreamDynamicNode> node = d.get("node", Ref<AudioStreamDynamicNode>());
		if (id >= 0 && node.is_valid()) {
			node->connect_changed(callable_mp(this, &AudioStreamDynamic::_on_node_changed));
			GraphNodeEntry entry;
			entry.node = node;
			entry.position = pos;
			graph_nodes.insert(id, entry);
			if (id >= next_node_id) {
				next_node_id = id + 1;
			}
		}
	}
	_ensure_output_node();
	_mark_dirty();
	emit_signal(SNAME("parameter_list_changed"));
}

TypedArray<Dictionary> AudioStreamDynamic::_get_nodes_data() const {
	PackedInt32Array ids = get_node_ids();
	TypedArray<Dictionary> arr;
	arr.resize(ids.size());
	for (int i = 0; i < ids.size(); i++) {
		int id = ids[i];
		const GraphNodeEntry &entry = graph_nodes[id];
		Dictionary d;
		d["id"] = id;
		d["pos"] = entry.position;
		d["node"] = entry.node;
		arr[i] = d;
	}
	return arr;
}

void AudioStreamDynamic::_set_connections_data(const TypedArray<Dictionary> &p_data) {
	connections.clear();
	for (int i = 0; i < p_data.size(); i++) {
		Dictionary d = p_data[i];
		Connection c;
		c.from_node = int(d.get("from_node", -1));
		c.from_port = int(d.get("from_port", 0));
		c.to_node = int(d.get("to_node", -1));
		c.to_port = int(d.get("to_port", 0));
		if (c.from_node >= 0 && c.to_node >= 0) {
			connections.push_back(c);
		}
	}
	_mark_dirty();
}

TypedArray<Dictionary> AudioStreamDynamic::_get_connections_data() const {
	return get_connections();
}

void AudioStreamDynamic::_bind_methods() {
	ClassDB::bind_method(D_METHOD("compile"), &AudioStreamDynamic::compile);
	ClassDB::bind_method(D_METHOD("get_parameter_info_list"), &AudioStreamDynamic::get_parameter_info_list);

	ClassDB::bind_method(D_METHOD("add_node", "node", "position", "id"), &AudioStreamDynamic::add_node, DEFVAL(Vector2()), DEFVAL(-1));
	ClassDB::bind_method(D_METHOD("remove_node", "id"), &AudioStreamDynamic::remove_node);
	ClassDB::bind_method(D_METHOD("has_node", "id"), &AudioStreamDynamic::has_node);
	ClassDB::bind_method(D_METHOD("get_node", "id"), &AudioStreamDynamic::get_node);
	ClassDB::bind_method(D_METHOD("get_node_ids"), &AudioStreamDynamic::get_node_ids);
	ClassDB::bind_method(D_METHOD("set_node_position", "id", "position"), &AudioStreamDynamic::set_node_position);
	ClassDB::bind_method(D_METHOD("get_node_position", "id"), &AudioStreamDynamic::get_node_position);

	ClassDB::bind_method(D_METHOD("can_connect_nodes", "from_node", "from_port", "to_node", "to_port"), &AudioStreamDynamic::can_connect_nodes);
	ClassDB::bind_method(D_METHOD("connect_nodes", "from_node", "from_port", "to_node", "to_port"), &AudioStreamDynamic::connect_nodes);
	ClassDB::bind_method(D_METHOD("disconnect_nodes", "from_node", "from_port", "to_node", "to_port"), &AudioStreamDynamic::disconnect_nodes);
	ClassDB::bind_method(D_METHOD("get_connections"), &AudioStreamDynamic::get_connections);

	ClassDB::bind_method(D_METHOD("add_parameter", "name", "type", "default_value", "min_value", "max_value", "options"), &AudioStreamDynamic::add_parameter, DEFVAL(Variant()), DEFVAL(0.0f), DEFVAL(1.0f), DEFVAL(PackedStringArray()));
	ClassDB::bind_method(D_METHOD("remove_parameter", "index"), &AudioStreamDynamic::remove_parameter);
	ClassDB::bind_method(D_METHOD("set_parameter_def", "index", "name", "type", "default_value", "min_value", "max_value", "options"), &AudioStreamDynamic::set_parameter_def, DEFVAL(0.0f), DEFVAL(1.0f), DEFVAL(PackedStringArray()));
	ClassDB::bind_method(D_METHOD("get_parameter_count"), &AudioStreamDynamic::get_parameter_count);
	ClassDB::bind_method(D_METHOD("get_parameter_name", "index"), &AudioStreamDynamic::get_parameter_name);
	ClassDB::bind_method(D_METHOD("get_parameter_type", "index"), &AudioStreamDynamic::get_parameter_type);
	ClassDB::bind_method(D_METHOD("get_parameter_default", "index"), &AudioStreamDynamic::get_parameter_default);
	ClassDB::bind_method(D_METHOD("get_parameter_min", "index"), &AudioStreamDynamic::get_parameter_min);
	ClassDB::bind_method(D_METHOD("get_parameter_max", "index"), &AudioStreamDynamic::get_parameter_max);
	ClassDB::bind_method(D_METHOD("get_parameter_options", "index"), &AudioStreamDynamic::get_parameter_options);
	ClassDB::bind_method(D_METHOD("find_parameter", "name"), &AudioStreamDynamic::find_parameter);

	ClassDB::bind_method(D_METHOD("set_max_polyphony", "polyphony"), &AudioStreamDynamic::set_max_polyphony);
	ClassDB::bind_method(D_METHOD("get_max_polyphony"), &AudioStreamDynamic::get_max_polyphony);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_polyphony", PROPERTY_HINT_RANGE, "1,64,1"), "set_max_polyphony", "get_max_polyphony");

	ClassDB::bind_method(D_METHOD("set_auto_stop_when_silent", "enable"), &AudioStreamDynamic::set_auto_stop_when_silent);
	ClassDB::bind_method(D_METHOD("get_auto_stop_when_silent"), &AudioStreamDynamic::get_auto_stop_when_silent);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_stop_when_silent"), "set_auto_stop_when_silent", "get_auto_stop_when_silent");

	ClassDB::bind_method(D_METHOD("set_silence_threshold_db", "db"), &AudioStreamDynamic::set_silence_threshold_db);
	ClassDB::bind_method(D_METHOD("get_silence_threshold_db"), &AudioStreamDynamic::get_silence_threshold_db);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "silence_threshold_db", PROPERTY_HINT_RANGE, "-120.0,-6.0,0.5"), "set_silence_threshold_db", "get_silence_threshold_db");

	ClassDB::bind_method(D_METHOD("clear_graph"), &AudioStreamDynamic::clear_graph);
	ClassDB::bind_method(D_METHOD("apply_preset", "preset"), &AudioStreamDynamic::apply_preset);
	ClassDB::bind_static_method("AudioStreamDynamic", D_METHOD("mix_playback_to_pcm16", "playback", "frames", "mono", "rate_scale"), &AudioStreamDynamic::mix_playback_to_pcm16, DEFVAL(true), DEFVAL(1.0f));

	// Internal serialized graph storage
	ClassDB::bind_method(D_METHOD("_set_parameters_data", "data"), &AudioStreamDynamic::_set_parameters_data);
	ClassDB::bind_method(D_METHOD("_get_parameters_data"), &AudioStreamDynamic::_get_parameters_data);
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "_parameters", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NO_EDITOR | PROPERTY_USAGE_STORAGE), "_set_parameters_data", "_get_parameters_data");

	ClassDB::bind_method(D_METHOD("_set_nodes_data", "data"), &AudioStreamDynamic::_set_nodes_data);
	ClassDB::bind_method(D_METHOD("_get_nodes_data"), &AudioStreamDynamic::_get_nodes_data);
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "_nodes", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NO_EDITOR | PROPERTY_USAGE_STORAGE), "_set_nodes_data", "_get_nodes_data");

	ClassDB::bind_method(D_METHOD("_set_connections_data", "data"), &AudioStreamDynamic::_set_connections_data);
	ClassDB::bind_method(D_METHOD("_get_connections_data"), &AudioStreamDynamic::_get_connections_data);
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "_connections", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NO_EDITOR | PROPERTY_USAGE_STORAGE), "_set_connections_data", "_get_connections_data");

	BIND_CONSTANT(NODE_ID_OUTPUT);

	BIND_ENUM_CONSTANT(PARAM_FLOAT);
	BIND_ENUM_CONSTANT(PARAM_INT);
	BIND_ENUM_CONSTANT(PARAM_BOOL);
	BIND_ENUM_CONSTANT(PARAM_STRING);
	BIND_ENUM_CONSTANT(PARAM_TRIGGER);

	BIND_ENUM_CONSTANT(PRESET_ONE_SHOT_VARIATIONS);
	BIND_ENUM_CONSTANT(PRESET_CONTINUOUS_SPEED_BLEND);
	BIND_ENUM_CONSTANT(PRESET_INTRO_LOOP_OUTRO);
	BIND_ENUM_CONSTANT(PRESET_SURFACE_SWITCH);
}

PackedByteArray AudioStreamDynamic::mix_playback_to_pcm16(const Ref<AudioStreamPlayback> &p_playback, int p_frames, bool p_mono, float p_rate_scale) {
	PackedByteArray out;
	if (p_playback.is_null() || p_frames <= 0) {
		return out;
	}

	const int channels = p_mono ? 1 : 2;
	out.resize(p_frames * channels * (int)sizeof(int16_t));
	int16_t *dst = reinterpret_cast<int16_t *>(out.ptrw());

	AudioFrame buf[512];
	int done = 0;
	while (done < p_frames) {
		const int n = MIN(512, p_frames - done);
		const int mixed = p_playback->mix(buf, p_rate_scale, n);
		if (mixed <= 0) {
			break;
		}
		if (p_mono) {
			for (int i = 0; i < mixed; i++) {
				const float m = CLAMP((buf[i].left + buf[i].right) * 0.5f, -1.0f, 1.0f);
				dst[done + i] = (int16_t)(m * 32767.0f);
			}
		} else {
			for (int i = 0; i < mixed; i++) {
				const float l = CLAMP(buf[i].left, -1.0f, 1.0f);
				const float r = CLAMP(buf[i].right, -1.0f, 1.0f);
				dst[(done + i) * 2 + 0] = (int16_t)(l * 32767.0f);
				dst[(done + i) * 2 + 1] = (int16_t)(r * 32767.0f);
			}
		}
		done += mixed;
		if (mixed < n) {
			break;
		}
	}

	if (done < p_frames) {
		out.resize(done * channels * (int)sizeof(int16_t));
	}
	return out;
}

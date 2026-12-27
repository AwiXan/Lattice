#include "audio_stream_playback_dynamic.h"

#include "core/object/class_db.h"
#include "servers/audio/audio_server.h"

#include <cmath>
#include <cstring>

static constexpr float DYNAMIC_PI = 3.14159265358979323846f;
static constexpr float DYNAMIC_TAU = 6.28318530717958647692f;

Mutex AudioStreamPlaybackDynamic::registry_mutex;
LocalVector<AudioStreamPlaybackDynamic *> AudioStreamPlaybackDynamic::active_registry;

AudioStreamPlaybackDynamic::AudioStreamPlaybackDynamic() {
	MutexLock lock(registry_mutex);
	active_registry.push_back(this);
}

AudioStreamPlaybackDynamic::~AudioStreamPlaybackDynamic() {
	MutexLock lock(registry_mutex);
	for (uint32_t i = 0; i < active_registry.size(); i++) {
		if (active_registry[i] == this) {
			active_registry.remove_at_unordered(i);
			break;
		}
	}
}

String AudioStreamPlaybackDynamic::get_owner_stream_path() const {
	MutexLock lock(pending_swap_mutex);
	return owner_stream_path;
}

void AudioStreamPlaybackDynamic::notify_stream_compiled(ObjectID p_stream_id, const String &p_stream_path, const Ref<AudioStreamDynamic::CompiledPatch> &p_patch) {
	if (p_patch.is_null() || p_stream_id.is_null()) {
		return;
	}
	LocalVector<Ref<AudioStreamPlaybackDynamic>> targets;
	{
		MutexLock lock(registry_mutex);
		for (uint32_t i = 0; i < active_registry.size(); i++) {
			AudioStreamPlaybackDynamic *pb = active_registry[i];
			if (!pb || pb->owner_stream_id != p_stream_id) {
				continue;
			}
			if (pb->reference()) {
				Ref<AudioStreamPlaybackDynamic> ref;
				ref = pb;
				pb->unreference();
				if (ref.is_valid()) {
					targets.push_back(ref);
				}
			}
		}
	}
	for (uint32_t i = 0; i < targets.size(); i++) {
		if (!p_stream_path.is_empty()) {
			MutexLock lock(targets[i]->pending_swap_mutex);
			targets[i]->owner_stream_path = p_stream_path;
		}
		targets[i]->queue_hot_swap(p_patch);
	}
}

void AudioStreamPlaybackDynamic::collect_playbacks_for_path(const String &p_res_path, LocalVector<Ref<AudioStreamPlaybackDynamic>> &r_out) {
	r_out.clear();
	if (p_res_path.is_empty()) {
		return;
	}
	const String sub_prefix = p_res_path + "::";
	MutexLock lock(registry_mutex);
	for (uint32_t i = 0; i < active_registry.size(); i++) {
		AudioStreamPlaybackDynamic *pb = active_registry[i];
		if (!pb) {
			continue;
		}
		String p;
		{
			MutexLock plock(pb->pending_swap_mutex);
			p = pb->owner_stream_path;
		}
		if (p != p_res_path && !p.begins_with(sub_prefix)) {
			continue;
		}
		if (pb->reference()) {
			Ref<AudioStreamPlaybackDynamic> ref;
			ref = pb;
			pb->unreference();
			if (ref.is_valid()) {
				r_out.push_back(ref);
			}
		}
	}
}

_FORCE_INLINE_ uint32_t AudioStreamPlaybackDynamic::_xorshift32(uint32_t &r_state) {
	uint32_t x = r_state;
	if (x == 0) {
		x = 0x6d2b79f5u;
	}
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	r_state = x;
	return x;
}

_FORCE_INLINE_ float AudioStreamPlaybackDynamic::_rand_float(uint32_t &r_state) {
	return (float)(_xorshift32(r_state) & 0x00FFFFFFu) / 16777216.0f;
}

_FORCE_INLINE_ float AudioStreamPlaybackDynamic::_sample_lut(const float *p_lut, int p_size, float p_t) {
	const float t = CLAMP(p_t, 0.0f, 1.0f) * (float)(p_size - 1);
	const int i0 = (int)t;
	const int i1 = MIN(i0 + 1, p_size - 1);
	const float frac = t - (float)i0;
	return p_lut[i0] + (p_lut[i1] - p_lut[i0]) * frac;
}

void AudioStreamPlaybackDynamic::_resolve_loop_params(const DynamicPcmAsset *p_asset, bool p_loop, bool p_respect_import, DynamicPcmAsset::LoopMode &r_mode, double &r_begin, double &r_end) {
	const double fc = p_asset ? (double)p_asset->frame_count : 0.0;
	if (!p_asset || fc <= 0.0 || !p_loop) {
		r_mode = DynamicPcmAsset::LOOP_DISABLED;
		r_begin = 0.0;
		r_end = fc;
		return;
	}
	if (p_respect_import && p_asset->loop_mode != DynamicPcmAsset::LOOP_DISABLED && p_asset->loop_end > p_asset->loop_begin) {
		r_mode = p_asset->loop_mode;
		r_begin = CLAMP((double)p_asset->loop_begin, 0.0, MAX(0.0, fc - 1.0));
		r_end = CLAMP((double)p_asset->loop_end, r_begin + 1.0, fc);
	} else {
		r_mode = DynamicPcmAsset::LOOP_FORWARD;
		r_begin = 0.0;
		r_end = fc;
	}
}

void AudioStreamPlaybackDynamic::_init_voice_pos(double p_start_frames, const DynamicPcmAsset *p_asset, bool p_loop, bool p_respect_import, double &r_pos, int8_t &r_dir) {
	DynamicPcmAsset::LoopMode mode;
	double lb = 0.0, le = 0.0;
	_resolve_loop_params(p_asset, p_loop, p_respect_import, mode, lb, le);

	const double start = MAX(0.0, p_start_frames);
	if (mode == DynamicPcmAsset::LOOP_DISABLED) {
		r_dir = 1;
		r_pos = start;
		return;
	}
	const double span = MAX(1.0, le - lb);
	if (mode == DynamicPcmAsset::LOOP_BACKWARD) {
		r_dir = -1;
		const double le_pt = MAX(lb, le - 1.0);
		if (start <= 0.0) {
			r_pos = le_pt;
		} else {
			const double rem = Math::fposmod(start, span);
			r_pos = (rem == 0.0) ? le_pt : (le - rem);
			r_pos = CLAMP(r_pos, lb, le_pt);
		}
		return;
	}
	if (mode == DynamicPcmAsset::LOOP_PINGPONG) {
		const double le_pt = MAX(lb, le - 1.0);
		const double pp_span = le_pt - lb;
		if (pp_span <= 0.0) {
			r_dir = 1;
			r_pos = lb;
			return;
		}
		if (start <= le_pt) {
			r_dir = 1;
			r_pos = start;
			return;
		}
		const double period = 2.0 * pp_span;
		const double p = Math::fposmod(start - lb, period);
		if (p <= pp_span) {
			r_pos = lb + p;
			r_dir = 1;
		} else {
			r_pos = le_pt - (p - pp_span);
			r_dir = -1;
		}
		return;
	}
	// LOOP_FORWARD
	r_dir = 1;
	if (start < le) {
		r_pos = start;
	} else {
		r_pos = lb + Math::fposmod(start - lb, span);
	}
}

void AudioStreamPlaybackDynamic::_advance_voice_pos(double &r_pos, int8_t &r_dir, double p_delta, const DynamicPcmAsset *p_asset, bool p_loop, bool p_respect_import, bool &r_finished) {
	r_finished = false;
	DynamicPcmAsset::LoopMode mode;
	double lb = 0.0, le = 0.0;
	_resolve_loop_params(p_asset, p_loop, p_respect_import, mode, lb, le);

	if (mode == DynamicPcmAsset::LOOP_DISABLED) {
		r_pos += p_delta;
		if (r_pos >= (double)p_asset->frame_count) {
			r_finished = true;
		}
		return;
	}
	const double span = MAX(1.0, le - lb);
	if (mode == DynamicPcmAsset::LOOP_FORWARD) {
		r_dir = 1;
		r_pos += p_delta;
		if (r_pos >= le) {
			r_pos = lb + Math::fposmod(r_pos - lb, span);
		}
		return;
	}
	if (mode == DynamicPcmAsset::LOOP_BACKWARD) {
		r_dir = -1;
		r_pos -= p_delta;
		if (r_pos < lb) {
			const double rem = Math::fposmod(lb - r_pos, span);
			r_pos = (rem == 0.0) ? lb : (le - rem);
			r_pos = CLAMP(r_pos, lb, MAX(lb, le - 1e-6));
		}
		return;
	}
	// LOOP_PINGPONG
	const double le_pt = MAX(lb, le - 1.0);
	const double pp_span = le_pt - lb;
	if (pp_span <= 0.0) {
		r_pos = lb;
		r_dir = 1;
		return;
	}
	r_pos += (double)r_dir * p_delta;
	if ((r_dir > 0 && r_pos > le_pt) || (r_dir < 0 && r_pos < lb)) {
		const double period = 2.0 * pp_span;
		double p = (r_dir > 0) ? (r_pos - lb) : (period - (r_pos - lb));
		p = Math::fposmod(p, period);
		if (p <= pp_span) {
			r_pos = lb + p;
			r_dir = 1;
		} else {
			r_pos = le_pt - (p - pp_span);
			r_dir = -1;
		}
	}
}

void AudioStreamPlaybackDynamic::_sample_asset_frame(const DynamicPcmAsset *p_asset, double p_pos, bool p_cubic, float &r_l, float &r_r, DynamicPcmAsset::LoopMode p_loop_mode, uint32_t p_loop_begin, uint32_t p_loop_end) {
	const uint32_t fc = p_asset->frame_count;
	if (fc == 0) {
		r_l = 0.0f;
		r_r = 0.0f;
		return;
	}
	const float *data = p_asset->ptr();
	if (p_pos < 0.0) {
		p_pos = 0.0;
	}
	int64_t idx1 = (int64_t)p_pos;
	if (idx1 >= (int64_t)fc) {
		idx1 = (int64_t)fc - 1;
	}
	const float t = (float)(p_pos - (double)idx1);

	const bool in_loop_region = (p_loop_mode != DynamicPcmAsset::LOOP_DISABLED && p_loop_end > p_loop_begin && (uint32_t)idx1 >= p_loop_begin && (uint32_t)idx1 < p_loop_end);
	const int64_t lb = in_loop_region ? (int64_t)p_loop_begin : 0;
	const int64_t le = in_loop_region ? (int64_t)MIN(p_loop_end, fc) : (int64_t)fc;
	const int64_t lspan = MAX((int64_t)1, le - lb);
	const bool wrap_neighbors = in_loop_region && (p_loop_mode == DynamicPcmAsset::LOOP_FORWARD || p_loop_mode == DynamicPcmAsset::LOOP_BACKWARD);

	auto map_idx = [&](int64_t idx) -> int64_t {
		if (wrap_neighbors) {
			int64_t rel = (idx - lb) % lspan;
			if (rel < 0) {
				rel += lspan;
			}
			return lb + rel;
		}
		return CLAMP(idx, lb, le - 1);
	};

	if (!p_cubic || fc < 4) {
		const int64_t idx2 = map_idx(idx1 + 1);
		const float l1 = data[idx1 * 2 + 0];
		const float r1 = data[idx1 * 2 + 1];
		const float l2 = data[idx2 * 2 + 0];
		const float r2 = data[idx2 * 2 + 1];
		r_l = l1 + (l2 - l1) * t;
		r_r = r1 + (r2 - r1) * t;
		return;
	}

	const int64_t idx0 = map_idx(idx1 - 1);
	const int64_t idx2 = map_idx(idx1 + 1);
	const int64_t idx3 = map_idx(idx1 + 2);
	const float t2 = t * t;
	const float t3 = t2 * t;

	for (int ch = 0; ch < 2; ch++) {
		const float p0 = data[idx0 * 2 + ch];
		const float p1 = data[idx1 * 2 + ch];
		const float p2 = data[idx2 * 2 + ch];
		const float p3 = data[idx3 * 2 + ch];
		const float val = 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
		if (ch == 0) {
			r_l = val;
		} else {
			r_r = val;
		}
	}
}

_FORCE_INLINE_ float AudioStreamPlaybackDynamic::_read_scalar_as_float(const AudioStreamDynamic::CompiledScalarInput &p_in, float p_default) const {
	if (p_in.slot < 0) {
		return p_default;
	}
	switch (p_in.src_type) {
		case AudioStreamDynamicNode::PORT_TYPE_FLOAT:
			return float_slots[p_in.slot];
		case AudioStreamDynamicNode::PORT_TYPE_INT:
			return (float)int_slots[p_in.slot];
		case AudioStreamDynamicNode::PORT_TYPE_BOOL:
			return bool_slots[p_in.slot] ? 1.0f : 0.0f;
		default:
			return p_default;
	}
}

_FORCE_INLINE_ bool AudioStreamPlaybackDynamic::_read_trigger_in(const AudioStreamDynamic::CompiledNode &p_cn, int p_port) const {
	const uint8_t count = p_cn.in_trig_counts[p_port];
	for (uint8_t i = 0; i < count; i++) {
		const int16_t slot = p_cn.in_trig_slots[p_port][i];
		if (slot >= 0 && !trigger_slots[slot].is_empty()) {
			return true;
		}
	}
	return false;
}

_FORCE_INLINE_ void AudioStreamPlaybackDynamic::_collect_trigger_in(const AudioStreamDynamic::CompiledNode &p_cn, int p_port, TriggerBuffer &r_out) const {
	r_out.clear();
	const uint8_t count = p_cn.in_trig_counts[p_port];
	for (uint8_t i = 0; i < count; i++) {
		const int16_t slot = p_cn.in_trig_slots[p_port][i];
		if (slot >= 0) {
			const TriggerBuffer &tb = trigger_slots[slot];
			for (uint8_t j = 0; j < tb.count; j++) {
				r_out.push(tb.offsets[j]);
			}
		}
	}
	if (r_out.count > 1) {
		r_out.sort_ascending();
	}
}

void AudioStreamPlaybackDynamic::_allocate_patch_buffers(const Ref<AudioStreamDynamic::CompiledPatch> &p_patch) {
	if (p_patch.is_null()) {
		return;
	}
	audio_buffers.resize(MAX(1, p_patch->num_audio_bufs) * BLOCK_SIZE);
	audio_buf_silent.resize(MAX(1, p_patch->num_audio_bufs));
	float_slots.resize(MAX(1, p_patch->num_float_slots));
	int_slots.resize(MAX(1, p_patch->num_int_slots));
	bool_slots.resize(MAX(1, p_patch->num_bool_slots));
	str_hash_slots.resize(MAX(1, p_patch->num_str_slots));
	trigger_slots.resize(MAX(1, p_patch->num_trigger_slots));
	node_effective_gain.resize(MAX(1, (int)p_patch->nodes.size()));
	node_states.resize(MAX(1, (int)p_patch->nodes.size()));
	voice_pool.resize(MAX(1, p_patch->num_voice_slots));
	dying_pool.resize(MAX(1, p_patch->num_voice_slots));
	eq_pool.resize(MAX(1, p_patch->num_eq_bands));
}

void AudioStreamPlaybackDynamic::setup(const Ref<AudioStreamDynamic::CompiledPatch> &p_patch, ObjectID p_owner_stream_id, const String &p_owner_stream_path) {
	{
		MutexLock lock(pending_swap_mutex);
		owner_stream_id = p_owner_stream_id;
		owner_stream_path = p_owner_stream_path;
		main_patch = p_patch;
		pending_patch.unref();
		pending_param_values.clear();
		swap_generation = 0;
		pending_cmd_generation = 0;
		audio_generation = 0;
		has_pending_swap.store(false, std::memory_order_release);
	}
	patch = p_patch;
	audio_patch_version.store(p_patch.is_valid() ? p_patch->version : 0u, std::memory_order_release);
	cmd_ring.clear();

	AudioServer *as = AudioServer::get_singleton();
	sample_rate = as ? MAX(8000.0f, as->get_mix_rate()) : 48000.0f;

	if (patch.is_null()) {
		return;
	}

	param_values.resize(patch->params.size());
	main_param_values.resize(patch->params.size());
	for (uint32_t i = 0; i < patch->params.size(); i++) {
		const auto &cp = patch->params[i];
		param_values[i].fval = cp.f_default;
		param_values[i].ival = cp.i_default;
		param_values[i].str_hash = cp.str_hash_default;
		param_values[i].trigger_pending = false;

		switch (cp.type) {
			case AudioStreamDynamic::PARAM_FLOAT:
				main_param_values.write[i] = cp.f_default;
				break;
			case AudioStreamDynamic::PARAM_INT:
				main_param_values.write[i] = cp.i_default;
				break;
			case AudioStreamDynamic::PARAM_BOOL:
				main_param_values.write[i] = (cp.i_default != 0);
				break;
			case AudioStreamDynamic::PARAM_STRING:
				main_param_values.write[i] = String();
				break;
			case AudioStreamDynamic::PARAM_TRIGGER:
				main_param_values.write[i] = false;
				break;
		}
	}

	_allocate_patch_buffers(patch);
	_reset_runtime_state();
}

void AudioStreamPlaybackDynamic::queue_hot_swap(const Ref<AudioStreamDynamic::CompiledPatch> &p_new_patch) {
	if (p_new_patch.is_null()) {
		return;
	}
	MutexLock lock(pending_swap_mutex);

	HashMap<StringName, Variant> prev_values;
	if (main_patch.is_valid()) {
		const uint32_t count = MIN((uint32_t)main_patch->params.size(), (uint32_t)main_param_values.size());
		for (uint32_t i = 0; i < count; i++) {
			if (main_patch->params[i].type != AudioStreamDynamic::PARAM_TRIGGER) {
				prev_values.insert(main_patch->params[i].name, main_param_values[i]);
			}
		}
	}

	Vector<Variant> new_main_vals;
	new_main_vals.resize(p_new_patch->params.size());
	LocalVector<ParamRuntimeValue> new_audio_vals;
	new_audio_vals.resize(p_new_patch->params.size());

	for (uint32_t i = 0; i < p_new_patch->params.size(); i++) {
		const auto &cp = p_new_patch->params[i];
		ParamRuntimeValue pv;
		pv.fval = cp.f_default;
		pv.ival = cp.i_default;
		pv.str_hash = cp.str_hash_default;
		pv.trigger_pending = false;

		const Variant *old_ptr = prev_values.getptr(cp.name);
		switch (cp.type) {
			case AudioStreamDynamic::PARAM_FLOAT: {
				const float v = old_ptr ? float(*old_ptr) : cp.f_default;
				pv.fval = v;
				new_main_vals.write[i] = v;
			} break;
			case AudioStreamDynamic::PARAM_INT: {
				const int32_t v = old_ptr ? int32_t(*old_ptr) : cp.i_default;
				pv.ival = v;
				new_main_vals.write[i] = v;
			} break;
			case AudioStreamDynamic::PARAM_BOOL: {
				const bool v = old_ptr ? bool(*old_ptr) : (cp.i_default != 0);
				pv.ival = v ? 1 : 0;
				new_main_vals.write[i] = v;
			} break;
			case AudioStreamDynamic::PARAM_STRING: {
				if (old_ptr) {
					const String s = String(*old_ptr);
					pv.str_hash = s.is_empty() ? 0u : s.hash();
					new_main_vals.write[i] = s;
				} else {
					new_main_vals.write[i] = String();
				}
			} break;
			case AudioStreamDynamic::PARAM_TRIGGER: {
				new_main_vals.write[i] = false;
			} break;
		}
		new_audio_vals[i] = pv;
	}

	main_patch = p_new_patch;
	main_param_values = new_main_vals;
	pending_patch = p_new_patch;
	pending_param_values = new_audio_vals;
	pending_cmd_generation = ++swap_generation;
	has_pending_swap.store(true, std::memory_order_release);
}

void AudioStreamPlaybackDynamic::_apply_pending_swap_audio_thread() {
	Ref<AudioStreamDynamic::CompiledPatch> new_patch;
	LocalVector<ParamRuntimeValue> new_params;
	uint32_t new_gen = 0;
	{
		MutexLock lock(pending_swap_mutex);
		if (!has_pending_swap.load(std::memory_order_relaxed)) {
			return;
		}
		new_patch = pending_patch;
		pending_patch.unref();
		new_params = pending_param_values;
		pending_param_values.clear();
		new_gen = pending_cmd_generation;
		has_pending_swap.store(false, std::memory_order_release);
	}
	if (new_patch.is_null()) {
		return;
	}

	patch = new_patch;
	param_values = new_params;
	audio_generation = new_gen;
	_allocate_patch_buffers(patch);
	_reset_runtime_state();
	first_block = true;
	if (active) {
		_arm_play_on_start_nodes(0.0);
	}
	audio_patch_version.store(patch->version, std::memory_order_release);
}

void AudioStreamPlaybackDynamic::_reset_runtime_state() {
	if (patch.is_null()) {
		return;
	}
	for (uint32_t i = 0; i < node_states.size(); i++) {
		node_states[i] = NodeRuntimeState();
		node_states[i].rng_state = 0x9E3779B9u ^ (i * 2654435761u + 17u);
		if (node_states[i].rng_state == 0) {
			node_states[i].rng_state = 0x12345678u;
		}
	}
	for (uint32_t i = 0; i < float_slots.size(); i++) {
		float_slots[i] = 0.0f;
	}
	for (uint32_t i = 0; i < int_slots.size(); i++) {
		int_slots[i] = 0;
	}
	for (uint32_t i = 0; i < bool_slots.size(); i++) {
		bool_slots[i] = 0;
	}
	for (uint32_t i = 0; i < str_hash_slots.size(); i++) {
		str_hash_slots[i] = 0u;
	}
	for (uint32_t i = 0; i < trigger_slots.size(); i++) {
		trigger_slots[i].clear();
	}
	for (uint32_t i = 0; i < voice_pool.size(); i++) {
		voice_pool[i] = VoiceSlot();
		dying_pool[i] = VoiceSlot();
	}
	for (uint32_t i = 0; i < eq_pool.size(); i++) {
		eq_pool[i] = EqBandState();
	}
	voice_birth_counter = 0;
	for (uint32_t i = 0; i < node_effective_gain.size(); i++) {
		node_effective_gain[i] = 1.0f;
	}
	for (int i = 0; i < MAX_TELEMETRY_NODES; i++) {
		telemetry.node_active_voices[i].store(0u, std::memory_order_relaxed);
		telemetry.node_audio_rms[i].store(0.0f, std::memory_order_relaxed);
		telemetry.node_trigger_counter[i].store(0u, std::memory_order_relaxed);
	}
}

int AudioStreamPlaybackDynamic::_pick_random_clip(const AudioStreamDynamic::CompiledNode &p_cn, NodeRuntimeState &r_st) const {
	int valid_count = 0;
	for (uint32_t a = 0; a < p_cn.assets.size(); a++) {
		if (p_cn.assets[a].is_valid() && !p_cn.assets[a]->is_empty()) {
			valid_count++;
		}
	}
	if (valid_count <= 0) {
		return -1;
	}
	const int avoid_n = MIN(p_cn.int_param, valid_count - 1);
	float total_w = 0.0f;
	for (uint32_t a = 0; a < p_cn.assets.size(); a++) {
		if (p_cn.assets[a].is_null() || p_cn.assets[a]->is_empty()) {
			continue;
		}
		bool recent = false;
		for (int r = 0; r < avoid_n; r++) {
			if (r_st.recent_indices[r] == (int)a) {
				recent = true;
				break;
			}
		}
		if (!recent) {
			total_w += (a < AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS) ? p_cn.array_floats[a] : 1.0f;
		}
	}
	int chosen = 0;
	float pick = _rand_float(r_st.rng_state) * MAX(total_w, 1e-6f);
	for (uint32_t a = 0; a < p_cn.assets.size(); a++) {
		if (p_cn.assets[a].is_null() || p_cn.assets[a]->is_empty()) {
			continue;
		}
		bool recent = false;
		for (int r = 0; r < avoid_n; r++) {
			if (r_st.recent_indices[r] == (int)a) {
				recent = true;
				break;
			}
		}
		if (recent && total_w > 0.0f) {
			continue;
		}
		float w = (a < AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS) ? p_cn.array_floats[a] : 1.0f;
		chosen = (int)a;
		if (pick <= w) {
			break;
		}
		pick -= w;
	}
	if (avoid_n > 0) {
		for (int r = 15; r > 0; r--) {
			r_st.recent_indices[r] = r_st.recent_indices[r - 1];
		}
		r_st.recent_indices[0] = chosen;
	}
	return chosen;
}

void AudioStreamPlaybackDynamic::_spawn_poly_voice(const AudioStreamDynamic::CompiledNode &p_cn, NodeRuntimeState &r_st, int p_clip_idx, double p_extra_offset_sec) {
	if (p_cn.voice_pool_offset < 0 || p_clip_idx < 0 || (uint32_t)p_clip_idx >= p_cn.assets.size()) {
		return;
	}
	const DynamicPcmAsset *asset = p_cn.assets[p_clip_idx].ptr();
	if (!asset || asset->is_empty()) {
		return;
	}

	const int pool_off = p_cn.voice_pool_offset;
	const int max_v = MAX(1, (int)p_cn.max_voices);
	int target_idx = -1;
	for (int s = 0; s < max_v; s++) {
		if (!voice_pool[pool_off + s].active) {
			target_idx = pool_off + s;
			break;
		}
	}

	if (target_idx < 0) {
		if (p_cn.voice_steal_mode == AudioStreamDynamicNode::REJECT_NEW) {
			return;
		}
		int victim_idx = pool_off;
		if (p_cn.voice_steal_mode == AudioStreamDynamicNode::STEAL_QUIETEST) {
			float min_rms = voice_pool[pool_off].last_rms;
			for (int s = 1; s < max_v; s++) {
				if (voice_pool[pool_off + s].last_rms < min_rms) {
					min_rms = voice_pool[pool_off + s].last_rms;
					victim_idx = pool_off + s;
				}
			}
		} else {
			uint64_t oldest = voice_pool[pool_off].birth_order;
			for (int s = 1; s < max_v; s++) {
				if (voice_pool[pool_off + s].birth_order < oldest) {
					oldest = voice_pool[pool_off + s].birth_order;
					victim_idx = pool_off + s;
				}
			}
		}

		const int fade_samples = (int)Math::round(p_cn.steal_fade_ms * 0.001f * sample_rate);
		if (fade_samples > 0) {
			int d_idx = pool_off;
			int min_rem = dying_pool[pool_off].fade_samples_left;
			for (int s = 0; s < max_v; s++) {
				if (!dying_pool[pool_off + s].active) {
					d_idx = pool_off + s;
					break;
				}
				if (dying_pool[pool_off + s].fade_samples_left < min_rem) {
					min_rem = dying_pool[pool_off + s].fade_samples_left;
					d_idx = pool_off + s;
				}
			}
			dying_pool[d_idx] = voice_pool[victim_idx];
			dying_pool[d_idx].fade_samples_total = fade_samples;
			dying_pool[d_idx].fade_samples_left = fade_samples;
			dying_pool[d_idx].active = true;
		}
		target_idx = victim_idx;
	}

	VoiceSlot &slot = voice_pool[target_idx];
	slot = VoiceSlot();
	slot.clip_idx = p_clip_idx;
	slot.pitch = p_cn.fparams[0] + (p_cn.fparams[1] - p_cn.fparams[0]) * _rand_float(r_st.rng_state);
	slot.gain = p_cn.fparams[2] + (p_cn.fparams[3] - p_cn.fparams[2]) * _rand_float(r_st.rng_state);
	const double start_sec = (double)p_cn.fparams[6] + (double)p_cn.fparams[7] * (double)_rand_float(r_st.rng_state) + p_extra_offset_sec;
	const double start_frames = MAX(0.0, start_sec) * (double)asset->sample_rate;
	const bool looping = (p_cn.kind != AudioStreamDynamic::KIND_SEQUENCE_CONTAINER) && p_cn.flag0;
	_init_voice_pos(start_frames, asset, looping, p_cn.respect_import_loop, slot.pos, slot.dir);
	slot.active = looping || (slot.pos < (double)asset->frame_count);
	slot.last_rms = 1.0f;
	slot.birth_order = ++voice_birth_counter;
}

void AudioStreamPlaybackDynamic::_stop_all_poly_voices(const AudioStreamDynamic::CompiledNode &p_cn) {
	if (p_cn.voice_pool_offset < 0) {
		return;
	}
	const int pool_off = p_cn.voice_pool_offset;
	const int max_v = MAX(1, (int)p_cn.max_voices);
	const int fade_samples = (int)Math::round(p_cn.steal_fade_ms * 0.001f * sample_rate);
	for (int s = 0; s < max_v; s++) {
		if (!voice_pool[pool_off + s].active) {
			continue;
		}
		if (fade_samples > 0) {
			int d_idx = pool_off + s;
			for (int d = 0; d < max_v; d++) {
				if (!dying_pool[pool_off + d].active) {
					d_idx = pool_off + d;
					break;
				}
			}
			dying_pool[d_idx] = voice_pool[pool_off + s];
			dying_pool[d_idx].fade_samples_total = fade_samples;
			dying_pool[d_idx].fade_samples_left = fade_samples;
			dying_pool[d_idx].active = true;
		}
		voice_pool[pool_off + s].active = false;
	}
}

void AudioStreamPlaybackDynamic::_render_polyphonic_node(uint32_t p_exec_idx, const AudioStreamDynamic::CompiledNode &p_cn, NodeRuntimeState &r_st, bool p_virtualized, float p_rate_scale, int p_frames, float p_block_dt, bool &r_any_voice_alive) {
	const int pool_off = p_cn.voice_pool_offset;
	const int max_v = MAX(1, (int)p_cn.max_voices);
	if (pool_off < 0) {
		return;
	}

	bool any_active_start = false;
	for (int s = 0; s < max_v; s++) {
		if (voice_pool[pool_off + s].active || dying_pool[pool_off + s].active) {
			any_active_start = true;
			break;
		}
	}

	if (p_cn.kind == AudioStreamDynamic::KIND_SEQUENCE_CONTAINER) {
		bool any_main_active = false;
		for (int s = 0; s < max_v; s++) {
			if (voice_pool[pool_off + s].active) {
				any_main_active = true;
				break;
			}
		}
		if (!any_main_active) {
			r_st.idle_time += p_block_dt;
		} else {
			r_st.idle_time = 0.0f;
		}
	}

	TriggerBuffer trig_in;
	TriggerBuffer ctrl_in;
	_collect_trigger_in(p_cn, 0, trig_in);
	_collect_trigger_in(p_cn, 1, ctrl_in);

	if (!any_active_start && trig_in.is_empty() && ctrl_in.is_empty()) {
		if (p_exec_idx < MAX_TELEMETRY_NODES) {
			telemetry.node_audio_rms[p_exec_idx].store(0.0f, std::memory_order_relaxed);
			telemetry.node_active_voices[p_exec_idx].store(0u, std::memory_order_relaxed);
		}
		return;
	}

	struct BlockEvent {
		uint16_t sample;
		uint8_t is_trig;
	};
	BlockEvent events[32];
	int event_count = 0;
	for (uint8_t i = 0; i < ctrl_in.count && event_count < 32; i++) {
		events[event_count++] = { MIN(ctrl_in.offsets[i], (uint16_t)(p_frames - 1)), 0 };
	}
	for (uint8_t i = 0; i < trig_in.count && event_count < 32; i++) {
		events[event_count++] = { MIN(trig_in.offsets[i], (uint16_t)(p_frames - 1)), 1 };
	}
	for (int i = 1; i < event_count; i++) {
		BlockEvent key = events[i];
		int j = i - 1;
		while (j >= 0 && (events[j].sample > key.sample || (events[j].sample == key.sample && events[j].is_trig > key.is_trig))) {
			events[j + 1] = events[j];
			j--;
		}
		events[j + 1] = key;
	}

	const float ext_pitch = MAX(0.01f, _read_scalar_as_float(p_cn.in_scalars[0], p_cn.fparams[4]));
	const float ext_gain = MAX(0.0f, _read_scalar_as_float(p_cn.in_scalars[1], p_cn.fparams[5]));
	const bool cubic = (p_cn.kind == AudioStreamDynamic::KIND_WAVE_PLAYER) && (p_cn.mode != 0);
	const bool looping = (p_cn.kind != AudioStreamDynamic::KIND_SEQUENCE_CONTAINER) && p_cn.flag0;

	AudioFrame *out = (!p_virtualized && p_cn.out_audio_buf >= 0) ? (audio_buffers.ptr() + p_cn.out_audio_buf * BLOCK_SIZE) : nullptr;
	if (out) {
		std::memset(out, 0, sizeof(AudioFrame) * p_frames);
	}

	TriggerBuffer finished_trigs;
	float peak_sq = 0.0f;
	int ev_idx = 0;
	int seg_start = 0;

	while (seg_start < p_frames || ev_idx < event_count) {
		while (ev_idx < event_count && events[ev_idx].sample == (uint16_t)seg_start) {
			const BlockEvent ev = events[ev_idx++];
			if (ev.is_trig == 0) {
				if (p_cn.kind == AudioStreamDynamic::KIND_SEQUENCE_CONTAINER) {
					r_st.active_clip = 0;
					r_st.seq_dir = 1;
					r_st.seq_has_started = false;
				} else {
					_stop_all_poly_voices(p_cn);
				}
			} else {
				int chosen_clip = -1;
				if (p_cn.kind == AudioStreamDynamic::KIND_WAVE_PLAYER) {
					chosen_clip = 0;
				} else if (p_cn.kind == AudioStreamDynamic::KIND_RANDOM_CONTAINER) {
					chosen_clip = _pick_random_clip(p_cn, r_st);
					if (chosen_clip >= 0) {
						r_st.active_clip = chosen_clip;
					}
				} else if (p_cn.kind == AudioStreamDynamic::KIND_SEQUENCE_CONTAINER) {
					const int n_clips = (int)p_cn.assets.size();
					if (n_clips > 0) {
						if (!r_st.seq_has_started) {
							r_st.active_clip = 0;
							r_st.seq_dir = 1;
							r_st.seq_has_started = true;
						} else if (p_cn.extra_param > 0.0f && r_st.idle_time >= p_cn.extra_param) {
							r_st.active_clip = 0;
							r_st.seq_dir = 1;
						} else if (p_cn.mode == AudioStreamDynamicNodeSequenceContainer::MODE_LOOP) {
							r_st.active_clip = (r_st.active_clip + 1) % n_clips;
						} else if (p_cn.mode == AudioStreamDynamicNodeSequenceContainer::MODE_PING_PONG) {
							if (n_clips > 1) {
								r_st.active_clip += r_st.seq_dir;
								if (r_st.active_clip >= n_clips) {
									r_st.active_clip = n_clips - 2;
									r_st.seq_dir = -1;
								} else if (r_st.active_clip < 0) {
									r_st.active_clip = 1;
									r_st.seq_dir = 1;
								}
							}
						} else {
							r_st.active_clip = MIN(r_st.active_clip + 1, n_clips - 1);
						}
						r_st.idle_time = 0.0f;
						chosen_clip = r_st.active_clip;
					}
				}
				if (chosen_clip >= 0) {
					_spawn_poly_voice(p_cn, r_st, chosen_clip, 0.0);
				}
			}
		}

		if (seg_start >= p_frames) {
			break;
		}
		const int seg_end = (ev_idx < event_count) ? (int)events[ev_idx].sample : p_frames;
		const int seg_len = seg_end - seg_start;
		if (seg_len <= 0) {
			continue;
		}

		for (int s = 0; s < max_v; s++) {
			VoiceSlot &slot = voice_pool[pool_off + s];
			if (!slot.active) {
				continue;
			}
			const DynamicPcmAsset *asset = (slot.clip_idx >= 0 && (uint32_t)slot.clip_idx < p_cn.assets.size() && p_cn.assets[slot.clip_idx].is_valid()) ? p_cn.assets[slot.clip_idx].ptr() : nullptr;
			if (!asset || asset->is_empty()) {
				slot.active = false;
				continue;
			}
			const double step = ((double)asset->sample_rate / (double)sample_rate) * (double)(ext_pitch * slot.pitch) * (double)p_rate_scale;
			const float total_g = ext_gain * slot.gain;
			DynamicPcmAsset::LoopMode eff_loop_mode;
			double eff_lb = 0.0, eff_le = 0.0;
			_resolve_loop_params(asset, looping, p_cn.respect_import_loop, eff_loop_mode, eff_lb, eff_le);
			if (!out) {
				bool finished = false;
				_advance_voice_pos(slot.pos, slot.dir, step * (double)seg_len, asset, looping, p_cn.respect_import_loop, finished);
				if (finished) {
					slot.active = false;
					finished_trigs.push((uint16_t)(seg_end - 1));
				}
			} else {
				float slot_sq = 0.0f;
				int rendered = 0;
				for (int f = seg_start; f < seg_end; f++) {
					if (eff_loop_mode == DynamicPcmAsset::LOOP_DISABLED && slot.pos >= (double)asset->frame_count) {
						slot.active = false;
						finished_trigs.push((uint16_t)f);
						break;
					}
					float l = 0.0f, r = 0.0f;
					_sample_asset_frame(asset, slot.pos, cubic, l, r, eff_loop_mode, (uint32_t)eff_lb, (uint32_t)eff_le);
					l *= total_g;
					r *= total_g;
					out[f].left += l;
					out[f].right += r;
					const float sq = l * l + r * r;
					slot_sq += sq;
					peak_sq = MAX(peak_sq, out[f].left * out[f].left + out[f].right * out[f].right);
					rendered++;
					bool finished = false;
					_advance_voice_pos(slot.pos, slot.dir, step, asset, looping, p_cn.respect_import_loop, finished);
					if (finished) {
						slot.active = false;
						finished_trigs.push((uint16_t)f);
						break;
					}
				}
				if (rendered > 0) {
					slot.last_rms = std::sqrt(slot_sq / (float)(rendered * 2));
				}
			}
		}

		for (int d = 0; d < max_v; d++) {
			VoiceSlot &dslot = dying_pool[pool_off + d];
			if (!dslot.active) {
				continue;
			}
			const DynamicPcmAsset *asset = (dslot.clip_idx >= 0 && (uint32_t)dslot.clip_idx < p_cn.assets.size() && p_cn.assets[dslot.clip_idx].is_valid()) ? p_cn.assets[dslot.clip_idx].ptr() : nullptr;
			if (!asset || asset->is_empty() || dslot.fade_samples_left <= 0) {
				dslot.active = false;
				continue;
			}
			const double step = ((double)asset->sample_rate / (double)sample_rate) * (double)(ext_pitch * dslot.pitch) * (double)p_rate_scale;
			const float total_g = ext_gain * dslot.gain;
			DynamicPcmAsset::LoopMode eff_loop_mode;
			double eff_lb = 0.0, eff_le = 0.0;
			_resolve_loop_params(asset, looping, p_cn.respect_import_loop, eff_loop_mode, eff_lb, eff_le);
			if (!out) {
				bool finished = false;
				_advance_voice_pos(dslot.pos, dslot.dir, step * (double)seg_len, asset, looping, p_cn.respect_import_loop, finished);
				dslot.fade_samples_left -= seg_len;
				if (dslot.fade_samples_left <= 0 || finished) {
					dslot.active = false;
				}
			} else {
				const float inv_total = 1.0f / (float)MAX(1, dslot.fade_samples_total);
				for (int f = seg_start; f < seg_end; f++) {
					if (dslot.fade_samples_left <= 0) {
						dslot.active = false;
						break;
					}
					if (eff_loop_mode == DynamicPcmAsset::LOOP_DISABLED && dslot.pos >= (double)asset->frame_count) {
						dslot.active = false;
						break;
					}
					const float fg = (float)dslot.fade_samples_left * inv_total;
					float l = 0.0f, r = 0.0f;
					_sample_asset_frame(asset, dslot.pos, cubic, l, r, eff_loop_mode, (uint32_t)eff_lb, (uint32_t)eff_le);
					out[f].left += l * total_g * fg;
					out[f].right += r * total_g * fg;
					peak_sq = MAX(peak_sq, out[f].left * out[f].left + out[f].right * out[f].right);
					bool finished = false;
					_advance_voice_pos(dslot.pos, dslot.dir, step, asset, looping, p_cn.respect_import_loop, finished);
					dslot.fade_samples_left--;
					if (finished) {
						dslot.active = false;
						break;
					}
				}
				if (dslot.fade_samples_left <= 0) {
					dslot.active = false;
				}
			}
		}

		seg_start = seg_end;
	}

	uint16_t active_count = 0;
	bool any_dying = false;
	for (int s = 0; s < max_v; s++) {
		if (voice_pool[pool_off + s].active) {
			active_count++;
		}
		if (dying_pool[pool_off + s].active) {
			any_dying = true;
		}
	}
	if (active_count > 0 || any_dying) {
		r_any_voice_alive = true;
	}

	if (out) {
		audio_buf_silent[p_cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
		if (p_exec_idx < MAX_TELEMETRY_NODES) {
			telemetry.node_audio_rms[p_exec_idx].store(std::sqrt(peak_sq * 0.5f), std::memory_order_relaxed);
		}
	}
	if (p_exec_idx < MAX_TELEMETRY_NODES) {
		telemetry.node_active_voices[p_exec_idx].store(active_count, std::memory_order_relaxed);
	}
	if (p_cn.out_trigger_slot >= 0 && !finished_trigs.is_empty()) {
		finished_trigs.sort_ascending();
		trigger_slots[p_cn.out_trigger_slot] = finished_trigs;
	}
}

void AudioStreamPlaybackDynamic::_arm_play_on_start_nodes(double p_seek_pos) {
	if (patch.is_null()) {
		return;
	}
	for (uint32_t i = 0; i < patch->nodes.size(); i++) {
		const auto &cn = patch->nodes[i];
		NodeRuntimeState &st = node_states[i];

		switch (cn.kind) {
			case AudioStreamDynamic::KIND_WAVE_PLAYER: {
				if (cn.flag1) {
					_spawn_poly_voice(cn, st, 0, p_seek_pos);
				}
			} break;

			case AudioStreamDynamic::KIND_RANDOM_CONTAINER: {
				if (cn.flag1 && !cn.assets.is_empty()) {
					int chosen = _pick_random_clip(cn, st);
					if (chosen >= 0) {
						st.active_clip = chosen;
						_spawn_poly_voice(cn, st, chosen, p_seek_pos);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_SEQUENCE_CONTAINER: {
				if (cn.flag1 && !cn.assets.is_empty()) {
					st.active_clip = 0;
					st.seq_dir = 1;
					st.seq_has_started = true;
					_spawn_poly_voice(cn, st, 0, p_seek_pos);
				}
			} break;

			case AudioStreamDynamic::KIND_STITCH_PLAYER: {
				if (cn.flag1) {
					if (cn.assets.size() >= 1 && cn.assets[0].is_valid() && !cn.assets[0]->is_empty()) {
						st.stitch_stage = 1;
						st.phase = p_seek_pos * (double)cn.assets[0]->sample_rate;
						st.playing = true;
					} else if (cn.assets.size() >= 2 && cn.assets[1].is_valid() && !cn.assets[1]->is_empty()) {
						st.stitch_stage = 2;
						_init_voice_pos(p_seek_pos * (double)cn.assets[1]->sample_rate, cn.assets[1].ptr(), true, cn.respect_import_loop, st.phase, st.stitch_dir);
						st.playing = true;
					} else if (cn.assets.size() >= 3 && cn.assets[2].is_valid() && !cn.assets[2]->is_empty()) {
						st.stitch_stage = 3;
						st.phase = p_seek_pos * (double)cn.assets[2]->sample_rate;
						st.playing = true;
					}
				}
			} break;

			case AudioStreamDynamic::KIND_ADSR: {
				if (cn.flag0) {
					st.adsr_stage = 1;
					st.adsr_level = 0.0f;
				}
			} break;

			default:
				break;
		}
	}
}

void AudioStreamPlaybackDynamic::start(double p_from_pos) {
	AudioServer *as = AudioServer::get_singleton();
	sample_rate = as ? MAX(8000.0f, as->get_mix_rate()) : 48000.0f;

	if (has_pending_swap.load(std::memory_order_acquire)) {
		_apply_pending_swap_audio_thread();
	}

	_reset_runtime_state();
	playback_position = MAX(0.0, p_from_pos);
	first_block = true;
	active = true;

	if (patch.is_null()) {
		active = false;
		return;
	}

	_arm_play_on_start_nodes(playback_position);
}

void AudioStreamPlaybackDynamic::stop() {
	active = false;
	playback_position = 0.0;
}

bool AudioStreamPlaybackDynamic::is_playing() const {
	return active;
}

double AudioStreamPlaybackDynamic::get_playback_position() const {
	return playback_position;
}

void AudioStreamPlaybackDynamic::seek(double p_time) {
	start(p_time);
}

void AudioStreamPlaybackDynamic::set_parameter(const StringName &p_name, const Variant &p_value) {
	MutexLock lock(pending_swap_mutex);
	if (main_patch.is_null()) {
		return;
	}
	const uint16_t *idx_ptr = main_patch->param_lookup.getptr(p_name);
	if (!idx_ptr) {
		return;
	}
	const uint16_t idx = *idx_ptr;
	const auto &cp = main_patch->params[idx];

	ParamCommand cmd;
	cmd.param_idx = idx;
	cmd.patch_generation = swap_generation;

	switch (cp.type) {
		case AudioStreamDynamic::PARAM_FLOAT: {
			float v = float(p_value);
			main_param_values.write[idx] = v;
			cmd.kind = CMD_SET_FLOAT;
			cmd.fval = v;
			cmd_ring.push(cmd);
		} break;
		case AudioStreamDynamic::PARAM_INT: {
			int32_t v = int32_t(p_value);
			main_param_values.write[idx] = v;
			cmd.kind = CMD_SET_INT;
			cmd.ival = v;
			cmd_ring.push(cmd);
		} break;
		case AudioStreamDynamic::PARAM_BOOL: {
			bool v = bool(p_value);
			main_param_values.write[idx] = v;
			cmd.kind = CMD_SET_BOOL;
			cmd.ival = v ? 1 : 0;
			cmd_ring.push(cmd);
		} break;
		case AudioStreamDynamic::PARAM_STRING: {
			String s = String(p_value);
			main_param_values.write[idx] = s;
			cmd.kind = CMD_SET_STRING_HASH;
			cmd.str_hash = s.is_empty() ? 0u : s.hash();
			cmd_ring.push(cmd);
		} break;
		case AudioStreamDynamic::PARAM_TRIGGER: {
			if (bool(p_value)) {
				cmd.kind = CMD_TRIGGER;
				cmd_ring.push(cmd);
			}
		} break;
	}
}

Variant AudioStreamPlaybackDynamic::get_parameter(const StringName &p_name) const {
	MutexLock lock(pending_swap_mutex);
	if (main_patch.is_null()) {
		return Variant();
	}
	const uint16_t *idx_ptr = main_patch->param_lookup.getptr(p_name);
	if (!idx_ptr) {
		return Variant();
	}
	const uint16_t idx = *idx_ptr;
	if ((int)idx < main_param_values.size()) {
		return main_param_values[idx];
	}
	return Variant();
}

void AudioStreamPlaybackDynamic::trigger(const StringName &p_name) {
	MutexLock lock(pending_swap_mutex);
	if (main_patch.is_null()) {
		return;
	}
	const uint16_t *idx_ptr = main_patch->param_lookup.getptr(p_name);
	if (!idx_ptr) {
		return;
	}
	ParamCommand cmd;
	cmd.param_idx = *idx_ptr;
	cmd.patch_generation = swap_generation;
	cmd.kind = CMD_TRIGGER;
	cmd_ring.push(cmd);
}

float AudioStreamPlaybackDynamic::get_node_activity(int p_node_id) const {
	Ref<AudioStreamDynamic::CompiledPatch> mp;
	{
		MutexLock lock(pending_swap_mutex);
		mp = main_patch;
	}
	if (mp.is_null() || audio_patch_version.load(std::memory_order_acquire) != mp->version) {
		return 0.0f;
	}
	const int32_t *exec_ptr = mp->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0.0f;
	}
	return telemetry.node_audio_rms[*exec_ptr].load(std::memory_order_relaxed);
}

float AudioStreamPlaybackDynamic::get_node_effective_gain(int p_node_id) const {
	Ref<AudioStreamDynamic::CompiledPatch> mp;
	{
		MutexLock lock(pending_swap_mutex);
		mp = main_patch;
	}
	if (mp.is_null() || audio_patch_version.load(std::memory_order_acquire) != mp->version) {
		return 0.0f;
	}
	const int32_t *exec_ptr = mp->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0.0f;
	}
	return telemetry.node_gain[*exec_ptr].load(std::memory_order_relaxed);
}

uint32_t AudioStreamPlaybackDynamic::get_node_trigger_count(int p_node_id) const {
	Ref<AudioStreamDynamic::CompiledPatch> mp;
	{
		MutexLock lock(pending_swap_mutex);
		mp = main_patch;
	}
	if (mp.is_null() || audio_patch_version.load(std::memory_order_acquire) != mp->version) {
		return 0u;
	}
	const int32_t *exec_ptr = mp->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0u;
	}
	return telemetry.node_trigger_counter[*exec_ptr].load(std::memory_order_relaxed);
}

float AudioStreamPlaybackDynamic::get_node_scalar_value(int p_node_id) const {
	Ref<AudioStreamDynamic::CompiledPatch> mp;
	{
		MutexLock lock(pending_swap_mutex);
		mp = main_patch;
	}
	if (mp.is_null() || audio_patch_version.load(std::memory_order_acquire) != mp->version) {
		return 0.0f;
	}
	const int32_t *exec_ptr = mp->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0.0f;
	}
	return telemetry.node_scalar_val[*exec_ptr].load(std::memory_order_relaxed);
}

int AudioStreamPlaybackDynamic::get_node_active_voices(int p_node_id) const {
	Ref<AudioStreamDynamic::CompiledPatch> mp;
	{
		MutexLock lock(pending_swap_mutex);
		mp = main_patch;
	}
	if (mp.is_null() || audio_patch_version.load(std::memory_order_acquire) != mp->version) {
		return 0;
	}
	const int32_t *exec_ptr = mp->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0;
	}
	return (int)telemetry.node_active_voices[*exec_ptr].load(std::memory_order_relaxed);
}

Dictionary AudioStreamPlaybackDynamic::capture_telemetry_snapshot() const {
	Dictionary out;
	out["playing"] = active;
	out["peak_l"] = telemetry.peak_l.load(std::memory_order_relaxed);
	out["peak_r"] = telemetry.peak_r.load(std::memory_order_relaxed);

	Ref<AudioStreamDynamic::CompiledPatch> mp;
	Vector<Variant> params_copy;
	{
		MutexLock lock(pending_swap_mutex);
		mp = main_patch;
		params_copy = main_param_values;
	}

	Dictionary params_dict;
	Dictionary node_scalar;
	Dictionary node_rms;
	Dictionary node_gain;
	Dictionary node_trig;
	Dictionary node_voices;

	if (mp.is_valid()) {
		const uint32_t pcount = MIN((uint32_t)mp->params.size(), (uint32_t)params_copy.size());
		for (uint32_t i = 0; i < pcount; i++) {
			if (mp->params[i].type != AudioStreamDynamic::PARAM_TRIGGER) {
				params_dict[String(mp->params[i].name)] = params_copy[i];
			}
		}

		if (audio_patch_version.load(std::memory_order_acquire) == mp->version) {
			const uint32_t ncount = MIN((uint32_t)mp->nodes.size(), (uint32_t)MAX_TELEMETRY_NODES);
			for (uint32_t exec_idx = 0; exec_idx < ncount; exec_idx++) {
				const int nid = mp->nodes[exec_idx].node_id;
				if (nid < 0) {
					continue;
				}
				node_scalar[nid] = telemetry.node_scalar_val[exec_idx].load(std::memory_order_relaxed);
				node_rms[nid] = telemetry.node_audio_rms[exec_idx].load(std::memory_order_relaxed);
				node_gain[nid] = telemetry.node_gain[exec_idx].load(std::memory_order_relaxed);
				node_trig[nid] = (int64_t)telemetry.node_trigger_counter[exec_idx].load(std::memory_order_relaxed);
				node_voices[nid] = (int)telemetry.node_active_voices[exec_idx].load(std::memory_order_relaxed);
			}
		}
	}

	out["params"] = params_dict;
	out["node_scalar"] = node_scalar;
	out["node_rms"] = node_rms;
	out["node_gain"] = node_gain;
	out["node_trig"] = node_trig;
	out["node_voices"] = node_voices;
	return out;
}

void AudioStreamPlaybackDynamic::_drain_commands() {
	ParamCommand cmd;
	while (cmd_ring.pop(cmd)) {
		if (cmd.patch_generation != audio_generation) {
			continue;
		}
		if (cmd.param_idx >= param_values.size()) {
			continue;
		}
		ParamRuntimeValue &pv = param_values[cmd.param_idx];
		switch (cmd.kind) {
			case CMD_SET_FLOAT:
				pv.fval = cmd.fval;
				break;
			case CMD_SET_INT:
				pv.ival = cmd.ival;
				break;
			case CMD_SET_BOOL:
				pv.ival = cmd.ival;
				break;
			case CMD_SET_STRING_HASH:
				pv.str_hash = cmd.str_hash;
				break;
			case CMD_TRIGGER:
				pv.trigger_pending = true;
				break;
		}
	}
}

void AudioStreamPlaybackDynamic::_compute_virtualization_gains() {
	if (first_block || patch->output_exec_idx < 0) {
		for (uint32_t i = 0; i < node_effective_gain.size(); i++) {
			node_effective_gain[i] = 1.0f;
		}
		return;
	}

	for (uint32_t i = 0; i < node_effective_gain.size(); i++) {
		node_effective_gain[i] = 0.0f;
	}
	node_effective_gain[patch->output_exec_idx] = 1.0f;

	for (int exec_idx = (int)patch->nodes.size() - 1; exec_idx >= 0; exec_idx--) {
		const float g = node_effective_gain[exec_idx];
		if (g <= 0.0f) {
			continue;
		}
		const auto &cn = patch->nodes[exec_idx];
		const NodeRuntimeState &st = node_states[exec_idx];

		switch (cn.kind) {
			case AudioStreamDynamic::KIND_OUTPUT: {
				if (cn.in_audio_src_exec[0] >= 0) {
					const float out_g = _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]);
					node_effective_gain[cn.in_audio_src_exec[0]] = MAX(node_effective_gain[cn.in_audio_src_exec[0]], g * out_g);
				}
			} break;
			case AudioStreamDynamic::KIND_BIQUAD_FILTER:
			case AudioStreamDynamic::KIND_DISTORTION:
			case AudioStreamDynamic::KIND_GAIN:
			case AudioStreamDynamic::KIND_EQUALIZER: {
				if (cn.in_audio_src_exec[0] >= 0) {
					node_effective_gain[cn.in_audio_src_exec[0]] = MAX(node_effective_gain[cn.in_audio_src_exec[0]], g);
				}
			} break;
			case AudioStreamDynamic::KIND_MIXER: {
				for (int k = 0; k < cn.int_param; k++) {
					if (cn.in_audio_src_exec[k] >= 0) {
						node_effective_gain[cn.in_audio_src_exec[k]] = MAX(node_effective_gain[cn.in_audio_src_exec[k]], g * MAX(0.0f, cn.array_floats[k]));
					}
				}
			} break;
			case AudioStreamDynamic::KIND_BLEND_1D:
			case AudioStreamDynamic::KIND_BLEND_2D:
			case AudioStreamDynamic::KIND_SWITCH: {
				for (int k = 0; k < cn.int_param; k++) {
					if (cn.in_audio_src_exec[k] >= 0) {
						const float w = st.weights_valid ? st.cached_weights[k] : 1.0f;
						node_effective_gain[cn.in_audio_src_exec[k]] = MAX(node_effective_gain[cn.in_audio_src_exec[k]], g * w);
					}
				}
			} break;
			default:
				break;
		}
	}
}

int AudioStreamPlaybackDynamic::mix(AudioFrame *p_buffer, float p_rate_scale, int p_frames) {
	if (has_pending_swap.load(std::memory_order_acquire)) {
		_apply_pending_swap_audio_thread();
	}

	if (!active || patch.is_null() || patch->output_exec_idx < 0 || p_frames <= 0) {
		for (int i = 0; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0.0f, 0.0f);
		}
		return p_frames;
	}

	int remaining = p_frames;
	int offset = 0;
	while (remaining > 0) {
		const int n = MIN(remaining, BLOCK_SIZE);
		_mix_block(p_buffer + offset, p_rate_scale, n);
		offset += n;
		remaining -= n;
	}

	playback_position += ((double)p_frames * (double)p_rate_scale) / (double)sample_rate;
	return p_frames;
}

void AudioStreamPlaybackDynamic::_mix_block(AudioFrame *p_out, float p_rate_scale, int p_frames) {
	_drain_commands();
	_compute_virtualization_gains();

	const float block_dt = ((float)p_frames * p_rate_scale) / sample_rate;
	const float silence_thr = patch->silence_threshold_linear;
	bool any_voice_alive = false;

	for (uint32_t i = 0; i < audio_buf_silent.size(); i++) {
		audio_buf_silent[i] = 1;
	}
	for (uint32_t i = 0; i < trigger_slots.size(); i++) {
		trigger_slots[i].clear();
	}

	for (uint32_t exec_idx = 0; exec_idx < patch->nodes.size(); exec_idx++) {
		const auto &cn = patch->nodes[exec_idx];
		NodeRuntimeState &st = node_states[exec_idx];
		const float eff_gain = node_effective_gain[exec_idx];
		const bool virtualized = (!first_block && eff_gain < silence_thr);

		if (exec_idx < MAX_TELEMETRY_NODES) {
			telemetry.node_gain[exec_idx].store(eff_gain, std::memory_order_relaxed);
		}

		switch (cn.kind) {
			case AudioStreamDynamic::KIND_PARAM_FLOAT: {
				float v = (cn.param_idx < param_values.size()) ? param_values[cn.param_idx].fval : cn.fparams[0];
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = v;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(v, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_PARAM_INT: {
				int32_t v = (cn.param_idx < param_values.size()) ? param_values[cn.param_idx].ival : cn.int_param;
				if (cn.out_int_slot >= 0) {
					int_slots[cn.out_int_slot] = v;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store((float)v, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_PARAM_BOOL: {
				bool v = (cn.param_idx < param_values.size()) ? (param_values[cn.param_idx].ival != 0) : cn.flag0;
				if (cn.out_bool_slot >= 0) {
					bool_slots[cn.out_bool_slot] = v ? 1 : 0;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(v ? 1.0f : 0.0f, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_PARAM_STRING: {
				uint32_t h = (cn.param_idx < param_values.size()) ? param_values[cn.param_idx].str_hash : cn.case_hashes[0];
				if (cn.out_str_hash_slot >= 0) {
					str_hash_slots[cn.out_str_hash_slot] = h;
				}
			} break;

			case AudioStreamDynamic::KIND_TRIGGER_INPUT: {
				if (cn.param_idx < param_values.size() && param_values[cn.param_idx].trigger_pending) {
					param_values[cn.param_idx].trigger_pending = false;
					if (cn.out_trigger_slot >= 0) {
						trigger_slots[cn.out_trigger_slot].push(0);
					}
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_trigger_counter[exec_idx].fetch_add(1, std::memory_order_relaxed);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_TRIGGER_REPEAT: {
				const float in_val = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				const bool enable = (cn.in_scalars[1].slot >= 0) ? (_read_scalar_as_float(cn.in_scalars[1], 1.0f) >= 0.5f) : true;

				float computed_rate = 0.0f;
				switch (cn.mode) {
					case AudioStreamDynamicNodeTriggerRepeat::MODE_PERIOD_SEC:
						computed_rate = (in_val > 1e-4f) ? (1.0f / in_val) : 0.0f;
						break;
					case AudioStreamDynamicNodeTriggerRepeat::MODE_STEP_DISTANCE:
						computed_rate = in_val / MAX(0.001f, cn.fparams[1]);
						break;
					default:
						computed_rate = in_val;
						break;
				}

				const float min_rate = cn.fparams[2];
				const float max_rate = MAX(min_rate + 1e-4f, cn.fparams[3]);
				const float jitter = CLAMP(cn.fparams[4], 0.0f, 0.5f);
				const bool active_rep = enable && (computed_rate >= min_rate);
				const float eff_rate = active_rep ? CLAMP(computed_rate, min_rate, max_rate) : 0.0f;
				const float norm_rate = active_rep ? CLAMP((eff_rate - min_rate) / MAX(1e-5f, max_rate - min_rate), 0.0f, 1.0f) : 0.0f;

				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = norm_rate;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(eff_rate, std::memory_order_relaxed);
				}

				TriggerBuffer reset_trigs;
				_collect_trigger_in(cn, 0, reset_trigs);

				auto recompute_threshold = [&st, jitter]() -> double {
					if (jitter <= 1e-5f) {
						return 1.0;
					}
					return MAX(0.1, 1.0 + ((double)_rand_float(st.rng_state) * 2.0 - 1.0) * (double)jitter);
				};

				TriggerBuffer out_trigs;
				if (!active_rep) {
					st.repeat_was_active = false;
					if (!reset_trigs.is_empty()) {
						st.phase = 0.0;
						st.repeat_next_threshold = recompute_threshold();
					}
				} else {
					any_voice_alive = true;
					if (!st.repeat_was_active) {
						st.repeat_was_active = true;
						st.phase = 0.0;
						st.repeat_next_threshold = recompute_threshold();
						if (cn.flag0) {
							out_trigs.push(0);
						}
					}

					const double dt_phase = ((double)eff_rate * (double)p_rate_scale) / (double)sample_rate;
					int r_idx = 0;
					int cur_s = 0;
					int guard = 0;
					while (cur_s < p_frames && guard < p_frames + 32) {
						guard++;
						while (r_idx < reset_trigs.count && (int)reset_trigs.offsets[r_idx] <= cur_s) {
							st.phase = 0.0;
							st.repeat_next_threshold = recompute_threshold();
							r_idx++;
						}
						const int seg_end = (r_idx < reset_trigs.count) ? MIN((int)reset_trigs.offsets[r_idx], p_frames) : p_frames;
						const double rem_phase = st.repeat_next_threshold - st.phase;
						if (dt_phase > 0.0) {
							const int steps_needed = (rem_phase <= 0.0) ? 0 : (int)std::ceil(rem_phase / dt_phase - 1e-12);
							if (cur_s + steps_needed < seg_end) {
								cur_s += steps_needed;
								st.phase += (double)steps_needed * dt_phase;
								out_trigs.push((uint16_t)cur_s);
								st.phase = MAX(0.0, st.phase - st.repeat_next_threshold);
								st.repeat_next_threshold = recompute_threshold();
								if (steps_needed == 0) {
									st.phase += dt_phase;
									cur_s++;
								}
								continue;
							}
						}
						st.phase += dt_phase * (double)(seg_end - cur_s);
						cur_s = seg_end;
					}
				}

				if (cn.out_trigger_slot >= 0 && !out_trigs.is_empty()) {
					trigger_slots[cn.out_trigger_slot] = out_trigs;
				}
				if (!out_trigs.is_empty() && exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_trigger_counter[exec_idx].fetch_add(out_trigs.count, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_TRIGGER_DELAY: {
				TriggerBuffer in_trigs;
				_collect_trigger_in(cn, 0, in_trigs);
				const float base_delay_ms = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				TriggerBuffer out_trigs;

				for (int s = 0; s < 16; s++) {
					if (!st.delay_active[s]) {
						continue;
					}
					if (st.delay_samples[s] < (double)p_frames) {
						out_trigs.push((uint16_t)CLAMP((int)Math::round(st.delay_samples[s]), 0, p_frames - 1));
						st.delay_active[s] = false;
					} else {
						any_voice_alive = true;
						st.delay_samples[s] -= (double)p_frames * (double)p_rate_scale;
					}
				}

				for (uint8_t j = 0; j < in_trigs.count; j++) {
					float d_ms = base_delay_ms;
					if (cn.fparams[1] > 0.0f) {
						d_ms += cn.fparams[1] * _rand_float(st.rng_state);
					}
					const double fire_sample = (double)in_trigs.offsets[j] + (double)d_ms * 0.001 * (double)sample_rate;
					if (fire_sample < (double)p_frames) {
						out_trigs.push((uint16_t)CLAMP((int)Math::round(fire_sample), 0, p_frames - 1));
					} else {
						any_voice_alive = true;
						for (int s = 0; s < 16; s++) {
							if (!st.delay_active[s]) {
								st.delay_active[s] = true;
								st.delay_samples[s] = fire_sample - (double)p_frames;
								break;
							}
						}
					}
				}

				if (out_trigs.count > 1) {
					out_trigs.sort_ascending();
				}
				if (cn.out_trigger_slot >= 0 && !out_trigs.is_empty()) {
					trigger_slots[cn.out_trigger_slot] = out_trigs;
				}
				if (!out_trigs.is_empty() && exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_trigger_counter[exec_idx].fetch_add(out_trigs.count, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_TRIGGER_CHANCE: {
				TriggerBuffer in_trigs;
				_collect_trigger_in(cn, 0, in_trigs);
				const float prob = CLAMP(_read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]), 0.0f, 1.0f);
				TriggerBuffer out_trigs;
				for (uint8_t j = 0; j < in_trigs.count; j++) {
					if (_rand_float(st.rng_state) <= prob) {
						out_trigs.push(in_trigs.offsets[j]);
					}
				}
				if (cn.out_trigger_slot >= 0 && !out_trigs.is_empty()) {
					trigger_slots[cn.out_trigger_slot] = out_trigs;
				}
				if (!out_trigs.is_empty() && exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_trigger_counter[exec_idx].fetch_add(out_trigs.count, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_TRIGGER_COOLDOWN: {
				TriggerBuffer in_trigs;
				_collect_trigger_in(cn, 0, in_trigs);
				const float cd_ms = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				const double cd_samples = (double)cd_ms * 0.001 * (double)sample_rate;
				TriggerBuffer out_trigs;
				int prev_k = 0;
				for (uint8_t j = 0; j < in_trigs.count; j++) {
					const int k = (int)in_trigs.offsets[j];
					st.cooldown_samples_remaining = MAX(0.0, st.cooldown_samples_remaining - (double)(k - prev_k) * (double)p_rate_scale);
					prev_k = k;
					if (st.cooldown_samples_remaining <= 0.0) {
						out_trigs.push((uint16_t)k);
						st.cooldown_samples_remaining = cd_samples;
					}
				}
				st.cooldown_samples_remaining = MAX(0.0, st.cooldown_samples_remaining - (double)(p_frames - prev_k) * (double)p_rate_scale);
				if (cn.out_trigger_slot >= 0 && !out_trigs.is_empty()) {
					trigger_slots[cn.out_trigger_slot] = out_trigs;
				}
				if (!out_trigs.is_empty() && exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_trigger_counter[exec_idx].fetch_add(out_trigs.count, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_PARAM_SMOOTHER: {
				const float target = _read_scalar_as_float(cn.in_scalars[0], 0.0f);
				if (!st.smooth_init) {
					st.smooth_val = target;
					st.smooth_init = true;
				} else {
					const float ms = (target >= st.smooth_val) ? cn.fparams[0] : cn.fparams[1];
					if (ms <= 0.01f) {
						st.smooth_val = target;
					} else {
						const float alpha = 1.0f - std::exp(-block_dt / (ms * 0.001f));
						st.smooth_val += (target - st.smooth_val) * alpha;
					}
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = st.smooth_val;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(st.smooth_val, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_MAP_RANGE_CURVE: {
				const float in_v = _read_scalar_as_float(cn.in_scalars[0], 0.0f);
				const float denom = cn.fparams[1] - cn.fparams[0];
				float t = Math::is_zero_approx(denom) ? 0.0f : (in_v - cn.fparams[0]) / denom;
				if (cn.flag0) {
					t = CLAMP(t, 0.0f, 1.0f);
				}
				if (cn.has_curve) {
					t = _sample_lut(cn.curve_lut, 256, t);
				}
				const float out_v = cn.fparams[2] + (cn.fparams[3] - cn.fparams[2]) * t;
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = out_v;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(out_v, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_ADSR: {
				if (_read_trigger_in(cn, 0)) {
					st.adsr_stage = 1;
				}
				if (_read_trigger_in(cn, 1) && st.adsr_stage != 0) {
					st.adsr_stage = 4;
				}
				bool finished_trig = false;
				const float attack_s = MAX(0.0001f, cn.fparams[0] * 0.001f);
				const float decay_s = MAX(0.0001f, cn.fparams[1] * 0.001f);
				const float sustain = cn.fparams[2];
				const float release_s = MAX(0.0001f, cn.fparams[3] * 0.001f);

				if (st.adsr_stage == 1) {
					st.adsr_level += block_dt / attack_s;
					if (st.adsr_level >= 1.0f) {
						st.adsr_level = 1.0f;
						st.adsr_stage = 2;
					}
				} else if (st.adsr_stage == 2) {
					st.adsr_level -= (1.0f - sustain) * (block_dt / decay_s);
					if (st.adsr_level <= sustain) {
						st.adsr_level = sustain;
						st.adsr_stage = 3;
					}
				} else if (st.adsr_stage == 3) {
					st.adsr_level = sustain;
				} else if (st.adsr_stage == 4) {
					st.adsr_level -= MAX(0.01f, sustain) * (block_dt / release_s);
					if (st.adsr_level <= 0.0f) {
						st.adsr_level = 0.0f;
						st.adsr_stage = 0;
						finished_trig = true;
					}
				}
				if (st.adsr_stage != 0) {
					any_voice_alive = true;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = st.adsr_level;
				}
				if (cn.out_trigger_slot >= 0 && finished_trig) {
					trigger_slots[cn.out_trigger_slot].push(0);
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(st.adsr_level, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_LFO: {
				const float freq = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				const double phase01 = Math::fposmod(st.phase, 1.0);
				float raw = 0.0f;
				switch (cn.mode) {
					case AudioStreamDynamicNodeLFO::WAVE_SINE:
						raw = 0.5f + 0.5f * std::sin((float)phase01 * DYNAMIC_TAU);
						break;
					case AudioStreamDynamicNodeLFO::WAVE_TRIANGLE:
						raw = 1.0f - std::abs(2.0f * (float)phase01 - 1.0f);
						break;
					case AudioStreamDynamicNodeLFO::WAVE_SAW:
						raw = (float)phase01;
						break;
					case AudioStreamDynamicNodeLFO::WAVE_SQUARE:
						raw = (phase01 < 0.5) ? 1.0f : 0.0f;
						break;
				}
				st.phase = Math::fposmod(st.phase + (double)freq * (double)block_dt, 1.0);
				const float val = cn.fparams[1] + (cn.fparams[2] - cn.fparams[1]) * raw;
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = val;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(val, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_WAVE_PLAYER:
			case AudioStreamDynamic::KIND_RANDOM_CONTAINER:
			case AudioStreamDynamic::KIND_SEQUENCE_CONTAINER: {
				_render_polyphonic_node(exec_idx, cn, st, virtualized, p_rate_scale, p_frames, block_dt, any_voice_alive);
			} break;

			case AudioStreamDynamic::KIND_STITCH_PLAYER: {
				const DynamicPcmAsset *a_intro = (cn.assets.size() >= 1 && cn.assets[0].is_valid() && !cn.assets[0]->is_empty()) ? cn.assets[0].ptr() : nullptr;
				const DynamicPcmAsset *a_loop = (cn.assets.size() >= 2 && cn.assets[1].is_valid() && !cn.assets[1]->is_empty()) ? cn.assets[1].ptr() : nullptr;
				const DynamicPcmAsset *a_outro = (cn.assets.size() >= 3 && cn.assets[2].is_valid() && !cn.assets[2]->is_empty()) ? cn.assets[2].ptr() : nullptr;

				if (_read_trigger_in(cn, 0)) {
					st.phase = 0.0;
					st.stitch_dir = 1;
					st.crossfade_progress = 1.0f;
					if (a_intro) {
						st.stitch_stage = 1;
						st.playing = true;
					} else if (a_loop) {
						st.stitch_stage = 2;
						_init_voice_pos(0.0, a_loop, true, cn.respect_import_loop, st.phase, st.stitch_dir);
						st.playing = true;
					} else if (a_outro) {
						st.stitch_stage = 3;
						st.playing = true;
					}
				}
				bool finished_trig = false;
				if (_read_trigger_in(cn, 1) && st.playing && st.stitch_stage != 3) {
					if (a_outro) {
						st.crossfade_phase = st.phase;
						st.prev_clip = (int)st.stitch_stage;
						st.stitch_stage = 3;
						st.phase = 0.0;
						const float xfade_samples = (cn.fparams[2] * 0.001f) * sample_rate;
						if (xfade_samples >= 1.0f) {
							st.crossfade_progress = 0.0f;
							st.crossfade_step = 1.0f / xfade_samples;
						} else {
							st.crossfade_progress = 1.0f;
						}
					} else {
						st.playing = false;
						st.stitch_stage = 0;
						finished_trig = true;
					}
				}

				const float pitch = MAX(0.01f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				const float gain = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]));

				if (st.playing && cn.out_audio_buf >= 0) {
					any_voice_alive = true;
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					float peak_sq = 0.0f;

					for (int f = 0; f < p_frames; f++) {
						const DynamicPcmAsset *cur = (st.stitch_stage == 1) ? a_intro : ((st.stitch_stage == 2) ? a_loop : a_outro);
						if (!cur) {
							st.playing = false;
							st.stitch_stage = 0;
							finished_trig = true;
							for (int z = f; z < p_frames; z++) {
								out[z] = AudioFrame(0.0f, 0.0f);
							}
							break;
						}
						const double step = ((double)cur->sample_rate / (double)sample_rate) * (double)pitch * (double)p_rate_scale;
						if (st.stitch_stage != 2 && st.phase >= (double)cur->frame_count) {
							if (st.stitch_stage == 1) {
								if (a_loop) {
									st.stitch_stage = 2;
									_init_voice_pos(st.phase - (double)cur->frame_count, a_loop, true, cn.respect_import_loop, st.phase, st.stitch_dir);
									cur = a_loop;
								} else if (a_outro) {
									st.stitch_stage = 3;
									st.phase -= (double)cur->frame_count;
									st.stitch_dir = 1;
									cur = a_outro;
								} else {
									st.playing = false;
									st.stitch_stage = 0;
									finished_trig = true;
									for (int z = f; z < p_frames; z++) {
										out[z] = AudioFrame(0.0f, 0.0f);
									}
									break;
								}
							} else {
								st.playing = false;
								st.stitch_stage = 0;
								finished_trig = true;
								for (int z = f; z < p_frames; z++) {
									out[z] = AudioFrame(0.0f, 0.0f);
								}
								break;
							}
						}

						DynamicPcmAsset::LoopMode cur_loop_mode = DynamicPcmAsset::LOOP_DISABLED;
						double cur_lb = 0.0, cur_le = (double)cur->frame_count;
						if (st.stitch_stage == 2) {
							_resolve_loop_params(cur, true, cn.respect_import_loop, cur_loop_mode, cur_lb, cur_le);
						}

						if (!virtualized) {
							float l = 0.0f, r = 0.0f;
							_sample_asset_frame(cur, st.phase, false, l, r, cur_loop_mode, (uint32_t)cur_lb, (uint32_t)cur_le);
							if (st.crossfade_progress < 1.0f) {
								const DynamicPcmAsset *prev = (st.prev_clip == 1) ? a_intro : a_loop;
								float pl = 0.0f, pr = 0.0f;
								if (prev && st.crossfade_phase < (double)prev->frame_count) {
									_sample_asset_frame(prev, st.crossfade_phase, false, pl, pr);
									st.crossfade_phase += ((double)prev->sample_rate / (double)sample_rate) * (double)pitch * (double)p_rate_scale;
								}
								const float w = st.crossfade_progress;
								l = pl * (1.0f - w) + l * w;
								r = pr * (1.0f - w) + r * w;
								st.crossfade_progress = MIN(1.0f, st.crossfade_progress + st.crossfade_step);
							}
							l *= gain;
							r *= gain;
							out[f] = AudioFrame(l, r);
							peak_sq = MAX(peak_sq, l * l + r * r);
						}
						if (st.stitch_stage == 2) {
							bool dummy_fin = false;
							_advance_voice_pos(st.phase, st.stitch_dir, step, cur, true, cn.respect_import_loop, dummy_fin);
						} else {
							st.phase += step;
						}
					}
					if (!virtualized) {
						audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
						if (exec_idx < MAX_TELEMETRY_NODES) {
							telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq * 0.5f), std::memory_order_relaxed);
						}
					}
				} else if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_audio_rms[exec_idx].store(0.0f, std::memory_order_relaxed);
				}

				if (cn.out_trigger_slot >= 0 && finished_trig) {
					trigger_slots[cn.out_trigger_slot].push(0);
				}
			} break;

			case AudioStreamDynamic::KIND_OSCILLATOR: {
				const float freq = CLAMP(_read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]), 1.0f, 20000.0f);
				const float gain = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]));
				const double step = ((double)freq / (double)sample_rate) * (double)p_rate_scale;

				if (virtualized || cn.out_audio_buf < 0) {
					st.phase = Math::fposmod(st.phase + step * (double)p_frames, 1.0);
				} else {
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					float peak_sq = 0.0f;
					for (int f = 0; f < p_frames; f++) {
						const float ph = (float)st.phase;
						float s = 0.0f;
						switch (cn.mode) {
							case AudioStreamDynamicNodeOscillator::WAVE_SINE:
								s = std::sin(ph * DYNAMIC_TAU);
								break;
							case AudioStreamDynamicNodeOscillator::WAVE_SAW:
								s = 2.0f * ph - 1.0f;
								break;
							case AudioStreamDynamicNodeOscillator::WAVE_SQUARE:
								s = (ph < 0.5f) ? 1.0f : -1.0f;
								break;
							case AudioStreamDynamicNodeOscillator::WAVE_TRIANGLE:
								s = 1.0f - 4.0f * std::abs(ph - 0.5f);
								break;
						}
						s *= gain;
						out[f] = AudioFrame(s, s);
						peak_sq = MAX(peak_sq, s * s);
						st.phase += step;
						if (st.phase >= 1.0) {
							st.phase -= std::floor(st.phase);
						}
					}
					audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq), std::memory_order_relaxed);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_NOISE_GENERATOR: {
				const float gain = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				if (!virtualized && cn.out_audio_buf >= 0) {
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					float peak_sq = 0.0f;
					for (int f = 0; f < p_frames; f++) {
						const float white = _rand_float(st.rng_state) * 2.0f - 1.0f;
						float s = white;
						if (cn.mode == AudioStreamDynamicNodeNoiseGenerator::NOISE_PINK) {
							st.pink_b[0] = 0.99886f * st.pink_b[0] + white * 0.0555179f;
							st.pink_b[1] = 0.99332f * st.pink_b[1] + white * 0.0750759f;
							st.pink_b[2] = 0.96900f * st.pink_b[2] + white * 0.1538520f;
							st.pink_b[3] = 0.86650f * st.pink_b[3] + white * 0.3104856f;
							st.pink_b[4] = 0.55000f * st.pink_b[4] + white * 0.5329522f;
							st.pink_b[5] = -0.7616f * st.pink_b[5] - white * 0.0168980f;
							s = (st.pink_b[0] + st.pink_b[1] + st.pink_b[2] + st.pink_b[3] + st.pink_b[4] + st.pink_b[5] + st.pink_b[6] + white * 0.5362f) * 0.11f;
							st.pink_b[6] = white * 0.115926f;
						}
						s *= gain;
						out[f] = AudioFrame(s, s);
						peak_sq = MAX(peak_sq, s * s);
					}
					audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq), std::memory_order_relaxed);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_BLEND_1D: {
				const int count = CLAMP(cn.int_param, 2, AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS);
				const float param_val = _read_scalar_as_float(cn.in_scalars[0], 0.0f);
				float weights[AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS] = {};

				if (cn.weight_curve_mask != 0) {
					const float t_min = cn.array_floats[0];
					const float t_max = cn.array_floats[count - 1];
					const float norm_t = Math::is_zero_approx(t_max - t_min) ? 0.0f : CLAMP((param_val - t_min) / (t_max - t_min), 0.0f, 1.0f);
					for (int k = 0; k < count; k++) {
						if (cn.weight_curve_mask & (1u << k)) {
							weights[k] = MAX(0.0f, _sample_lut(cn.weight_curve_luts[k], 128, norm_t));
						}
					}
				} else {
					if (param_val <= cn.array_floats[0]) {
						weights[0] = 1.0f;
					} else if (param_val >= cn.array_floats[count - 1]) {
						weights[count - 1] = 1.0f;
					} else {
						for (int k = 0; k < count - 1; k++) {
							const float a = cn.array_floats[k];
							const float b = cn.array_floats[k + 1];
							if (param_val >= a && param_val <= b) {
								const float span = b - a;
								const float t = Math::is_zero_approx(span) ? 0.0f : (param_val - a) / span;
								if (cn.flag0) {
									weights[k] = std::cos(t * DYNAMIC_PI * 0.5f);
									weights[k + 1] = std::sin(t * DYNAMIC_PI * 0.5f);
								} else {
									weights[k] = 1.0f - t;
									weights[k + 1] = t;
								}
								break;
							}
						}
					}
				}

				if (cn.flag0 && cn.weight_curve_mask != 0) {
					float sum_sq = 0.0f;
					for (int k = 0; k < count; k++) {
						sum_sq += weights[k] * weights[k];
					}
					if (sum_sq > 1e-8f) {
						const float inv = 1.0f / std::sqrt(sum_sq);
						for (int k = 0; k < count; k++) {
							weights[k] *= inv;
						}
					}
				}

				for (int k = 0; k < count; k++) {
					st.cached_weights[k] = weights[k];
				}
				st.weights_valid = true;

				if (!virtualized && cn.out_audio_buf >= 0) {
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					std::memset(out, 0, sizeof(AudioFrame) * p_frames);
					bool any_non_silent = false;
					for (int k = 0; k < count; k++) {
						const float w = weights[k];
						const int16_t in_buf = cn.in_audio_bufs[k];
						if (w >= silence_thr && in_buf >= 0 && !audio_buf_silent[in_buf]) {
							any_non_silent = true;
							const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
							for (int f = 0; f < p_frames; f++) {
								out[f].left += src[f].left * w;
								out[f].right += src[f].right * w;
							}
						}
					}
					audio_buf_silent[cn.out_audio_buf] = any_non_silent ? 0 : 1;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(param_val, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_BLEND_2D: {
				const int count = CLAMP(cn.int_param, 2, AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS);
				const float px = _read_scalar_as_float(cn.in_scalars[0], 0.0f);
				const float py = _read_scalar_as_float(cn.in_scalars[1], 0.0f);
				const float falloff = MAX(0.1f, cn.fparams[0]);
				float weights[AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS] = {};
				float w_sum = 0.0f;
				int exact_idx = -1;

				for (int k = 0; k < count; k++) {
					const float dx = px - cn.blend2d_points[k].x;
					const float dy = py - cn.blend2d_points[k].y;
					const float dist_sq = dx * dx + dy * dy;
					if (dist_sq < 1e-8f) {
						exact_idx = k;
						break;
					}
					weights[k] = 1.0f / std::pow(std::sqrt(dist_sq), falloff);
					w_sum += weights[k];
				}
				if (exact_idx >= 0) {
					for (int k = 0; k < count; k++) {
						weights[k] = (k == exact_idx) ? 1.0f : 0.0f;
					}
				} else if (w_sum > 1e-8f) {
					if (cn.flag0) {
						float sum_sq = 0.0f;
						for (int k = 0; k < count; k++) {
							sum_sq += weights[k] * weights[k];
						}
						const float inv = 1.0f / std::sqrt(MAX(sum_sq, 1e-8f));
						for (int k = 0; k < count; k++) {
							weights[k] *= inv;
						}
					} else {
						const float inv = 1.0f / w_sum;
						for (int k = 0; k < count; k++) {
							weights[k] *= inv;
						}
					}
				}

				for (int k = 0; k < count; k++) {
					st.cached_weights[k] = weights[k];
				}
				st.weights_valid = true;

				if (!virtualized && cn.out_audio_buf >= 0) {
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					std::memset(out, 0, sizeof(AudioFrame) * p_frames);
					bool any_non_silent = false;
					for (int k = 0; k < count; k++) {
						const float w = weights[k];
						const int16_t in_buf = cn.in_audio_bufs[k];
						if (w >= silence_thr && in_buf >= 0 && !audio_buf_silent[in_buf]) {
							any_non_silent = true;
							const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
							for (int f = 0; f < p_frames; f++) {
								out[f].left += src[f].left * w;
								out[f].right += src[f].right * w;
							}
						}
					}
					audio_buf_silent[cn.out_audio_buf] = any_non_silent ? 0 : 1;
				}
			} break;

			case AudioStreamDynamic::KIND_SWITCH: {
				const int count = CLAMP(cn.int_param, 2, AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS);
				int target_idx = 0;
				if (cn.in_scalars[0].slot >= 0) {
					if (cn.mode == AudioStreamDynamicNodeSwitch::SWITCH_STRING) {
						const uint32_t h = str_hash_slots[cn.in_scalars[0].slot];
						for (int k = 0; k < count; k++) {
							if (cn.case_hashes[k] == h && h != 0u) {
								target_idx = k;
								break;
							}
						}
					} else if (cn.mode == AudioStreamDynamicNodeSwitch::SWITCH_INT) {
						target_idx = CLAMP(int_slots[cn.in_scalars[0].slot], 0, count - 1);
					} else {
						target_idx = bool_slots[cn.in_scalars[0].slot] ? 1 : 0;
					}
				}

				if (first_block) {
					st.switch_active = target_idx;
					st.switch_prev = target_idx;
					st.switch_xfade = 1.0f;
				} else if (target_idx != st.switch_active) {
					st.switch_prev = st.switch_active;
					st.switch_active = target_idx;
					st.switch_xfade = (cn.fparams[0] <= 0.1f) ? 1.0f : 0.0f;
				}

				const float xfade_step = (cn.fparams[0] > 0.1f) ? (1.0f / ((cn.fparams[0] * 0.001f) * sample_rate)) : 1.0f;
				const float end_t = MIN(1.0f, st.switch_xfade + xfade_step * (float)p_frames);
				for (int k = 0; k < count; k++) {
					st.cached_weights[k] = 0.0f;
				}
				if (st.switch_xfade >= 1.0f || st.switch_prev == st.switch_active) {
					st.cached_weights[st.switch_active] = 1.0f;
				} else {
					st.cached_weights[st.switch_active] = MAX(st.switch_xfade, end_t);
					st.cached_weights[st.switch_prev] = MAX(1.0f - st.switch_xfade, 1.0f - end_t);
				}
				st.weights_valid = true;

				if (!virtualized && cn.out_audio_buf >= 0) {
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					const int16_t cur_buf = cn.in_audio_bufs[st.switch_active];
					const int16_t prev_buf = cn.in_audio_bufs[st.switch_prev];
					const bool cur_valid = (cur_buf >= 0 && !audio_buf_silent[cur_buf]);
					const bool prev_valid = (prev_buf >= 0 && !audio_buf_silent[prev_buf]);

					if (st.switch_xfade >= 1.0f || st.switch_prev == st.switch_active) {
						if (cur_valid) {
							std::memcpy(out, audio_buffers.ptr() + cur_buf * BLOCK_SIZE, sizeof(AudioFrame) * p_frames);
							audio_buf_silent[cn.out_audio_buf] = 0;
						} else {
							std::memset(out, 0, sizeof(AudioFrame) * p_frames);
							audio_buf_silent[cn.out_audio_buf] = 1;
						}
					} else {
						const AudioFrame *src_cur = cur_valid ? (audio_buffers.ptr() + cur_buf * BLOCK_SIZE) : nullptr;
						const AudioFrame *src_prev = prev_valid ? (audio_buffers.ptr() + prev_buf * BLOCK_SIZE) : nullptr;
						for (int f = 0; f < p_frames; f++) {
							const float w = st.switch_xfade;
							const AudioFrame a = src_prev ? src_prev[f] : AudioFrame(0.0f, 0.0f);
							const AudioFrame b = src_cur ? src_cur[f] : AudioFrame(0.0f, 0.0f);
							out[f].left = a.left * (1.0f - w) + b.left * w;
							out[f].right = a.right * (1.0f - w) + b.right * w;
							st.switch_xfade = MIN(1.0f, st.switch_xfade + xfade_step);
						}
						audio_buf_silent[cn.out_audio_buf] = (cur_valid || prev_valid) ? 0 : 1;
					}
				} else {
					st.switch_xfade = end_t;
				}
			} break;

			case AudioStreamDynamic::KIND_MIXER: {
				const int count = CLAMP(cn.int_param, 2, AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS);
				if (!virtualized && cn.out_audio_buf >= 0) {
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					std::memset(out, 0, sizeof(AudioFrame) * p_frames);
					bool any_non_silent = false;
					for (int k = 0; k < count; k++) {
						const float g = MAX(0.0f, cn.array_floats[k]);
						const int16_t in_buf = cn.in_audio_bufs[k];
						if (g >= silence_thr && in_buf >= 0 && !audio_buf_silent[in_buf]) {
							any_non_silent = true;
							const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
							for (int f = 0; f < p_frames; f++) {
								out[f].left += src[f].left * g;
								out[f].right += src[f].right * g;
							}
						}
					}
					audio_buf_silent[cn.out_audio_buf] = any_non_silent ? 0 : 1;
				}
			} break;

			case AudioStreamDynamic::KIND_BIQUAD_FILTER: {
				const int16_t in_buf = cn.in_audio_bufs[0];
				if (!virtualized && cn.out_audio_buf >= 0 && in_buf >= 0 && !audio_buf_silent[in_buf]) {
					const float cutoff = CLAMP(_read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]), 20.0f, sample_rate * 0.45f);
					const float q = CLAMP(_read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]), 0.1f, 24.0f);
					if (cn.mode != st.bq_last_mode || std::abs(cutoff - st.bq_last_cutoff) > 0.5f || std::abs(q - st.bq_last_q) > 0.005f) {
						st.bq_last_mode = cn.mode;
						st.bq_last_cutoff = cutoff;
						st.bq_last_q = q;
						const float w0 = DYNAMIC_TAU * (cutoff / sample_rate);
						const float cos_w0 = std::cos(w0);
						const float sin_w0 = std::sin(w0);
						const float alpha = sin_w0 / (2.0f * q);
						const float inv_a0 = 1.0f / (1.0f + alpha);
						if (cn.mode == AudioStreamDynamicNodeBiquadFilter::FILTER_LOWPASS) {
							st.bq_b0 = (1.0f - cos_w0) * 0.5f * inv_a0;
							st.bq_b1 = (1.0f - cos_w0) * inv_a0;
							st.bq_b2 = st.bq_b0;
						} else if (cn.mode == AudioStreamDynamicNodeBiquadFilter::FILTER_HIGHPASS) {
							st.bq_b0 = (1.0f + cos_w0) * 0.5f * inv_a0;
							st.bq_b1 = -(1.0f + cos_w0) * inv_a0;
							st.bq_b2 = st.bq_b0;
						} else {
							st.bq_b0 = alpha * inv_a0;
							st.bq_b1 = 0.0f;
							st.bq_b2 = -alpha * inv_a0;
						}
						st.bq_a1 = (-2.0f * cos_w0) * inv_a0;
						st.bq_a2 = (1.0f - alpha) * inv_a0;
					}
					const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					float peak_sq = 0.0f;
					for (int f = 0; f < p_frames; f++) {
						const float xl = src[f].left;
						const float yl = st.bq_b0 * xl + st.bq_z1_l;
						st.bq_z1_l = st.bq_b1 * xl - st.bq_a1 * yl + st.bq_z2_l;
						st.bq_z2_l = st.bq_b2 * xl - st.bq_a2 * yl;

						const float xr = src[f].right;
						const float yr = st.bq_b0 * xr + st.bq_z1_r;
						st.bq_z1_r = st.bq_b1 * xr - st.bq_a1 * yr + st.bq_z2_r;
						st.bq_z2_r = st.bq_b2 * xr - st.bq_a2 * yr;

						out[f] = AudioFrame(yl, yr);
						peak_sq = MAX(peak_sq, yl * yl + yr * yr);
					}
					if (std::abs(st.bq_z1_l) < 1e-20f) st.bq_z1_l = 0.0f;
					if (std::abs(st.bq_z2_l) < 1e-20f) st.bq_z2_l = 0.0f;
					if (std::abs(st.bq_z1_r) < 1e-20f) st.bq_z1_r = 0.0f;
					if (std::abs(st.bq_z2_r) < 1e-20f) st.bq_z2_r = 0.0f;
					audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq * 0.5f), std::memory_order_relaxed);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_DISTORTION: {
				const int16_t in_buf = cn.in_audio_bufs[0];
				if (!virtualized && cn.out_audio_buf >= 0 && in_buf >= 0 && !audio_buf_silent[in_buf]) {
					const float drive = CLAMP(_read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]), 0.0f, 10.0f);
					const float mix_v = CLAMP(_read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]), 0.0f, 1.0f);
					const float out_g = cn.fparams[2];
					const float pre_lin = (float)Math::db_to_linear(cn.fparams[3]);
					const float tone_hz = cn.fparams[4];
					const bool auto_g = cn.flag0;

					const bool use_tone = (tone_hz < 19500.0f);
					const float lp_a = use_tone ? (1.0f - std::exp(-DYNAMIC_TAU * CLAMP(tone_hz, 200.0f, sample_rate * 0.45f) / sample_rate)) : 1.0f;

					const float d_norm = CLAMP(drive, 0.0f, 1.0f);
					const float target_bits = CLAMP(cn.fparams[5], 1.0f, 16.0f);
					const float target_hz = CLAMP(cn.fparams[6], 500.0f, sample_rate);
					const float eff_bits = Math::lerp(16.0f, target_bits, std::sqrt(d_norm));
					const bool do_quant = (eff_bits < 15.95f);
					const float crush_levels = std::pow(2.0f, eff_bits - 1.0f);
					const float inv_crush = 1.0f / MAX(1.0f, crush_levels);
					const float eff_rate = (target_hz >= sample_rate * 0.99f) ? sample_rate : (sample_rate * std::pow(target_hz / sample_rate, d_norm));
					const float hold_inc = CLAMP(eff_rate / sample_rate, 0.001f, 1.0f);

					// Precompute mode gain & loudness compensation so distortion adds harmonics
					// instead of just acting as a volume boost on quiet game SFX.
					float mode_g = 1.0f;
					float comp = 1.0f;
					float clip_thresh = 1.0f;
					float ws_k = 0.0f;
					switch (cn.mode) {
						case AudioStreamDynamicNodeDistortion::DRIVE_TANH:
							mode_g = 1.0f + drive * drive * 40.0f;
							comp = auto_g ? (0.5f / MAX(0.5f, std::tanh(0.5f * mode_g))) : 1.0f;
							break;
						case AudioStreamDynamicNodeDistortion::DRIVE_ATAN:
							mode_g = 1.0f + drive * drive * 60.0f;
							comp = auto_g ? (0.55f / MAX(0.55f, (2.0f / DYNAMIC_PI) * std::atan(0.55f * mode_g))) : 1.0f;
							break;
						case AudioStreamDynamicNodeDistortion::DRIVE_HARD_CLIP:
							clip_thresh = CLAMP(1.0f - d_norm * 0.92f, 0.04f, 1.0f);
							mode_g = 1.0f + drive * drive * 24.0f;
							comp = auto_g ? Math::lerp(1.0f, 0.55f, CLAMP(drive * 2.0f, 0.0f, 1.0f)) : 1.0f;
							break;
						case AudioStreamDynamicNodeDistortion::DRIVE_FOLD:
							mode_g = 1.0f + drive * drive * 24.0f;
							comp = auto_g ? (0.6f / MAX(0.6f, MIN(1.0f, 0.6f * mode_g))) : 1.0f;
							break;
						case AudioStreamDynamicNodeDistortion::DRIVE_OVERDRIVE:
							mode_g = 1.0f + drive * drive * 32.0f;
							comp = auto_g ? (0.52f / MAX(0.52f, std::tanh(0.52f * mode_g))) : 1.0f;
							break;
						case AudioStreamDynamicNodeDistortion::DRIVE_WAVESHAPE: {
							const float dw = CLAMP(drive, 0.0f, 0.99f);
							mode_g = 1.0f + drive * drive * 12.0f;
							ws_k = (2.0f * dw) / (1.0f - dw);
							const float ref_in = 0.55f * mode_g;
							const float ref_out = ((1.0f + ws_k) * ref_in) / (1.0f + ws_k * ref_in);
							comp = auto_g ? (0.55f / MAX(0.55f, ref_out)) : 1.0f;
						} break;
						default:
							break;
					}

					const float asym = CLAMP(drive, 0.0f, 1.0f);
					const float neg_scale = 1.0f + 0.45f * asym;
					const float neg_bias = 0.12f * asym;
					const float tanh_bias = std::tanh(neg_bias);
					auto shape_sample = [&](float x) -> float {
						switch (cn.mode) {
							case AudioStreamDynamicNodeDistortion::DRIVE_TANH:
								return std::tanh(x * mode_g) * comp;
							case AudioStreamDynamicNodeDistortion::DRIVE_ATAN:
								return (2.0f / DYNAMIC_PI) * std::atan(x * mode_g) * comp;
							case AudioStreamDynamicNodeDistortion::DRIVE_HARD_CLIP:
								return (CLAMP(x * mode_g, -clip_thresh, clip_thresh) / clip_thresh) * comp;
							case AudioStreamDynamicNodeDistortion::DRIVE_FOLD:
								return std::sin(x * mode_g * (DYNAMIC_PI * 0.5f)) * comp;
							case AudioStreamDynamicNodeDistortion::DRIVE_OVERDRIVE: {
								const float d = x * mode_g;
								const float y = (d >= 0.0f) ? std::tanh(d) : (std::tanh(d * neg_scale + neg_bias) - tanh_bias);
								return y * comp;
							}
							case AudioStreamDynamicNodeDistortion::DRIVE_WAVESHAPE: {
								const float d = x * mode_g;
								return (((1.0f + ws_k) * d) / (1.0f + ws_k * std::abs(d))) * comp;
							}
							default:
								return std::tanh(x * mode_g) * comp;
						}
					};

					const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					float peak_sq = 0.0f;

					for (int f = 0; f < p_frames; f++) {
						const float dry_l = src[f].left;
						const float dry_r = src[f].right;
						float wl = 0.0f;
						float wr = 0.0f;
						if (cn.mode == AudioStreamDynamicNodeDistortion::DRIVE_BITCRUSH) {
							if (d_norm <= 0.0001f) {
								wl = dry_l * pre_lin;
								wr = dry_r * pre_lin;
							} else {
								auto quantize_sample = [&](float v) -> float {
									return do_quant ? (std::round(v * crush_levels) * inv_crush) : v;
								};
								if (hold_inc >= 0.999f) {
									wl = quantize_sample(dry_l * pre_lin);
									wr = quantize_sample(dry_r * pre_lin);
								} else {
									st.dist_hold_phase += hold_inc;
									if (st.dist_hold_phase >= 1.0f) {
										st.dist_hold_phase -= std::floor(st.dist_hold_phase);
										st.dist_hold_l = quantize_sample(dry_l * pre_lin);
										st.dist_hold_r = quantize_sample(dry_r * pre_lin);
									}
									wl = st.dist_hold_l;
									wr = st.dist_hold_r;
								}
							}
						} else {
							wl = shape_sample(dry_l * pre_lin);
							wr = shape_sample(dry_r * pre_lin);
						}

						if (use_tone) {
							st.dist_tone_l += (wl - st.dist_tone_l) * lp_a;
							st.dist_tone_r += (wr - st.dist_tone_r) * lp_a;
							wl = st.dist_tone_l;
							wr = st.dist_tone_r;
						}

						const float ol = (dry_l * (1.0f - mix_v) + wl * mix_v) * out_g;
						const float or_ = (dry_r * (1.0f - mix_v) + wr * mix_v) * out_g;
						out[f] = AudioFrame(ol, or_);
						peak_sq = MAX(peak_sq, ol * ol + or_ * or_);
					}

					if (std::abs(st.dist_tone_l) < 1e-20f) st.dist_tone_l = 0.0f;
					if (std::abs(st.dist_tone_r) < 1e-20f) st.dist_tone_r = 0.0f;
					audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq * 0.5f), std::memory_order_relaxed);
						telemetry.node_scalar_val[exec_idx].store(drive, std::memory_order_relaxed);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_EQUALIZER: {
				const int16_t in_buf = cn.in_audio_bufs[0];
				const int bc = CLAMP(cn.int_param, 2, AudioStreamDynamic::CompiledNode::MAX_EQ_BANDS);
				if (!virtualized && cn.out_audio_buf >= 0 && in_buf >= 0 && !audio_buf_silent[in_buf] && cn.eq_pool_offset >= 0 && (uint32_t)(cn.eq_pool_offset + bc) <= eq_pool.size()) {
					const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					const float mix_v = CLAMP(cn.fparams[0], 0.0f, 1.0f);
					const float out_g = cn.fparams[1];

					std::memcpy(out, src, sizeof(AudioFrame) * p_frames);

					for (int b = 0; b < bc; b++) {
						EqBandState &es = eq_pool[cn.eq_pool_offset + b];
						const float gain_db = CLAMP(_read_scalar_as_float(cn.in_scalars[b], cn.eq_gains_db[b]), -24.0f, 24.0f);
						if (std::abs(gain_db - es.last_gain_db) > 0.02f) {
							es.last_gain_db = gain_db;
							if (std::abs(gain_db) < 0.05f) {
								es.bypass = true;
								es.b0 = 1.0f;
								es.b1 = 0.0f;
								es.b2 = 0.0f;
								es.a1 = 0.0f;
								es.a2 = 0.0f;
							} else {
								es.bypass = false;
								const float freq = CLAMP(cn.eq_freqs[b], 20.0f, sample_rate * 0.45f);
								const float q = MAX(0.25f, cn.eq_q[b]);
								const float A = std::pow(10.0f, gain_db / 40.0f);
								const float w0 = DYNAMIC_TAU * (freq / sample_rate);
								const float cos_w0 = std::cos(w0);
								const float sin_w0 = std::sin(w0);
								const float alpha = sin_w0 / (2.0f * q);

								float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a0 = 1.0f, a1 = 0.0f, a2 = 0.0f;
								if (b == 0) {
									// Low Shelf (RBJ)
									const float two_sqA_a = 2.0f * std::sqrt(A) * alpha;
									b0 = A * ((A + 1.0f) - (A - 1.0f) * cos_w0 + two_sqA_a);
									b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cos_w0);
									b2 = A * ((A + 1.0f) - (A - 1.0f) * cos_w0 - two_sqA_a);
									a0 = (A + 1.0f) + (A - 1.0f) * cos_w0 + two_sqA_a;
									a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cos_w0);
									a2 = (A + 1.0f) + (A - 1.0f) * cos_w0 - two_sqA_a;
								} else if (b == bc - 1) {
									// High Shelf (RBJ)
									const float two_sqA_a = 2.0f * std::sqrt(A) * alpha;
									b0 = A * ((A + 1.0f) + (A - 1.0f) * cos_w0 + two_sqA_a);
									b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cos_w0);
									b2 = A * ((A + 1.0f) + (A - 1.0f) * cos_w0 - two_sqA_a);
									a0 = (A + 1.0f) - (A - 1.0f) * cos_w0 + two_sqA_a;
									a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cos_w0);
									a2 = (A + 1.0f) - (A - 1.0f) * cos_w0 - two_sqA_a;
								} else {
									// Peaking EQ (RBJ)
									b0 = 1.0f + alpha * A;
									b1 = -2.0f * cos_w0;
									b2 = 1.0f - alpha * A;
									a0 = 1.0f + alpha / A;
									a1 = -2.0f * cos_w0;
									a2 = 1.0f - alpha / A;
								}
								const float inv_a0 = 1.0f / MAX(1e-6f, std::abs(a0)) * (a0 < 0.0f ? -1.0f : 1.0f);
								es.b0 = b0 * inv_a0;
								es.b1 = b1 * inv_a0;
								es.b2 = b2 * inv_a0;
								es.a1 = a1 * inv_a0;
								es.a2 = a2 * inv_a0;
							}
						}

						if (!es.bypass) {
							for (int f = 0; f < p_frames; f++) {
								const float xl = out[f].left;
								const float yl = es.b0 * xl + es.z1_l;
								es.z1_l = es.b1 * xl - es.a1 * yl + es.z2_l;
								es.z2_l = es.b2 * xl - es.a2 * yl;

								const float xr = out[f].right;
								const float yr = es.b0 * xr + es.z1_r;
								es.z1_r = es.b1 * xr - es.a1 * yr + es.z2_r;
								es.z2_r = es.b2 * xr - es.a2 * yr;

								out[f].left = yl;
								out[f].right = yr;
							}
							if (std::abs(es.z1_l) < 1e-20f) es.z1_l = 0.0f;
							if (std::abs(es.z2_l) < 1e-20f) es.z2_l = 0.0f;
							if (std::abs(es.z1_r) < 1e-20f) es.z1_r = 0.0f;
							if (std::abs(es.z2_r) < 1e-20f) es.z2_r = 0.0f;
						}
					}

					float peak_sq = 0.0f;
					for (int f = 0; f < p_frames; f++) {
						const float ol = (src[f].left * (1.0f - mix_v) + out[f].left * mix_v) * out_g;
						const float or_ = (src[f].right * (1.0f - mix_v) + out[f].right * mix_v) * out_g;
						out[f] = AudioFrame(ol, or_);
						peak_sq = MAX(peak_sq, ol * ol + or_ * or_);
					}
					audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq * 0.5f), std::memory_order_relaxed);
					}
				} else if (cn.out_audio_buf >= 0) {
					audio_buf_silent[cn.out_audio_buf] = 1;
				}
			} break;

			case AudioStreamDynamic::KIND_FLOAT_CONSTANT: {
				const float v = cn.fparams[0];
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = v;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(v, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_MATH: {
				const float a = _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]);
				const float b = _read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]);
				float res = 0.0f;
				switch (cn.mode) {
					case AudioStreamDynamicNodeMath::OP_ADD:
						res = a + b;
						break;
					case AudioStreamDynamicNodeMath::OP_SUBTRACT:
						res = a - b;
						break;
					case AudioStreamDynamicNodeMath::OP_MULTIPLY:
						res = a * b;
						break;
					case AudioStreamDynamicNodeMath::OP_DIVIDE:
						res = (std::abs(b) > 1e-6f) ? (a / b) : 0.0f;
						break;
					case AudioStreamDynamicNodeMath::OP_POWER:
						res = (a < 0.0f && b != std::floor(b)) ? 0.0f : std::pow(a, b);
						break;
					case AudioStreamDynamicNodeMath::OP_MODULO:
						res = (std::abs(b) > 1e-6f) ? std::fmod(a, b) : 0.0f;
						break;
					case AudioStreamDynamicNodeMath::OP_MIN:
						res = MIN(a, b);
						break;
					case AudioStreamDynamicNodeMath::OP_MAX:
						res = MAX(a, b);
						break;
				}
				if (!std::isfinite(res)) {
					res = 0.0f;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = res;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_MATH_FUNC: {
				const float x = _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]);
				float res = 0.0f;
				switch (cn.mode) {
					case AudioStreamDynamicNodeMathFunc::FUNC_ABS:
						res = std::abs(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_NEGATE:
						res = -x;
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_ONE_MINUS:
						res = 1.0f - x;
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_SQRT:
						res = std::sqrt(MAX(0.0f, x));
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_SQUARE:
						res = x * x;
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_SIN:
						res = std::sin(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_COS:
						res = std::cos(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_FLOOR:
						res = std::floor(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_CEIL:
						res = std::ceil(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_ROUND:
						res = std::round(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_FRACT:
						res = x - std::floor(x);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_SIGN:
						res = (x > 0.0f) ? 1.0f : ((x < 0.0f) ? -1.0f : 0.0f);
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_EXP:
						res = std::exp(CLAMP(x, -40.0f, 40.0f));
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_LOG:
						res = std::log(MAX(1e-6f, x));
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_DB_TO_LINEAR:
						res = (float)Math::db_to_linear(CLAMP(x, -120.0f, 40.0f));
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_LINEAR_TO_DB:
						res = (float)Math::linear_to_db(MAX(1e-6f, x));
						break;
					case AudioStreamDynamicNodeMathFunc::FUNC_SEMITONES_TO_PITCH:
						res = std::pow(2.0f, CLAMP(x, -60.0f, 60.0f) / 12.0f);
						break;
				}
				if (!std::isfinite(res)) {
					res = 0.0f;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = res;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_CLAMP: {
				const float v = _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]);
				const float m0 = _read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]);
				const float m1 = _read_scalar_as_float(cn.in_scalars[2], cn.fparams[2]);
				const float lo = MIN(m0, m1);
				const float hi = MAX(m0, m1);
				float res = CLAMP(v, lo, hi);
				if (!std::isfinite(res)) {
					res = 0.0f;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = res;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_LERP: {
				const float a = _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]);
				const float b = _read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]);
				const float t = _read_scalar_as_float(cn.in_scalars[2], cn.fparams[2]);
				float res = 0.0f;
				if (cn.mode == AudioStreamDynamicNodeLerp::MODE_LERP) {
					const float t_eff = cn.flag0 ? CLAMP(t, 0.0f, 1.0f) : t;
					res = a + (b - a) * t_eff;
				} else if (cn.mode == AudioStreamDynamicNodeLerp::MODE_INVERSE_LERP) {
					const float denom = b - a;
					res = Math::is_zero_approx(denom) ? 0.0f : (t - a) / denom;
					if (cn.flag0) {
						res = CLAMP(res, 0.0f, 1.0f);
					}
				} else {
					const float denom = b - a;
					const float u = Math::is_zero_approx(denom) ? (t >= b ? 1.0f : 0.0f) : CLAMP((t - a) / denom, 0.0f, 1.0f);
					res = u * u * (3.0f - 2.0f * u);
				}
				if (!std::isfinite(res)) {
					res = 0.0f;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = res;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_COMPARE: {
				const float a = _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]);
				const float b = _read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]);
				bool res = false;
				switch (cn.mode) {
					case AudioStreamDynamicNodeCompare::CMP_GREATER:
						res = a > b;
						break;
					case AudioStreamDynamicNodeCompare::CMP_GREATER_EQUAL:
						res = a >= b;
						break;
					case AudioStreamDynamicNodeCompare::CMP_LESS:
						res = a < b;
						break;
					case AudioStreamDynamicNodeCompare::CMP_LESS_EQUAL:
						res = a <= b;
						break;
					case AudioStreamDynamicNodeCompare::CMP_EQUAL:
						res = Math::is_equal_approx(a, b);
						break;
					case AudioStreamDynamicNodeCompare::CMP_NOT_EQUAL:
						res = !Math::is_equal_approx(a, b);
						break;
				}
				if (cn.out_bool_slot >= 0) {
					bool_slots[cn.out_bool_slot] = res ? 1 : 0;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res ? 1.0f : 0.0f, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_SELECT: {
				const bool cond = (cn.in_scalars[0].slot >= 0) ? (_read_scalar_as_float(cn.in_scalars[0], cn.flag0 ? 1.0f : 0.0f) >= 0.5f) : cn.flag0;
				const float v_true = _read_scalar_as_float(cn.in_scalars[1], cn.fparams[0]);
				const float v_false = _read_scalar_as_float(cn.in_scalars[2], cn.fparams[1]);
				float res = cond ? v_true : v_false;
				if (!std::isfinite(res)) {
					res = 0.0f;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = res;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_GAIN: {
				const int16_t in_buf = cn.in_audio_bufs[0];
				const float g = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				if (!virtualized && cn.out_audio_buf >= 0 && in_buf >= 0 && !audio_buf_silent[in_buf] && g >= silence_thr) {
					const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;
					float peak_sq = 0.0f;
					for (int f = 0; f < p_frames; f++) {
						const float l = src[f].left * g;
						const float r = src[f].right * g;
						out[f] = AudioFrame(l, r);
						peak_sq = MAX(peak_sq, l * l + r * r);
					}
					audio_buf_silent[cn.out_audio_buf] = (peak_sq < 1e-10f) ? 1 : 0;
					if (exec_idx < MAX_TELEMETRY_NODES) {
						telemetry.node_audio_rms[exec_idx].store(std::sqrt(peak_sq * 0.5f), std::memory_order_relaxed);
					}
				} else if (cn.out_audio_buf >= 0) {
					audio_buf_silent[cn.out_audio_buf] = 1;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(g, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_REMAP: {
				const float val = _read_scalar_as_float(cn.in_scalars[0], 0.0f);
				const float in_min = _read_scalar_as_float(cn.in_scalars[1], cn.fparams[0]);
				const float in_max = _read_scalar_as_float(cn.in_scalars[2], cn.fparams[1]);
				const float out_min = _read_scalar_as_float(cn.in_scalars[3], cn.fparams[2]);
				const float out_max = _read_scalar_as_float(cn.in_scalars[4], cn.fparams[3]);
				const float denom = in_max - in_min;
				float t = (Math::abs(denom) < 1e-6f) ? (val >= in_max ? 1.0f : 0.0f) : ((val - in_min) / denom);
				if (cn.flag0) {
					t = CLAMP(t, 0.0f, 1.0f);
				}
				float res = out_min + (out_max - out_min) * t;
				if (!std::isfinite(res)) {
					res = 0.0f;
				}
				if (cn.out_float_slot >= 0) {
					float_slots[cn.out_float_slot] = res;
				}
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_scalar_val[exec_idx].store(res, std::memory_order_relaxed);
				}
			} break;

			case AudioStreamDynamic::KIND_OUTPUT: {
				const float out_gain = MAX(0.0f, _read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]));
				const int16_t in_buf = cn.in_audio_bufs[0];
				float pk_l = 0.0f;
				float pk_r = 0.0f;
				if (in_buf >= 0 && !audio_buf_silent[in_buf] && out_gain > 0.0f) {
					const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
					for (int f = 0; f < p_frames; f++) {
						const float l = src[f].left * out_gain;
						const float r = src[f].right * out_gain;
						p_out[f] = AudioFrame(l, r);
						pk_l = MAX(pk_l, std::abs(l));
						pk_r = MAX(pk_r, std::abs(r));
					}
				} else {
					std::memset(p_out, 0, sizeof(AudioFrame) * p_frames);
				}
				telemetry.peak_l.store(pk_l, std::memory_order_relaxed);
				telemetry.peak_r.store(pk_r, std::memory_order_relaxed);
				if (exec_idx < MAX_TELEMETRY_NODES) {
					telemetry.node_audio_rms[exec_idx].store(MAX(pk_l, pk_r), std::memory_order_relaxed);
				}
			} break;
		}
	}

	first_block = false;
	if (patch->auto_stop_when_silent && patch->has_finite_voice_nodes && !any_voice_alive) {
		active = false;
	}
}

void AudioStreamPlaybackDynamic::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_parameter", "name", "value"), &AudioStreamPlaybackDynamic::set_parameter);
	ClassDB::bind_method(D_METHOD("get_parameter", "name"), &AudioStreamPlaybackDynamic::get_parameter);
	ClassDB::bind_method(D_METHOD("trigger", "name"), &AudioStreamPlaybackDynamic::trigger);
	ClassDB::bind_method(D_METHOD("get_peak_left"), &AudioStreamPlaybackDynamic::get_peak_left);
	ClassDB::bind_method(D_METHOD("get_peak_right"), &AudioStreamPlaybackDynamic::get_peak_right);
	ClassDB::bind_method(D_METHOD("get_node_activity", "node_id"), &AudioStreamPlaybackDynamic::get_node_activity);
	ClassDB::bind_method(D_METHOD("get_node_effective_gain", "node_id"), &AudioStreamPlaybackDynamic::get_node_effective_gain);
	ClassDB::bind_method(D_METHOD("get_node_trigger_count", "node_id"), &AudioStreamPlaybackDynamic::get_node_trigger_count);
	ClassDB::bind_method(D_METHOD("get_node_scalar_value", "node_id"), &AudioStreamPlaybackDynamic::get_node_scalar_value);
	ClassDB::bind_method(D_METHOD("get_node_active_voices", "node_id"), &AudioStreamPlaybackDynamic::get_node_active_voices);
}

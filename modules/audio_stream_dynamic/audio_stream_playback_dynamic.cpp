#include "audio_stream_playback_dynamic.h"

#include "core/object/class_db.h"
#include "servers/audio/audio_server.h"

#include <cmath>
#include <cstring>

static constexpr float DYNAMIC_PI = 3.14159265358979323846f;
static constexpr float DYNAMIC_TAU = 6.28318530717958647692f;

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

void AudioStreamPlaybackDynamic::_sample_asset_frame(const DynamicPcmAsset *p_asset, double p_pos, bool p_cubic, float &r_l, float &r_r) {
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

	if (!p_cubic || fc < 4) {
		const int64_t idx2 = MIN(idx1 + 1, (int64_t)fc - 1);
		const float l1 = data[idx1 * 2 + 0];
		const float r1 = data[idx1 * 2 + 1];
		const float l2 = data[idx2 * 2 + 0];
		const float r2 = data[idx2 * 2 + 1];
		r_l = l1 + (l2 - l1) * t;
		r_r = r1 + (r2 - r1) * t;
		return;
	}

	const int64_t idx0 = MAX(idx1 - 1, (int64_t)0);
	const int64_t idx2 = MIN(idx1 + 1, (int64_t)fc - 1);
	const int64_t idx3 = MIN(idx1 + 2, (int64_t)fc - 1);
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

void AudioStreamPlaybackDynamic::setup(const Ref<AudioStreamDynamic::CompiledPatch> &p_patch) {
	patch = p_patch;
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

	audio_buffers.resize(MAX(1, patch->num_audio_bufs) * BLOCK_SIZE);
	audio_buf_silent.resize(MAX(1, patch->num_audio_bufs));
	float_slots.resize(MAX(1, patch->num_float_slots));
	int_slots.resize(MAX(1, patch->num_int_slots));
	bool_slots.resize(MAX(1, patch->num_bool_slots));
	str_hash_slots.resize(MAX(1, patch->num_str_slots));
	trigger_slots.resize(MAX(1, patch->num_trigger_slots));
	node_effective_gain.resize(MAX(1, (int)patch->nodes.size()));
	node_states.resize(MAX(1, (int)patch->nodes.size()));
	voice_pool.resize(MAX(1, patch->num_voice_slots));
	dying_pool.resize(MAX(1, patch->num_voice_slots));

	_reset_runtime_state();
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
	slot.pos = MAX(0.0, start_sec) * (double)asset->sample_rate;
	const bool looping = (p_cn.kind != AudioStreamDynamic::KIND_SEQUENCE_CONTAINER) && p_cn.flag0;
	if (looping) {
		slot.pos = Math::fposmod(slot.pos, (double)asset->frame_count);
	}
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
			if (!out) {
				slot.pos += step * (double)seg_len;
				if (looping) {
					slot.pos = Math::fposmod(slot.pos, (double)asset->frame_count);
				} else if (slot.pos >= (double)asset->frame_count) {
					slot.active = false;
					finished_trigs.push((uint16_t)(seg_end - 1));
				}
			} else {
				float slot_sq = 0.0f;
				int rendered = 0;
				for (int f = seg_start; f < seg_end; f++) {
					if (slot.pos >= (double)asset->frame_count) {
						if (looping) {
							slot.pos = Math::fposmod(slot.pos, (double)asset->frame_count);
						} else {
							slot.active = false;
							finished_trigs.push((uint16_t)f);
							break;
						}
					}
					float l = 0.0f, r = 0.0f;
					_sample_asset_frame(asset, slot.pos, cubic, l, r);
					l *= total_g;
					r *= total_g;
					out[f].left += l;
					out[f].right += r;
					const float sq = l * l + r * r;
					slot_sq += sq;
					peak_sq = MAX(peak_sq, out[f].left * out[f].left + out[f].right * out[f].right);
					rendered++;
					slot.pos += step;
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
			if (!out) {
				dslot.pos += step * (double)seg_len;
				dslot.fade_samples_left -= seg_len;
				if (dslot.fade_samples_left <= 0 || (!looping && dslot.pos >= (double)asset->frame_count)) {
					dslot.active = false;
				}
			} else {
				const float inv_total = 1.0f / (float)MAX(1, dslot.fade_samples_total);
				for (int f = seg_start; f < seg_end; f++) {
					if (dslot.fade_samples_left <= 0) {
						dslot.active = false;
						break;
					}
					if (dslot.pos >= (double)asset->frame_count) {
						if (looping) {
							dslot.pos = Math::fposmod(dslot.pos, (double)asset->frame_count);
						} else {
							dslot.active = false;
							break;
						}
					}
					const float fg = (float)dslot.fade_samples_left * inv_total;
					float l = 0.0f, r = 0.0f;
					_sample_asset_frame(asset, dslot.pos, cubic, l, r);
					out[f].left += l * total_g * fg;
					out[f].right += r * total_g * fg;
					peak_sq = MAX(peak_sq, out[f].left * out[f].left + out[f].right * out[f].right);
					dslot.pos += step;
					dslot.fade_samples_left--;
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

void AudioStreamPlaybackDynamic::start(double p_from_pos) {
	AudioServer *as = AudioServer::get_singleton();
	sample_rate = as ? MAX(8000.0f, as->get_mix_rate()) : 48000.0f;

	_reset_runtime_state();
	playback_position = MAX(0.0, p_from_pos);
	first_block = true;
	active = true;

	if (patch.is_null()) {
		active = false;
		return;
	}

	// Arm play_on_start nodes and optional seek offset.
	for (uint32_t i = 0; i < patch->nodes.size(); i++) {
		const auto &cn = patch->nodes[i];
		NodeRuntimeState &st = node_states[i];

		switch (cn.kind) {
			case AudioStreamDynamic::KIND_WAVE_PLAYER: {
				if (cn.flag1) {
					_spawn_poly_voice(cn, st, 0, playback_position);
				}
			} break;

			case AudioStreamDynamic::KIND_RANDOM_CONTAINER: {
				if (cn.flag1 && !cn.assets.is_empty()) {
					int chosen = _pick_random_clip(cn, st);
					if (chosen >= 0) {
						st.active_clip = chosen;
						_spawn_poly_voice(cn, st, chosen, playback_position);
					}
				}
			} break;

			case AudioStreamDynamic::KIND_SEQUENCE_CONTAINER: {
				if (cn.flag1 && !cn.assets.is_empty()) {
					st.active_clip = 0;
					st.seq_dir = 1;
					st.seq_has_started = true;
					_spawn_poly_voice(cn, st, 0, playback_position);
				}
			} break;

			case AudioStreamDynamic::KIND_STITCH_PLAYER: {
				if (cn.flag1) {
					if (cn.assets.size() >= 1 && cn.assets[0].is_valid() && !cn.assets[0]->is_empty()) {
						st.stitch_stage = 1;
						st.phase = playback_position * (double)cn.assets[0]->sample_rate;
						st.playing = true;
					} else if (cn.assets.size() >= 2 && cn.assets[1].is_valid() && !cn.assets[1]->is_empty()) {
						st.stitch_stage = 2;
						st.phase = Math::fposmod(playback_position * (double)cn.assets[1]->sample_rate, (double)cn.assets[1]->frame_count);
						st.playing = true;
					} else if (cn.assets.size() >= 3 && cn.assets[2].is_valid() && !cn.assets[2]->is_empty()) {
						st.stitch_stage = 3;
						st.phase = playback_position * (double)cn.assets[2]->sample_rate;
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
	if (patch.is_null()) {
		return;
	}
	const uint16_t *idx_ptr = patch->param_lookup.getptr(p_name);
	if (!idx_ptr) {
		return;
	}
	const uint16_t idx = *idx_ptr;
	const auto &cp = patch->params[idx];

	ParamCommand cmd;
	cmd.param_idx = idx;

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
	if (patch.is_null()) {
		return Variant();
	}
	const uint16_t *idx_ptr = patch->param_lookup.getptr(p_name);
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
	if (patch.is_null()) {
		return;
	}
	const uint16_t *idx_ptr = patch->param_lookup.getptr(p_name);
	if (!idx_ptr) {
		return;
	}
	ParamCommand cmd;
	cmd.param_idx = *idx_ptr;
	cmd.kind = CMD_TRIGGER;
	cmd_ring.push(cmd);
}

float AudioStreamPlaybackDynamic::get_node_activity(int p_node_id) const {
	if (patch.is_null()) {
		return 0.0f;
	}
	const int32_t *exec_ptr = patch->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0.0f;
	}
	return telemetry.node_audio_rms[*exec_ptr].load(std::memory_order_relaxed);
}

float AudioStreamPlaybackDynamic::get_node_effective_gain(int p_node_id) const {
	if (patch.is_null()) {
		return 0.0f;
	}
	const int32_t *exec_ptr = patch->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0.0f;
	}
	return telemetry.node_gain[*exec_ptr].load(std::memory_order_relaxed);
}

uint32_t AudioStreamPlaybackDynamic::get_node_trigger_count(int p_node_id) const {
	if (patch.is_null()) {
		return 0u;
	}
	const int32_t *exec_ptr = patch->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0u;
	}
	return telemetry.node_trigger_counter[*exec_ptr].load(std::memory_order_relaxed);
}

float AudioStreamPlaybackDynamic::get_node_scalar_value(int p_node_id) const {
	if (patch.is_null()) {
		return 0.0f;
	}
	const int32_t *exec_ptr = patch->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0.0f;
	}
	return telemetry.node_scalar_val[*exec_ptr].load(std::memory_order_relaxed);
}

int AudioStreamPlaybackDynamic::get_node_active_voices(int p_node_id) const {
	if (patch.is_null()) {
		return 0;
	}
	const int32_t *exec_ptr = patch->node_id_to_exec_idx.getptr(p_node_id);
	if (!exec_ptr || *exec_ptr < 0 || *exec_ptr >= MAX_TELEMETRY_NODES) {
		return 0;
	}
	return (int)telemetry.node_active_voices[*exec_ptr].load(std::memory_order_relaxed);
}

void AudioStreamPlaybackDynamic::_drain_commands() {
	ParamCommand cmd;
	while (cmd_ring.pop(cmd)) {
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
			case AudioStreamDynamic::KIND_DISTORTION: {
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
					st.crossfade_progress = 1.0f;
					if (a_intro) {
						st.stitch_stage = 1;
						st.playing = true;
					} else if (a_loop) {
						st.stitch_stage = 2;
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
						if (st.phase >= (double)cur->frame_count) {
							if (st.stitch_stage == 1) {
								if (a_loop) {
									st.stitch_stage = 2;
									st.phase = Math::fposmod(st.phase - (double)cur->frame_count, (double)a_loop->frame_count);
									cur = a_loop;
								} else if (a_outro) {
									st.stitch_stage = 3;
									st.phase -= (double)cur->frame_count;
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
							} else if (st.stitch_stage == 2) {
								st.phase = Math::fposmod(st.phase, (double)cur->frame_count);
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

						if (!virtualized) {
							float l = 0.0f, r = 0.0f;
							_sample_asset_frame(cur, st.phase, false, l, r);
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
						st.phase += step;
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
					}
					if (std::abs(st.bq_z1_l) < 1e-20f) st.bq_z1_l = 0.0f;
					if (std::abs(st.bq_z2_l) < 1e-20f) st.bq_z2_l = 0.0f;
					if (std::abs(st.bq_z1_r) < 1e-20f) st.bq_z1_r = 0.0f;
					if (std::abs(st.bq_z2_r) < 1e-20f) st.bq_z2_r = 0.0f;
					audio_buf_silent[cn.out_audio_buf] = 0;
				}
			} break;

			case AudioStreamDynamic::KIND_DISTORTION: {
				const int16_t in_buf = cn.in_audio_bufs[0];
				if (!virtualized && cn.out_audio_buf >= 0 && in_buf >= 0 && !audio_buf_silent[in_buf]) {
					const float drive = CLAMP(_read_scalar_as_float(cn.in_scalars[0], cn.fparams[0]), 0.01f, 100.0f);
					const float mix_v = CLAMP(_read_scalar_as_float(cn.in_scalars[1], cn.fparams[1]), 0.0f, 1.0f);
					const float out_g = cn.fparams[2];
					const AudioFrame *src = audio_buffers.ptr() + in_buf * BLOCK_SIZE;
					AudioFrame *out = audio_buffers.ptr() + cn.out_audio_buf * BLOCK_SIZE;

					auto shape_sample = [drive, mode = cn.mode](float x) -> float {
						const float d = x * drive;
						switch (mode) {
							case AudioStreamDynamicNodeDistortion::DRIVE_TANH:
								return std::tanh(d);
							case AudioStreamDynamicNodeDistortion::DRIVE_ATAN:
								return (2.0f / DYNAMIC_PI) * std::atan(d);
							case AudioStreamDynamicNodeDistortion::DRIVE_HARD_CLIP:
								return CLAMP(d, -1.0f, 1.0f);
							case AudioStreamDynamicNodeDistortion::DRIVE_FOLD:
								return std::sin(d);
							default:
								return std::tanh(d);
						}
					};

					for (int f = 0; f < p_frames; f++) {
						const float wl = shape_sample(src[f].left);
						const float wr = shape_sample(src[f].right);
						out[f].left = (src[f].left * (1.0f - mix_v) + wl * mix_v) * out_g;
						out[f].right = (src[f].right * (1.0f - mix_v) + wr * mix_v) * out_g;
					}
					audio_buf_silent[cn.out_audio_buf] = 0;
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

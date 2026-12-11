#include "audio_stream_voice.h"

#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include "servers/audio/audio_server.h"

#include <opus.h>

#include <cmath>
#include <cstring>

void AudioStreamPlaybackVoice::BiquadFilter::setup_highpass(float p_cutoff, float p_sample_rate) {
	const float q = 0.70710678f;
	const float w0 = 2.0f * 3.14159265358979323846f * p_cutoff / MAX(8000.0f, p_sample_rate);
	const float cos_w0 = std::cos(w0);
	const float alpha = std::sin(w0) / (2.0f * q);
	const float a0 = 1.0f + alpha;

	b0 = ((1.0f + cos_w0) * 0.5f) / a0;
	b1 = (-(1.0f + cos_w0)) / a0;
	b2 = ((1.0f + cos_w0) * 0.5f) / a0;
	a1 = (-2.0f * cos_w0) / a0;
	a2 = (1.0f - alpha) / a0;
}

void AudioStreamPlaybackVoice::BiquadFilter::setup_lowpass(float p_cutoff, float p_sample_rate) {
	const float q = 0.70710678f;
	const float w0 = 2.0f * 3.14159265358979323846f * p_cutoff / MAX(8000.0f, p_sample_rate);
	const float cos_w0 = std::cos(w0);
	const float alpha = std::sin(w0) / (2.0f * q);
	const float a0 = 1.0f + alpha;

	b0 = ((1.0f - cos_w0) * 0.5f) / a0;
	b1 = (1.0f - cos_w0) / a0;
	b2 = ((1.0f - cos_w0) * 0.5f) / a0;
	a1 = (-2.0f * cos_w0) / a0;
	a2 = (1.0f - alpha) / a0;
}

AudioStreamPlaybackVoice::AudioStreamPlaybackVoice() {
	shared = std::make_shared<VoiceStreamSharedState>();
	int err = OPUS_OK;
	decoder = opus_decoder_create(OPUS_SAMPLE_RATE, 1, &err);
	ERR_FAIL_COND_MSG(err != OPUS_OK || !decoder, vformat("AudioStreamPlaybackVoice: opus_decoder_create failed: %s", opus_strerror(err)));
	radio_hpf.setup_highpass(300.0f, (float)OPUS_SAMPLE_RATE);
	radio_lpf.setup_lowpass(3400.0f, (float)OPUS_SAMPLE_RATE);
}

AudioStreamPlaybackVoice::AudioStreamPlaybackVoice(std::shared_ptr<VoiceStreamSharedState> p_shared) :
		shared(p_shared) {
	if (!shared) {
		shared = std::make_shared<VoiceStreamSharedState>();
	}
	seen_flush_gen = shared->flush_gen.load(std::memory_order_acquire);
	int err = OPUS_OK;
	decoder = opus_decoder_create(OPUS_SAMPLE_RATE, 1, &err);
	ERR_FAIL_COND_MSG(err != OPUS_OK || !decoder, vformat("AudioStreamPlaybackVoice: opus_decoder_create failed: %s", opus_strerror(err)));
	radio_hpf.setup_highpass(300.0f, (float)OPUS_SAMPLE_RATE);
	radio_lpf.setup_lowpass(3400.0f, (float)OPUS_SAMPLE_RATE);
}

AudioStreamPlaybackVoice::~AudioStreamPlaybackVoice() {
	if (decoder) {
		opus_decoder_destroy(decoder);
		decoder = nullptr;
	}
}

void AudioStreamPlaybackVoice::start(double p_from_pos) {
	active = true;
}

void AudioStreamPlaybackVoice::stop() {
	active = false;
	_reset_jitter();
	if (shared) {
		shared->speaking_rms.store(0.0f, std::memory_order_relaxed);
	}
}

bool AudioStreamPlaybackVoice::is_playing() const {
	return active;
}

void AudioStreamPlaybackVoice::_reset_jitter() {
	for (int i = 0; i < JITTER_SLOTS; i++) {
		jitter_slots[i].occupied = false;
	}
	buf_state = STATE_IDLE;
	expected_seq = 0;
	consecutive_plc = 0;
	buffering_wait_samples = 0;
	current_flags = 0;
	sample_pos = (double)OPUS_FRAME_SAMPLES;
	last_frame_tail = 0.0f;
	std::memset(current_pcm, 0, sizeof(current_pcm));
	radio_hpf.reset();
	radio_lpf.reset();
	glitch_hold_sample = 0.0f;
	glitch_hold_counter = 0;
	rms_smoothed = 0.0f;
	if (decoder) {
		opus_decoder_ctl(decoder, OPUS_RESET_STATE);
	}
}

void AudioStreamPlaybackVoice::_drain_spsc() {
	if (!shared) {
		return;
	}
	VoiceStreamSharedState::IncomingPacket pkt;
	while (shared->pop(pkt)) {
		// If currently playing and packet is drastically older than expected_seq, discard (unless jump > 2000 = stream reset).
		if (buf_state == STATE_PLAYING) {
			const int16_t diff = _seq_diff(pkt.seq, expected_seq);
			if (diff < 0 && diff > -2000) {
				continue; // Too late; already played or concealed
			}
			if (diff <= -2000 || diff > 2000) {
				// Sender restarted sequence numbering; resync jitter buffer around new seq.
				for (int i = 0; i < JITTER_SLOTS; i++) {
					jitter_slots[i].occupied = false;
				}
				buf_state = STATE_BUFFERING;
				buffering_wait_samples = 0;
				consecutive_plc = 0;
			}
		}

		JitterSlot &slot = jitter_slots[pkt.seq & (JITTER_SLOTS - 1)];
		if (slot.occupied && slot.seq != pkt.seq) {
			// Only overwrite if incoming seq is newer.
			if (_seq_diff(pkt.seq, slot.seq) < 0) {
				continue;
			}
		}
		slot.occupied = true;
		slot.seq = pkt.seq;
		slot.len = pkt.len;
		slot.flags = pkt.flags;
		std::memcpy(slot.data, pkt.data, pkt.len);
	}
}

int AudioStreamPlaybackVoice::_count_queued_packets() const {
	int count = 0;
	for (int i = 0; i < JITTER_SLOTS; i++) {
		if (jitter_slots[i].occupied) {
			count++;
		}
	}
	return count;
}

bool AudioStreamPlaybackVoice::_find_min_seq(uint16_t &r_seq) const {
	bool found = false;
	uint16_t best = 0;
	for (int i = 0; i < JITTER_SLOTS; i++) {
		if (!jitter_slots[i].occupied) {
			continue;
		}
		if (!found || _seq_diff(jitter_slots[i].seq, best) < 0) {
			best = jitter_slots[i].seq;
			found = true;
		}
	}
	r_seq = best;
	return found;
}

AudioStreamPlaybackVoice::JitterSlot *AudioStreamPlaybackVoice::_take_slot(uint16_t p_seq) {
	JitterSlot &slot = jitter_slots[p_seq & (JITTER_SLOTS - 1)];
	if (slot.occupied && slot.seq == p_seq) {
		slot.occupied = false;
		return &slot;
	}
	return nullptr;
}

AudioStreamPlaybackVoice::JitterSlot *AudioStreamPlaybackVoice::_peek_slot(uint16_t p_seq) {
	JitterSlot &slot = jitter_slots[p_seq & (JITTER_SLOTS - 1)];
	if (slot.occupied && slot.seq == p_seq) {
		return &slot;
	}
	return nullptr;
}

void AudioStreamPlaybackVoice::_discard_old_slots(uint16_t p_before_seq) {
	for (int i = 0; i < JITTER_SLOTS; i++) {
		if (jitter_slots[i].occupied && _seq_diff(jitter_slots[i].seq, p_before_seq) < 0) {
			jitter_slots[i].occupied = false;
		}
	}
}

bool AudioStreamPlaybackVoice::_decode_next_frame() {
	if (!decoder) {
		return false;
	}

	const int target_ms = shared ? shared->jitter_target_ms.load(std::memory_order_relaxed) : 60;
	const int target_frames = MAX(1, (target_ms + 19) / 20);

	if (buf_state == STATE_IDLE) {
		if (_count_queued_packets() == 0) {
			return false;
		}
		buf_state = STATE_BUFFERING;
		buffering_wait_samples = 0;
	}

	if (buf_state == STATE_BUFFERING) {
		const int queued = _count_queued_packets();
		if (queued == 0) {
			buf_state = STATE_IDLE;
			return false;
		}
		if (queued < target_frames && buffering_wait_samples < (target_frames * OPUS_FRAME_SAMPLES)) {
			// Wait a bit more up to target_ms before starting so short reorder spikes settle.
			return false;
		}
		uint16_t min_seq = 0;
		if (!_find_min_seq(min_seq)) {
			buf_state = STATE_IDLE;
			return false;
		}
		expected_seq = min_seq;
		consecutive_plc = 0;
		buf_state = STATE_PLAYING;
	}

	// STATE_PLAYING
	_discard_old_slots(expected_seq);

	int decoded = -1;
	float plc_attenuation = 1.0f;

	JitterSlot *exact = _take_slot(expected_seq);
	if (exact) {
		decoded = opus_decode_float(decoder, exact->data, (opus_int32)exact->len, current_pcm, OPUS_FRAME_SAMPLES, 0);
		current_flags = exact->flags;
		consecutive_plc = 0;
		expected_seq = (uint16_t)(expected_seq + 1);
	} else {
		// Check next packet for in-band FEC recovery.
		JitterSlot *next_pkt = _peek_slot((uint16_t)(expected_seq + 1));
		if (next_pkt) {
			decoded = opus_decode_float(decoder, next_pkt->data, (opus_int32)next_pkt->len, current_pcm, OPUS_FRAME_SAMPLES, 1);
			current_flags = next_pkt->flags;
			consecutive_plc++;
			if (shared) {
				shared->packets_lost.fetch_add(1, std::memory_order_relaxed);
			}
			expected_seq = (uint16_t)(expected_seq + 1);
		} else {
			const int queued = _count_queued_packets();
			if (queued > 0 || consecutive_plc < MAX_CONSECUTIVE_PLC) {
				// If packets are waiting far ahead (big gap > 8 frames), fast-forward instead of sluggish PLC.
				uint16_t min_seq = 0;
				if (queued > 0 && _find_min_seq(min_seq) && _seq_diff(min_seq, expected_seq) > 8) {
					expected_seq = min_seq;
					JitterSlot *jump_slot = _take_slot(expected_seq);
					if (jump_slot) {
						decoded = opus_decode_float(decoder, jump_slot->data, (opus_int32)jump_slot->len, current_pcm, OPUS_FRAME_SAMPLES, 0);
						current_flags = jump_slot->flags;
						consecutive_plc = 0;
						expected_seq = (uint16_t)(expected_seq + 1);
					}
				} else {
					decoded = opus_decode_float(decoder, nullptr, 0, current_pcm, OPUS_FRAME_SAMPLES, 0);
					consecutive_plc++;
					plc_attenuation = MAX(0.0f, 1.0f - 0.25f * (float)(consecutive_plc - 1));
					if (queued > 0 && shared) {
						shared->packets_lost.fetch_add(1, std::memory_order_relaxed);
					}
					expected_seq = (uint16_t)(expected_seq + 1);
				}
			} else {
				// Talkspurt finished / prolonged underrun.
				buf_state = STATE_IDLE;
				current_flags = 0;
				std::memset(current_pcm, 0, sizeof(current_pcm));
				return false;
			}
		}
	}

	if (decoded <= 0) {
		std::memset(current_pcm, 0, sizeof(current_pcm));
		return false;
	}

	if (plc_attenuation < 0.999f) {
		for (int i = 0; i < OPUS_FRAME_SAMPLES; i++) {
			current_pcm[i] *= plc_attenuation;
		}
	}

	// Apply Radio DSP and Glitch DSP directly on decoded 48 kHz mono frame.
	const bool apply_radio = param_radio_fx.load(std::memory_order_relaxed) || ((current_flags & 1) != 0);
	const float glitch = CLAMP(param_glitch_amount.load(std::memory_order_relaxed), 0.0f, 1.0f);

	if (apply_radio) {
		for (int i = 0; i < OPUS_FRAME_SAMPLES; i++) {
			float s = radio_hpf.process(current_pcm[i]);
			s = radio_lpf.process(s);
			s = std::tanh(s * 2.2f) * 0.72f;
			// Subtle bandpass radio static floor when speech is active.
			if (std::fabs(s) > 0.004f) {
				s += _next_noise() * 0.008f;
			}
			current_pcm[i] = CLAMP(s, -1.0f, 1.0f);
		}
	}

	if (glitch > 0.001f) {
		const int hold_period = 1 + (int)(glitch * 14.0f);
		const float quant_levels = MAX(4.0f, 64.0f * (1.0f - glitch * 0.88f));
		const float crackle_gain = glitch * glitch * 0.22f;
		// Occasional short cutout stutter bursts when glitch is high.
		const float drop_chance = glitch * 0.28f;
		bool block_muted = false;

		for (int i = 0; i < OPUS_FRAME_SAMPLES; i++) {
			if ((i & 127) == 0) {
				const float r = (_next_noise() + 1.0f) * 0.5f;
				block_muted = (r < drop_chance);
			}
			if (glitch_hold_counter <= 0) {
				float s = block_muted ? 0.0f : current_pcm[i];
				s = std::round(s * quant_levels) / quant_levels;
				glitch_hold_sample = s;
				glitch_hold_counter = hold_period;
			}
			glitch_hold_counter--;

			float out_s = glitch_hold_sample * (1.0f - glitch * 0.25f) + _next_noise() * crackle_gain;
			current_pcm[i] = CLAMP(out_s, -1.0f, 1.0f);
		}
	}

	return true;
}

int AudioStreamPlaybackVoice::mix(AudioFrame *p_buffer, float p_rate_scale, int p_frames) {
	if (!p_buffer || p_frames <= 0) {
		return 0;
	}
	if (!active) {
		for (int i = 0; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0.0f, 0.0f);
		}
		return p_frames;
	}

	if (shared) {
		const uint32_t fg = shared->flush_gen.load(std::memory_order_acquire);
		if (fg != seen_flush_gen) {
			seen_flush_gen = fg;
			_reset_jitter();
		}
	}

	_drain_spsc();

	AudioServer *as = AudioServer::get_singleton();
	const float mix_rate = as ? MAX(8000.0f, as->get_mix_rate()) : (float)OPUS_SAMPLE_RATE;
	const double step = ((double)OPUS_SAMPLE_RATE / (double)mix_rate) * MAX(0.05, (double)p_rate_scale);

	double sum_sq = 0.0;
	int i = 0;

	while (i < p_frames) {
		if (sample_pos >= (double)OPUS_FRAME_SAMPLES) {
			last_frame_tail = current_pcm[OPUS_FRAME_SAMPLES - 1];
			if (buf_state == STATE_BUFFERING) {
				buffering_wait_samples += MIN(OPUS_FRAME_SAMPLES, p_frames - i);
			}
			if (!_decode_next_frame()) {
				// Fill remaining samples with silence / decay RMS.
				for (; i < p_frames; i++) {
					p_buffer[i] = AudioFrame(0.0f, 0.0f);
				}
				break;
			}
			sample_pos -= (double)OPUS_FRAME_SAMPLES;
			if (sample_pos < 0.0) {
				sample_pos = 0.0;
			}
		}

		while (i < p_frames && sample_pos < (double)OPUS_FRAME_SAMPLES) {
			float sample = 0.0f;
			if (std::fabs(step - 1.0) < 1e-5) {
				const int idx = CLAMP((int)sample_pos, 0, OPUS_FRAME_SAMPLES - 1);
				sample = current_pcm[idx];
			} else {
				const int idx = (int)std::floor(sample_pos);
				const float frac = (float)(sample_pos - (double)idx);
				const float s0 = (idx <= 0) ? last_frame_tail : current_pcm[idx - 1];
				const float s1 = current_pcm[CLAMP(idx, 0, OPUS_FRAME_SAMPLES - 1)];
				sample = s0 + (s1 - s0) * frac;
			}

			p_buffer[i] = AudioFrame(sample, sample);
			sum_sq += (double)sample * (double)sample;
			sample_pos += step;
			i++;
		}
	}

	const float block_rms = (float)std::sqrt(sum_sq / (double)MAX(1, p_frames));
	const float alpha = (block_rms > rms_smoothed) ? 0.55f : 0.18f;
	rms_smoothed = rms_smoothed + alpha * (block_rms - rms_smoothed);
	if (rms_smoothed < 1e-5f) {
		rms_smoothed = 0.0f;
	}
	if (shared) {
		shared->speaking_rms.store(rms_smoothed, std::memory_order_relaxed);
	}

	return p_frames;
}

void AudioStreamPlaybackVoice::set_parameter(const StringName &p_name, const Variant &p_value) {
	if (p_name == StringName("radio_fx")) {
		param_radio_fx.store((bool)p_value, std::memory_order_relaxed);
	} else if (p_name == StringName("glitch_amount")) {
		param_glitch_amount.store(CLAMP((float)p_value, 0.0f, 1.0f), std::memory_order_relaxed);
	}
}

Variant AudioStreamPlaybackVoice::get_parameter(const StringName &p_name) const {
	if (p_name == StringName("radio_fx")) {
		return param_radio_fx.load(std::memory_order_relaxed);
	} else if (p_name == StringName("glitch_amount")) {
		return param_glitch_amount.load(std::memory_order_relaxed);
	}
	return Variant();
}

float AudioStreamPlaybackVoice::get_speaking_rms() const {
	if (shared) {
		return shared->speaking_rms.load(std::memory_order_relaxed);
	}
	return 0.0f;
}

void AudioStreamPlaybackVoice::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_parameter", "name", "value"), &AudioStreamPlaybackVoice::set_parameter);
	ClassDB::bind_method(D_METHOD("get_parameter", "name"), &AudioStreamPlaybackVoice::get_parameter);
	ClassDB::bind_method(D_METHOD("get_speaking_rms"), &AudioStreamPlaybackVoice::get_speaking_rms);
}

// ============================================================================
// AudioStreamVoice
// ============================================================================

AudioStreamVoice::AudioStreamVoice() {
	shared = std::make_shared<VoiceStreamSharedState>();
}

AudioStreamVoice::~AudioStreamVoice() {
}

Ref<AudioStreamPlayback> AudioStreamVoice::instantiate_playback() {
	return Ref<AudioStreamPlayback>(memnew(AudioStreamPlaybackVoice(shared)));
}

void AudioStreamVoice::get_parameter_list(List<Parameter> *r_parameters) {
	if (!r_parameters) {
		return;
	}
	r_parameters->push_back(Parameter(PropertyInfo(Variant::BOOL, "radio_fx"), false));
	r_parameters->push_back(Parameter(PropertyInfo(Variant::FLOAT, "glitch_amount", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), 0.0f));
}

TypedArray<Dictionary> AudioStreamVoice::get_parameter_info_list() {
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

bool AudioStreamVoice::push_packet(int p_seq, const PackedByteArray &p_opus_bytes, bool p_radio_mode) {
	if (!shared || p_opus_bytes.is_empty() || p_opus_bytes.size() > VoiceStreamSharedState::MAX_PACKET_BYTES) {
		return false;
	}
	const uint16_t seq16 = (uint16_t)(p_seq & 0xFFFF);
	const uint8_t flags = p_radio_mode ? 1 : 0;
	return shared->push(seq16, p_opus_bytes.ptr(), (uint16_t)p_opus_bytes.size(), flags);
}

void AudioStreamVoice::clear_buffer() {
	if (!shared) {
		return;
	}
	// Advance read index to match write index and bump flush_gen so playback resets cleanly.
	shared->read_idx.store(shared->write_idx.load(std::memory_order_acquire), std::memory_order_release);
	shared->flush_gen.fetch_add(1, std::memory_order_release);
	shared->speaking_rms.store(0.0f, std::memory_order_relaxed);
}

float AudioStreamVoice::get_speaking_rms() const {
	return shared ? shared->speaking_rms.load(std::memory_order_relaxed) : 0.0f;
}

void AudioStreamVoice::set_jitter_target_ms(int p_ms) {
	if (shared) {
		shared->jitter_target_ms.store(CLAMP(p_ms, 20, 240), std::memory_order_relaxed);
	}
}

int AudioStreamVoice::get_jitter_target_ms() const {
	return shared ? shared->jitter_target_ms.load(std::memory_order_relaxed) : 60;
}

int64_t AudioStreamVoice::get_packets_received() const {
	return shared ? shared->packets_received.load(std::memory_order_relaxed) : 0;
}

int64_t AudioStreamVoice::get_packets_lost() const {
	return shared ? shared->packets_lost.load(std::memory_order_relaxed) : 0;
}

PackedByteArray AudioStreamVoice::mix_playback_to_pcm16(const Ref<AudioStreamPlayback> &p_playback, int p_frames, bool p_mono, float p_rate_scale) {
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
		std::memset(dst + done * channels, 0, (size_t)(p_frames - done) * channels * sizeof(int16_t));
	}
	return out;
}

void AudioStreamVoice::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_parameter_info_list"), &AudioStreamVoice::get_parameter_info_list);
	ClassDB::bind_method(D_METHOD("push_packet", "seq", "opus_bytes", "radio_mode"), &AudioStreamVoice::push_packet, DEFVAL(false));
	ClassDB::bind_method(D_METHOD("clear_buffer"), &AudioStreamVoice::clear_buffer);
	ClassDB::bind_method(D_METHOD("get_speaking_rms"), &AudioStreamVoice::get_speaking_rms);

	ClassDB::bind_method(D_METHOD("set_jitter_target_ms", "ms"), &AudioStreamVoice::set_jitter_target_ms);
	ClassDB::bind_method(D_METHOD("get_jitter_target_ms"), &AudioStreamVoice::get_jitter_target_ms);
	ClassDB::bind_method(D_METHOD("get_packets_received"), &AudioStreamVoice::get_packets_received);
	ClassDB::bind_method(D_METHOD("get_packets_lost"), &AudioStreamVoice::get_packets_lost);

	ClassDB::bind_static_method("AudioStreamVoice", D_METHOD("mix_playback_to_pcm16", "playback", "frames", "mono", "rate_scale"), &AudioStreamVoice::mix_playback_to_pcm16, DEFVAL(true), DEFVAL(1.0f));

	ADD_PROPERTY(PropertyInfo(Variant::INT, "jitter_target_ms", PROPERTY_HINT_RANGE, "20,240,10"), "set_jitter_target_ms", "get_jitter_target_ms");
}

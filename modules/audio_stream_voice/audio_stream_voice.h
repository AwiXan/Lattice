#pragma once

#include "core/os/memory.h"
#include "core/variant/typed_array.h"
#include "servers/audio/audio_stream.h"

#include <atomic>
#include <cstdint>
#include <memory>

struct OpusDecoder;

struct VoiceStreamSharedState {
	static constexpr int SPSC_CAPACITY = 128; // Power of 2
	static constexpr int MAX_PACKET_BYTES = 512;

	struct IncomingPacket {
		uint16_t seq = 0;
		uint16_t len = 0;
		uint8_t flags = 0;
		uint8_t data[MAX_PACKET_BYTES] = {};
	};

	IncomingPacket ring[SPSC_CAPACITY];
	std::atomic<uint32_t> write_idx{ 0 };
	std::atomic<uint32_t> read_idx{ 0 };
	std::atomic<uint32_t> flush_gen{ 0 };

	std::atomic<float> speaking_rms{ 0.0f };
	std::atomic<int> jitter_target_ms{ 60 };
	std::atomic<int64_t> packets_received{ 0 };
	std::atomic<int64_t> packets_lost{ 0 };

	bool push(uint16_t p_seq, const uint8_t *p_data, uint16_t p_len, uint8_t p_flags) {
		if (!p_data || p_len == 0 || p_len > MAX_PACKET_BYTES) {
			return false;
		}
		const uint32_t w = write_idx.load(std::memory_order_relaxed);
		const uint32_t r = read_idx.load(std::memory_order_acquire);
		if ((w - r) >= SPSC_CAPACITY) {
			return false; // Ring full; drop rather than block or corrupt
		}
		IncomingPacket &slot = ring[w & (SPSC_CAPACITY - 1)];
		slot.seq = p_seq;
		slot.len = p_len;
		slot.flags = p_flags;
		memcpy(slot.data, p_data, p_len);
		write_idx.store(w + 1, std::memory_order_release);
		packets_received.fetch_add(1, std::memory_order_relaxed);
		return true;
	}

	bool pop(IncomingPacket &r_pkt) {
		const uint32_t r = read_idx.load(std::memory_order_relaxed);
		const uint32_t w = write_idx.load(std::memory_order_acquire);
		if (r == w) {
			return false;
		}
		r_pkt = ring[r & (SPSC_CAPACITY - 1)];
		read_idx.store(r + 1, std::memory_order_release);
		return true;
	}
};

class AudioStreamPlaybackVoice : public AudioStreamPlayback {
	GDCLASS(AudioStreamPlaybackVoice, AudioStreamPlayback);

public:
	static constexpr int OPUS_SAMPLE_RATE = 48000;
	static constexpr int OPUS_FRAME_SAMPLES = 960;
	static constexpr int JITTER_SLOTS = 64; // Must be power of 2
	static constexpr int MAX_CONSECUTIVE_PLC = 4;

private:
	struct JitterSlot {
		bool occupied = false;
		uint16_t seq = 0;
		uint16_t len = 0;
		uint8_t flags = 0;
		uint8_t data[VoiceStreamSharedState::MAX_PACKET_BYTES] = {};
	};

	struct BiquadFilter {
		float b0 = 1.0f;
		float b1 = 0.0f;
		float b2 = 0.0f;
		float a1 = 0.0f;
		float a2 = 0.0f;
		float z1 = 0.0f;
		float z2 = 0.0f;

		void setup_highpass(float p_cutoff, float p_sample_rate);
		void setup_lowpass(float p_cutoff, float p_sample_rate);
		void reset() {
			z1 = 0.0f;
			z2 = 0.0f;
		}
		_FORCE_INLINE_ float process(float p_x) {
			float y = b0 * p_x + z1;
			z1 = b1 * p_x - a1 * y + z2;
			z2 = b2 * p_x - a2 * y;
			return y;
		}
	};

	enum BufferState {
		STATE_IDLE = 0,
		STATE_BUFFERING = 1,
		STATE_PLAYING = 2,
	};

	std::shared_ptr<VoiceStreamSharedState> shared;
	OpusDecoder *decoder = nullptr;
	bool active = false;

	JitterSlot jitter_slots[JITTER_SLOTS];
	BufferState buf_state = STATE_IDLE;
	uint16_t expected_seq = 0;
	int consecutive_plc = 0;
	int buffering_wait_samples = 0;
	uint32_t seen_flush_gen = 0;

	// Decoded 48 kHz mono frame buffer + cross-frame resampler state.
	float current_pcm[OPUS_FRAME_SAMPLES] = {};
	uint8_t current_flags = 0;
	double sample_pos = (double)OPUS_FRAME_SAMPLES; // Start exhausted so first mix pulls frame
	float last_frame_tail = 0.0f;

	// Parameters (atomic for cross-thread access).
	std::atomic<bool> param_radio_fx{ false };
	std::atomic<float> param_glitch_amount{ 0.0f };

	// DSP state (audio thread only).
	BiquadFilter radio_hpf;
	BiquadFilter radio_lpf;
	uint32_t rng_state = 0x12345678u;
	float glitch_hold_sample = 0.0f;
	int glitch_hold_counter = 0;
	float rms_smoothed = 0.0f;

	static _FORCE_INLINE_ int16_t _seq_diff(uint16_t p_a, uint16_t p_b) {
		return (int16_t)(p_a - p_b);
	}

	_FORCE_INLINE_ float _next_noise() {
		rng_state = rng_state * 1664525u + 1013904223u;
		return ((float)((int32_t)(rng_state >> 9)) / 4194304.0f) - 1.0f;
	}

	void _reset_jitter();
	void _drain_spsc();
	int _count_queued_packets() const;
	bool _find_min_seq(uint16_t &r_seq) const;
	JitterSlot *_take_slot(uint16_t p_seq);
	JitterSlot *_peek_slot(uint16_t p_seq);
	void _discard_old_slots(uint16_t p_before_seq);
	bool _decode_next_frame();

protected:
	static void _bind_methods();

public:
	AudioStreamPlaybackVoice();
	AudioStreamPlaybackVoice(std::shared_ptr<VoiceStreamSharedState> p_shared);
	~AudioStreamPlaybackVoice();

	virtual void start(double p_from_pos = 0.0) override;
	virtual void stop() override;
	virtual bool is_playing() const override;

	virtual int mix(AudioFrame *p_buffer, float p_rate_scale, int p_frames) override;

	virtual void set_parameter(const StringName &p_name, const Variant &p_value) override;
	virtual Variant get_parameter(const StringName &p_name) const override;

	float get_speaking_rms() const;
};

class AudioStreamVoice : public AudioStream {
	GDCLASS(AudioStreamVoice, AudioStream);

private:
	std::shared_ptr<VoiceStreamSharedState> shared;

protected:
	static void _bind_methods();

public:
	AudioStreamVoice();
	~AudioStreamVoice();

	virtual Ref<AudioStreamPlayback> instantiate_playback() override;
	virtual String get_stream_name() const override { return "Voice"; }
	virtual double get_length() const override { return 0.0; }
	virtual bool is_monophonic() const override { return true; }

	virtual void get_parameter_list(List<Parameter> *r_parameters) override;
	TypedArray<Dictionary> get_parameter_info_list();

	bool push_packet(int p_seq, const PackedByteArray &p_opus_bytes, bool p_radio_mode = false);
	void clear_buffer();

	float get_speaking_rms() const;
	void set_jitter_target_ms(int p_ms);
	int get_jitter_target_ms() const;
	int64_t get_packets_received() const;
	int64_t get_packets_lost() const;

	static PackedByteArray mix_playback_to_pcm16(const Ref<AudioStreamPlayback> &p_playback, int p_frames, bool p_mono = true, float p_rate_scale = 1.0f);
};

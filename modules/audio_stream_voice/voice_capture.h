#pragma once

#include "core/object/ref_counted.h"
#include "core/templates/local_vector.h"
#include "core/variant/typed_array.h"

class VoiceCapture : public RefCounted {
	GDCLASS(VoiceCapture, RefCounted);

public:
	static constexpr int TARGET_SAMPLE_RATE = 48000;
	static constexpr int FRAME_SAMPLES = 960;
	static constexpr int MAX_BUFFER_SAMPLES = 24000; // 500 ms cap

private:
	struct BiquadHPF {
		float b0 = 1.0f;
		float b1 = 0.0f;
		float b2 = 0.0f;
		float a1 = 0.0f;
		float a2 = 0.0f;
		float z1 = 0.0f;
		float z2 = 0.0f;

		void setup_80hz(float p_sample_rate);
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

	bool capturing = false;
	String input_device = "Default";

	bool vad_enabled = true;
	float vad_threshold_db = -40.0f;
	float vad_hold_ms = 250.0f;
	float input_gain_db = 0.0f;

	float input_rms = 0.0f;
	float input_db = -120.0f;
	float vad_hold_remaining_ms = 0.0f;
	bool voice_active = false;

	BiquadHPF hpf;
	LocalVector<float> fifo;
	double resample_phase = 0.0;
	float resample_prev = 0.0f;
	bool has_resample_prev = false;

	void _drain_audio_server();
	void _append_samples(const float *p_samples, int p_count);
	PackedFloat32Array _process_next_frame(bool p_ignore_vad);

protected:
	static void _bind_methods();

public:
	VoiceCapture();
	~VoiceCapture();

	PackedStringArray get_input_devices() const;
	void set_input_device(const String &p_device);
	String get_input_device() const;

	Error start();
	void stop();
	bool is_capturing() const { return capturing; }

	void set_vad_enabled(bool p_enabled);
	bool is_vad_enabled() const { return vad_enabled; }

	void set_vad_threshold_db(float p_db);
	float get_vad_threshold_db() const { return vad_threshold_db; }

	void set_vad_hold_ms(float p_ms);
	float get_vad_hold_ms() const { return vad_hold_ms; }

	void set_input_gain_db(float p_db);
	float get_input_gain_db() const { return input_gain_db; }

	float get_input_rms() const { return input_rms; }
	float get_input_db() const { return input_db; }
	bool is_voice_active() const { return vad_enabled ? voice_active : capturing; }

	void push_test_pcm(const PackedFloat32Array &p_pcm);
	void clear_buffer();
	int get_buffered_samples() const { return (int)fifo.size(); }

	PackedFloat32Array poll_frame();
	PackedFloat32Array poll_raw_frame();
};

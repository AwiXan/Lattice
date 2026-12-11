#include "voice_capture.h"

#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include "servers/audio/audio_server.h"

#include <cmath>
#include <cstring>

void VoiceCapture::BiquadHPF::setup_80hz(float p_sample_rate) {
	const float fc = 80.0f;
	const float q = 0.70710678f;
	const float w0 = 2.0f * 3.14159265358979323846f * fc / MAX(8000.0f, p_sample_rate);
	const float cos_w0 = std::cos(w0);
	const float alpha = std::sin(w0) / (2.0f * q);
	const float a0 = 1.0f + alpha;

	b0 = ((1.0f + cos_w0) * 0.5f) / a0;
	b1 = (-(1.0f + cos_w0)) / a0;
	b2 = ((1.0f + cos_w0) * 0.5f) / a0;
	a1 = (-2.0f * cos_w0) / a0;
	a2 = (1.0f - alpha) / a0;
}

VoiceCapture::VoiceCapture() {
	hpf.setup_80hz((float)TARGET_SAMPLE_RATE);
}

VoiceCapture::~VoiceCapture() {
	if (capturing) {
		stop();
	}
}

PackedStringArray VoiceCapture::get_input_devices() const {
	AudioServer *as = AudioServer::get_singleton();
	if (!as) {
		PackedStringArray fallback;
		fallback.push_back("Default");
		return fallback;
	}
	return as->get_input_device_list();
}

void VoiceCapture::set_input_device(const String &p_device) {
	input_device = p_device.is_empty() ? String("Default") : p_device;
	AudioServer *as = AudioServer::get_singleton();
	if (as) {
		as->set_input_device(input_device);
	}
}

String VoiceCapture::get_input_device() const {
	return input_device;
}

Error VoiceCapture::start() {
	AudioServer *as = AudioServer::get_singleton();
	if (!as) {
		return ERR_UNAVAILABLE;
	}
	clear_buffer();
	hpf.setup_80hz((float)TARGET_SAMPLE_RATE);
	hpf.reset();
	input_rms = 0.0f;
	input_db = -120.0f;
	vad_hold_remaining_ms = 0.0f;
	voice_active = false;

	if (!input_device.is_empty()) {
		as->set_input_device(input_device);
	}
	Error err = as->set_input_device_active(true);
	if (err == OK) {
		capturing = true;
		// Flush any stale frames already sitting in driver ring.
		const int stale = as->get_input_frames_available();
		if (stale > 0) {
			as->get_input_frames(stale);
		}
	}
	return err;
}

void VoiceCapture::stop() {
	capturing = false;
	input_rms = 0.0f;
	input_db = -120.0f;
	vad_hold_remaining_ms = 0.0f;
	voice_active = false;
	clear_buffer();

	AudioServer *as = AudioServer::get_singleton();
	if (as) {
		as->set_input_device_active(false);
	}
}

void VoiceCapture::set_vad_enabled(bool p_enabled) {
	vad_enabled = p_enabled;
}

void VoiceCapture::set_vad_threshold_db(float p_db) {
	vad_threshold_db = CLAMP(p_db, -80.0f, -1.0f);
}

void VoiceCapture::set_vad_hold_ms(float p_ms) {
	vad_hold_ms = CLAMP(p_ms, 0.0f, 3000.0f);
}

void VoiceCapture::set_input_gain_db(float p_db) {
	input_gain_db = CLAMP(p_db, -30.0f, 30.0f);
}

void VoiceCapture::clear_buffer() {
	fifo.clear();
	resample_phase = 0.0;
	resample_prev = 0.0f;
	has_resample_prev = false;
}

void VoiceCapture::_append_samples(const float *p_samples, int p_count) {
	if (!p_samples || p_count <= 0) {
		return;
	}
	const int old_size = (int)fifo.size();
	fifo.resize(old_size + p_count);
	std::memcpy(fifo.ptr() + old_size, p_samples, (size_t)p_count * sizeof(float));

	if ((int)fifo.size() > MAX_BUFFER_SAMPLES) {
		const int drop = (int)fifo.size() - MAX_BUFFER_SAMPLES;
		const int keep = (int)fifo.size() - drop;
		std::memmove(fifo.ptr(), fifo.ptr() + drop, (size_t)keep * sizeof(float));
		fifo.resize(keep);
	}
}

void VoiceCapture::push_test_pcm(const PackedFloat32Array &p_pcm) {
	if (p_pcm.is_empty()) {
		return;
	}
	_append_samples(p_pcm.ptr(), (int)p_pcm.size());
}

void VoiceCapture::_drain_audio_server() {
	if (!capturing) {
		return;
	}
	AudioServer *as = AudioServer::get_singleton();
	if (!as) {
		return;
	}
	const int avail = as->get_input_frames_available();
	if (avail <= 0) {
		return;
	}
	const PackedVector2Array raw = as->get_input_frames(avail);
	const int count = (int)raw.size();
	if (count <= 0) {
		return;
	}
	const Vector2 *src = raw.ptr();
	const float in_rate = MAX(8000.0f, as->get_input_mix_rate());

	LocalVector<float> mono;
	mono.resize(count);
	for (int i = 0; i < count; i++) {
		mono[i] = 0.5f * (src[i].x + src[i].y);
	}

	if (std::fabs(in_rate - (float)TARGET_SAMPLE_RATE) < 1.0f) {
		_append_samples(mono.ptr(), count);
		resample_prev = mono[count - 1];
		has_resample_prev = true;
		return;
	}

	const double step = (double)in_rate / (double)TARGET_SAMPLE_RATE;
	if (!has_resample_prev) {
		resample_prev = mono[0];
		has_resample_prev = true;
		resample_phase = 0.0;
	}

	LocalVector<float> resampled;
	resampled.reserve((int)((double)count / step) + 4);
	// Linear interpolation using negative index -1 mapped to resample_prev.
	while (resample_phase < (double)(count - 1)) {
		const int idx = (int)std::floor(resample_phase);
		const float frac = (float)(resample_phase - (double)idx);
		const float s0 = (idx < 0) ? resample_prev : mono[idx];
		const float s1 = mono[idx + 1];
		resampled.push_back(s0 + (s1 - s0) * frac);
		resample_phase += step;
	}
	resample_phase -= (double)count;
	resample_prev = mono[count - 1];

	if (!resampled.is_empty()) {
		_append_samples(resampled.ptr(), (int)resampled.size());
	}
}

PackedFloat32Array VoiceCapture::_process_next_frame(bool p_ignore_vad) {
	_drain_audio_server();
	if ((int)fifo.size() < FRAME_SAMPLES) {
		return PackedFloat32Array();
	}

	PackedFloat32Array out;
	out.resize(FRAME_SAMPLES);
	float *dst = out.ptrw();

	const float gain = Math::db_to_linear(input_gain_db);
	double sum_sq = 0.0;

	for (int i = 0; i < FRAME_SAMPLES; i++) {
		float s = hpf.process(fifo[i]) * gain;
		const float abs_s = std::fabs(s);
		if (abs_s > 0.85f) {
			const float sign = (s >= 0.0f) ? 1.0f : -1.0f;
			s = sign * (0.85f + 0.15f * std::tanh((abs_s - 0.85f) / 0.15f));
		}
		dst[i] = s;
		sum_sq += (double)s * (double)s;
	}

	const int remain = (int)fifo.size() - FRAME_SAMPLES;
	if (remain > 0) {
		std::memmove(fifo.ptr(), fifo.ptr() + FRAME_SAMPLES, (size_t)remain * sizeof(float));
	}
	fifo.resize(remain);

	const float frame_rms = (float)std::sqrt(sum_sq / (double)FRAME_SAMPLES);
	// Fast attack, smooth release RMS telemetry.
	const float coeff = (frame_rms > input_rms) ? 0.65f : 0.25f;
	input_rms = input_rms + coeff * (frame_rms - input_rms);
	input_db = (frame_rms > 1e-6f) ? (20.0f * std::log10(frame_rms)) : -120.0f;

	if (input_db >= vad_threshold_db) {
		vad_hold_remaining_ms = vad_hold_ms;
		voice_active = true;
	} else if (vad_hold_remaining_ms > 0.0f) {
		vad_hold_remaining_ms = MAX(0.0f, vad_hold_remaining_ms - 20.0f);
		voice_active = (vad_hold_remaining_ms > 0.0f);
	} else {
		voice_active = false;
	}

	if (!p_ignore_vad && vad_enabled && !voice_active) {
		return PackedFloat32Array();
	}
	return out;
}

PackedFloat32Array VoiceCapture::poll_frame() {
	return _process_next_frame(false);
}

PackedFloat32Array VoiceCapture::poll_raw_frame() {
	return _process_next_frame(true);
}

void VoiceCapture::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_input_devices"), &VoiceCapture::get_input_devices);
	ClassDB::bind_method(D_METHOD("set_input_device", "device"), &VoiceCapture::set_input_device);
	ClassDB::bind_method(D_METHOD("get_input_device"), &VoiceCapture::get_input_device);

	ClassDB::bind_method(D_METHOD("start"), &VoiceCapture::start);
	ClassDB::bind_method(D_METHOD("stop"), &VoiceCapture::stop);
	ClassDB::bind_method(D_METHOD("is_capturing"), &VoiceCapture::is_capturing);

	ClassDB::bind_method(D_METHOD("set_vad_enabled", "enabled"), &VoiceCapture::set_vad_enabled);
	ClassDB::bind_method(D_METHOD("is_vad_enabled"), &VoiceCapture::is_vad_enabled);
	ClassDB::bind_method(D_METHOD("set_vad_threshold_db", "db"), &VoiceCapture::set_vad_threshold_db);
	ClassDB::bind_method(D_METHOD("get_vad_threshold_db"), &VoiceCapture::get_vad_threshold_db);
	ClassDB::bind_method(D_METHOD("set_vad_hold_ms", "ms"), &VoiceCapture::set_vad_hold_ms);
	ClassDB::bind_method(D_METHOD("get_vad_hold_ms"), &VoiceCapture::get_vad_hold_ms);
	ClassDB::bind_method(D_METHOD("set_input_gain_db", "db"), &VoiceCapture::set_input_gain_db);
	ClassDB::bind_method(D_METHOD("get_input_gain_db"), &VoiceCapture::get_input_gain_db);

	ClassDB::bind_method(D_METHOD("get_input_rms"), &VoiceCapture::get_input_rms);
	ClassDB::bind_method(D_METHOD("get_input_db"), &VoiceCapture::get_input_db);
	ClassDB::bind_method(D_METHOD("is_voice_active"), &VoiceCapture::is_voice_active);

	ClassDB::bind_method(D_METHOD("push_test_pcm", "pcm"), &VoiceCapture::push_test_pcm);
	ClassDB::bind_method(D_METHOD("clear_buffer"), &VoiceCapture::clear_buffer);
	ClassDB::bind_method(D_METHOD("get_buffered_samples"), &VoiceCapture::get_buffered_samples);

	ClassDB::bind_method(D_METHOD("poll_frame"), &VoiceCapture::poll_frame);
	ClassDB::bind_method(D_METHOD("poll_raw_frame"), &VoiceCapture::poll_raw_frame);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "input_device"), "set_input_device", "get_input_device");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "vad_enabled"), "set_vad_enabled", "is_vad_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vad_threshold_db", PROPERTY_HINT_RANGE, "-80,-1,1"), "set_vad_threshold_db", "get_vad_threshold_db");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "vad_hold_ms", PROPERTY_HINT_RANGE, "0,3000,10"), "set_vad_hold_ms", "get_vad_hold_ms");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "input_gain_db", PROPERTY_HINT_RANGE, "-30,30,0.5"), "set_input_gain_db", "get_input_gain_db");

	BIND_CONSTANT(TARGET_SAMPLE_RATE);
	BIND_CONSTANT(FRAME_SAMPLES);
}

#pragma once

#include "core/io/resource.h"
#include "core/variant/typed_array.h"
#include "scene/resources/curve.h"
#include "servers/audio/audio_stream.h"

class AudioStreamDynamicNode : public Resource {
	GDCLASS(AudioStreamDynamicNode, Resource);

public:
	enum PortType {
		PORT_TYPE_AUDIO = 0,
		PORT_TYPE_FLOAT = 1,
		PORT_TYPE_INT = 2,
		PORT_TYPE_BOOL = 3,
		PORT_TYPE_STRING = 4,
		PORT_TYPE_TRIGGER = 5,
		PORT_TYPE_MAX = 6,
	};

	enum VoiceStealMode {
		STEAL_OLDEST = 0,
		STEAL_QUIETEST = 1,
		REJECT_NEW = 2,
	};

	static constexpr int MAX_DYNAMIC_INPUTS = 8;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const { return "Node"; }
	virtual String get_category() const { return "Misc"; }

	virtual int get_input_port_count() const { return 0; }
	virtual PortType get_input_port_type(int p_port) const { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const { return String(); }

	virtual int get_output_port_count() const { return 0; }
	virtual PortType get_output_port_type(int p_port) const { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const { return String(); }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNode::PortType);
VARIANT_ENUM_CAST(AudioStreamDynamicNode::VoiceStealMode);

// 1. Output
class AudioStreamDynamicNodeOutput : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeOutput, AudioStreamDynamicNode);

	float gain = 1.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Output"; }
	virtual String get_category() const override { return "Output"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "audio" : "gain"; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }
};

// 2. ParamFloat
class AudioStreamDynamicNodeParamFloat : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeParamFloat, AudioStreamDynamicNode);

	StringName param_name = SNAME("param_float");
	float default_value = 0.0f;
	float min_value = 0.0f;
	float max_value = 1.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Param Float"; }
	virtual String get_category() const override { return "Input"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_param_name(const StringName &p_name);
	StringName get_param_name() const { return param_name; }

	void set_default_value(float p_val);
	float get_default_value() const { return default_value; }

	void set_min_value(float p_min);
	float get_min_value() const { return min_value; }

	void set_max_value(float p_max);
	float get_max_value() const { return max_value; }
};

// 3. ParamInt
class AudioStreamDynamicNodeParamInt : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeParamInt, AudioStreamDynamicNode);

	StringName param_name = SNAME("param_int");
	int default_value = 0;
	int min_value = 0;
	int max_value = 10;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Param Int"; }
	virtual String get_category() const override { return "Input"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_INT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_param_name(const StringName &p_name);
	StringName get_param_name() const { return param_name; }

	void set_default_value(int p_val);
	int get_default_value() const { return default_value; }

	void set_min_value(int p_min);
	int get_min_value() const { return min_value; }

	void set_max_value(int p_max);
	int get_max_value() const { return max_value; }
};

// 4. ParamBool
class AudioStreamDynamicNodeParamBool : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeParamBool, AudioStreamDynamicNode);

	StringName param_name = SNAME("param_bool");
	bool default_value = false;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Param Bool"; }
	virtual String get_category() const override { return "Input"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_BOOL; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_param_name(const StringName &p_name);
	StringName get_param_name() const { return param_name; }

	void set_default_value(bool p_val);
	bool get_default_value() const { return default_value; }
};

// 5. ParamString
class AudioStreamDynamicNodeParamString : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeParamString, AudioStreamDynamicNode);

	StringName param_name = SNAME("param_string");
	String default_value = "default";
	PackedStringArray options;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Param String"; }
	virtual String get_category() const override { return "Input"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_STRING; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_param_name(const StringName &p_name);
	StringName get_param_name() const { return param_name; }

	void set_default_value(const String &p_val);
	String get_default_value() const { return default_value; }

	void set_options(const PackedStringArray &p_options);
	PackedStringArray get_options() const { return options; }
};

// 6. TriggerInput
class AudioStreamDynamicNodeTriggerInput : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeTriggerInput, AudioStreamDynamicNode);

	StringName param_name = SNAME("on_trigger");

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Trigger Input"; }
	virtual String get_category() const override { return "Input"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return "trigger"; }

	void set_param_name(const StringName &p_name);
	StringName get_param_name() const { return param_name; }
};

// 7. WavePlayer
class AudioStreamDynamicNodeWavePlayer : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeWavePlayer, AudioStreamDynamicNode);

	Ref<AudioStream> stream;
	bool loop = false;
	bool respect_import_loop = true;
	float pitch_scale = 1.0f;
	float gain = 1.0f;
	float start_offset = 0.0f;
	float start_offset_jitter_sec = 0.0f;
	bool cubic_interpolation = false;
	bool play_on_start = true;
	int max_voices = 1;
	VoiceStealMode voice_steal_mode = STEAL_OLDEST;
	float steal_fade_ms = 2.5f;
	Vector2 pitch_range = Vector2(1.0f, 1.0f);
	Vector2 gain_range = Vector2(1.0f, 1.0f);

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Wave Player"; }
	virtual String get_category() const override { return "Generator"; }

	virtual int get_input_port_count() const override { return 4; }
	virtual PortType get_input_port_type(int p_port) const override;
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 2; }
	virtual PortType get_output_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return p_port == 0 ? "audio" : "finished"; }

	void set_stream(const Ref<AudioStream> &p_stream);
	Ref<AudioStream> get_stream() const { return stream; }

	void set_loop(bool p_loop);
	bool get_loop() const { return loop; }

	void set_respect_import_loop(bool p_respect);
	bool get_respect_import_loop() const { return respect_import_loop; }

	void set_pitch_scale(float p_pitch);
	float get_pitch_scale() const { return pitch_scale; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }

	void set_start_offset(float p_offset);
	float get_start_offset() const { return start_offset; }

	void set_start_offset_jitter_sec(float p_offset);
	float get_start_offset_jitter_sec() const { return start_offset_jitter_sec; }

	void set_random_start_offset(float p_offset);
	float get_random_start_offset() const { return start_offset_jitter_sec; }

	void set_cubic_interpolation(bool p_cubic);
	bool get_cubic_interpolation() const { return cubic_interpolation; }

	void set_play_on_start(bool p_play);
	bool get_play_on_start() const { return play_on_start; }

	void set_max_voices(int p_voices);
	int get_max_voices() const { return max_voices; }

	void set_voice_steal_mode(VoiceStealMode p_mode);
	VoiceStealMode get_voice_steal_mode() const { return voice_steal_mode; }

	void set_steal_fade_ms(float p_ms);
	float get_steal_fade_ms() const { return steal_fade_ms; }

	void set_pitch_range(const Vector2 &p_range);
	Vector2 get_pitch_range() const { return pitch_range; }

	void set_gain_range(const Vector2 &p_range);
	Vector2 get_gain_range() const { return gain_range; }
};

// 8. RandomContainer
class AudioStreamDynamicNodeRandomContainer : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeRandomContainer, AudioStreamDynamicNode);

	TypedArray<AudioStream> streams;
	PackedFloat32Array weights;
	int avoid_recent_count = 1;
	Vector2 pitch_range = Vector2(0.95f, 1.05f);
	Vector2 gain_range = Vector2(0.841395f, 1.0f);
	bool loop = false;
	bool respect_import_loop = true;
	bool play_on_start = true;
	int max_voices = 4;
	VoiceStealMode voice_steal_mode = STEAL_OLDEST;
	float steal_fade_ms = 2.5f;
	float start_offset_jitter_sec = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Random Container"; }
	virtual String get_category() const override { return "Generator"; }

	virtual int get_input_port_count() const override { return 4; }
	virtual PortType get_input_port_type(int p_port) const override;
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 2; }
	virtual PortType get_output_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return p_port == 0 ? "audio" : "finished"; }

	void set_streams(const TypedArray<AudioStream> &p_streams);
	TypedArray<AudioStream> get_streams() const { return streams; }

	void set_weights(const PackedFloat32Array &p_weights);
	PackedFloat32Array get_weights() const { return weights; }

	void set_avoid_recent_count(int p_n);
	int get_avoid_recent_count() const { return avoid_recent_count; }

	void set_avoid_recent_n(int p_n);
	int get_avoid_recent_n() const { return avoid_recent_count; }

	void set_pitch_range(const Vector2 &p_range);
	Vector2 get_pitch_range() const { return pitch_range; }

	void set_gain_range(const Vector2 &p_range);
	Vector2 get_gain_range() const { return gain_range; }

	void set_pitch_min(float p_min);
	float get_pitch_min() const { return pitch_range.x; }

	void set_pitch_max(float p_max);
	float get_pitch_max() const { return pitch_range.y; }

	void set_gain_min_db(float p_db);
	float get_gain_min_db() const;

	void set_gain_max_db(float p_db);
	float get_gain_max_db() const;

	void set_loop(bool p_loop);
	bool get_loop() const { return loop; }

	void set_respect_import_loop(bool p_respect);
	bool get_respect_import_loop() const { return respect_import_loop; }

	void set_play_on_start(bool p_play);
	bool get_play_on_start() const { return play_on_start; }

	void set_max_voices(int p_voices);
	int get_max_voices() const { return max_voices; }

	void set_voice_steal_mode(VoiceStealMode p_mode);
	VoiceStealMode get_voice_steal_mode() const { return voice_steal_mode; }

	void set_steal_fade_ms(float p_ms);
	float get_steal_fade_ms() const { return steal_fade_ms; }

	void set_start_offset_jitter_sec(float p_offset);
	float get_start_offset_jitter_sec() const { return start_offset_jitter_sec; }
};

// 9. SequenceContainer
class AudioStreamDynamicNodeSequenceContainer : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeSequenceContainer, AudioStreamDynamicNode);

public:
	enum Mode {
		MODE_LOOP = 0,
		MODE_PING_PONG = 1,
		MODE_CLAMP = 2,
	};

private:
	TypedArray<AudioStream> streams;
	Mode mode = MODE_LOOP;
	float reset_timeout = 0.0f;
	float pitch_scale = 1.0f;
	float gain = 1.0f;
	bool respect_import_loop = true;
	bool play_on_start = true;
	int max_voices = 4;
	VoiceStealMode voice_steal_mode = STEAL_OLDEST;
	float steal_fade_ms = 2.5f;
	Vector2 pitch_range = Vector2(1.0f, 1.0f);
	Vector2 gain_range = Vector2(1.0f, 1.0f);
	float start_offset_jitter_sec = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Sequence Container"; }
	virtual String get_category() const override { return "Generator"; }

	virtual int get_input_port_count() const override { return 4; }
	virtual PortType get_input_port_type(int p_port) const override;
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 2; }
	virtual PortType get_output_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return p_port == 0 ? "audio" : "finished"; }

	void set_streams(const TypedArray<AudioStream> &p_streams);
	TypedArray<AudioStream> get_streams() const { return streams; }

	void set_mode(Mode p_mode);
	Mode get_mode() const { return mode; }

	void set_reset_timeout(float p_sec);
	float get_reset_timeout() const { return reset_timeout; }

	void set_pitch_scale(float p_pitch);
	float get_pitch_scale() const { return pitch_scale; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }

	void set_respect_import_loop(bool p_respect);
	bool get_respect_import_loop() const { return respect_import_loop; }

	void set_play_on_start(bool p_play);
	bool get_play_on_start() const { return play_on_start; }

	void set_max_voices(int p_voices);
	int get_max_voices() const { return max_voices; }

	void set_voice_steal_mode(VoiceStealMode p_mode);
	VoiceStealMode get_voice_steal_mode() const { return voice_steal_mode; }

	void set_steal_fade_ms(float p_ms);
	float get_steal_fade_ms() const { return steal_fade_ms; }

	void set_pitch_range(const Vector2 &p_range);
	Vector2 get_pitch_range() const { return pitch_range; }

	void set_gain_range(const Vector2 &p_range);
	Vector2 get_gain_range() const { return gain_range; }

	void set_start_offset_jitter_sec(float p_offset);
	float get_start_offset_jitter_sec() const { return start_offset_jitter_sec; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeSequenceContainer::Mode);

// 10. StitchPlayer
class AudioStreamDynamicNodeStitchPlayer : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeStitchPlayer, AudioStreamDynamicNode);

	Ref<AudioStream> intro_stream;
	Ref<AudioStream> loop_stream;
	Ref<AudioStream> outro_stream;
	float crossfade_ms = 5.0f;
	float pitch_scale = 1.0f;
	float gain = 1.0f;
	bool respect_import_loop = true;
	bool play_on_start = true;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Stitch Player"; }
	virtual String get_category() const override { return "Generator"; }

	virtual int get_input_port_count() const override { return 4; }
	virtual PortType get_input_port_type(int p_port) const override;
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 2; }
	virtual PortType get_output_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return p_port == 0 ? "audio" : "finished"; }

	void set_intro_stream(const Ref<AudioStream> &p_stream);
	Ref<AudioStream> get_intro_stream() const { return intro_stream; }

	void set_loop_stream(const Ref<AudioStream> &p_stream);
	Ref<AudioStream> get_loop_stream() const { return loop_stream; }

	void set_outro_stream(const Ref<AudioStream> &p_stream);
	Ref<AudioStream> get_outro_stream() const { return outro_stream; }

	void set_crossfade_ms(float p_ms);
	float get_crossfade_ms() const { return crossfade_ms; }

	void set_pitch_scale(float p_pitch);
	float get_pitch_scale() const { return pitch_scale; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }

	void set_respect_import_loop(bool p_respect);
	bool get_respect_import_loop() const { return respect_import_loop; }

	void set_play_on_start(bool p_play);
	bool get_play_on_start() const { return play_on_start; }
};

// 11. Oscillator
class AudioStreamDynamicNodeOscillator : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeOscillator, AudioStreamDynamicNode);

public:
	enum Waveform {
		WAVE_SINE = 0,
		WAVE_SAW = 1,
		WAVE_SQUARE = 2,
		WAVE_TRIANGLE = 3,
	};

private:
	Waveform waveform = WAVE_SINE;
	float frequency = 220.0f;
	float gain = 0.25f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Oscillator"; }
	virtual String get_category() const override { return "Generator"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "frequency" : "gain"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_waveform(Waveform p_waveform);
	Waveform get_waveform() const { return waveform; }

	void set_frequency(float p_freq);
	float get_frequency() const { return frequency; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeOscillator::Waveform);

// 12. NoiseGenerator
class AudioStreamDynamicNodeNoiseGenerator : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeNoiseGenerator, AudioStreamDynamicNode);

public:
	enum NoiseType {
		NOISE_WHITE = 0,
		NOISE_PINK = 1,
	};

private:
	NoiseType noise_type = NOISE_WHITE;
	float gain = 0.25f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Noise Generator"; }
	virtual String get_category() const override { return "Generator"; }

	virtual int get_input_port_count() const override { return 1; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return "gain"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_noise_type(NoiseType p_type);
	NoiseType get_noise_type() const { return noise_type; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeNoiseGenerator::NoiseType);

// 13. Blend1D
class AudioStreamDynamicNodeBlend1D : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeBlend1D, AudioStreamDynamicNode);

	int input_count = 2;
	PackedFloat32Array thresholds;
	bool equal_power = true;
	TypedArray<Curve> weight_curves;

protected:
	static void _bind_methods();

public:
	AudioStreamDynamicNodeBlend1D();

	virtual String get_caption() const override { return "Blend 1D"; }
	virtual String get_category() const override { return "Routing"; }

	virtual int get_input_port_count() const override { return 1 + input_count; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_FLOAT : PORT_TYPE_AUDIO; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_input_count(int p_count);
	int get_input_count() const { return input_count; }

	void set_thresholds(const PackedFloat32Array &p_thresholds);
	PackedFloat32Array get_thresholds() const { return thresholds; }

	void set_equal_power(bool p_equal_power);
	bool get_equal_power() const { return equal_power; }

	void set_weight_curves(const TypedArray<Curve> &p_curves);
	TypedArray<Curve> get_weight_curves() const { return weight_curves; }
};

// 14. Blend2D
class AudioStreamDynamicNodeBlend2D : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeBlend2D, AudioStreamDynamicNode);

	int input_count = 4;
	PackedVector2Array points;
	bool equal_power = true;
	float falloff = 1.5f;

protected:
	static void _bind_methods();

public:
	AudioStreamDynamicNodeBlend2D();

	virtual String get_caption() const override { return "Blend 2D"; }
	virtual String get_category() const override { return "Routing"; }

	virtual int get_input_port_count() const override { return 2 + input_count; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port < 2 ? PORT_TYPE_FLOAT : PORT_TYPE_AUDIO; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_input_count(int p_count);
	int get_input_count() const { return input_count; }

	void set_points(const PackedVector2Array &p_points);
	PackedVector2Array get_points() const { return points; }

	void set_equal_power(bool p_equal_power);
	bool get_equal_power() const { return equal_power; }

	void set_falloff(float p_falloff);
	float get_falloff() const { return falloff; }
};

// 15. Switch
class AudioStreamDynamicNodeSwitch : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeSwitch, AudioStreamDynamicNode);

public:
	enum SwitchMode {
		SWITCH_STRING = 0,
		SWITCH_INT = 1,
		SWITCH_BOOL = 2,
	};

private:
	SwitchMode switch_mode = SWITCH_STRING;
	int input_count = 2;
	PackedStringArray cases;
	float crossfade_ms = 15.0f;

protected:
	static void _bind_methods();

public:
	AudioStreamDynamicNodeSwitch();

	virtual String get_caption() const override { return "Switch"; }
	virtual String get_category() const override { return "Routing"; }

	virtual int get_input_port_count() const override { return 1 + input_count; }
	virtual PortType get_input_port_type(int p_port) const override;
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_switch_mode(SwitchMode p_mode);
	SwitchMode get_switch_mode() const { return switch_mode; }

	void set_input_count(int p_count);
	int get_input_count() const { return input_count; }

	void set_cases(const PackedStringArray &p_cases);
	PackedStringArray get_cases() const { return cases; }

	void set_crossfade_ms(float p_ms);
	float get_crossfade_ms() const { return crossfade_ms; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeSwitch::SwitchMode);

// 16. Mixer
class AudioStreamDynamicNodeMixer : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeMixer, AudioStreamDynamicNode);

	int input_count = 4;
	PackedFloat32Array gains;

protected:
	static void _bind_methods();

public:
	AudioStreamDynamicNodeMixer();

	virtual String get_caption() const override { return "Mixer"; }
	virtual String get_category() const override { return "Routing"; }

	virtual int get_input_port_count() const override { return input_count; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_input_port_name(int p_port) const override { return "in_" + itos(p_port); }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_input_count(int p_count);
	int get_input_count() const { return input_count; }

	void set_gains(const PackedFloat32Array &p_gains);
	PackedFloat32Array get_gains() const { return gains; }
};

// 17. ParamSmoother
class AudioStreamDynamicNodeParamSmoother : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeParamSmoother, AudioStreamDynamicNode);

	float attack_ms = 10.0f;
	float release_ms = 50.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Param Smoother"; }
	virtual String get_category() const override { return "Modulation"; }

	virtual int get_input_port_count() const override { return 1; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return "value"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_attack_ms(float p_ms);
	float get_attack_ms() const { return attack_ms; }

	void set_release_ms(float p_ms);
	float get_release_ms() const { return release_ms; }
};

// 18. MapRangeCurve
class AudioStreamDynamicNodeMapRangeCurve : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeMapRangeCurve, AudioStreamDynamicNode);

	float in_min = 0.0f;
	float in_max = 1.0f;
	float out_min = 0.0f;
	float out_max = 1.0f;
	bool clamp = true;
	Ref<Curve> curve;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Map Range Curve"; }
	virtual String get_category() const override { return "Modulation"; }

	virtual int get_input_port_count() const override { return 1; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return "value"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_in_min(float p_v);
	float get_in_min() const { return in_min; }

	void set_in_max(float p_v);
	float get_in_max() const { return in_max; }

	void set_out_min(float p_v);
	float get_out_min() const { return out_min; }

	void set_out_max(float p_v);
	float get_out_max() const { return out_max; }

	void set_clamp(bool p_clamp);
	bool get_clamp() const { return clamp; }

	void set_curve(const Ref<Curve> &p_curve);
	Ref<Curve> get_curve() const { return curve; }
};

// 19. ADSR
class AudioStreamDynamicNodeADSR : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeADSR, AudioStreamDynamicNode);

	float attack_ms = 10.0f;
	float decay_ms = 100.0f;
	float sustain = 0.7f;
	float release_ms = 200.0f;
	bool auto_trigger = true;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "ADSR"; }
	virtual String get_category() const override { return "Modulation"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_TRIGGER; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "trigger" : "release"; }

	virtual int get_output_port_count() const override { return 2; }
	virtual PortType get_output_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_FLOAT : PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return p_port == 0 ? "value" : "finished"; }

	void set_attack_ms(float p_ms);
	float get_attack_ms() const { return attack_ms; }

	void set_decay_ms(float p_ms);
	float get_decay_ms() const { return decay_ms; }

	void set_sustain(float p_sustain);
	float get_sustain() const { return sustain; }

	void set_release_ms(float p_ms);
	float get_release_ms() const { return release_ms; }

	void set_auto_trigger(bool p_auto);
	bool get_auto_trigger() const { return auto_trigger; }
};

// 20. LFO
class AudioStreamDynamicNodeLFO : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeLFO, AudioStreamDynamicNode);

public:
	enum Waveform {
		WAVE_SINE = 0,
		WAVE_TRIANGLE = 1,
		WAVE_SAW = 2,
		WAVE_SQUARE = 3,
	};

private:
	Waveform waveform = WAVE_SINE;
	float frequency = 2.0f;
	float min_value = 0.0f;
	float max_value = 1.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "LFO"; }
	virtual String get_category() const override { return "Modulation"; }

	virtual int get_input_port_count() const override { return 1; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return "frequency"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_waveform(Waveform p_wf);
	Waveform get_waveform() const { return waveform; }

	void set_frequency(float p_freq);
	float get_frequency() const { return frequency; }

	void set_min_value(float p_min);
	float get_min_value() const { return min_value; }

	void set_max_value(float p_max);
	float get_max_value() const { return max_value; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeLFO::Waveform);

// 21. BiquadFilter
class AudioStreamDynamicNodeBiquadFilter : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeBiquadFilter, AudioStreamDynamicNode);

public:
	enum FilterMode {
		FILTER_LOWPASS = 0,
		FILTER_HIGHPASS = 1,
		FILTER_BANDPASS = 2,
	};

private:
	FilterMode filter_mode = FILTER_LOWPASS;
	float cutoff_hz = 2000.0f;
	float resonance_q = 0.707f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Biquad Filter"; }
	virtual String get_category() const override { return "DSP"; }

	virtual int get_input_port_count() const override { return 3; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_filter_mode(FilterMode p_mode);
	FilterMode get_filter_mode() const { return filter_mode; }

	void set_cutoff_hz(float p_hz);
	float get_cutoff_hz() const { return cutoff_hz; }

	void set_resonance_q(float p_q);
	float get_resonance_q() const { return resonance_q; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeBiquadFilter::FilterMode);

// 22. Distortion
class AudioStreamDynamicNodeDistortion : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeDistortion, AudioStreamDynamicNode);

public:
	enum DriveMode {
		DRIVE_TANH = 0,
		DRIVE_ATAN = 1,
		DRIVE_HARD_CLIP = 2,
		DRIVE_FOLD = 3,
		DRIVE_OVERDRIVE = 4,
		DRIVE_WAVESHAPE = 5,
		DRIVE_BITCRUSH = 6,
	};

private:
	DriveMode drive_mode = DRIVE_TANH;
	float drive = 0.5f;
	float pre_gain_db = 0.0f;
	float tone_hz = 12000.0f;
	float mix = 1.0f;
	float output_gain = 1.0f;
	bool auto_gain = true;
	float bit_depth = 4.0f;
	float downsample_hz = 4000.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Distortion"; }
	virtual String get_category() const override { return "DSP"; }

	virtual int get_input_port_count() const override { return 3; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_drive_mode(DriveMode p_mode);
	DriveMode get_drive_mode() const { return drive_mode; }

	void set_drive(float p_drive);
	float get_drive() const { return drive; }

	void set_pre_gain_db(float p_db);
	float get_pre_gain_db() const { return pre_gain_db; }

	void set_tone_hz(float p_hz);
	float get_tone_hz() const { return tone_hz; }

	void set_mix(float p_mix);
	float get_mix() const { return mix; }

	void set_output_gain(float p_gain);
	float get_output_gain() const { return output_gain; }

	void set_auto_gain(bool p_enable);
	bool get_auto_gain() const { return auto_gain; }

	void set_bit_depth(float p_bits);
	float get_bit_depth() const { return bit_depth; }

	void set_downsample_hz(float p_hz);
	float get_downsample_hz() const { return downsample_hz; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeDistortion::DriveMode);

// 23. TriggerDelay
class AudioStreamDynamicNodeTriggerDelay : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeTriggerDelay, AudioStreamDynamicNode);

	float delay_ms = 100.0f;
	float random_delay_ms = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Trigger Delay"; }
	virtual String get_category() const override { return "Triggers"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_TRIGGER : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "trigger" : "delay_ms"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return "trigger"; }

	void set_delay_ms(float p_ms);
	float get_delay_ms() const { return delay_ms; }

	void set_random_delay_ms(float p_ms);
	float get_random_delay_ms() const { return random_delay_ms; }
};

// 24. TriggerChance
class AudioStreamDynamicNodeTriggerChance : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeTriggerChance, AudioStreamDynamicNode);

	float probability = 0.5f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Trigger Chance"; }
	virtual String get_category() const override { return "Triggers"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_TRIGGER : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "trigger" : "probability"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return "trigger"; }

	void set_probability(float p_prob);
	float get_probability() const { return probability; }
};

// 25. TriggerCooldown
class AudioStreamDynamicNodeTriggerCooldown : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeTriggerCooldown, AudioStreamDynamicNode);

	float cooldown_ms = 100.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Trigger Cooldown"; }
	virtual String get_category() const override { return "Triggers"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_TRIGGER : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "trigger" : "cooldown_ms"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_TRIGGER; }
	virtual String get_output_port_name(int p_port) const override { return "trigger"; }

	void set_cooldown_ms(float p_ms);
	float get_cooldown_ms() const { return cooldown_ms; }
};

// 26. TriggerRepeat
class AudioStreamDynamicNodeTriggerRepeat : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeTriggerRepeat, AudioStreamDynamicNode);

public:
	enum Mode {
		MODE_RATE_HZ = 0,
		MODE_PERIOD_SEC = 1,
		MODE_STEP_DISTANCE = 2,
	};

private:
	Mode mode = MODE_RATE_HZ;
	float rate_hz = 4.0f;
	float period_sec = 0.25f;
	float step_distance = 0.35f;
	float speed = 0.0f;
	float min_rate_hz = 0.25f;
	float max_rate_hz = 40.0f;
	float interval_jitter = 0.0f;
	bool fire_on_enable = true;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Trigger Repeat"; }
	virtual String get_category() const override { return "Triggers"; }

	virtual int get_input_port_count() const override { return 3; }
	virtual PortType get_input_port_type(int p_port) const override;
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 2; }
	virtual PortType get_output_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_TRIGGER : PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return p_port == 0 ? "trigger" : "normalized_rate"; }

	void set_mode(Mode p_mode);
	Mode get_mode() const { return mode; }

	void set_rate_hz(float p_hz);
	float get_rate_hz() const { return rate_hz; }

	void set_period_sec(float p_sec);
	float get_period_sec() const { return period_sec; }

	void set_step_distance(float p_dist);
	float get_step_distance() const { return step_distance; }

	void set_speed(float p_speed);
	float get_speed() const { return speed; }

	void set_min_rate_hz(float p_hz);
	float get_min_rate_hz() const { return min_rate_hz; }

	void set_max_rate_hz(float p_hz);
	float get_max_rate_hz() const { return max_rate_hz; }

	void set_interval_jitter(float p_jitter);
	float get_interval_jitter() const { return interval_jitter; }

	void set_fire_on_enable(bool p_enable);
	bool get_fire_on_enable() const { return fire_on_enable; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeTriggerRepeat::Mode);

// 27. FloatConstant
class AudioStreamDynamicNodeFloatConstant : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeFloatConstant, AudioStreamDynamicNode);

	float value = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Float Constant"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_value(float p_val);
	float get_value() const { return value; }
};

// 28. Math (Binary float operator)
class AudioStreamDynamicNodeMath : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeMath, AudioStreamDynamicNode);

public:
	enum Operation {
		OP_ADD = 0,
		OP_SUBTRACT = 1,
		OP_MULTIPLY = 2,
		OP_DIVIDE = 3,
		OP_POWER = 4,
		OP_MODULO = 5,
		OP_MIN = 6,
		OP_MAX = 7,
	};

private:
	Operation operation = OP_MULTIPLY;
	float default_a = 0.0f;
	float default_b = 1.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Math"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "a" : "b"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_operation(Operation p_op);
	Operation get_operation() const { return operation; }

	void set_default_a(float p_val);
	float get_default_a() const { return default_a; }

	void set_default_b(float p_val);
	float get_default_b() const { return default_b; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeMath::Operation);

// 29. MathFunc (Unary float function)
class AudioStreamDynamicNodeMathFunc : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeMathFunc, AudioStreamDynamicNode);

public:
	enum Function {
		FUNC_ABS = 0,
		FUNC_NEGATE = 1,
		FUNC_ONE_MINUS = 2,
		FUNC_SQRT = 3,
		FUNC_SQUARE = 4,
		FUNC_SIN = 5,
		FUNC_COS = 6,
		FUNC_FLOOR = 7,
		FUNC_CEIL = 8,
		FUNC_ROUND = 9,
		FUNC_FRACT = 10,
		FUNC_SIGN = 11,
		FUNC_EXP = 12,
		FUNC_LOG = 13,
		FUNC_DB_TO_LINEAR = 14,
		FUNC_LINEAR_TO_DB = 15,
		FUNC_SEMITONES_TO_PITCH = 16,
	};

private:
	Function function = FUNC_ABS;
	float default_value = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Math Function"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 1; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return "value"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_function(Function p_func);
	Function get_function() const { return function; }

	void set_default_value(float p_val);
	float get_default_value() const { return default_value; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeMathFunc::Function);

// 30. Clamp
class AudioStreamDynamicNodeClamp : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeClamp, AudioStreamDynamicNode);

	float default_value = 0.0f;
	float min_value = 0.0f;
	float max_value = 1.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Clamp"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 3; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_default_value(float p_val);
	float get_default_value() const { return default_value; }

	void set_min_value(float p_min);
	float get_min_value() const { return min_value; }

	void set_max_value(float p_max);
	float get_max_value() const { return max_value; }
};

// 31. Lerp / InverseLerp / Smoothstep
class AudioStreamDynamicNodeLerp : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeLerp, AudioStreamDynamicNode);

public:
	enum Mode {
		MODE_LERP = 0,
		MODE_INVERSE_LERP = 1,
		MODE_SMOOTHSTEP = 2,
	};

private:
	Mode mode = MODE_LERP;
	float default_a = 0.0f;
	float default_b = 1.0f;
	float default_t = 0.5f;
	bool clamp_result = true;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Lerp"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 3; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_mode(Mode p_mode);
	Mode get_mode() const { return mode; }

	void set_default_a(float p_val);
	float get_default_a() const { return default_a; }

	void set_default_b(float p_val);
	float get_default_b() const { return default_b; }

	void set_default_t(float p_val);
	float get_default_t() const { return default_t; }

	void set_clamp_result(bool p_clamp);
	bool get_clamp_result() const { return clamp_result; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeLerp::Mode);

// 32. Compare
class AudioStreamDynamicNodeCompare : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeCompare, AudioStreamDynamicNode);

public:
	enum Comparison {
		CMP_GREATER = 0,
		CMP_GREATER_EQUAL = 1,
		CMP_LESS = 2,
		CMP_LESS_EQUAL = 3,
		CMP_EQUAL = 4,
		CMP_NOT_EQUAL = 5,
	};

private:
	Comparison comparison = CMP_GREATER;
	float default_a = 0.0f;
	float default_b = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Compare"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "a" : "b"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_BOOL; }
	virtual String get_output_port_name(int p_port) const override { return "result"; }

	void set_comparison(Comparison p_cmp);
	Comparison get_comparison() const { return comparison; }

	void set_default_a(float p_val);
	float get_default_a() const { return default_a; }

	void set_default_b(float p_val);
	float get_default_b() const { return default_b; }
};

VARIANT_ENUM_CAST(AudioStreamDynamicNodeCompare::Comparison);

// 33. Select Float
class AudioStreamDynamicNodeSelect : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeSelect, AudioStreamDynamicNode);

	bool default_condition = false;
	float default_true = 1.0f;
	float default_false = 0.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Select Float"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 3; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_BOOL : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "value"; }

	void set_default_condition(bool p_cond);
	bool get_default_condition() const { return default_condition; }

	void set_default_true(float p_val);
	float get_default_true() const { return default_true; }

	void set_default_false(float p_val);
	float get_default_false() const { return default_false; }
};

// 34. Gain (Audio DSP)
class AudioStreamDynamicNodeGain : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeGain, AudioStreamDynamicNode);

	float gain = 1.0f;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Gain"; }
	virtual String get_category() const override { return "DSP"; }

	virtual int get_input_port_count() const override { return 2; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override { return p_port == 0 ? "audio" : "gain"; }

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_gain(float p_gain);
	float get_gain() const { return gain; }
};

// 35. Remap (Linear range mapping with optional clamp)
class AudioStreamDynamicNodeRemap : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeRemap, AudioStreamDynamicNode);

	float in_min = 0.0f;
	float in_max = 1.0f;
	float out_min = 0.0f;
	float out_max = 1.0f;
	bool clamp_result = true;

protected:
	static void _bind_methods();

public:
	virtual String get_caption() const override { return "Remap"; }
	virtual String get_category() const override { return "Math"; }

	virtual int get_input_port_count() const override { return 5; }
	virtual PortType get_input_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_FLOAT; }
	virtual String get_output_port_name(int p_port) const override { return "Out"; }

	void set_in_min(float p_val);
	float get_in_min() const { return in_min; }

	void set_in_max(float p_val);
	float get_in_max() const { return in_max; }

	void set_out_min(float p_val);
	float get_out_min() const { return out_min; }

	void set_out_max(float p_val);
	float get_out_max() const { return out_max; }

	void set_clamp_result(bool p_clamp);
	bool get_clamp_result() const { return clamp_result; }
};

// 36. Equalizer (multi-band EQ with configurable band count & divider frequencies)
class AudioStreamDynamicNodeEqualizer : public AudioStreamDynamicNode {
	GDCLASS(AudioStreamDynamicNodeEqualizer, AudioStreamDynamicNode);

public:
	static constexpr int MAX_EQ_BANDS = 10;

private:
	int band_count = 5;
	PackedFloat32Array divider_frequencies;
	PackedFloat32Array band_gains_db;
	float mix = 1.0f;
	float output_gain = 1.0f;

	static PackedFloat32Array _sanitize_dividers(const PackedFloat32Array &p_freqs);

protected:
	static void _bind_methods();

public:
	AudioStreamDynamicNodeEqualizer();

	static PackedFloat32Array compute_default_dividers(int p_band_count);

	virtual String get_caption() const override { return "Equalizer"; }
	virtual String get_category() const override { return "DSP"; }

	virtual int get_input_port_count() const override { return 1 + band_count; }
	virtual PortType get_input_port_type(int p_port) const override { return p_port == 0 ? PORT_TYPE_AUDIO : PORT_TYPE_FLOAT; }
	virtual String get_input_port_name(int p_port) const override;

	virtual int get_output_port_count() const override { return 1; }
	virtual PortType get_output_port_type(int p_port) const override { return PORT_TYPE_AUDIO; }
	virtual String get_output_port_name(int p_port) const override { return "audio"; }

	void set_band_count(int p_count);
	int get_band_count() const { return band_count; }

	void set_divider_frequencies(const PackedFloat32Array &p_freqs);
	PackedFloat32Array get_divider_frequencies() const { return divider_frequencies; }

	void set_band_gains_db(const PackedFloat32Array &p_gains);
	PackedFloat32Array get_band_gains_db() const { return band_gains_db; }

	void set_band_gain_db(int p_band, float p_db);
	float get_band_gain_db(int p_band) const;

	void set_divider_frequency(int p_idx, float p_hz);
	float get_divider_frequency(int p_idx) const;

	void reset_default_dividers();
	void reset_flat();

	void set_mix(float p_mix);
	float get_mix() const { return mix; }

	void set_output_gain(float p_gain);
	float get_output_gain() const { return output_gain; }
};

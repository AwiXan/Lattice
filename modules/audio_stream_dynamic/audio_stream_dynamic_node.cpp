#include "audio_stream_dynamic_node.h"

#include "core/object/class_db.h"

void AudioStreamDynamicNode::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_caption"), &AudioStreamDynamicNode::get_caption);
	ClassDB::bind_method(D_METHOD("get_category"), &AudioStreamDynamicNode::get_category);
	ClassDB::bind_method(D_METHOD("get_input_port_count"), &AudioStreamDynamicNode::get_input_port_count);
	ClassDB::bind_method(D_METHOD("get_input_port_type", "port"), &AudioStreamDynamicNode::get_input_port_type);
	ClassDB::bind_method(D_METHOD("get_input_port_name", "port"), &AudioStreamDynamicNode::get_input_port_name);
	ClassDB::bind_method(D_METHOD("get_output_port_count"), &AudioStreamDynamicNode::get_output_port_count);
	ClassDB::bind_method(D_METHOD("get_output_port_type", "port"), &AudioStreamDynamicNode::get_output_port_type);
	ClassDB::bind_method(D_METHOD("get_output_port_name", "port"), &AudioStreamDynamicNode::get_output_port_name);

	BIND_ENUM_CONSTANT(PORT_TYPE_AUDIO);
	BIND_ENUM_CONSTANT(PORT_TYPE_FLOAT);
	BIND_ENUM_CONSTANT(PORT_TYPE_INT);
	BIND_ENUM_CONSTANT(PORT_TYPE_BOOL);
	BIND_ENUM_CONSTANT(PORT_TYPE_STRING);
	BIND_ENUM_CONSTANT(PORT_TYPE_TRIGGER);
	BIND_ENUM_CONSTANT(PORT_TYPE_MAX);

	BIND_ENUM_CONSTANT(STEAL_OLDEST);
	BIND_ENUM_CONSTANT(STEAL_QUIETEST);
	BIND_ENUM_CONSTANT(REJECT_NEW);
}

// 1. Output
void AudioStreamDynamicNodeOutput::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_gain", "gain"), &AudioStreamDynamicNodeOutput::set_gain);
	ClassDB::bind_method(D_METHOD("get_gain"), &AudioStreamDynamicNodeOutput::get_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01,or_greater"), "set_gain", "get_gain");
}

void AudioStreamDynamicNodeOutput::set_gain(float p_gain) {
	gain = MAX(0.0f, p_gain);
	emit_changed();
}

// 2. ParamFloat
void AudioStreamDynamicNodeParamFloat::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param_name", "name"), &AudioStreamDynamicNodeParamFloat::set_param_name);
	ClassDB::bind_method(D_METHOD("get_param_name"), &AudioStreamDynamicNodeParamFloat::get_param_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "param_name"), "set_param_name", "get_param_name");

	ClassDB::bind_method(D_METHOD("set_default_value", "value"), &AudioStreamDynamicNodeParamFloat::set_default_value);
	ClassDB::bind_method(D_METHOD("get_default_value"), &AudioStreamDynamicNodeParamFloat::get_default_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "default_value"), "set_default_value", "get_default_value");

	ClassDB::bind_method(D_METHOD("set_min_value", "min"), &AudioStreamDynamicNodeParamFloat::set_min_value);
	ClassDB::bind_method(D_METHOD("get_min_value"), &AudioStreamDynamicNodeParamFloat::get_min_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_value"), "set_min_value", "get_min_value");

	ClassDB::bind_method(D_METHOD("set_max_value", "max"), &AudioStreamDynamicNodeParamFloat::set_max_value);
	ClassDB::bind_method(D_METHOD("get_max_value"), &AudioStreamDynamicNodeParamFloat::get_max_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_value"), "set_max_value", "get_max_value");
}

void AudioStreamDynamicNodeParamFloat::set_param_name(const StringName &p_name) {
	param_name = p_name;
	emit_changed();
}

void AudioStreamDynamicNodeParamFloat::set_default_value(float p_val) {
	default_value = p_val;
	emit_changed();
}

void AudioStreamDynamicNodeParamFloat::set_min_value(float p_min) {
	min_value = p_min;
	emit_changed();
}

void AudioStreamDynamicNodeParamFloat::set_max_value(float p_max) {
	max_value = p_max;
	emit_changed();
}

// 3. ParamInt
void AudioStreamDynamicNodeParamInt::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param_name", "name"), &AudioStreamDynamicNodeParamInt::set_param_name);
	ClassDB::bind_method(D_METHOD("get_param_name"), &AudioStreamDynamicNodeParamInt::get_param_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "param_name"), "set_param_name", "get_param_name");

	ClassDB::bind_method(D_METHOD("set_default_value", "value"), &AudioStreamDynamicNodeParamInt::set_default_value);
	ClassDB::bind_method(D_METHOD("get_default_value"), &AudioStreamDynamicNodeParamInt::get_default_value);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "default_value"), "set_default_value", "get_default_value");

	ClassDB::bind_method(D_METHOD("set_min_value", "min"), &AudioStreamDynamicNodeParamInt::set_min_value);
	ClassDB::bind_method(D_METHOD("get_min_value"), &AudioStreamDynamicNodeParamInt::get_min_value);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "min_value"), "set_min_value", "get_min_value");

	ClassDB::bind_method(D_METHOD("set_max_value", "max"), &AudioStreamDynamicNodeParamInt::set_max_value);
	ClassDB::bind_method(D_METHOD("get_max_value"), &AudioStreamDynamicNodeParamInt::get_max_value);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_value"), "set_max_value", "get_max_value");
}

void AudioStreamDynamicNodeParamInt::set_param_name(const StringName &p_name) {
	param_name = p_name;
	emit_changed();
}

void AudioStreamDynamicNodeParamInt::set_default_value(int p_val) {
	default_value = p_val;
	emit_changed();
}

void AudioStreamDynamicNodeParamInt::set_min_value(int p_min) {
	min_value = p_min;
	emit_changed();
}

void AudioStreamDynamicNodeParamInt::set_max_value(int p_max) {
	max_value = p_max;
	emit_changed();
}

// 4. ParamBool
void AudioStreamDynamicNodeParamBool::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param_name", "name"), &AudioStreamDynamicNodeParamBool::set_param_name);
	ClassDB::bind_method(D_METHOD("get_param_name"), &AudioStreamDynamicNodeParamBool::get_param_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "param_name"), "set_param_name", "get_param_name");

	ClassDB::bind_method(D_METHOD("set_default_value", "value"), &AudioStreamDynamicNodeParamBool::set_default_value);
	ClassDB::bind_method(D_METHOD("get_default_value"), &AudioStreamDynamicNodeParamBool::get_default_value);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "default_value"), "set_default_value", "get_default_value");
}

void AudioStreamDynamicNodeParamBool::set_param_name(const StringName &p_name) {
	param_name = p_name;
	emit_changed();
}

void AudioStreamDynamicNodeParamBool::set_default_value(bool p_val) {
	default_value = p_val;
	emit_changed();
}

// 5. ParamString
void AudioStreamDynamicNodeParamString::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param_name", "name"), &AudioStreamDynamicNodeParamString::set_param_name);
	ClassDB::bind_method(D_METHOD("get_param_name"), &AudioStreamDynamicNodeParamString::get_param_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "param_name"), "set_param_name", "get_param_name");

	ClassDB::bind_method(D_METHOD("set_default_value", "value"), &AudioStreamDynamicNodeParamString::set_default_value);
	ClassDB::bind_method(D_METHOD("get_default_value"), &AudioStreamDynamicNodeParamString::get_default_value);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "default_value"), "set_default_value", "get_default_value");

	ClassDB::bind_method(D_METHOD("set_options", "options"), &AudioStreamDynamicNodeParamString::set_options);
	ClassDB::bind_method(D_METHOD("get_options"), &AudioStreamDynamicNodeParamString::get_options);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "options"), "set_options", "get_options");
}

void AudioStreamDynamicNodeParamString::set_param_name(const StringName &p_name) {
	param_name = p_name;
	emit_changed();
}

void AudioStreamDynamicNodeParamString::set_default_value(const String &p_val) {
	default_value = p_val;
	emit_changed();
}

void AudioStreamDynamicNodeParamString::set_options(const PackedStringArray &p_options) {
	options = p_options;
	emit_changed();
}

// 6. TriggerInput
void AudioStreamDynamicNodeTriggerInput::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_param_name", "name"), &AudioStreamDynamicNodeTriggerInput::set_param_name);
	ClassDB::bind_method(D_METHOD("get_param_name"), &AudioStreamDynamicNodeTriggerInput::get_param_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "param_name"), "set_param_name", "get_param_name");
}

void AudioStreamDynamicNodeTriggerInput::set_param_name(const StringName &p_name) {
	param_name = p_name;
	emit_changed();
}

// 7. WavePlayer
AudioStreamDynamicNode::PortType AudioStreamDynamicNodeWavePlayer::get_input_port_type(int p_port) const {
	switch (p_port) {
		case 0:
		case 1:
			return PORT_TYPE_TRIGGER;
		default:
			return PORT_TYPE_FLOAT;
	}
}

String AudioStreamDynamicNodeWavePlayer::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			return "trigger";
		case 1:
			return "stop";
		case 2:
			return "pitch";
		case 3:
			return "gain";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeWavePlayer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_stream", "stream"), &AudioStreamDynamicNodeWavePlayer::set_stream);
	ClassDB::bind_method(D_METHOD("get_stream"), &AudioStreamDynamicNodeWavePlayer::get_stream);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "stream", PROPERTY_HINT_RESOURCE_TYPE, "AudioStream"), "set_stream", "get_stream");

	ClassDB::bind_method(D_METHOD("set_loop", "loop"), &AudioStreamDynamicNodeWavePlayer::set_loop);
	ClassDB::bind_method(D_METHOD("get_loop"), &AudioStreamDynamicNodeWavePlayer::get_loop);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "get_loop");

	ClassDB::bind_method(D_METHOD("set_pitch_scale", "pitch"), &AudioStreamDynamicNodeWavePlayer::set_pitch_scale);
	ClassDB::bind_method(D_METHOD("get_pitch_scale"), &AudioStreamDynamicNodeWavePlayer::get_pitch_scale);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "pitch_scale", PROPERTY_HINT_RANGE, "0.05,4.0,0.01,or_greater"), "set_pitch_scale", "get_pitch_scale");

	ClassDB::bind_method(D_METHOD("set_gain", "gain"), &AudioStreamDynamicNodeWavePlayer::set_gain);
	ClassDB::bind_method(D_METHOD("get_gain"), &AudioStreamDynamicNodeWavePlayer::get_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01,or_greater"), "set_gain", "get_gain");

	ClassDB::bind_method(D_METHOD("set_start_offset", "offset"), &AudioStreamDynamicNodeWavePlayer::set_start_offset);
	ClassDB::bind_method(D_METHOD("get_start_offset"), &AudioStreamDynamicNodeWavePlayer::get_start_offset);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "start_offset", PROPERTY_HINT_RANGE, "0.0,60.0,0.001,or_greater"), "set_start_offset", "get_start_offset");

	ClassDB::bind_method(D_METHOD("set_start_offset_jitter_sec", "offset"), &AudioStreamDynamicNodeWavePlayer::set_start_offset_jitter_sec);
	ClassDB::bind_method(D_METHOD("get_start_offset_jitter_sec"), &AudioStreamDynamicNodeWavePlayer::get_start_offset_jitter_sec);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "start_offset_jitter_sec", PROPERTY_HINT_RANGE, "0.0,60.0,0.001,or_greater"), "set_start_offset_jitter_sec", "get_start_offset_jitter_sec");

	ClassDB::bind_method(D_METHOD("set_random_start_offset", "offset"), &AudioStreamDynamicNodeWavePlayer::set_random_start_offset);
	ClassDB::bind_method(D_METHOD("get_random_start_offset"), &AudioStreamDynamicNodeWavePlayer::get_random_start_offset);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "random_start_offset", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_random_start_offset", "get_random_start_offset");

	ClassDB::bind_method(D_METHOD("set_cubic_interpolation", "cubic"), &AudioStreamDynamicNodeWavePlayer::set_cubic_interpolation);
	ClassDB::bind_method(D_METHOD("get_cubic_interpolation"), &AudioStreamDynamicNodeWavePlayer::get_cubic_interpolation);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cubic_interpolation"), "set_cubic_interpolation", "get_cubic_interpolation");

	ClassDB::bind_method(D_METHOD("set_play_on_start", "play"), &AudioStreamDynamicNodeWavePlayer::set_play_on_start);
	ClassDB::bind_method(D_METHOD("get_play_on_start"), &AudioStreamDynamicNodeWavePlayer::get_play_on_start);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "play_on_start"), "set_play_on_start", "get_play_on_start");

	ClassDB::bind_method(D_METHOD("set_max_voices", "voices"), &AudioStreamDynamicNodeWavePlayer::set_max_voices);
	ClassDB::bind_method(D_METHOD("get_max_voices"), &AudioStreamDynamicNodeWavePlayer::get_max_voices);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_voices", PROPERTY_HINT_RANGE, "1,16,1"), "set_max_voices", "get_max_voices");

	ClassDB::bind_method(D_METHOD("set_voice_steal_mode", "mode"), &AudioStreamDynamicNodeWavePlayer::set_voice_steal_mode);
	ClassDB::bind_method(D_METHOD("get_voice_steal_mode"), &AudioStreamDynamicNodeWavePlayer::get_voice_steal_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "voice_steal_mode", PROPERTY_HINT_ENUM, "Steal Oldest,Steal Quietest,Reject New"), "set_voice_steal_mode", "get_voice_steal_mode");

	ClassDB::bind_method(D_METHOD("set_steal_fade_ms", "ms"), &AudioStreamDynamicNodeWavePlayer::set_steal_fade_ms);
	ClassDB::bind_method(D_METHOD("get_steal_fade_ms"), &AudioStreamDynamicNodeWavePlayer::get_steal_fade_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "steal_fade_ms", PROPERTY_HINT_RANGE, "0.0,50.0,0.1"), "set_steal_fade_ms", "get_steal_fade_ms");

	ClassDB::bind_method(D_METHOD("set_pitch_range", "range"), &AudioStreamDynamicNodeWavePlayer::set_pitch_range);
	ClassDB::bind_method(D_METHOD("get_pitch_range"), &AudioStreamDynamicNodeWavePlayer::get_pitch_range);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "pitch_range"), "set_pitch_range", "get_pitch_range");

	ClassDB::bind_method(D_METHOD("set_gain_range", "range"), &AudioStreamDynamicNodeWavePlayer::set_gain_range);
	ClassDB::bind_method(D_METHOD("get_gain_range"), &AudioStreamDynamicNodeWavePlayer::get_gain_range);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "gain_range"), "set_gain_range", "get_gain_range");
}

void AudioStreamDynamicNodeWavePlayer::set_stream(const Ref<AudioStream> &p_stream) {
	stream = p_stream;
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_loop(bool p_loop) {
	loop = p_loop;
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_pitch_scale(float p_pitch) {
	pitch_scale = MAX(0.01f, p_pitch);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_gain(float p_gain) {
	gain = MAX(0.0f, p_gain);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_start_offset(float p_offset) {
	start_offset = MAX(0.0f, p_offset);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_start_offset_jitter_sec(float p_offset) {
	start_offset_jitter_sec = MAX(0.0f, p_offset);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_random_start_offset(float p_offset) {
	set_start_offset_jitter_sec(p_offset);
}

void AudioStreamDynamicNodeWavePlayer::set_cubic_interpolation(bool p_cubic) {
	cubic_interpolation = p_cubic;
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_play_on_start(bool p_play) {
	play_on_start = p_play;
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_max_voices(int p_voices) {
	max_voices = CLAMP(p_voices, 1, 16);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_voice_steal_mode(VoiceStealMode p_mode) {
	voice_steal_mode = p_mode;
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_steal_fade_ms(float p_ms) {
	steal_fade_ms = CLAMP(p_ms, 0.0f, 100.0f);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_pitch_range(const Vector2 &p_range) {
	float lo = MAX(0.05f, MIN(p_range.x, p_range.y));
	float hi = MAX(lo, MAX(p_range.x, p_range.y));
	pitch_range = Vector2(lo, hi);
	emit_changed();
}

void AudioStreamDynamicNodeWavePlayer::set_gain_range(const Vector2 &p_range) {
	float lo = MAX(0.0f, MIN(p_range.x, p_range.y));
	float hi = MAX(lo, MAX(p_range.x, p_range.y));
	gain_range = Vector2(lo, hi);
	emit_changed();
}

// 8. RandomContainer
AudioStreamDynamicNode::PortType AudioStreamDynamicNodeRandomContainer::get_input_port_type(int p_port) const {
	switch (p_port) {
		case 0:
		case 1:
			return PORT_TYPE_TRIGGER;
		default:
			return PORT_TYPE_FLOAT;
	}
}

String AudioStreamDynamicNodeRandomContainer::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			return "trigger";
		case 1:
			return "stop";
		case 2:
			return "pitch";
		case 3:
			return "gain";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeRandomContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_streams", "streams"), &AudioStreamDynamicNodeRandomContainer::set_streams);
	ClassDB::bind_method(D_METHOD("get_streams"), &AudioStreamDynamicNodeRandomContainer::get_streams);
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "streams", PROPERTY_HINT_ARRAY_TYPE, "AudioStream"), "set_streams", "get_streams");

	ClassDB::bind_method(D_METHOD("set_weights", "weights"), &AudioStreamDynamicNodeRandomContainer::set_weights);
	ClassDB::bind_method(D_METHOD("get_weights"), &AudioStreamDynamicNodeRandomContainer::get_weights);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "weights"), "set_weights", "get_weights");

	ClassDB::bind_method(D_METHOD("set_avoid_recent_count", "n"), &AudioStreamDynamicNodeRandomContainer::set_avoid_recent_count);
	ClassDB::bind_method(D_METHOD("get_avoid_recent_count"), &AudioStreamDynamicNodeRandomContainer::get_avoid_recent_count);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "avoid_recent_count", PROPERTY_HINT_RANGE, "0,15,1"), "set_avoid_recent_count", "get_avoid_recent_count");

	ClassDB::bind_method(D_METHOD("set_avoid_recent_n", "n"), &AudioStreamDynamicNodeRandomContainer::set_avoid_recent_n);
	ClassDB::bind_method(D_METHOD("get_avoid_recent_n"), &AudioStreamDynamicNodeRandomContainer::get_avoid_recent_n);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "avoid_recent_n", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_avoid_recent_n", "get_avoid_recent_n");

	ClassDB::bind_method(D_METHOD("set_pitch_range", "range"), &AudioStreamDynamicNodeRandomContainer::set_pitch_range);
	ClassDB::bind_method(D_METHOD("get_pitch_range"), &AudioStreamDynamicNodeRandomContainer::get_pitch_range);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "pitch_range"), "set_pitch_range", "get_pitch_range");

	ClassDB::bind_method(D_METHOD("set_gain_range", "range"), &AudioStreamDynamicNodeRandomContainer::set_gain_range);
	ClassDB::bind_method(D_METHOD("get_gain_range"), &AudioStreamDynamicNodeRandomContainer::get_gain_range);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "gain_range"), "set_gain_range", "get_gain_range");

	ClassDB::bind_method(D_METHOD("set_pitch_min", "min"), &AudioStreamDynamicNodeRandomContainer::set_pitch_min);
	ClassDB::bind_method(D_METHOD("get_pitch_min"), &AudioStreamDynamicNodeRandomContainer::get_pitch_min);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "pitch_min", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_pitch_min", "get_pitch_min");

	ClassDB::bind_method(D_METHOD("set_pitch_max", "max"), &AudioStreamDynamicNodeRandomContainer::set_pitch_max);
	ClassDB::bind_method(D_METHOD("get_pitch_max"), &AudioStreamDynamicNodeRandomContainer::get_pitch_max);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "pitch_max", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_pitch_max", "get_pitch_max");

	ClassDB::bind_method(D_METHOD("set_gain_min_db", "db"), &AudioStreamDynamicNodeRandomContainer::set_gain_min_db);
	ClassDB::bind_method(D_METHOD("get_gain_min_db"), &AudioStreamDynamicNodeRandomContainer::get_gain_min_db);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain_min_db", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_gain_min_db", "get_gain_min_db");

	ClassDB::bind_method(D_METHOD("set_gain_max_db", "db"), &AudioStreamDynamicNodeRandomContainer::set_gain_max_db);
	ClassDB::bind_method(D_METHOD("get_gain_max_db"), &AudioStreamDynamicNodeRandomContainer::get_gain_max_db);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain_max_db", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "set_gain_max_db", "get_gain_max_db");

	ClassDB::bind_method(D_METHOD("set_loop", "loop"), &AudioStreamDynamicNodeRandomContainer::set_loop);
	ClassDB::bind_method(D_METHOD("get_loop"), &AudioStreamDynamicNodeRandomContainer::get_loop);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "get_loop");

	ClassDB::bind_method(D_METHOD("set_play_on_start", "play"), &AudioStreamDynamicNodeRandomContainer::set_play_on_start);
	ClassDB::bind_method(D_METHOD("get_play_on_start"), &AudioStreamDynamicNodeRandomContainer::get_play_on_start);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "play_on_start"), "set_play_on_start", "get_play_on_start");

	ClassDB::bind_method(D_METHOD("set_max_voices", "voices"), &AudioStreamDynamicNodeRandomContainer::set_max_voices);
	ClassDB::bind_method(D_METHOD("get_max_voices"), &AudioStreamDynamicNodeRandomContainer::get_max_voices);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_voices", PROPERTY_HINT_RANGE, "1,16,1"), "set_max_voices", "get_max_voices");

	ClassDB::bind_method(D_METHOD("set_voice_steal_mode", "mode"), &AudioStreamDynamicNodeRandomContainer::set_voice_steal_mode);
	ClassDB::bind_method(D_METHOD("get_voice_steal_mode"), &AudioStreamDynamicNodeRandomContainer::get_voice_steal_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "voice_steal_mode", PROPERTY_HINT_ENUM, "Steal Oldest,Steal Quietest,Reject New"), "set_voice_steal_mode", "get_voice_steal_mode");

	ClassDB::bind_method(D_METHOD("set_steal_fade_ms", "ms"), &AudioStreamDynamicNodeRandomContainer::set_steal_fade_ms);
	ClassDB::bind_method(D_METHOD("get_steal_fade_ms"), &AudioStreamDynamicNodeRandomContainer::get_steal_fade_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "steal_fade_ms", PROPERTY_HINT_RANGE, "0.0,50.0,0.1"), "set_steal_fade_ms", "get_steal_fade_ms");

	ClassDB::bind_method(D_METHOD("set_start_offset_jitter_sec", "offset"), &AudioStreamDynamicNodeRandomContainer::set_start_offset_jitter_sec);
	ClassDB::bind_method(D_METHOD("get_start_offset_jitter_sec"), &AudioStreamDynamicNodeRandomContainer::get_start_offset_jitter_sec);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "start_offset_jitter_sec", PROPERTY_HINT_RANGE, "0.0,60.0,0.001,or_greater"), "set_start_offset_jitter_sec", "get_start_offset_jitter_sec");
}

void AudioStreamDynamicNodeRandomContainer::set_streams(const TypedArray<AudioStream> &p_streams) {
	streams = p_streams;
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_weights(const PackedFloat32Array &p_weights) {
	weights = p_weights;
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_avoid_recent_count(int p_n) {
	avoid_recent_count = CLAMP(p_n, 0, 15);
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_avoid_recent_n(int p_n) {
	set_avoid_recent_count(p_n);
}

void AudioStreamDynamicNodeRandomContainer::set_pitch_range(const Vector2 &p_range) {
	float lo = MAX(0.05f, MIN(p_range.x, p_range.y));
	float hi = MAX(lo, MAX(p_range.x, p_range.y));
	pitch_range = Vector2(lo, hi);
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_gain_range(const Vector2 &p_range) {
	float lo = MAX(0.0f, MIN(p_range.x, p_range.y));
	float hi = MAX(lo, MAX(p_range.x, p_range.y));
	gain_range = Vector2(lo, hi);
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_pitch_min(float p_min) {
	pitch_range.x = MAX(0.05f, p_min);
	if (pitch_range.y < pitch_range.x) {
		pitch_range.y = pitch_range.x;
	}
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_pitch_max(float p_max) {
	pitch_range.y = MAX(pitch_range.x, MAX(0.05f, p_max));
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_gain_min_db(float p_db) {
	gain_range.x = Math::db_to_linear(p_db);
	if (gain_range.y < gain_range.x) {
		gain_range.y = gain_range.x;
	}
	emit_changed();
}

float AudioStreamDynamicNodeRandomContainer::get_gain_min_db() const {
	return Math::linear_to_db(MAX(1e-5f, gain_range.x));
}

void AudioStreamDynamicNodeRandomContainer::set_gain_max_db(float p_db) {
	gain_range.y = MAX(gain_range.x, Math::db_to_linear(p_db));
	emit_changed();
}

float AudioStreamDynamicNodeRandomContainer::get_gain_max_db() const {
	return Math::linear_to_db(MAX(1e-5f, gain_range.y));
}

void AudioStreamDynamicNodeRandomContainer::set_loop(bool p_loop) {
	loop = p_loop;
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_play_on_start(bool p_play) {
	play_on_start = p_play;
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_max_voices(int p_voices) {
	max_voices = CLAMP(p_voices, 1, 16);
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_voice_steal_mode(VoiceStealMode p_mode) {
	voice_steal_mode = p_mode;
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_steal_fade_ms(float p_ms) {
	steal_fade_ms = CLAMP(p_ms, 0.0f, 100.0f);
	emit_changed();
}

void AudioStreamDynamicNodeRandomContainer::set_start_offset_jitter_sec(float p_offset) {
	start_offset_jitter_sec = MAX(0.0f, p_offset);
	emit_changed();
}

// 9. SequenceContainer
AudioStreamDynamicNode::PortType AudioStreamDynamicNodeSequenceContainer::get_input_port_type(int p_port) const {
	switch (p_port) {
		case 0:
		case 1:
			return PORT_TYPE_TRIGGER;
		default:
			return PORT_TYPE_FLOAT;
	}
}

String AudioStreamDynamicNodeSequenceContainer::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			return "trigger";
		case 1:
			return "reset";
		case 2:
			return "pitch";
		case 3:
			return "gain";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeSequenceContainer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_streams", "streams"), &AudioStreamDynamicNodeSequenceContainer::set_streams);
	ClassDB::bind_method(D_METHOD("get_streams"), &AudioStreamDynamicNodeSequenceContainer::get_streams);
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "streams", PROPERTY_HINT_ARRAY_TYPE, "AudioStream"), "set_streams", "get_streams");

	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &AudioStreamDynamicNodeSequenceContainer::set_mode);
	ClassDB::bind_method(D_METHOD("get_mode"), &AudioStreamDynamicNodeSequenceContainer::get_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Loop,PingPong,Clamp"), "set_mode", "get_mode");

	ClassDB::bind_method(D_METHOD("set_reset_timeout", "seconds"), &AudioStreamDynamicNodeSequenceContainer::set_reset_timeout);
	ClassDB::bind_method(D_METHOD("get_reset_timeout"), &AudioStreamDynamicNodeSequenceContainer::get_reset_timeout);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reset_timeout", PROPERTY_HINT_RANGE, "0.0,30.0,0.05,or_greater"), "set_reset_timeout", "get_reset_timeout");

	ClassDB::bind_method(D_METHOD("set_pitch_scale", "pitch"), &AudioStreamDynamicNodeSequenceContainer::set_pitch_scale);
	ClassDB::bind_method(D_METHOD("get_pitch_scale"), &AudioStreamDynamicNodeSequenceContainer::get_pitch_scale);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "pitch_scale", PROPERTY_HINT_RANGE, "0.05,4.0,0.01,or_greater"), "set_pitch_scale", "get_pitch_scale");

	ClassDB::bind_method(D_METHOD("set_gain", "gain"), &AudioStreamDynamicNodeSequenceContainer::set_gain);
	ClassDB::bind_method(D_METHOD("get_gain"), &AudioStreamDynamicNodeSequenceContainer::get_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01,or_greater"), "set_gain", "get_gain");

	ClassDB::bind_method(D_METHOD("set_play_on_start", "play"), &AudioStreamDynamicNodeSequenceContainer::set_play_on_start);
	ClassDB::bind_method(D_METHOD("get_play_on_start"), &AudioStreamDynamicNodeSequenceContainer::get_play_on_start);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "play_on_start"), "set_play_on_start", "get_play_on_start");

	ClassDB::bind_method(D_METHOD("set_max_voices", "voices"), &AudioStreamDynamicNodeSequenceContainer::set_max_voices);
	ClassDB::bind_method(D_METHOD("get_max_voices"), &AudioStreamDynamicNodeSequenceContainer::get_max_voices);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_voices", PROPERTY_HINT_RANGE, "1,16,1"), "set_max_voices", "get_max_voices");

	ClassDB::bind_method(D_METHOD("set_voice_steal_mode", "mode"), &AudioStreamDynamicNodeSequenceContainer::set_voice_steal_mode);
	ClassDB::bind_method(D_METHOD("get_voice_steal_mode"), &AudioStreamDynamicNodeSequenceContainer::get_voice_steal_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "voice_steal_mode", PROPERTY_HINT_ENUM, "Steal Oldest,Steal Quietest,Reject New"), "set_voice_steal_mode", "get_voice_steal_mode");

	ClassDB::bind_method(D_METHOD("set_steal_fade_ms", "ms"), &AudioStreamDynamicNodeSequenceContainer::set_steal_fade_ms);
	ClassDB::bind_method(D_METHOD("get_steal_fade_ms"), &AudioStreamDynamicNodeSequenceContainer::get_steal_fade_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "steal_fade_ms", PROPERTY_HINT_RANGE, "0.0,50.0,0.1"), "set_steal_fade_ms", "get_steal_fade_ms");

	ClassDB::bind_method(D_METHOD("set_pitch_range", "range"), &AudioStreamDynamicNodeSequenceContainer::set_pitch_range);
	ClassDB::bind_method(D_METHOD("get_pitch_range"), &AudioStreamDynamicNodeSequenceContainer::get_pitch_range);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "pitch_range"), "set_pitch_range", "get_pitch_range");

	ClassDB::bind_method(D_METHOD("set_gain_range", "range"), &AudioStreamDynamicNodeSequenceContainer::set_gain_range);
	ClassDB::bind_method(D_METHOD("get_gain_range"), &AudioStreamDynamicNodeSequenceContainer::get_gain_range);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "gain_range"), "set_gain_range", "get_gain_range");

	ClassDB::bind_method(D_METHOD("set_start_offset_jitter_sec", "offset"), &AudioStreamDynamicNodeSequenceContainer::set_start_offset_jitter_sec);
	ClassDB::bind_method(D_METHOD("get_start_offset_jitter_sec"), &AudioStreamDynamicNodeSequenceContainer::get_start_offset_jitter_sec);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "start_offset_jitter_sec", PROPERTY_HINT_RANGE, "0.0,60.0,0.001,or_greater"), "set_start_offset_jitter_sec", "get_start_offset_jitter_sec");

	BIND_ENUM_CONSTANT(MODE_LOOP);
	BIND_ENUM_CONSTANT(MODE_PING_PONG);
	BIND_ENUM_CONSTANT(MODE_CLAMP);
}

void AudioStreamDynamicNodeSequenceContainer::set_streams(const TypedArray<AudioStream> &p_streams) {
	streams = p_streams;
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_mode(Mode p_mode) {
	mode = p_mode;
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_reset_timeout(float p_sec) {
	reset_timeout = MAX(0.0f, p_sec);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_pitch_scale(float p_pitch) {
	pitch_scale = MAX(0.01f, p_pitch);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_gain(float p_gain) {
	gain = MAX(0.0f, p_gain);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_play_on_start(bool p_play) {
	play_on_start = p_play;
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_max_voices(int p_voices) {
	max_voices = CLAMP(p_voices, 1, 16);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_voice_steal_mode(VoiceStealMode p_mode) {
	voice_steal_mode = p_mode;
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_steal_fade_ms(float p_ms) {
	steal_fade_ms = CLAMP(p_ms, 0.0f, 100.0f);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_pitch_range(const Vector2 &p_range) {
	float lo = MAX(0.05f, MIN(p_range.x, p_range.y));
	float hi = MAX(lo, MAX(p_range.x, p_range.y));
	pitch_range = Vector2(lo, hi);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_gain_range(const Vector2 &p_range) {
	float lo = MAX(0.0f, MIN(p_range.x, p_range.y));
	float hi = MAX(lo, MAX(p_range.x, p_range.y));
	gain_range = Vector2(lo, hi);
	emit_changed();
}

void AudioStreamDynamicNodeSequenceContainer::set_start_offset_jitter_sec(float p_offset) {
	start_offset_jitter_sec = MAX(0.0f, p_offset);
	emit_changed();
}

// 10. StitchPlayer
AudioStreamDynamicNode::PortType AudioStreamDynamicNodeStitchPlayer::get_input_port_type(int p_port) const {
	switch (p_port) {
		case 0:
		case 1:
			return PORT_TYPE_TRIGGER;
		default:
			return PORT_TYPE_FLOAT;
	}
}

String AudioStreamDynamicNodeStitchPlayer::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			return "trigger";
		case 1:
			return "on_stop";
		case 2:
			return "pitch";
		case 3:
			return "gain";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeStitchPlayer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_intro_stream", "stream"), &AudioStreamDynamicNodeStitchPlayer::set_intro_stream);
	ClassDB::bind_method(D_METHOD("get_intro_stream"), &AudioStreamDynamicNodeStitchPlayer::get_intro_stream);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "intro_stream", PROPERTY_HINT_RESOURCE_TYPE, "AudioStream"), "set_intro_stream", "get_intro_stream");

	ClassDB::bind_method(D_METHOD("set_loop_stream", "stream"), &AudioStreamDynamicNodeStitchPlayer::set_loop_stream);
	ClassDB::bind_method(D_METHOD("get_loop_stream"), &AudioStreamDynamicNodeStitchPlayer::get_loop_stream);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "loop_stream", PROPERTY_HINT_RESOURCE_TYPE, "AudioStream"), "set_loop_stream", "get_loop_stream");

	ClassDB::bind_method(D_METHOD("set_outro_stream", "stream"), &AudioStreamDynamicNodeStitchPlayer::set_outro_stream);
	ClassDB::bind_method(D_METHOD("get_outro_stream"), &AudioStreamDynamicNodeStitchPlayer::get_outro_stream);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "outro_stream", PROPERTY_HINT_RESOURCE_TYPE, "AudioStream"), "set_outro_stream", "get_outro_stream");

	ClassDB::bind_method(D_METHOD("set_crossfade_ms", "ms"), &AudioStreamDynamicNodeStitchPlayer::set_crossfade_ms);
	ClassDB::bind_method(D_METHOD("get_crossfade_ms"), &AudioStreamDynamicNodeStitchPlayer::get_crossfade_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "crossfade_ms", PROPERTY_HINT_RANGE, "0.0,200.0,0.5"), "set_crossfade_ms", "get_crossfade_ms");

	ClassDB::bind_method(D_METHOD("set_pitch_scale", "pitch"), &AudioStreamDynamicNodeStitchPlayer::set_pitch_scale);
	ClassDB::bind_method(D_METHOD("get_pitch_scale"), &AudioStreamDynamicNodeStitchPlayer::get_pitch_scale);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "pitch_scale", PROPERTY_HINT_RANGE, "0.05,4.0,0.01,or_greater"), "set_pitch_scale", "get_pitch_scale");

	ClassDB::bind_method(D_METHOD("set_gain", "gain"), &AudioStreamDynamicNodeStitchPlayer::set_gain);
	ClassDB::bind_method(D_METHOD("get_gain"), &AudioStreamDynamicNodeStitchPlayer::get_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01,or_greater"), "set_gain", "get_gain");

	ClassDB::bind_method(D_METHOD("set_play_on_start", "play"), &AudioStreamDynamicNodeStitchPlayer::set_play_on_start);
	ClassDB::bind_method(D_METHOD("get_play_on_start"), &AudioStreamDynamicNodeStitchPlayer::get_play_on_start);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "play_on_start"), "set_play_on_start", "get_play_on_start");
}

void AudioStreamDynamicNodeStitchPlayer::set_intro_stream(const Ref<AudioStream> &p_stream) {
	intro_stream = p_stream;
	emit_changed();
}

void AudioStreamDynamicNodeStitchPlayer::set_loop_stream(const Ref<AudioStream> &p_stream) {
	loop_stream = p_stream;
	emit_changed();
}

void AudioStreamDynamicNodeStitchPlayer::set_outro_stream(const Ref<AudioStream> &p_stream) {
	outro_stream = p_stream;
	emit_changed();
}

void AudioStreamDynamicNodeStitchPlayer::set_crossfade_ms(float p_ms) {
	crossfade_ms = CLAMP(p_ms, 0.0f, 500.0f);
	emit_changed();
}

void AudioStreamDynamicNodeStitchPlayer::set_pitch_scale(float p_pitch) {
	pitch_scale = MAX(0.01f, p_pitch);
	emit_changed();
}

void AudioStreamDynamicNodeStitchPlayer::set_gain(float p_gain) {
	gain = MAX(0.0f, p_gain);
	emit_changed();
}

void AudioStreamDynamicNodeStitchPlayer::set_play_on_start(bool p_play) {
	play_on_start = p_play;
	emit_changed();
}

// 11. Oscillator
void AudioStreamDynamicNodeOscillator::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_waveform", "waveform"), &AudioStreamDynamicNodeOscillator::set_waveform);
	ClassDB::bind_method(D_METHOD("get_waveform"), &AudioStreamDynamicNodeOscillator::get_waveform);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "waveform", PROPERTY_HINT_ENUM, "Sine,Saw,Square,Triangle"), "set_waveform", "get_waveform");

	ClassDB::bind_method(D_METHOD("set_frequency", "hz"), &AudioStreamDynamicNodeOscillator::set_frequency);
	ClassDB::bind_method(D_METHOD("get_frequency"), &AudioStreamDynamicNodeOscillator::get_frequency);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "frequency", PROPERTY_HINT_RANGE, "20.0,16000.0,0.5,exp"), "set_frequency", "get_frequency");

	ClassDB::bind_method(D_METHOD("set_gain", "gain"), &AudioStreamDynamicNodeOscillator::set_gain);
	ClassDB::bind_method(D_METHOD("get_gain"), &AudioStreamDynamicNodeOscillator::get_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01,or_greater"), "set_gain", "get_gain");

	BIND_ENUM_CONSTANT(WAVE_SINE);
	BIND_ENUM_CONSTANT(WAVE_SAW);
	BIND_ENUM_CONSTANT(WAVE_SQUARE);
	BIND_ENUM_CONSTANT(WAVE_TRIANGLE);
}

void AudioStreamDynamicNodeOscillator::set_waveform(Waveform p_waveform) {
	waveform = p_waveform;
	emit_changed();
}

void AudioStreamDynamicNodeOscillator::set_frequency(float p_freq) {
	frequency = CLAMP(p_freq, 1.0f, 20000.0f);
	emit_changed();
}

void AudioStreamDynamicNodeOscillator::set_gain(float p_gain) {
	gain = MAX(0.0f, p_gain);
	emit_changed();
}

// 12. NoiseGenerator
void AudioStreamDynamicNodeNoiseGenerator::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_noise_type", "type"), &AudioStreamDynamicNodeNoiseGenerator::set_noise_type);
	ClassDB::bind_method(D_METHOD("get_noise_type"), &AudioStreamDynamicNodeNoiseGenerator::get_noise_type);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "noise_type", PROPERTY_HINT_ENUM, "White,Pink"), "set_noise_type", "get_noise_type");

	ClassDB::bind_method(D_METHOD("set_gain", "gain"), &AudioStreamDynamicNodeNoiseGenerator::set_gain);
	ClassDB::bind_method(D_METHOD("get_gain"), &AudioStreamDynamicNodeNoiseGenerator::get_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01,or_greater"), "set_gain", "get_gain");

	BIND_ENUM_CONSTANT(NOISE_WHITE);
	BIND_ENUM_CONSTANT(NOISE_PINK);
}

void AudioStreamDynamicNodeNoiseGenerator::set_noise_type(NoiseType p_type) {
	noise_type = p_type;
	emit_changed();
}

void AudioStreamDynamicNodeNoiseGenerator::set_gain(float p_gain) {
	gain = MAX(0.0f, p_gain);
	emit_changed();
}

// 13. Blend1D
AudioStreamDynamicNodeBlend1D::AudioStreamDynamicNodeBlend1D() {
	thresholds.push_back(0.0f);
	thresholds.push_back(1.0f);
}

String AudioStreamDynamicNodeBlend1D::get_input_port_name(int p_port) const {
	if (p_port == 0) {
		return "param";
	}
	return "in_" + itos(p_port - 1);
}

void AudioStreamDynamicNodeBlend1D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_input_count", "count"), &AudioStreamDynamicNodeBlend1D::set_input_count);
	ClassDB::bind_method(D_METHOD("get_input_count"), &AudioStreamDynamicNodeBlend1D::get_input_count);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "input_count", PROPERTY_HINT_RANGE, "2,8,1"), "set_input_count", "get_input_count");

	ClassDB::bind_method(D_METHOD("set_thresholds", "thresholds"), &AudioStreamDynamicNodeBlend1D::set_thresholds);
	ClassDB::bind_method(D_METHOD("get_thresholds"), &AudioStreamDynamicNodeBlend1D::get_thresholds);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "thresholds"), "set_thresholds", "get_thresholds");

	ClassDB::bind_method(D_METHOD("set_equal_power", "equal_power"), &AudioStreamDynamicNodeBlend1D::set_equal_power);
	ClassDB::bind_method(D_METHOD("get_equal_power"), &AudioStreamDynamicNodeBlend1D::get_equal_power);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "equal_power"), "set_equal_power", "get_equal_power");

	ClassDB::bind_method(D_METHOD("set_weight_curves", "curves"), &AudioStreamDynamicNodeBlend1D::set_weight_curves);
	ClassDB::bind_method(D_METHOD("get_weight_curves"), &AudioStreamDynamicNodeBlend1D::get_weight_curves);
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "weight_curves", PROPERTY_HINT_ARRAY_TYPE, "Curve"), "set_weight_curves", "get_weight_curves");
}

void AudioStreamDynamicNodeBlend1D::set_input_count(int p_count) {
	int clamped = CLAMP(p_count, 2, MAX_DYNAMIC_INPUTS);
	if (input_count == clamped) {
		return;
	}
	input_count = clamped;
	while (thresholds.size() < input_count) {
		float next_v = thresholds.is_empty() ? 0.0f : thresholds[thresholds.size() - 1] + 1.0f;
		thresholds.push_back(next_v);
	}
	if (thresholds.size() > input_count) {
		thresholds.resize(input_count);
	}
	notify_property_list_changed();
	emit_changed();
}

void AudioStreamDynamicNodeBlend1D::set_thresholds(const PackedFloat32Array &p_thresholds) {
	thresholds = p_thresholds;
	emit_changed();
}

void AudioStreamDynamicNodeBlend1D::set_equal_power(bool p_equal_power) {
	equal_power = p_equal_power;
	emit_changed();
}

void AudioStreamDynamicNodeBlend1D::set_weight_curves(const TypedArray<Curve> &p_curves) {
	weight_curves = p_curves;
	emit_changed();
}

// 14. Blend2D
AudioStreamDynamicNodeBlend2D::AudioStreamDynamicNodeBlend2D() {
	points.push_back(Vector2(0.0f, 0.0f));
	points.push_back(Vector2(1.0f, 0.0f));
	points.push_back(Vector2(0.0f, 1.0f));
	points.push_back(Vector2(1.0f, 1.0f));
}

String AudioStreamDynamicNodeBlend2D::get_input_port_name(int p_port) const {
	if (p_port == 0) {
		return "x";
	}
	if (p_port == 1) {
		return "y";
	}
	return "in_" + itos(p_port - 2);
}

void AudioStreamDynamicNodeBlend2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_input_count", "count"), &AudioStreamDynamicNodeBlend2D::set_input_count);
	ClassDB::bind_method(D_METHOD("get_input_count"), &AudioStreamDynamicNodeBlend2D::get_input_count);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "input_count", PROPERTY_HINT_RANGE, "2,8,1"), "set_input_count", "get_input_count");

	ClassDB::bind_method(D_METHOD("set_points", "points"), &AudioStreamDynamicNodeBlend2D::set_points);
	ClassDB::bind_method(D_METHOD("get_points"), &AudioStreamDynamicNodeBlend2D::get_points);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_VECTOR2_ARRAY, "points"), "set_points", "get_points");

	ClassDB::bind_method(D_METHOD("set_equal_power", "equal_power"), &AudioStreamDynamicNodeBlend2D::set_equal_power);
	ClassDB::bind_method(D_METHOD("get_equal_power"), &AudioStreamDynamicNodeBlend2D::get_equal_power);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "equal_power"), "set_equal_power", "get_equal_power");

	ClassDB::bind_method(D_METHOD("set_falloff", "falloff"), &AudioStreamDynamicNodeBlend2D::set_falloff);
	ClassDB::bind_method(D_METHOD("get_falloff"), &AudioStreamDynamicNodeBlend2D::get_falloff);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "falloff", PROPERTY_HINT_RANGE, "0.1,8.0,0.05"), "set_falloff", "get_falloff");
}

void AudioStreamDynamicNodeBlend2D::set_input_count(int p_count) {
	int clamped = CLAMP(p_count, 2, MAX_DYNAMIC_INPUTS);
	if (input_count == clamped) {
		return;
	}
	input_count = clamped;
	while (points.size() < input_count) {
		points.push_back(Vector2((float)points.size(), 0.0f));
	}
	if (points.size() > input_count) {
		points.resize(input_count);
	}
	notify_property_list_changed();
	emit_changed();
}

void AudioStreamDynamicNodeBlend2D::set_points(const PackedVector2Array &p_points) {
	points = p_points;
	emit_changed();
}

void AudioStreamDynamicNodeBlend2D::set_equal_power(bool p_equal_power) {
	equal_power = p_equal_power;
	emit_changed();
}

void AudioStreamDynamicNodeBlend2D::set_falloff(float p_falloff) {
	falloff = MAX(0.05f, p_falloff);
	emit_changed();
}

// 15. Switch
AudioStreamDynamicNodeSwitch::AudioStreamDynamicNodeSwitch() {
	cases.push_back("case_0");
	cases.push_back("case_1");
}

AudioStreamDynamicNode::PortType AudioStreamDynamicNodeSwitch::get_input_port_type(int p_port) const {
	if (p_port == 0) {
		switch (switch_mode) {
			case SWITCH_STRING:
				return PORT_TYPE_STRING;
			case SWITCH_INT:
				return PORT_TYPE_INT;
			case SWITCH_BOOL:
				return PORT_TYPE_BOOL;
		}
	}
	return PORT_TYPE_AUDIO;
}

String AudioStreamDynamicNodeSwitch::get_input_port_name(int p_port) const {
	if (p_port == 0) {
		return "selector";
	}
	int idx = p_port - 1;
	if (switch_mode == SWITCH_STRING && idx < cases.size() && !cases[idx].is_empty()) {
		return cases[idx];
	}
	if (switch_mode == SWITCH_BOOL) {
		return idx == 0 ? "false" : "true";
	}
	return "in_" + itos(idx);
}

void AudioStreamDynamicNodeSwitch::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_switch_mode", "mode"), &AudioStreamDynamicNodeSwitch::set_switch_mode);
	ClassDB::bind_method(D_METHOD("get_switch_mode"), &AudioStreamDynamicNodeSwitch::get_switch_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "switch_mode", PROPERTY_HINT_ENUM, "String,Int,Bool"), "set_switch_mode", "get_switch_mode");

	ClassDB::bind_method(D_METHOD("set_input_count", "count"), &AudioStreamDynamicNodeSwitch::set_input_count);
	ClassDB::bind_method(D_METHOD("get_input_count"), &AudioStreamDynamicNodeSwitch::get_input_count);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "input_count", PROPERTY_HINT_RANGE, "2,8,1"), "set_input_count", "get_input_count");

	ClassDB::bind_method(D_METHOD("set_cases", "cases"), &AudioStreamDynamicNodeSwitch::set_cases);
	ClassDB::bind_method(D_METHOD("get_cases"), &AudioStreamDynamicNodeSwitch::get_cases);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "cases"), "set_cases", "get_cases");

	ClassDB::bind_method(D_METHOD("set_crossfade_ms", "ms"), &AudioStreamDynamicNodeSwitch::set_crossfade_ms);
	ClassDB::bind_method(D_METHOD("get_crossfade_ms"), &AudioStreamDynamicNodeSwitch::get_crossfade_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "crossfade_ms", PROPERTY_HINT_RANGE, "0.0,500.0,0.5"), "set_crossfade_ms", "get_crossfade_ms");

	BIND_ENUM_CONSTANT(SWITCH_STRING);
	BIND_ENUM_CONSTANT(SWITCH_INT);
	BIND_ENUM_CONSTANT(SWITCH_BOOL);
}

void AudioStreamDynamicNodeSwitch::set_switch_mode(SwitchMode p_mode) {
	if (switch_mode == p_mode) {
		return;
	}
	switch_mode = p_mode;
	if (switch_mode == SWITCH_BOOL) {
		input_count = 2;
	}
	notify_property_list_changed();
	emit_changed();
}

void AudioStreamDynamicNodeSwitch::set_input_count(int p_count) {
	int clamped = (switch_mode == SWITCH_BOOL) ? 2 : CLAMP(p_count, 2, MAX_DYNAMIC_INPUTS);
	if (input_count == clamped) {
		return;
	}
	input_count = clamped;
	while (cases.size() < input_count) {
		cases.push_back("case_" + itos(cases.size()));
	}
	if (cases.size() > input_count) {
		cases.resize(input_count);
	}
	notify_property_list_changed();
	emit_changed();
}

void AudioStreamDynamicNodeSwitch::set_cases(const PackedStringArray &p_cases) {
	cases = p_cases;
	emit_changed();
}

void AudioStreamDynamicNodeSwitch::set_crossfade_ms(float p_ms) {
	crossfade_ms = CLAMP(p_ms, 0.0f, 1000.0f);
	emit_changed();
}

// 16. Mixer
AudioStreamDynamicNodeMixer::AudioStreamDynamicNodeMixer() {
	for (int i = 0; i < input_count; i++) {
		gains.push_back(1.0f);
	}
}

void AudioStreamDynamicNodeMixer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_input_count", "count"), &AudioStreamDynamicNodeMixer::set_input_count);
	ClassDB::bind_method(D_METHOD("get_input_count"), &AudioStreamDynamicNodeMixer::get_input_count);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "input_count", PROPERTY_HINT_RANGE, "2,8,1"), "set_input_count", "get_input_count");

	ClassDB::bind_method(D_METHOD("set_gains", "gains"), &AudioStreamDynamicNodeMixer::set_gains);
	ClassDB::bind_method(D_METHOD("get_gains"), &AudioStreamDynamicNodeMixer::get_gains);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "gains"), "set_gains", "get_gains");
}

void AudioStreamDynamicNodeMixer::set_input_count(int p_count) {
	int clamped = CLAMP(p_count, 2, MAX_DYNAMIC_INPUTS);
	if (input_count == clamped) {
		return;
	}
	input_count = clamped;
	while (gains.size() < input_count) {
		gains.push_back(1.0f);
	}
	if (gains.size() > input_count) {
		gains.resize(input_count);
	}
	notify_property_list_changed();
	emit_changed();
}

void AudioStreamDynamicNodeMixer::set_gains(const PackedFloat32Array &p_gains) {
	gains = p_gains;
	emit_changed();
}

// 17. ParamSmoother
void AudioStreamDynamicNodeParamSmoother::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_attack_ms", "ms"), &AudioStreamDynamicNodeParamSmoother::set_attack_ms);
	ClassDB::bind_method(D_METHOD("get_attack_ms"), &AudioStreamDynamicNodeParamSmoother::get_attack_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "attack_ms", PROPERTY_HINT_RANGE, "0.0,5000.0,0.5"), "set_attack_ms", "get_attack_ms");

	ClassDB::bind_method(D_METHOD("set_release_ms", "ms"), &AudioStreamDynamicNodeParamSmoother::set_release_ms);
	ClassDB::bind_method(D_METHOD("get_release_ms"), &AudioStreamDynamicNodeParamSmoother::get_release_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "release_ms", PROPERTY_HINT_RANGE, "0.0,5000.0,0.5"), "set_release_ms", "get_release_ms");
}

void AudioStreamDynamicNodeParamSmoother::set_attack_ms(float p_ms) {
	attack_ms = MAX(0.0f, p_ms);
	emit_changed();
}

void AudioStreamDynamicNodeParamSmoother::set_release_ms(float p_ms) {
	release_ms = MAX(0.0f, p_ms);
	emit_changed();
}

// 18. MapRangeCurve
void AudioStreamDynamicNodeMapRangeCurve::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_in_min", "value"), &AudioStreamDynamicNodeMapRangeCurve::set_in_min);
	ClassDB::bind_method(D_METHOD("get_in_min"), &AudioStreamDynamicNodeMapRangeCurve::get_in_min);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "in_min"), "set_in_min", "get_in_min");

	ClassDB::bind_method(D_METHOD("set_in_max", "value"), &AudioStreamDynamicNodeMapRangeCurve::set_in_max);
	ClassDB::bind_method(D_METHOD("get_in_max"), &AudioStreamDynamicNodeMapRangeCurve::get_in_max);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "in_max"), "set_in_max", "get_in_max");

	ClassDB::bind_method(D_METHOD("set_out_min", "value"), &AudioStreamDynamicNodeMapRangeCurve::set_out_min);
	ClassDB::bind_method(D_METHOD("get_out_min"), &AudioStreamDynamicNodeMapRangeCurve::get_out_min);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "out_min"), "set_out_min", "get_out_min");

	ClassDB::bind_method(D_METHOD("set_out_max", "value"), &AudioStreamDynamicNodeMapRangeCurve::set_out_max);
	ClassDB::bind_method(D_METHOD("get_out_max"), &AudioStreamDynamicNodeMapRangeCurve::get_out_max);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "out_max"), "set_out_max", "get_out_max");

	ClassDB::bind_method(D_METHOD("set_clamp", "clamp"), &AudioStreamDynamicNodeMapRangeCurve::set_clamp);
	ClassDB::bind_method(D_METHOD("get_clamp"), &AudioStreamDynamicNodeMapRangeCurve::get_clamp);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clamp"), "set_clamp", "get_clamp");

	ClassDB::bind_method(D_METHOD("set_curve", "curve"), &AudioStreamDynamicNodeMapRangeCurve::set_curve);
	ClassDB::bind_method(D_METHOD("get_curve"), &AudioStreamDynamicNodeMapRangeCurve::get_curve);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "curve", PROPERTY_HINT_RESOURCE_TYPE, "Curve"), "set_curve", "get_curve");
}

void AudioStreamDynamicNodeMapRangeCurve::set_in_min(float p_v) {
	in_min = p_v;
	emit_changed();
}

void AudioStreamDynamicNodeMapRangeCurve::set_in_max(float p_v) {
	in_max = p_v;
	emit_changed();
}

void AudioStreamDynamicNodeMapRangeCurve::set_out_min(float p_v) {
	out_min = p_v;
	emit_changed();
}

void AudioStreamDynamicNodeMapRangeCurve::set_out_max(float p_v) {
	out_max = p_v;
	emit_changed();
}

void AudioStreamDynamicNodeMapRangeCurve::set_clamp(bool p_clamp) {
	clamp = p_clamp;
	emit_changed();
}

void AudioStreamDynamicNodeMapRangeCurve::set_curve(const Ref<Curve> &p_curve) {
	curve = p_curve;
	emit_changed();
}

// 19. ADSR
void AudioStreamDynamicNodeADSR::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_attack_ms", "ms"), &AudioStreamDynamicNodeADSR::set_attack_ms);
	ClassDB::bind_method(D_METHOD("get_attack_ms"), &AudioStreamDynamicNodeADSR::get_attack_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "attack_ms", PROPERTY_HINT_RANGE, "0.0,10000.0,0.5"), "set_attack_ms", "get_attack_ms");

	ClassDB::bind_method(D_METHOD("set_decay_ms", "ms"), &AudioStreamDynamicNodeADSR::set_decay_ms);
	ClassDB::bind_method(D_METHOD("get_decay_ms"), &AudioStreamDynamicNodeADSR::get_decay_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "decay_ms", PROPERTY_HINT_RANGE, "0.0,10000.0,0.5"), "set_decay_ms", "get_decay_ms");

	ClassDB::bind_method(D_METHOD("set_sustain", "sustain"), &AudioStreamDynamicNodeADSR::set_sustain);
	ClassDB::bind_method(D_METHOD("get_sustain"), &AudioStreamDynamicNodeADSR::get_sustain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "sustain", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_sustain", "get_sustain");

	ClassDB::bind_method(D_METHOD("set_release_ms", "ms"), &AudioStreamDynamicNodeADSR::set_release_ms);
	ClassDB::bind_method(D_METHOD("get_release_ms"), &AudioStreamDynamicNodeADSR::get_release_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "release_ms", PROPERTY_HINT_RANGE, "0.0,10000.0,0.5"), "set_release_ms", "get_release_ms");

	ClassDB::bind_method(D_METHOD("set_auto_trigger", "auto"), &AudioStreamDynamicNodeADSR::set_auto_trigger);
	ClassDB::bind_method(D_METHOD("get_auto_trigger"), &AudioStreamDynamicNodeADSR::get_auto_trigger);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_trigger"), "set_auto_trigger", "get_auto_trigger");
}

void AudioStreamDynamicNodeADSR::set_attack_ms(float p_ms) {
	attack_ms = MAX(0.0f, p_ms);
	emit_changed();
}

void AudioStreamDynamicNodeADSR::set_decay_ms(float p_ms) {
	decay_ms = MAX(0.0f, p_ms);
	emit_changed();
}

void AudioStreamDynamicNodeADSR::set_sustain(float p_sustain) {
	sustain = CLAMP(p_sustain, 0.0f, 1.0f);
	emit_changed();
}

void AudioStreamDynamicNodeADSR::set_release_ms(float p_ms) {
	release_ms = MAX(0.0f, p_ms);
	emit_changed();
}

void AudioStreamDynamicNodeADSR::set_auto_trigger(bool p_auto) {
	auto_trigger = p_auto;
	emit_changed();
}

// 20. LFO
void AudioStreamDynamicNodeLFO::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_waveform", "waveform"), &AudioStreamDynamicNodeLFO::set_waveform);
	ClassDB::bind_method(D_METHOD("get_waveform"), &AudioStreamDynamicNodeLFO::get_waveform);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "waveform", PROPERTY_HINT_ENUM, "Sine,Triangle,Saw,Square"), "set_waveform", "get_waveform");

	ClassDB::bind_method(D_METHOD("set_frequency", "hz"), &AudioStreamDynamicNodeLFO::set_frequency);
	ClassDB::bind_method(D_METHOD("get_frequency"), &AudioStreamDynamicNodeLFO::get_frequency);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "frequency", PROPERTY_HINT_RANGE, "0.01,100.0,0.01,or_greater"), "set_frequency", "get_frequency");

	ClassDB::bind_method(D_METHOD("set_min_value", "min"), &AudioStreamDynamicNodeLFO::set_min_value);
	ClassDB::bind_method(D_METHOD("get_min_value"), &AudioStreamDynamicNodeLFO::get_min_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_value"), "set_min_value", "get_min_value");

	ClassDB::bind_method(D_METHOD("set_max_value", "max"), &AudioStreamDynamicNodeLFO::set_max_value);
	ClassDB::bind_method(D_METHOD("get_max_value"), &AudioStreamDynamicNodeLFO::get_max_value);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_value"), "set_max_value", "get_max_value");

	BIND_ENUM_CONSTANT(WAVE_SINE);
	BIND_ENUM_CONSTANT(WAVE_TRIANGLE);
	BIND_ENUM_CONSTANT(WAVE_SAW);
	BIND_ENUM_CONSTANT(WAVE_SQUARE);
}

void AudioStreamDynamicNodeLFO::set_waveform(Waveform p_wf) {
	waveform = p_wf;
	emit_changed();
}

void AudioStreamDynamicNodeLFO::set_frequency(float p_freq) {
	frequency = MAX(0.0f, p_freq);
	emit_changed();
}

void AudioStreamDynamicNodeLFO::set_min_value(float p_min) {
	min_value = p_min;
	emit_changed();
}

void AudioStreamDynamicNodeLFO::set_max_value(float p_max) {
	max_value = p_max;
	emit_changed();
}

// 21. BiquadFilter
String AudioStreamDynamicNodeBiquadFilter::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			return "audio";
		case 1:
			return "cutoff_hz";
		case 2:
			return "resonance_q";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeBiquadFilter::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_filter_mode", "mode"), &AudioStreamDynamicNodeBiquadFilter::set_filter_mode);
	ClassDB::bind_method(D_METHOD("get_filter_mode"), &AudioStreamDynamicNodeBiquadFilter::get_filter_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "filter_mode", PROPERTY_HINT_ENUM, "LowPass,HighPass,BandPass"), "set_filter_mode", "get_filter_mode");

	ClassDB::bind_method(D_METHOD("set_cutoff_hz", "hz"), &AudioStreamDynamicNodeBiquadFilter::set_cutoff_hz);
	ClassDB::bind_method(D_METHOD("get_cutoff_hz"), &AudioStreamDynamicNodeBiquadFilter::get_cutoff_hz);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cutoff_hz", PROPERTY_HINT_RANGE, "20.0,20000.0,1.0,exp"), "set_cutoff_hz", "get_cutoff_hz");

	ClassDB::bind_method(D_METHOD("set_resonance_q", "q"), &AudioStreamDynamicNodeBiquadFilter::set_resonance_q);
	ClassDB::bind_method(D_METHOD("get_resonance_q"), &AudioStreamDynamicNodeBiquadFilter::get_resonance_q);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "resonance_q", PROPERTY_HINT_RANGE, "0.1,16.0,0.01"), "set_resonance_q", "get_resonance_q");

	BIND_ENUM_CONSTANT(FILTER_LOWPASS);
	BIND_ENUM_CONSTANT(FILTER_HIGHPASS);
	BIND_ENUM_CONSTANT(FILTER_BANDPASS);
}

void AudioStreamDynamicNodeBiquadFilter::set_filter_mode(FilterMode p_mode) {
	filter_mode = p_mode;
	emit_changed();
}

void AudioStreamDynamicNodeBiquadFilter::set_cutoff_hz(float p_hz) {
	cutoff_hz = CLAMP(p_hz, 20.0f, 20000.0f);
	emit_changed();
}

void AudioStreamDynamicNodeBiquadFilter::set_resonance_q(float p_q) {
	resonance_q = CLAMP(p_q, 0.1f, 24.0f);
	emit_changed();
}

// 22. Distortion
String AudioStreamDynamicNodeDistortion::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			return "audio";
		case 1:
			return "drive";
		case 2:
			return "mix";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeDistortion::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_drive_mode", "mode"), &AudioStreamDynamicNodeDistortion::set_drive_mode);
	ClassDB::bind_method(D_METHOD("get_drive_mode"), &AudioStreamDynamicNodeDistortion::get_drive_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "drive_mode", PROPERTY_HINT_ENUM, "Tanh,Atan,HardClip,Fold"), "set_drive_mode", "get_drive_mode");

	ClassDB::bind_method(D_METHOD("set_drive", "drive"), &AudioStreamDynamicNodeDistortion::set_drive);
	ClassDB::bind_method(D_METHOD("get_drive"), &AudioStreamDynamicNodeDistortion::get_drive);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "drive", PROPERTY_HINT_RANGE, "0.1,20.0,0.05"), "set_drive", "get_drive");

	ClassDB::bind_method(D_METHOD("set_mix", "mix"), &AudioStreamDynamicNodeDistortion::set_mix);
	ClassDB::bind_method(D_METHOD("get_mix"), &AudioStreamDynamicNodeDistortion::get_mix);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "mix", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_mix", "get_mix");

	ClassDB::bind_method(D_METHOD("set_output_gain", "gain"), &AudioStreamDynamicNodeDistortion::set_output_gain);
	ClassDB::bind_method(D_METHOD("get_output_gain"), &AudioStreamDynamicNodeDistortion::get_output_gain);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "output_gain", PROPERTY_HINT_RANGE, "0.0,2.0,0.01"), "set_output_gain", "get_output_gain");

	BIND_ENUM_CONSTANT(DRIVE_TANH);
	BIND_ENUM_CONSTANT(DRIVE_ATAN);
	BIND_ENUM_CONSTANT(DRIVE_HARD_CLIP);
	BIND_ENUM_CONSTANT(DRIVE_FOLD);
}

void AudioStreamDynamicNodeDistortion::set_drive_mode(DriveMode p_mode) {
	drive_mode = p_mode;
	emit_changed();
}

void AudioStreamDynamicNodeDistortion::set_drive(float p_drive) {
	drive = CLAMP(p_drive, 0.01f, 100.0f);
	emit_changed();
}

void AudioStreamDynamicNodeDistortion::set_mix(float p_mix) {
	mix = CLAMP(p_mix, 0.0f, 1.0f);
	emit_changed();
}

void AudioStreamDynamicNodeDistortion::set_output_gain(float p_gain) {
	output_gain = MAX(0.0f, p_gain);
	emit_changed();
}

// 23. TriggerDelay
void AudioStreamDynamicNodeTriggerDelay::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_delay_ms", "ms"), &AudioStreamDynamicNodeTriggerDelay::set_delay_ms);
	ClassDB::bind_method(D_METHOD("get_delay_ms"), &AudioStreamDynamicNodeTriggerDelay::get_delay_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "delay_ms", PROPERTY_HINT_RANGE, "0.0,10000.0,1.0"), "set_delay_ms", "get_delay_ms");

	ClassDB::bind_method(D_METHOD("set_random_delay_ms", "ms"), &AudioStreamDynamicNodeTriggerDelay::set_random_delay_ms);
	ClassDB::bind_method(D_METHOD("get_random_delay_ms"), &AudioStreamDynamicNodeTriggerDelay::get_random_delay_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "random_delay_ms", PROPERTY_HINT_RANGE, "0.0,5000.0,1.0"), "set_random_delay_ms", "get_random_delay_ms");
}

void AudioStreamDynamicNodeTriggerDelay::set_delay_ms(float p_ms) {
	delay_ms = MAX(0.0f, p_ms);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerDelay::set_random_delay_ms(float p_ms) {
	random_delay_ms = MAX(0.0f, p_ms);
	emit_changed();
}

// 24. TriggerChance
void AudioStreamDynamicNodeTriggerChance::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_probability", "prob"), &AudioStreamDynamicNodeTriggerChance::set_probability);
	ClassDB::bind_method(D_METHOD("get_probability"), &AudioStreamDynamicNodeTriggerChance::get_probability);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "probability", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_probability", "get_probability");
}

void AudioStreamDynamicNodeTriggerChance::set_probability(float p_prob) {
	probability = CLAMP(p_prob, 0.0f, 1.0f);
	emit_changed();
}

// 25. TriggerCooldown
void AudioStreamDynamicNodeTriggerCooldown::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_cooldown_ms", "ms"), &AudioStreamDynamicNodeTriggerCooldown::set_cooldown_ms);
	ClassDB::bind_method(D_METHOD("get_cooldown_ms"), &AudioStreamDynamicNodeTriggerCooldown::get_cooldown_ms);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cooldown_ms", PROPERTY_HINT_RANGE, "0.0,10000.0,1.0"), "set_cooldown_ms", "get_cooldown_ms");
}

void AudioStreamDynamicNodeTriggerCooldown::set_cooldown_ms(float p_ms) {
	cooldown_ms = MAX(0.0f, p_ms);
	emit_changed();
}

// 26. TriggerRepeat
AudioStreamDynamicNode::PortType AudioStreamDynamicNodeTriggerRepeat::get_input_port_type(int p_port) const {
	switch (p_port) {
		case 0:
			return PORT_TYPE_FLOAT;
		case 1:
			return PORT_TYPE_BOOL;
		case 2:
			return PORT_TYPE_TRIGGER;
		default:
			return PORT_TYPE_FLOAT;
	}
}

String AudioStreamDynamicNodeTriggerRepeat::get_input_port_name(int p_port) const {
	switch (p_port) {
		case 0:
			switch (mode) {
				case MODE_PERIOD_SEC:
					return "period";
				case MODE_STEP_DISTANCE:
					return "speed";
				default:
					return "rate";
			}
		case 1:
			return "enable";
		case 2:
			return "phase_reset";
		default:
			return String();
	}
}

void AudioStreamDynamicNodeTriggerRepeat::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &AudioStreamDynamicNodeTriggerRepeat::set_mode);
	ClassDB::bind_method(D_METHOD("get_mode"), &AudioStreamDynamicNodeTriggerRepeat::get_mode);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Rate Hz,Period Sec,Step Distance"), "set_mode", "get_mode");

	ClassDB::bind_method(D_METHOD("set_rate_hz", "hz"), &AudioStreamDynamicNodeTriggerRepeat::set_rate_hz);
	ClassDB::bind_method(D_METHOD("get_rate_hz"), &AudioStreamDynamicNodeTriggerRepeat::get_rate_hz);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rate_hz", PROPERTY_HINT_RANGE, "0.0,100.0,0.05,or_greater"), "set_rate_hz", "get_rate_hz");

	ClassDB::bind_method(D_METHOD("set_period_sec", "sec"), &AudioStreamDynamicNodeTriggerRepeat::set_period_sec);
	ClassDB::bind_method(D_METHOD("get_period_sec"), &AudioStreamDynamicNodeTriggerRepeat::get_period_sec);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "period_sec", PROPERTY_HINT_RANGE, "0.01,10.0,0.01,or_greater"), "set_period_sec", "get_period_sec");

	ClassDB::bind_method(D_METHOD("set_step_distance", "meters"), &AudioStreamDynamicNodeTriggerRepeat::set_step_distance);
	ClassDB::bind_method(D_METHOD("get_step_distance"), &AudioStreamDynamicNodeTriggerRepeat::get_step_distance);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "step_distance", PROPERTY_HINT_RANGE, "0.01,10.0,0.01,or_greater"), "set_step_distance", "get_step_distance");

	ClassDB::bind_method(D_METHOD("set_speed", "speed"), &AudioStreamDynamicNodeTriggerRepeat::set_speed);
	ClassDB::bind_method(D_METHOD("get_speed"), &AudioStreamDynamicNodeTriggerRepeat::get_speed);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed", PROPERTY_HINT_RANGE, "0.0,100.0,0.05,or_greater"), "set_speed", "get_speed");

	ClassDB::bind_method(D_METHOD("set_min_rate_hz", "hz"), &AudioStreamDynamicNodeTriggerRepeat::set_min_rate_hz);
	ClassDB::bind_method(D_METHOD("get_min_rate_hz"), &AudioStreamDynamicNodeTriggerRepeat::get_min_rate_hz);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_rate_hz", PROPERTY_HINT_RANGE, "0.0,20.0,0.05,or_greater"), "set_min_rate_hz", "get_min_rate_hz");

	ClassDB::bind_method(D_METHOD("set_max_rate_hz", "hz"), &AudioStreamDynamicNodeTriggerRepeat::set_max_rate_hz);
	ClassDB::bind_method(D_METHOD("get_max_rate_hz"), &AudioStreamDynamicNodeTriggerRepeat::get_max_rate_hz);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_rate_hz", PROPERTY_HINT_RANGE, "0.5,200.0,0.5,or_greater"), "set_max_rate_hz", "get_max_rate_hz");

	ClassDB::bind_method(D_METHOD("set_interval_jitter", "jitter"), &AudioStreamDynamicNodeTriggerRepeat::set_interval_jitter);
	ClassDB::bind_method(D_METHOD("get_interval_jitter"), &AudioStreamDynamicNodeTriggerRepeat::get_interval_jitter);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "interval_jitter", PROPERTY_HINT_RANGE, "0.0,0.5,0.01"), "set_interval_jitter", "get_interval_jitter");

	ClassDB::bind_method(D_METHOD("set_fire_on_enable", "enable"), &AudioStreamDynamicNodeTriggerRepeat::set_fire_on_enable);
	ClassDB::bind_method(D_METHOD("get_fire_on_enable"), &AudioStreamDynamicNodeTriggerRepeat::get_fire_on_enable);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "fire_on_enable"), "set_fire_on_enable", "get_fire_on_enable");

	BIND_ENUM_CONSTANT(MODE_RATE_HZ);
	BIND_ENUM_CONSTANT(MODE_PERIOD_SEC);
	BIND_ENUM_CONSTANT(MODE_STEP_DISTANCE);
}

void AudioStreamDynamicNodeTriggerRepeat::set_mode(Mode p_mode) {
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;
	notify_property_list_changed();
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_rate_hz(float p_hz) {
	rate_hz = MAX(0.0f, p_hz);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_period_sec(float p_sec) {
	period_sec = MAX(0.001f, p_sec);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_step_distance(float p_dist) {
	step_distance = MAX(0.001f, p_dist);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_speed(float p_speed) {
	speed = MAX(0.0f, p_speed);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_min_rate_hz(float p_hz) {
	min_rate_hz = MAX(0.0f, p_hz);
	if (max_rate_hz < min_rate_hz + 0.01f) {
		max_rate_hz = min_rate_hz + 0.01f;
	}
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_max_rate_hz(float p_hz) {
	max_rate_hz = MAX(min_rate_hz + 0.01f, p_hz);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_interval_jitter(float p_jitter) {
	interval_jitter = CLAMP(p_jitter, 0.0f, 0.5f);
	emit_changed();
}

void AudioStreamDynamicNodeTriggerRepeat::set_fire_on_enable(bool p_enable) {
	fire_on_enable = p_enable;
	emit_changed();
}

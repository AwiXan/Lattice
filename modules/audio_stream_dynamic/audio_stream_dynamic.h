#pragma once

#include "audio_stream_dynamic_node.h"
#include "dynamic_pcm_cache.h"

#include "core/os/mutex.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/templates/vector.h"
#include "servers/audio/audio_stream.h"

class AudioStreamDynamic : public AudioStream {
	GDCLASS(AudioStreamDynamic, AudioStream);

public:
	static constexpr int NODE_ID_OUTPUT = 0;

	enum ParamType {
		PARAM_FLOAT = 0,
		PARAM_INT = 1,
		PARAM_BOOL = 2,
		PARAM_STRING = 3,
		PARAM_TRIGGER = 4,
	};

	enum PresetType {
		PRESET_ONE_SHOT_VARIATIONS = 0,
		PRESET_CONTINUOUS_SPEED_BLEND = 1,
		PRESET_INTRO_LOOP_OUTRO = 2,
		PRESET_SURFACE_SWITCH = 3,
	};

	struct ParameterDef {
		StringName name;
		ParamType type = PARAM_FLOAT;
		Variant default_value = 0.0f;
		float min_value = 0.0f;
		float max_value = 1.0f;
		PackedStringArray options;
	};

	struct Connection {
		int from_node = -1;
		int from_port = 0;
		int to_node = -1;
		int to_port = 0;

		bool operator==(const Connection &p_other) const {
			return from_node == p_other.from_node &&
					from_port == p_other.from_port &&
					to_node == p_other.to_node &&
					to_port == p_other.to_port;
		}
	};

	enum CompiledNodeKind {
		KIND_OUTPUT = 0,
		KIND_PARAM_FLOAT,
		KIND_PARAM_INT,
		KIND_PARAM_BOOL,
		KIND_PARAM_STRING,
		KIND_TRIGGER_INPUT,
		KIND_WAVE_PLAYER,
		KIND_RANDOM_CONTAINER,
		KIND_SEQUENCE_CONTAINER,
		KIND_STITCH_PLAYER,
		KIND_OSCILLATOR,
		KIND_NOISE_GENERATOR,
		KIND_BLEND_1D,
		KIND_BLEND_2D,
		KIND_SWITCH,
		KIND_MIXER,
		KIND_PARAM_SMOOTHER,
		KIND_MAP_RANGE_CURVE,
		KIND_ADSR,
		KIND_LFO,
		KIND_BIQUAD_FILTER,
		KIND_DISTORTION,
		KIND_TRIGGER_DELAY,
		KIND_TRIGGER_CHANCE,
		KIND_TRIGGER_COOLDOWN,
		KIND_TRIGGER_REPEAT,
		KIND_FLOAT_CONSTANT,
		KIND_MATH,
		KIND_MATH_FUNC,
		KIND_CLAMP,
		KIND_LERP,
		KIND_COMPARE,
		KIND_SELECT,
		KIND_GAIN,
		KIND_REMAP,
		KIND_EQUALIZER,
	};

	struct CompiledParam {
		StringName name;
		ParamType type = PARAM_FLOAT;
		float f_default = 0.0f;
		int32_t i_default = 0;
		uint32_t str_hash_default = 0;
	};

	struct CompiledScalarInput {
		int16_t slot = -1;
		uint8_t src_type = AudioStreamDynamicNode::PORT_TYPE_FLOAT;
	};

	struct CompiledNode {
		int32_t node_id = -1;
		CompiledNodeKind kind = KIND_OUTPUT;

		int16_t out_audio_buf = -1;
		int16_t out_float_slot = -1;
		int16_t out_int_slot = -1;
		int16_t out_bool_slot = -1;
		int16_t out_str_hash_slot = -1;
		int16_t out_trigger_slot = -1;

		static constexpr int MAX_AUDIO_INPUTS = AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS;
		static constexpr int MAX_SCALAR_INPUTS = 10;
		static constexpr int MAX_TRIG_INPUTS = 2;
		static constexpr int MAX_TRIG_FANIN = 4;
		static constexpr int MAX_EQ_BANDS = AudioStreamDynamicNodeEqualizer::MAX_EQ_BANDS;

		int16_t in_audio_bufs[MAX_AUDIO_INPUTS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
		int16_t in_audio_src_exec[MAX_AUDIO_INPUTS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
		uint8_t in_audio_count = 0;

		CompiledScalarInput in_scalars[MAX_SCALAR_INPUTS];

		int16_t in_trig_slots[MAX_TRIG_INPUTS][MAX_TRIG_FANIN] = {};
		uint8_t in_trig_counts[MAX_TRIG_INPUTS] = { 0, 0 };

		uint16_t param_idx = UINT16_MAX;
		int32_t mode = 0;
		int32_t int_param = 0;
		bool flag0 = false;
		bool flag1 = false;
		bool respect_import_loop = true;
		float fparams[8] = {};
		float extra_param = 0.0f;
		float steal_fade_ms = 2.5f;
		uint8_t max_voices = 1;
		uint8_t voice_steal_mode = 0;
		int32_t voice_pool_offset = -1;
		int32_t eq_pool_offset = -1;
		float eq_freqs[MAX_EQ_BANDS] = {};
		float eq_q[MAX_EQ_BANDS] = {};
		float eq_gains_db[MAX_EQ_BANDS] = {};
		float array_floats[MAX_AUDIO_INPUTS] = {};
		Vector2 blend2d_points[MAX_AUDIO_INPUTS] = {};
		uint32_t case_hashes[MAX_AUDIO_INPUTS] = {};

		LocalVector<Ref<DynamicPcmAsset>> assets;
		bool has_curve = false;
		float curve_lut[256] = {};
		uint8_t weight_curve_mask = 0;
		float weight_curve_luts[MAX_AUDIO_INPUTS][128] = {};
	};

	class CompiledPatch : public RefCounted {
	public:
		uint32_t version = 1;
		LocalVector<CompiledParam> params;
		HashMap<StringName, uint16_t> param_lookup;
		LocalVector<CompiledNode> nodes;
		HashMap<int32_t, int32_t> node_id_to_exec_idx;
		int32_t output_exec_idx = -1;

		int num_audio_bufs = 0;
		int num_float_slots = 0;
		int num_int_slots = 0;
		int num_bool_slots = 0;
		int num_str_slots = 0;
		int num_trigger_slots = 0;
		int num_voice_slots = 0;
		int num_eq_bands = 0;

		bool has_finite_voice_nodes = false;
		bool auto_stop_when_silent = true;
		float silence_threshold_linear = 0.001f;
		int max_polyphony = 8;
	};

private:
	struct GraphNodeEntry {
		Ref<AudioStreamDynamicNode> node;
		Vector2 position;
	};

	HashMap<int, GraphNodeEntry> graph_nodes;
	Vector<Connection> connections;
	Vector<ParameterDef> parameters;
	int next_node_id = 1;

	int max_polyphony = 8;
	bool auto_stop_when_silent = true;
	float silence_threshold_db = -60.0f;

	mutable Mutex compile_mutex;
	Ref<CompiledPatch> compiled_patch;
	bool patch_dirty = true;
	uint32_t patch_version = 0;

	void _mark_dirty();
	void _on_node_changed();
	bool _creates_cycle(int p_from_node, int p_to_node) const;
	static bool _are_port_types_compatible(AudioStreamDynamicNode::PortType p_from, AudioStreamDynamicNode::PortType p_to);
	void _collect_effective_parameters(Vector<ParameterDef> &r_out) const;
	void _ensure_output_node();

	// Serialization helpers
	void _set_parameters_data(const TypedArray<Dictionary> &p_data);
	TypedArray<Dictionary> _get_parameters_data() const;
	void _set_nodes_data(const TypedArray<Dictionary> &p_data);
	TypedArray<Dictionary> _get_nodes_data() const;
	void _set_connections_data(const TypedArray<Dictionary> &p_data);
	TypedArray<Dictionary> _get_connections_data() const;

protected:
	static void _bind_methods();

public:
	AudioStreamDynamic();
	~AudioStreamDynamic();

	// AudioStream overrides
	virtual Ref<AudioStreamPlayback> instantiate_playback() override;
	virtual String get_stream_name() const override { return "Dynamic Audio"; }
	virtual double get_length() const override { return 0.0; }
	virtual bool is_monophonic() const override { return false; }
	virtual void get_parameter_list(List<Parameter> *r_parameters) override;
	TypedArray<Dictionary> get_parameter_info_list();

	// Compilation
	void compile();
	Ref<CompiledPatch> get_compiled_patch();

	// Node graph editing
	int add_node(const Ref<AudioStreamDynamicNode> &p_node, const Vector2 &p_position = Vector2(), int p_id = -1);
	void remove_node(int p_id);
	bool has_node(int p_id) const;
	Ref<AudioStreamDynamicNode> get_node(int p_id) const;
	PackedInt32Array get_node_ids() const;
	void set_node_position(int p_id, const Vector2 &p_pos);
	Vector2 get_node_position(int p_id) const;

	bool can_connect_nodes(int p_from_node, int p_from_port, int p_to_node, int p_to_port) const;
	Error connect_nodes(int p_from_node, int p_from_port, int p_to_node, int p_to_port);
	void disconnect_nodes(int p_from_node, int p_from_port, int p_to_node, int p_to_port);
	TypedArray<Dictionary> get_connections() const;
	const Vector<Connection> &get_connections_raw() const { return connections; }

	// Parameter registry
	int add_parameter(const StringName &p_name, ParamType p_type, const Variant &p_default = Variant(), float p_min = 0.0f, float p_max = 1.0f, const PackedStringArray &p_options = PackedStringArray());
	void remove_parameter(int p_index);
	void set_parameter_def(int p_index, const StringName &p_name, ParamType p_type, const Variant &p_default, float p_min = 0.0f, float p_max = 1.0f, const PackedStringArray &p_options = PackedStringArray());
	int get_parameter_count() const;
	StringName get_parameter_name(int p_index) const;
	ParamType get_parameter_type(int p_index) const;
	Variant get_parameter_default(int p_index) const;
	float get_parameter_min(int p_index) const;
	float get_parameter_max(int p_index) const;
	PackedStringArray get_parameter_options(int p_index) const;
	int find_parameter(const StringName &p_name) const;

	// Global settings
	void set_max_polyphony(int p_polyphony);
	int get_max_polyphony() const { return max_polyphony; }

	void set_auto_stop_when_silent(bool p_enable);
	bool get_auto_stop_when_silent() const { return auto_stop_when_silent; }

	void set_silence_threshold_db(float p_db);
	float get_silence_threshold_db() const { return silence_threshold_db; }

	// Presets & clear
	void clear_graph();
	void apply_preset(PresetType p_preset);

	// Live sync snapshot serialization (pure-Variant for EngineDebugger IPC)
	Dictionary export_live_snapshot() const;
	bool apply_live_snapshot(const Dictionary &p_snapshot);
	static void register_debugger_capture();
	static void unregister_debugger_capture();

	// Fast AudioStreamPlayback -> PCM16 converter for OpenAL VAStreamSource
	static PackedByteArray mix_playback_to_pcm16(const Ref<AudioStreamPlayback> &p_playback, int p_frames, bool p_mono = true, float p_rate_scale = 1.0f);
};

VARIANT_ENUM_CAST(AudioStreamDynamic::ParamType);
VARIANT_ENUM_CAST(AudioStreamDynamic::PresetType);

#pragma once

#include "audio_stream_dynamic.h"
#include "core/os/mutex.h"
#include "servers/audio/audio_stream.h"

#include <atomic>

class AudioStreamPlaybackDynamic : public AudioStreamPlayback {
	GDCLASS(AudioStreamPlaybackDynamic, AudioStreamPlayback);

public:
	static constexpr int BLOCK_SIZE = 512;
	static constexpr int MAX_TELEMETRY_NODES = 128;

private:
	enum CommandKind : uint8_t {
		CMD_SET_FLOAT = 0,
		CMD_SET_INT = 1,
		CMD_SET_BOOL = 2,
		CMD_SET_STRING_HASH = 3,
		CMD_TRIGGER = 4,
	};

	struct ParamCommand {
		uint16_t param_idx = 0;
		uint8_t kind = CMD_SET_FLOAT;
		uint32_t patch_generation = 0;
		float fval = 0.0f;
		int32_t ival = 0;
		uint32_t str_hash = 0;
	};

	template <typename T, uint32_t CAPACITY>
	class SpscRingBuffer {
		static_assert((CAPACITY & (CAPACITY - 1)) == 0, "CAPACITY must be power of two");
		T buffer[CAPACITY];
		std::atomic<uint32_t> read_idx{ 0 };
		std::atomic<uint32_t> write_idx{ 0 };

	public:
		bool push(const T &p_item) {
			const uint32_t w = write_idx.load(std::memory_order_relaxed);
			const uint32_t next_w = (w + 1) & (CAPACITY - 1);
			if (next_w == read_idx.load(std::memory_order_acquire)) {
				return false;
			}
			buffer[w] = p_item;
			write_idx.store(next_w, std::memory_order_release);
			return true;
		}

		bool pop(T &r_item) {
			const uint32_t r = read_idx.load(std::memory_order_relaxed);
			if (r == write_idx.load(std::memory_order_acquire)) {
				return false;
			}
			r_item = buffer[r];
			read_idx.store((r + 1) & (CAPACITY - 1), std::memory_order_release);
			return true;
		}

		void clear() {
			read_idx.store(0, std::memory_order_relaxed);
			write_idx.store(0, std::memory_order_relaxed);
		}
	};

	struct TriggerBuffer {
		static constexpr int MAX_TRIGGERS_PER_BLOCK = 16;
		uint16_t offsets[MAX_TRIGGERS_PER_BLOCK] = {};
		uint8_t count = 0;

		_FORCE_INLINE_ void clear() { count = 0; }
		_FORCE_INLINE_ bool is_empty() const { return count == 0; }
		_FORCE_INLINE_ void push(uint16_t p_offset) {
			if (count < MAX_TRIGGERS_PER_BLOCK) {
				offsets[count++] = p_offset;
			}
		}
		_FORCE_INLINE_ void sort_ascending() {
			for (uint8_t i = 1; i < count; i++) {
				uint16_t key = offsets[i];
				int j = (int)i - 1;
				while (j >= 0 && offsets[j] > key) {
					offsets[j + 1] = offsets[j];
					j--;
				}
				offsets[j + 1] = key;
			}
		}
	};

	struct VoiceSlot {
		int clip_idx = 0;
		double pos = 0.0;
		int8_t dir = 1;
		float pitch = 1.0f;
		float gain = 1.0f;
		int fade_samples_left = 0;
		int fade_samples_total = 0;
		float last_rms = 1.0f;
		uint64_t birth_order = 0;
		bool active = false;
	};

	struct ParamRuntimeValue {
		float fval = 0.0f;
		int32_t ival = 0;
		uint32_t str_hash = 0;
		bool trigger_pending = false;
	};

	struct NodeRuntimeState {
		// Playback / generator state
		double phase = 0.0;
		double crossfade_phase = 0.0;
		bool playing = false;
		int active_clip = 0;
		int prev_clip = -1;
		float voice_pitch = 1.0f;
		float voice_gain = 1.0f;
		int seq_dir = 1;
		bool seq_has_started = false;
		float idle_time = 0.0f;

		// Random recent history (supports up to 15 avoid_recent_count)
		int recent_indices[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };

		// Stitch state: 0=idle, 1=intro, 2=loop, 3=outro
		uint8_t stitch_stage = 0;
		int8_t stitch_dir = 1;
		float crossfade_progress = 1.0f;
		float crossfade_step = 0.0f;

		// Pink noise (Paul Kellet 7-tap)
		float pink_b[7] = {};

		// Smoother / ADSR / LFO
		float smooth_val = 0.0f;
		bool smooth_init = false;
		uint8_t adsr_stage = 0; // 0=idle, 1=attack, 2=decay, 3=sustain, 4=release
		float adsr_level = 0.0f;

		// Switch crossfade
		int switch_active = 0;
		int switch_prev = 0;
		float switch_xfade = 1.0f;

		// Biquad stereo DF2T
		float bq_z1_l = 0.0f, bq_z2_l = 0.0f;
		float bq_z1_r = 0.0f, bq_z2_r = 0.0f;
		float bq_last_cutoff = -1.0f;
		float bq_last_q = -1.0f;
		int bq_last_mode = -1;
		float bq_b0 = 1.0f, bq_b1 = 0.0f, bq_b2 = 0.0f, bq_a1 = 0.0f, bq_a2 = 0.0f;

		// Distortion post-tone filter & bitcrush sample-and-hold state
		float dist_tone_l = 0.0f;
		float dist_tone_r = 0.0f;
		float dist_hold_l = 0.0f;
		float dist_hold_r = 0.0f;
		float dist_hold_phase = 1.0f;

		// Sample-accurate trigger delay queue & cooldown & repeat
		double delay_samples[16] = {};
		bool delay_active[16] = {};
		double cooldown_samples_remaining = 0.0;
		double repeat_next_threshold = 1.0;
		bool repeat_was_active = false;

		// Per-node xorshift32 PRNG
		uint32_t rng_state = 0x12345678u;

		// Cached routing weights for reverse virtualization pass
		float cached_weights[AudioStreamDynamicNode::MAX_DYNAMIC_INPUTS] = {};
		bool weights_valid = false;
	};

	struct Telemetry {
		std::atomic<float> peak_l{ 0.0f };
		std::atomic<float> peak_r{ 0.0f };
		std::atomic<float> node_audio_rms[MAX_TELEMETRY_NODES];
		std::atomic<float> node_gain[MAX_TELEMETRY_NODES];
		std::atomic<uint32_t> node_trigger_counter[MAX_TELEMETRY_NODES];
		std::atomic<float> node_scalar_val[MAX_TELEMETRY_NODES];
		std::atomic<uint16_t> node_active_voices[MAX_TELEMETRY_NODES];

		Telemetry() {
			for (int i = 0; i < MAX_TELEMETRY_NODES; i++) {
				node_audio_rms[i].store(0.0f, std::memory_order_relaxed);
				node_gain[i].store(0.0f, std::memory_order_relaxed);
				node_trigger_counter[i].store(0u, std::memory_order_relaxed);
				node_scalar_val[i].store(0.0f, std::memory_order_relaxed);
				node_active_voices[i].store(0u, std::memory_order_relaxed);
			}
		}
	};

	// Active playback registry for live hot-swap and debugger telemetry.
	static Mutex registry_mutex;
	static LocalVector<AudioStreamPlaybackDynamic *> active_registry;

	ObjectID owner_stream_id;
	String owner_stream_path;

	// Audio-thread active patch vs main-thread mirror patch.
	Ref<AudioStreamDynamic::CompiledPatch> patch;
	Ref<AudioStreamDynamic::CompiledPatch> main_patch;
	SpscRingBuffer<ParamCommand, 256> cmd_ring;

	// Hot-swap handoff (main thread -> audio thread).
	mutable Mutex pending_swap_mutex;
	Ref<AudioStreamDynamic::CompiledPatch> pending_patch;
	LocalVector<ParamRuntimeValue> pending_param_values;
	uint32_t swap_generation = 0;
	uint32_t pending_cmd_generation = 0;
	uint32_t audio_generation = 0;
	std::atomic<bool> has_pending_swap{ false };
	std::atomic<uint32_t> audio_patch_version{ 0 };

	// Main-thread mirror for get_parameter() (guarded by pending_swap_mutex during swaps).
	Vector<Variant> main_param_values;

	struct EqBandState {
		float z1_l = 0.0f, z2_l = 0.0f;
		float z1_r = 0.0f, z2_r = 0.0f;
		float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
		float a1 = 0.0f, a2 = 0.0f;
		float last_gain_db = 9999.0f;
		bool bypass = true;
	};

	// Pre-allocated audio-thread working buffers (never resized in mix())
	LocalVector<ParamRuntimeValue> param_values;
	LocalVector<AudioFrame> audio_buffers;
	LocalVector<uint8_t> audio_buf_silent;
	LocalVector<float> float_slots;
	LocalVector<int32_t> int_slots;
	LocalVector<uint8_t> bool_slots;
	LocalVector<uint32_t> str_hash_slots;
	LocalVector<TriggerBuffer> trigger_slots;
	LocalVector<float> node_effective_gain;
	LocalVector<NodeRuntimeState> node_states;
	LocalVector<VoiceSlot> voice_pool;
	LocalVector<VoiceSlot> dying_pool;
	LocalVector<EqBandState> eq_pool;
	uint64_t voice_birth_counter = 0;

	Telemetry telemetry;

	bool active = false;
	bool first_block = true;
	double playback_position = 0.0;
	float sample_rate = 48000.0f;

	void _reset_runtime_state();
	void _arm_play_on_start_nodes(double p_seek_pos);
	void _allocate_patch_buffers(const Ref<AudioStreamDynamic::CompiledPatch> &p_patch);
	void _apply_pending_swap_audio_thread();
	void _drain_commands();
	void _compute_virtualization_gains();
	void _mix_block(AudioFrame *p_out, float p_rate_scale, int p_frames);

	static _FORCE_INLINE_ uint32_t _xorshift32(uint32_t &r_state);
	static _FORCE_INLINE_ float _rand_float(uint32_t &r_state);
	static _FORCE_INLINE_ float _sample_lut(const float *p_lut, int p_size, float p_t);
	static void _resolve_loop_params(const DynamicPcmAsset *p_asset, bool p_loop, bool p_respect_import, DynamicPcmAsset::LoopMode &r_mode, double &r_begin, double &r_end);
	static void _init_voice_pos(double p_start_frames, const DynamicPcmAsset *p_asset, bool p_loop, bool p_respect_import, double &r_pos, int8_t &r_dir);
	static void _advance_voice_pos(double &r_pos, int8_t &r_dir, double p_delta, const DynamicPcmAsset *p_asset, bool p_loop, bool p_respect_import, bool &r_finished);
	static void _sample_asset_frame(const DynamicPcmAsset *p_asset, double p_pos, bool p_cubic, float &r_l, float &r_r, DynamicPcmAsset::LoopMode p_loop_mode = DynamicPcmAsset::LOOP_DISABLED, uint32_t p_loop_begin = 0, uint32_t p_loop_end = 0);

	_FORCE_INLINE_ float _read_scalar_as_float(const AudioStreamDynamic::CompiledScalarInput &p_in, float p_default) const;
	_FORCE_INLINE_ bool _read_trigger_in(const AudioStreamDynamic::CompiledNode &p_cn, int p_port) const;
	_FORCE_INLINE_ void _collect_trigger_in(const AudioStreamDynamic::CompiledNode &p_cn, int p_port, TriggerBuffer &r_out) const;
	int _pick_random_clip(const AudioStreamDynamic::CompiledNode &p_cn, NodeRuntimeState &r_st) const;
	void _spawn_poly_voice(const AudioStreamDynamic::CompiledNode &p_cn, NodeRuntimeState &r_st, int p_clip_idx, double p_extra_offset_sec);
	void _stop_all_poly_voices(const AudioStreamDynamic::CompiledNode &p_cn);
	void _render_polyphonic_node(uint32_t p_exec_idx, const AudioStreamDynamic::CompiledNode &p_cn, NodeRuntimeState &r_st, bool p_virtualized, float p_rate_scale, int p_frames, float p_block_dt, bool &r_any_voice_alive);

protected:
	static void _bind_methods();

public:
	void setup(const Ref<AudioStreamDynamic::CompiledPatch> &p_patch, ObjectID p_owner_stream_id = ObjectID(), const String &p_owner_stream_path = String());
	void queue_hot_swap(const Ref<AudioStreamDynamic::CompiledPatch> &p_new_patch);
	ObjectID get_owner_stream_id() const { return owner_stream_id; }
	String get_owner_stream_path() const;
	Dictionary capture_telemetry_snapshot() const;

	static void notify_stream_compiled(ObjectID p_stream_id, const String &p_stream_path, const Ref<AudioStreamDynamic::CompiledPatch> &p_patch);
	static void collect_playbacks_for_path(const String &p_res_path, LocalVector<Ref<AudioStreamPlaybackDynamic>> &r_out);

	virtual void start(double p_from_pos = 0.0) override;
	virtual void stop() override;
	virtual bool is_playing() const override;
	virtual int get_loop_count() const override { return 0; }
	virtual double get_playback_position() const override;
	virtual void seek(double p_time) override;
	virtual int mix(AudioFrame *p_buffer, float p_rate_scale, int p_frames) override;

	virtual void set_parameter(const StringName &p_name, const Variant &p_value) override;
	virtual Variant get_parameter(const StringName &p_name) const override;

	void trigger(const StringName &p_name);

	// Editor telemetry getters (thread-safe atomic loads)
	float get_peak_left() const { return telemetry.peak_l.load(std::memory_order_relaxed); }
	float get_peak_right() const { return telemetry.peak_r.load(std::memory_order_relaxed); }
	float get_node_activity(int p_node_id) const;
	float get_node_effective_gain(int p_node_id) const;
	uint32_t get_node_trigger_count(int p_node_id) const;
	float get_node_scalar_value(int p_node_id) const;
	int get_node_active_voices(int p_node_id) const;

	AudioStreamPlaybackDynamic();
	~AudioStreamPlaybackDynamic();
};

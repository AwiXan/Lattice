#pragma once

#include "core/object/object_id.h"
#include "core/object/ref_counted.h"
#include "core/os/mutex.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "servers/audio/audio_stream.h"

class DynamicPcmAsset : public RefCounted {
	GDCLASS(DynamicPcmAsset, RefCounted);

public:
	static constexpr uint32_t TARGET_SAMPLE_RATE = 48000;

	enum LoopMode : uint8_t {
		LOOP_DISABLED = 0,
		LOOP_FORWARD = 1,
		LOOP_PINGPONG = 2,
		LOOP_BACKWARD = 3,
	};

	LocalVector<float> interleaved_stereo; // L, R pairs at sample_rate.
	uint32_t frame_count = 0;
	uint32_t sample_rate = TARGET_SAMPLE_RATE;

	// Loop metadata resampled into `sample_rate` frame units.
	LoopMode loop_mode = LOOP_DISABLED;
	uint32_t loop_begin = 0;
	uint32_t loop_end = 0; // Exclusive upper bound in [loop_begin + 1, frame_count].

	// Original stream-unit loop points (for UI badge display).
	uint32_t source_loop_begin = 0;
	uint32_t source_loop_end = 0;

	_FORCE_INLINE_ const float *ptr() const { return interleaved_stereo.ptr(); }
	_FORCE_INLINE_ bool is_empty() const { return frame_count == 0; }
};

class DynamicPcmCache {
	struct StreamSignature {
		int loop_mode = 0;
		int64_t loop_begin = 0;
		int64_t loop_end = 0;
		double loop_offset = 0.0;
		double length = 0.0;
		int wav_format = -1;
		int wav_mix_rate = 0;
		bool wav_stereo = false;
		uint64_t file_mtime = 0;

		bool operator==(const StreamSignature &p_other) const {
			return loop_mode == p_other.loop_mode &&
					loop_begin == p_other.loop_begin &&
					loop_end == p_other.loop_end &&
					Math::is_equal_approx(loop_offset, p_other.loop_offset) &&
					Math::is_equal_approx(length, p_other.length) &&
					wav_format == p_other.wav_format &&
					wav_mix_rate == p_other.wav_mix_rate &&
					wav_stereo == p_other.wav_stereo &&
					file_mtime == p_other.file_mtime;
		}
	};

	struct CacheEntry {
		Object *raw_ptr = nullptr;
		String resource_path;
		StreamSignature signature;
		Ref<DynamicPcmAsset> asset;
	};

	static inline Mutex cache_mutex;
	static inline HashMap<ObjectID, CacheEntry> cache_map;

	static StreamSignature _compute_signature(const Ref<AudioStream> &p_stream, const String &p_path);
	static void _resample_stereo_linear(const LocalVector<float> &p_src, uint32_t p_src_frames, uint32_t p_src_rate, LocalVector<float> &r_dst, uint32_t &r_dst_frames, uint32_t p_dst_rate);

public:
	// Main / compile-thread only. Never call from the audio thread.
	static Ref<DynamicPcmAsset> get_or_decode(const Ref<AudioStream> &p_stream);
	static void invalidate(ObjectID p_id);
	static void clear();
};

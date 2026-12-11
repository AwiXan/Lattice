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

	LocalVector<float> interleaved_stereo; // L, R pairs at sample_rate.
	uint32_t frame_count = 0;
	uint32_t sample_rate = TARGET_SAMPLE_RATE;

	_FORCE_INLINE_ const float *ptr() const { return interleaved_stereo.ptr(); }
	_FORCE_INLINE_ bool is_empty() const { return frame_count == 0; }
};

class DynamicPcmCache {
	struct CacheEntry {
		Object *raw_ptr = nullptr;
		String resource_path;
		Ref<DynamicPcmAsset> asset;
	};

	static inline Mutex cache_mutex;
	static inline HashMap<ObjectID, CacheEntry> cache_map;

	static void _resample_stereo_linear(const LocalVector<float> &p_src, uint32_t p_src_frames, uint32_t p_src_rate, LocalVector<float> &r_dst, uint32_t &r_dst_frames, uint32_t p_dst_rate);

public:
	// Main / compile-thread only. Never call from the audio thread.
	static Ref<DynamicPcmAsset> get_or_decode(const Ref<AudioStream> &p_stream);
	static void invalidate(ObjectID p_id);
	static void clear();
};

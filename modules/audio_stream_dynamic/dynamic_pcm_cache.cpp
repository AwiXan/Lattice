#include "dynamic_pcm_cache.h"

#include "core/object/object.h"
#include "scene/resources/audio_stream_wav.h"
#include "servers/audio/audio_server.h"

void DynamicPcmCache::_resample_stereo_linear(const LocalVector<float> &p_src, uint32_t p_src_frames, uint32_t p_src_rate, LocalVector<float> &r_dst, uint32_t &r_dst_frames, uint32_t p_dst_rate) {
	if (p_src_frames == 0 || p_src_rate == 0 || p_dst_rate == 0) {
		r_dst.clear();
		r_dst_frames = 0;
		return;
	}

	if (p_src_rate == p_dst_rate) {
		r_dst = p_src;
		r_dst_frames = p_src_frames;
		return;
	}

	const double ratio = (double)p_src_rate / (double)p_dst_rate;
	const uint32_t out_frames = MAX((uint32_t)1, (uint32_t)Math::round((double)p_src_frames * ((double)p_dst_rate / (double)p_src_rate)));
	r_dst.resize(out_frames * 2);
	float *dst_ptr = r_dst.ptr();
	const float *src_ptr = p_src.ptr();

	for (uint32_t i = 0; i < out_frames; i++) {
		double src_pos = (double)i * ratio;
		uint32_t idx0 = (uint32_t)src_pos;
		if (idx0 >= p_src_frames) {
			idx0 = p_src_frames - 1;
		}
		uint32_t idx1 = MIN(idx0 + 1, p_src_frames - 1);
		float frac = (float)(src_pos - (double)idx0);

		float l0 = src_ptr[idx0 * 2 + 0];
		float r0 = src_ptr[idx0 * 2 + 1];
		float l1 = src_ptr[idx1 * 2 + 0];
		float r1 = src_ptr[idx1 * 2 + 1];

		dst_ptr[i * 2 + 0] = l0 + (l1 - l0) * frac;
		dst_ptr[i * 2 + 1] = r0 + (r1 - r0) * frac;
	}
	r_dst_frames = out_frames;
}

Ref<DynamicPcmAsset> DynamicPcmCache::get_or_decode(const Ref<AudioStream> &p_stream) {
	if (p_stream.is_null()) {
		return Ref<DynamicPcmAsset>();
	}

	// Never cache AudioStreamDynamic or live/infinite streams to avoid recursion or hangs.
	if (p_stream->is_class("AudioStreamDynamic")) {
		return Ref<DynamicPcmAsset>();
	}

	const ObjectID id = p_stream->get_instance_id();
	const String path = p_stream->get_path();

	{
		MutexLock lock(cache_mutex);
		CacheEntry *existing = cache_map.getptr(id);
		if (existing && existing->raw_ptr == p_stream.ptr() && existing->resource_path == path && existing->asset.is_valid()) {
			return existing->asset;
		}
	}

	LocalVector<float> raw_stereo;
	uint32_t raw_frames = 0;
	uint32_t src_rate = DynamicPcmAsset::TARGET_SAMPLE_RATE;
	bool decoded = false;

	// Fast path for uncompressed AudioStreamWAV (8-bit / 16-bit PCM).
	Ref<AudioStreamWAV> wav = p_stream;
	if (wav.is_valid() && (wav->get_format() == AudioStreamWAV::FORMAT_8_BITS || wav->get_format() == AudioStreamWAV::FORMAT_16_BITS)) {
		Vector<uint8_t> data = wav->get_data();
		const int data_bytes = data.size();
		const bool stereo = wav->is_stereo();
		const int channels = stereo ? 2 : 1;
		const int bytes_per_sample = (wav->get_format() == AudioStreamWAV::FORMAT_8_BITS) ? 1 : 2;
		const int frame_stride = channels * bytes_per_sample;
		src_rate = (uint32_t)MAX(1, wav->get_mix_rate());

		if (data_bytes >= frame_stride) {
			raw_frames = (uint32_t)(data_bytes / frame_stride);
			raw_stereo.resize(raw_frames * 2);
			const uint8_t *src_bytes = data.ptr();
			float *dst = raw_stereo.ptr();

			if (wav->get_format() == AudioStreamWAV::FORMAT_8_BITS) {
				const int8_t *samples = reinterpret_cast<const int8_t *>(src_bytes);
				for (uint32_t i = 0; i < raw_frames; i++) {
					if (stereo) {
						dst[i * 2 + 0] = (float)samples[i * 2 + 0] / 128.0f;
						dst[i * 2 + 1] = (float)samples[i * 2 + 1] / 128.0f;
					} else {
						float s = (float)samples[i] / 128.0f;
						dst[i * 2 + 0] = s;
						dst[i * 2 + 1] = s;
					}
				}
			} else {
				const int16_t *samples = reinterpret_cast<const int16_t *>(src_bytes);
				for (uint32_t i = 0; i < raw_frames; i++) {
					if (stereo) {
						dst[i * 2 + 0] = (float)samples[i * 2 + 0] / 32768.0f;
						dst[i * 2 + 1] = (float)samples[i * 2 + 1] / 32768.0f;
					} else {
						float s = (float)samples[i] / 32768.0f;
						dst[i * 2 + 0] = s;
						dst[i * 2 + 1] = s;
					}
				}
			}
			decoded = raw_frames > 0;
		}
	}

	// Universal fallback via AudioStreamPlayback::mix() (Ogg Vorbis, MP3, ADPCM, QOA, etc.).
	if (!decoded) {
		const double length_sec = p_stream->get_length();
		if (length_sec <= 0.0) {
			return Ref<DynamicPcmAsset>();
		}

		Ref<AudioStreamPlayback> pb = p_stream->instantiate_playback();
		if (pb.is_null()) {
			return Ref<DynamicPcmAsset>();
		}

		AudioServer *as = AudioServer::get_singleton();
		const float mix_rate_f = as ? as->get_mix_rate() : 48000.0f;
		src_rate = (uint32_t)MAX(8000, (int)Math::round(mix_rate_f));

		// Cap at 120 seconds for safety.
		const uint32_t max_frames = (uint32_t)MIN((int64_t)(src_rate * 120), (int64_t)Math::ceil(length_sec * (double)src_rate));
		constexpr int CHUNK_FRAMES = 4096;
		LocalVector<AudioFrame> chunk;
		chunk.resize(CHUNK_FRAMES);

		pb->start(0.0);
		raw_stereo.reserve(max_frames * 2);

		while (raw_frames < max_frames) {
			const int to_mix = (int)MIN((uint32_t)CHUNK_FRAMES, max_frames - raw_frames);
			const int mixed = pb->mix(chunk.ptr(), 1.0f, to_mix);
			if (mixed <= 0) {
				break;
			}
			const uint32_t old_size = raw_stereo.size();
			raw_stereo.resize(old_size + (uint32_t)mixed * 2);
			float *dst = raw_stereo.ptr() + old_size;
			for (int i = 0; i < mixed; i++) {
				dst[i * 2 + 0] = chunk[i].left;
				dst[i * 2 + 1] = chunk[i].right;
			}
			raw_frames += (uint32_t)mixed;
			if (mixed < to_mix || !pb->is_playing()) {
				break;
			}
		}
		pb->stop();
		decoded = raw_frames > 0;
	}

	if (!decoded) {
		return Ref<DynamicPcmAsset>();
	}

	Ref<DynamicPcmAsset> asset;
	asset.instantiate();
	asset->sample_rate = DynamicPcmAsset::TARGET_SAMPLE_RATE;
	_resample_stereo_linear(raw_stereo, raw_frames, src_rate, asset->interleaved_stereo, asset->frame_count, DynamicPcmAsset::TARGET_SAMPLE_RATE);

	{
		MutexLock lock(cache_mutex);
		CacheEntry entry;
		entry.raw_ptr = p_stream.ptr();
		entry.resource_path = path;
		entry.asset = asset;
		cache_map.insert(id, entry);
	}

	return asset;
}

void DynamicPcmCache::invalidate(ObjectID p_id) {
	MutexLock lock(cache_mutex);
	cache_map.erase(p_id);
}

void DynamicPcmCache::clear() {
	MutexLock lock(cache_mutex);
	cache_map.clear();
}

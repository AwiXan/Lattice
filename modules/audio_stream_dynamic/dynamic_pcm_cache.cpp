#include "dynamic_pcm_cache.h"

#include "core/io/file_access.h"
#include "core/object/object.h"
#include "scene/resources/audio_stream_wav.h"
#include "servers/audio/audio_server.h"

DynamicPcmCache::StreamSignature DynamicPcmCache::_compute_signature(const Ref<AudioStream> &p_stream, const String &p_path) {
	StreamSignature sig;
	if (p_stream.is_null()) {
		return sig;
	}
	sig.length = p_stream->get_length();
	if (!p_path.is_empty()) {
		sig.file_mtime = FileAccess::get_modified_time(p_path);
	}
	Ref<AudioStreamWAV> wav = p_stream;
	if (wav.is_valid()) {
		sig.wav_format = (int)wav->get_format();
		sig.wav_mix_rate = wav->get_mix_rate();
		sig.wav_stereo = wav->is_stereo();
		sig.loop_mode = (int)wav->get_loop_mode();
		sig.loop_begin = wav->get_loop_begin();
		sig.loop_end = wav->get_loop_end();
	} else {
		sig.loop_mode = p_stream->has_loop() ? 1 : 0;
		bool valid = false;
		Variant lo_var = p_stream->get(SNAME("loop_offset"), &valid);
		if (valid) {
			sig.loop_offset = MAX(0.0, double(lo_var));
		}
	}
	return sig;
}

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

static bool _decode_via_playback_no_loop(const Ref<AudioStream> &p_stream, LocalVector<float> &r_raw_stereo, uint32_t &r_raw_frames, uint32_t &r_src_rate) {
	const double length_sec = p_stream->get_length();
	if (length_sec <= 0.0) {
		return false;
	}

	Ref<AudioStreamPlayback> pb = p_stream->instantiate_playback();
	if (pb.is_null()) {
		return false;
	}

	// Ensure OGG/MP3 streams stop cleanly at EOF instead of looping into the decoded buffer.
	pb->set_parameter(SNAME("looping"), false);

	AudioServer *as = AudioServer::get_singleton();
	const float mix_rate_f = as ? as->get_mix_rate() : 48000.0f;
	r_src_rate = (uint32_t)MAX(8000, (int)Math::round(mix_rate_f));

	// Cap at 120 seconds for safety.
	const uint32_t max_frames = (uint32_t)MIN((int64_t)(r_src_rate * 120), (int64_t)Math::ceil(length_sec * (double)r_src_rate));
	constexpr int CHUNK_FRAMES = 4096;
	LocalVector<AudioFrame> chunk;
	chunk.resize(CHUNK_FRAMES);

	pb->start(0.0);
	r_raw_stereo.clear();
	r_raw_stereo.reserve(max_frames * 2);
	r_raw_frames = 0;

	while (r_raw_frames < max_frames) {
		const int to_mix = (int)MIN((uint32_t)CHUNK_FRAMES, max_frames - r_raw_frames);
		const int mixed = pb->mix(chunk.ptr(), 1.0f, to_mix);
		if (mixed <= 0) {
			break;
		}
		const uint32_t old_size = r_raw_stereo.size();
		r_raw_stereo.resize(old_size + (uint32_t)mixed * 2);
		float *dst = r_raw_stereo.ptr() + old_size;
		for (int i = 0; i < mixed; i++) {
			dst[i * 2 + 0] = chunk[i].left;
			dst[i * 2 + 1] = chunk[i].right;
		}
		r_raw_frames += (uint32_t)mixed;
		if (mixed < to_mix || !pb->is_playing()) {
			break;
		}
	}
	pb->stop();
	return r_raw_frames > 0;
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
	const StreamSignature sig = _compute_signature(p_stream, path);

	{
		MutexLock lock(cache_mutex);
		CacheEntry *existing = cache_map.getptr(id);
		if (existing && existing->raw_ptr == p_stream.ptr() && existing->resource_path == path && existing->signature == sig && existing->asset.is_valid()) {
			return existing->asset;
		}
	}

	LocalVector<float> raw_stereo;
	uint32_t raw_frames = 0;
	uint32_t src_rate = DynamicPcmAsset::TARGET_SAMPLE_RATE;
	bool decoded = false;

	DynamicPcmAsset::LoopMode loop_mode = DynamicPcmAsset::LOOP_DISABLED;
	double loop_begin_sec = 0.0;
	double loop_end_sec = 0.0;
	uint32_t src_loop_begin = 0;
	uint32_t src_loop_end = 0;
	bool has_explicit_loop_end = false;

	Ref<AudioStreamWAV> wav = p_stream;
	if (wav.is_valid()) {
		const AudioStreamWAV::Format wav_fmt = wav->get_format();
		const int wav_mix_rate = MAX(1, wav->get_mix_rate());
		const bool wav_stereo = wav->is_stereo();
		const AudioStreamWAV::LoopMode wav_loop_mode = wav->get_loop_mode();
		const int64_t wav_loop_begin = wav->get_loop_begin();
		const int64_t wav_loop_end = wav->get_loop_end();

		uint32_t wav_source_frames = 0;

		if (wav_fmt == AudioStreamWAV::FORMAT_8_BITS || wav_fmt == AudioStreamWAV::FORMAT_16_BITS) {
			Vector<uint8_t> data = wav->get_data();
			const int data_bytes = data.size();
			const int channels = wav_stereo ? 2 : 1;
			const int bytes_per_sample = (wav_fmt == AudioStreamWAV::FORMAT_8_BITS) ? 1 : 2;
			const int frame_stride = channels * bytes_per_sample;
			src_rate = (uint32_t)wav_mix_rate;

			if (data_bytes >= frame_stride) {
				raw_frames = (uint32_t)(data_bytes / frame_stride);
				wav_source_frames = raw_frames;
				raw_stereo.resize(raw_frames * 2);
				const uint8_t *src_bytes = data.ptr();
				float *dst = raw_stereo.ptr();

				if (wav_fmt == AudioStreamWAV::FORMAT_8_BITS) {
					const int8_t *samples = reinterpret_cast<const int8_t *>(src_bytes);
					for (uint32_t i = 0; i < raw_frames; i++) {
						if (wav_stereo) {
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
						if (wav_stereo) {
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
		} else if (wav_fmt == AudioStreamWAV::FORMAT_QOA) {
			Vector<uint8_t> data = wav->get_data();
			if (data.size() >= QOA_MIN_FILESIZE) {
				qoa_desc desc = {};
				uint32_t offset = qoa_decode_header(data.ptr(), data.size(), &desc);
				if (offset == 8 && desc.samples > 0 && desc.channels >= 1 && desc.channels <= QOA_MAX_CHANNELS) {
					src_rate = desc.samplerate > 0 ? desc.samplerate : (uint32_t)wav_mix_rate;
					wav_source_frames = desc.samples;
					raw_stereo.resize(desc.samples * 2);
					float *dst = raw_stereo.ptr();

					LocalVector<int16_t> frame_pcm;
					frame_pcm.resize((uint32_t)QOA_FRAME_LEN * desc.channels);
					const uint32_t max_fsize = qoa_max_frame_size(&desc);
					const uint32_t data_size = (uint32_t)data.size();
					uint32_t written = 0;

					while (offset < data_size && written < desc.samples) {
						unsigned int frame_len = 0;
						const uint32_t avail = MIN(max_fsize, data_size - offset);
						unsigned int consumed = qoa_decode_frame(data.ptr() + offset, avail, &desc, frame_pcm.ptr(), &frame_len);
						if (consumed == 0 || frame_len == 0) {
							break;
						}
						offset += consumed;
						const uint32_t to_copy = MIN((uint32_t)frame_len, desc.samples - written);
						if (desc.channels >= 2) {
							for (uint32_t i = 0; i < to_copy; i++) {
								dst[(written + i) * 2 + 0] = (float)frame_pcm[i * desc.channels + 0] / 32768.0f;
								dst[(written + i) * 2 + 1] = (float)frame_pcm[i * desc.channels + 1] / 32768.0f;
							}
						} else {
							for (uint32_t i = 0; i < to_copy; i++) {
								const float s = (float)frame_pcm[i] / 32768.0f;
								dst[(written + i) * 2 + 0] = s;
								dst[(written + i) * 2 + 1] = s;
							}
						}
						written += to_copy;
					}

					if (written > 0) {
						raw_frames = written;
						wav_source_frames = written;
						if (written < desc.samples) {
							raw_stereo.resize(written * 2);
						}
						decoded = true;
					}
				}
			}
		} else if (wav_fmt == AudioStreamWAV::FORMAT_IMA_ADPCM) {
			// Clone metadata with LOOP_DISABLED so decoding never loops or ping-pongs.
			Ref<AudioStreamWAV> tmp;
			tmp.instantiate();
			tmp->set_data(wav->get_data());
			tmp->set_format(wav_fmt);
			tmp->set_mix_rate(wav_mix_rate);
			tmp->set_stereo(wav_stereo);
			tmp->set_loop_mode(AudioStreamWAV::LOOP_DISABLED);
			decoded = _decode_via_playback_no_loop(tmp, raw_stereo, raw_frames, src_rate);
			if (decoded) {
				wav_source_frames = (uint32_t)MAX(1.0, Math::round(tmp->get_length() * (double)wav_mix_rate));
			}
		}

		if (decoded) {
			switch (wav_loop_mode) {
				case AudioStreamWAV::LOOP_FORWARD:
					loop_mode = DynamicPcmAsset::LOOP_FORWARD;
					break;
				case AudioStreamWAV::LOOP_PINGPONG:
					loop_mode = DynamicPcmAsset::LOOP_PINGPONG;
					break;
				case AudioStreamWAV::LOOP_BACKWARD:
					loop_mode = DynamicPcmAsset::LOOP_BACKWARD;
					break;
				default:
					loop_mode = DynamicPcmAsset::LOOP_DISABLED;
					break;
			}

			const double effective_rate = (double)MAX(1, wav_mix_rate);
			if (loop_mode != DynamicPcmAsset::LOOP_DISABLED && wav_source_frames > 0) {
				int64_t lb = wav_loop_begin;
				int64_t le = wav_loop_end;
				if (lb < 0) {
					lb = CLAMP(lb + (int64_t)wav_source_frames, (int64_t)0, (int64_t)wav_source_frames - 1);
				}
				if (le < 0) {
					le = CLAMP(le + (int64_t)wav_source_frames, (int64_t)0, (int64_t)wav_source_frames);
				}
				lb = CLAMP(lb, (int64_t)0, (int64_t)MAX((int64_t)0, (int64_t)wav_source_frames - 1));
				if (le <= lb || le > (int64_t)wav_source_frames) {
					le = (int64_t)wav_source_frames;
				}
				src_loop_begin = (uint32_t)lb;
				src_loop_end = (uint32_t)le;
				loop_begin_sec = (double)lb / effective_rate;
				loop_end_sec = (double)le / effective_rate;
				has_explicit_loop_end = true;
			} else {
				src_loop_begin = 0;
				src_loop_end = wav_source_frames;
			}
		}
	} else {
		// Universal fallback via AudioStreamPlayback::mix() (Ogg Vorbis, MP3, etc.).
		decoded = _decode_via_playback_no_loop(p_stream, raw_stereo, raw_frames, src_rate);
		if (decoded && p_stream->has_loop()) {
			loop_mode = DynamicPcmAsset::LOOP_FORWARD;
			bool valid = false;
			Variant lo_var = p_stream->get(SNAME("loop_offset"), &valid);
			loop_begin_sec = valid ? MAX(0.0, double(lo_var)) : 0.0;
			src_loop_begin = (uint32_t)Math::round(loop_begin_sec * (double)src_rate);

			const double bpm = p_stream->get_bpm();
			const int beat_count = p_stream->get_beat_count();
			if (bpm > 0.0 && beat_count > 0) {
				const double beat_end_sec = ((double)beat_count * 60.0) / bpm;
				const double stream_len = (double)raw_frames / (double)MAX(1u, src_rate);
				if (beat_end_sec > loop_begin_sec && beat_end_sec < stream_len) {
					loop_end_sec = beat_end_sec;
					src_loop_end = (uint32_t)Math::round(beat_end_sec * (double)src_rate);
					has_explicit_loop_end = true;
				}
			}
		}
	}

	if (!decoded) {
		return Ref<DynamicPcmAsset>();
	}

	Ref<DynamicPcmAsset> asset;
	asset.instantiate();
	asset->sample_rate = DynamicPcmAsset::TARGET_SAMPLE_RATE;
	_resample_stereo_linear(raw_stereo, raw_frames, src_rate, asset->interleaved_stereo, asset->frame_count, DynamicPcmAsset::TARGET_SAMPLE_RATE);

	asset->loop_mode = loop_mode;
	if (asset->frame_count == 0) {
		asset->loop_begin = 0;
		asset->loop_end = 0;
		asset->source_loop_begin = 0;
		asset->source_loop_end = 0;
	} else if (loop_mode != DynamicPcmAsset::LOOP_DISABLED) {
		uint32_t lb = (uint32_t)Math::round(loop_begin_sec * (double)asset->sample_rate);
		uint32_t le = has_explicit_loop_end ? (uint32_t)Math::round(loop_end_sec * (double)asset->sample_rate) : asset->frame_count;
		if (asset->frame_count == 1) {
			lb = 0;
			le = 1;
		} else {
			lb = MIN(lb, asset->frame_count - 1);
			le = CLAMP(le, lb + 1, asset->frame_count);
		}
		asset->loop_begin = lb;
		asset->loop_end = le;
		asset->source_loop_begin = src_loop_begin;
		asset->source_loop_end = (src_loop_end > src_loop_begin) ? src_loop_end : asset->frame_count;
	} else {
		asset->loop_begin = 0;
		asset->loop_end = asset->frame_count;
		asset->source_loop_begin = 0;
		asset->source_loop_end = src_loop_end > 0 ? src_loop_end : asset->frame_count;
	}

	{
		MutexLock lock(cache_mutex);
		CacheEntry entry;
		entry.raw_ptr = p_stream.ptr();
		entry.resource_path = path;
		entry.signature = sig;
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

#pragma once

#include "core/object/ref_counted.h"

#include <opus.h>

class VoiceCodecOpus : public RefCounted {
	GDCLASS(VoiceCodecOpus, RefCounted);

public:
	static constexpr int SAMPLE_RATE = 48000;
	static constexpr int CHANNELS = 1;
	static constexpr int FRAME_SAMPLES = 960;
	static constexpr int MAX_PACKET_BYTES = 1276;

private:
	OpusEncoder *encoder = nullptr;
	OpusDecoder *decoder = nullptr;

	int bitrate = 28000;
	bool fec_enabled = true;
	bool dtx_enabled = true;
	int expected_loss_perc = 5;

	void _apply_encoder_settings();

protected:
	static void _bind_methods();

public:
	VoiceCodecOpus();
	~VoiceCodecOpus();

	void set_bitrate(int p_bitrate);
	int get_bitrate() const { return bitrate; }

	void set_fec_enabled(bool p_enabled);
	bool is_fec_enabled() const { return fec_enabled; }

	void set_dtx_enabled(bool p_enabled);
	bool is_dtx_enabled() const { return dtx_enabled; }

	void set_expected_loss_perc(int p_perc);
	int get_expected_loss_perc() const { return expected_loss_perc; }

	void reset();
	PackedByteArray encode(const PackedFloat32Array &p_pcm_960);
	PackedFloat32Array decode(const PackedByteArray &p_opus_bytes, bool p_decode_fec = false);
	PackedFloat32Array decode_plc();
};

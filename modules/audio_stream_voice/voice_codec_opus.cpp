#include "voice_codec_opus.h"

#include "core/math/math_funcs.h"
#include "core/object/class_db.h"

#include <cstring>

VoiceCodecOpus::VoiceCodecOpus() {
	int enc_err = OPUS_OK;
	encoder = opus_encoder_create(SAMPLE_RATE, CHANNELS, OPUS_APPLICATION_VOIP, &enc_err);
	ERR_FAIL_COND_MSG(enc_err != OPUS_OK || !encoder, vformat("VoiceCodecOpus: opus_encoder_create failed: %s", opus_strerror(enc_err)));

	int dec_err = OPUS_OK;
	decoder = opus_decoder_create(SAMPLE_RATE, CHANNELS, &dec_err);
	ERR_FAIL_COND_MSG(dec_err != OPUS_OK || !decoder, vformat("VoiceCodecOpus: opus_decoder_create failed: %s", opus_strerror(dec_err)));

	_apply_encoder_settings();
}

VoiceCodecOpus::~VoiceCodecOpus() {
	if (encoder) {
		opus_encoder_destroy(encoder);
		encoder = nullptr;
	}
	if (decoder) {
		opus_decoder_destroy(decoder);
		decoder = nullptr;
	}
}

void VoiceCodecOpus::_apply_encoder_settings() {
	if (!encoder) {
		return;
	}
	opus_encoder_ctl(encoder, OPUS_SET_BITRATE(bitrate));
	opus_encoder_ctl(encoder, OPUS_SET_INBAND_FEC(fec_enabled ? 1 : 0));
	opus_encoder_ctl(encoder, OPUS_SET_DTX(dtx_enabled ? 1 : 0));
	opus_encoder_ctl(encoder, OPUS_SET_PACKET_LOSS_PERC(expected_loss_perc));
	opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(5));
	opus_encoder_ctl(encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
}

void VoiceCodecOpus::set_bitrate(int p_bitrate) {
	bitrate = CLAMP(p_bitrate, 8000, 64000);
	if (encoder) {
		opus_encoder_ctl(encoder, OPUS_SET_BITRATE(bitrate));
	}
}

void VoiceCodecOpus::set_fec_enabled(bool p_enabled) {
	fec_enabled = p_enabled;
	if (encoder) {
		opus_encoder_ctl(encoder, OPUS_SET_INBAND_FEC(fec_enabled ? 1 : 0));
	}
}

void VoiceCodecOpus::set_dtx_enabled(bool p_enabled) {
	dtx_enabled = p_enabled;
	if (encoder) {
		opus_encoder_ctl(encoder, OPUS_SET_DTX(dtx_enabled ? 1 : 0));
	}
}

void VoiceCodecOpus::set_expected_loss_perc(int p_perc) {
	expected_loss_perc = CLAMP(p_perc, 0, 100);
	if (encoder) {
		opus_encoder_ctl(encoder, OPUS_SET_PACKET_LOSS_PERC(expected_loss_perc));
	}
}

void VoiceCodecOpus::reset() {
	if (encoder) {
		opus_encoder_ctl(encoder, OPUS_RESET_STATE);
		_apply_encoder_settings();
	}
	if (decoder) {
		opus_decoder_ctl(decoder, OPUS_RESET_STATE);
	}
}

PackedByteArray VoiceCodecOpus::encode(const PackedFloat32Array &p_pcm_960) {
	PackedByteArray out;
	if (!encoder) {
		return out;
	}
	ERR_FAIL_COND_V_MSG(p_pcm_960.size() != FRAME_SAMPLES, out, vformat("VoiceCodecOpus::encode expects %d samples, got %d", FRAME_SAMPLES, p_pcm_960.size()));

	out.resize(MAX_PACKET_BYTES);
	const opus_int32 nbytes = opus_encode_float(encoder, p_pcm_960.ptr(), FRAME_SAMPLES, out.ptrw(), MAX_PACKET_BYTES);
	if (nbytes < 0) {
		ERR_PRINT(vformat("VoiceCodecOpus::encode error: %s", opus_strerror(nbytes)));
		out.clear();
		return out;
	}
	out.resize(nbytes);
	return out;
}

PackedFloat32Array VoiceCodecOpus::decode(const PackedByteArray &p_opus_bytes, bool p_decode_fec) {
	PackedFloat32Array out;
	out.resize(FRAME_SAMPLES);
	float *dst = out.ptrw();
	std::memset(dst, 0, (size_t)FRAME_SAMPLES * sizeof(float));

	if (!decoder || p_opus_bytes.is_empty()) {
		return out;
	}
	const int decoded = opus_decode_float(decoder, p_opus_bytes.ptr(), (opus_int32)p_opus_bytes.size(), dst, FRAME_SAMPLES, p_decode_fec ? 1 : 0);
	if (decoded < 0) {
		ERR_PRINT(vformat("VoiceCodecOpus::decode error: %s", opus_strerror(decoded)));
		std::memset(dst, 0, (size_t)FRAME_SAMPLES * sizeof(float));
	}
	return out;
}

PackedFloat32Array VoiceCodecOpus::decode_plc() {
	PackedFloat32Array out;
	out.resize(FRAME_SAMPLES);
	float *dst = out.ptrw();
	std::memset(dst, 0, (size_t)FRAME_SAMPLES * sizeof(float));

	if (!decoder) {
		return out;
	}
	const int decoded = opus_decode_float(decoder, nullptr, 0, dst, FRAME_SAMPLES, 0);
	if (decoded < 0) {
		std::memset(dst, 0, (size_t)FRAME_SAMPLES * sizeof(float));
	}
	return out;
}

void VoiceCodecOpus::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_bitrate", "bitrate"), &VoiceCodecOpus::set_bitrate);
	ClassDB::bind_method(D_METHOD("get_bitrate"), &VoiceCodecOpus::get_bitrate);
	ClassDB::bind_method(D_METHOD("set_fec_enabled", "enabled"), &VoiceCodecOpus::set_fec_enabled);
	ClassDB::bind_method(D_METHOD("is_fec_enabled"), &VoiceCodecOpus::is_fec_enabled);
	ClassDB::bind_method(D_METHOD("set_dtx_enabled", "enabled"), &VoiceCodecOpus::set_dtx_enabled);
	ClassDB::bind_method(D_METHOD("is_dtx_enabled"), &VoiceCodecOpus::is_dtx_enabled);
	ClassDB::bind_method(D_METHOD("set_expected_loss_perc", "perc"), &VoiceCodecOpus::set_expected_loss_perc);
	ClassDB::bind_method(D_METHOD("get_expected_loss_perc"), &VoiceCodecOpus::get_expected_loss_perc);

	ClassDB::bind_method(D_METHOD("reset"), &VoiceCodecOpus::reset);
	ClassDB::bind_method(D_METHOD("encode", "pcm_960"), &VoiceCodecOpus::encode);
	ClassDB::bind_method(D_METHOD("decode", "opus_bytes", "decode_fec"), &VoiceCodecOpus::decode, DEFVAL(false));
	ClassDB::bind_method(D_METHOD("decode_plc"), &VoiceCodecOpus::decode_plc);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "bitrate", PROPERTY_HINT_RANGE, "8000,64000,1000"), "set_bitrate", "get_bitrate");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "fec_enabled"), "set_fec_enabled", "is_fec_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "dtx_enabled"), "set_dtx_enabled", "is_dtx_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "expected_loss_perc", PROPERTY_HINT_RANGE, "0,100,1"), "set_expected_loss_perc", "get_expected_loss_perc");

	BIND_CONSTANT(SAMPLE_RATE);
	BIND_CONSTANT(CHANNELS);
	BIND_CONSTANT(FRAME_SAMPLES);
}

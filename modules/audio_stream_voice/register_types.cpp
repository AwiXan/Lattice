#include "register_types.h"

#include "audio_stream_voice.h"
#include "voice_capture.h"
#include "voice_codec_opus.h"

#include "core/object/class_db.h"

void initialize_audio_stream_voice_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(VoiceCapture);
		GDREGISTER_CLASS(VoiceCodecOpus);
		GDREGISTER_CLASS(AudioStreamVoice);
		GDREGISTER_ABSTRACT_CLASS(AudioStreamPlaybackVoice);
	}
}

void uninitialize_audio_stream_voice_module(ModuleInitializationLevel p_level) {
}

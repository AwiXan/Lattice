#include "register_types.h"

#include "audio_stream_dynamic.h"
#include "audio_stream_dynamic_node.h"
#include "audio_stream_playback_dynamic.h"
#include "dynamic_pcm_cache.h"

#include "core/object/class_db.h"

#ifdef TOOLS_ENABLED
#include "editor/audio_stream_dynamic_editor_plugin.h"
#endif

void initialize_audio_stream_dynamic_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(AudioStreamDynamic);
		GDREGISTER_ABSTRACT_CLASS(AudioStreamPlaybackDynamic);
		GDREGISTER_ABSTRACT_CLASS(AudioStreamDynamicNode);

		GDREGISTER_CLASS(AudioStreamDynamicNodeOutput);
		GDREGISTER_CLASS(AudioStreamDynamicNodeParamFloat);
		GDREGISTER_CLASS(AudioStreamDynamicNodeParamInt);
		GDREGISTER_CLASS(AudioStreamDynamicNodeParamBool);
		GDREGISTER_CLASS(AudioStreamDynamicNodeParamString);
		GDREGISTER_CLASS(AudioStreamDynamicNodeTriggerInput);

		GDREGISTER_CLASS(AudioStreamDynamicNodeWavePlayer);
		GDREGISTER_CLASS(AudioStreamDynamicNodeRandomContainer);
		GDREGISTER_CLASS(AudioStreamDynamicNodeSequenceContainer);
		GDREGISTER_CLASS(AudioStreamDynamicNodeStitchPlayer);
		GDREGISTER_CLASS(AudioStreamDynamicNodeOscillator);
		GDREGISTER_CLASS(AudioStreamDynamicNodeNoiseGenerator);

		GDREGISTER_CLASS(AudioStreamDynamicNodeBlend1D);
		GDREGISTER_CLASS(AudioStreamDynamicNodeBlend2D);
		GDREGISTER_CLASS(AudioStreamDynamicNodeSwitch);
		GDREGISTER_CLASS(AudioStreamDynamicNodeMixer);

		GDREGISTER_CLASS(AudioStreamDynamicNodeParamSmoother);
		GDREGISTER_CLASS(AudioStreamDynamicNodeMapRangeCurve);
		GDREGISTER_CLASS(AudioStreamDynamicNodeADSR);
		GDREGISTER_CLASS(AudioStreamDynamicNodeLFO);

		GDREGISTER_CLASS(AudioStreamDynamicNodeBiquadFilter);
		GDREGISTER_CLASS(AudioStreamDynamicNodeDistortion);

		GDREGISTER_CLASS(AudioStreamDynamicNodeTriggerDelay);
		GDREGISTER_CLASS(AudioStreamDynamicNodeTriggerChance);
		GDREGISTER_CLASS(AudioStreamDynamicNodeTriggerCooldown);
		GDREGISTER_CLASS(AudioStreamDynamicNodeTriggerRepeat);

		GDREGISTER_CLASS(AudioStreamDynamicNodeFloatConstant);
		GDREGISTER_CLASS(AudioStreamDynamicNodeMath);
		GDREGISTER_CLASS(AudioStreamDynamicNodeMathFunc);
		GDREGISTER_CLASS(AudioStreamDynamicNodeClamp);
		GDREGISTER_CLASS(AudioStreamDynamicNodeLerp);
		GDREGISTER_CLASS(AudioStreamDynamicNodeCompare);
		GDREGISTER_CLASS(AudioStreamDynamicNodeSelect);
		GDREGISTER_CLASS(AudioStreamDynamicNodeGain);
		GDREGISTER_CLASS(AudioStreamDynamicNodeRemap);
		GDREGISTER_CLASS(AudioStreamDynamicNodeEqualizer);

		AudioStreamDynamic::register_debugger_capture();
	}
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		EditorPlugins::add_by_type<AudioStreamDynamicEditorPlugin>();
	}
#endif
}

void uninitialize_audio_stream_dynamic_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		AudioStreamDynamic::unregister_debugger_capture();
		DynamicPcmCache::clear();
	}
}

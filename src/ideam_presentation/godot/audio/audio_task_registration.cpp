#include "godot/audio/audio_task_registration.h"

#include "core/audio/metadata_logic/audio_frequency_octave_band_metadata_logic.h"
#include "core/audio/query_logic/audio_peak_and_onset_transient_query_logic.h"
#include "core/audio/transform_logic/audio_bus_volume_and_effect_sync_transform_logic.h"
#include "core/audio/transform_logic/audio_generator_procedural_pcm_transform_logic.h"
#include "core/audio/transform_logic/audio_polyphonic_stream_trigger_transform_logic.h"
#include "core/audio/transform_logic/audio_spectrum_analyzer_capture_transform_logic.h"
#include "core/audio/transform_logic/spatial_audio_attenuation_and_doppler_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_audio_query_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AudioPeakAndOnsetTransientQueryLogic<>, true>(
        r_out, static_cast<uint32_t>(AudioQueryLogicId::PEAK_AND_ONSET_TRANSIENT)
    );
}

void generate_audio_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AudioBusVolumeAndEffectSyncTransformLogic<>>(
        r_out, static_cast<uint32_t>(AudioTransformLogicId::BUS_VOLUME_AND_EFFECT_SYNC)
    );
    detail::populate_logic_ui_entry<AudioGeneratorProceduralPCMTransformLogic<>>(
        r_out, static_cast<uint32_t>(AudioTransformLogicId::GENERATOR_PROCEDURAL_PCM)
    );
    detail::populate_logic_ui_entry<AudioPolyphonicStreamTriggerTransformLogic<>>(
        r_out, static_cast<uint32_t>(AudioTransformLogicId::POLYPHONIC_STREAM_TRIGGER)
    );
    detail::populate_logic_ui_entry<AudioSpectrumAnalyzerCaptureTransformLogic<>>(
        r_out, static_cast<uint32_t>(AudioTransformLogicId::SPECTRUM_ANALYZER_CAPTURE)
    );
    detail::populate_logic_ui_entry<SpatialAudioAttenuationAndDopplerTransformLogic<>>(
        r_out, static_cast<uint32_t>(AudioTransformLogicId::SPATIAL_ATTENUATION_AND_DOPPLER)
    );
}

void generate_audio_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<AudioFrequencyOctaveBandMetadataLogic<>>(
        r_out, static_cast<uint32_t>(AudioMetadataLogicId::FREQUENCY_OCTAVE_BAND)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_audio_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<AudioTransformLogicId>(p_logic_id)) {
        case AudioTransformLogicId::BUS_VOLUME_AND_EFFECT_SYNC:
            if (type_id == MemoryTypes::FLOAT64) {
                return detail::make_transform_task<AudioBusVolumeAndEffectSyncTransformLogic<double>>();
            }
            return detail::make_transform_task<AudioBusVolumeAndEffectSyncTransformLogic<float>>();
        case AudioTransformLogicId::GENERATOR_PROCEDURAL_PCM:
            if (type_id == MemoryTypes::FLOAT32) {
                return detail::make_transform_task<AudioGeneratorProceduralPCMTransformLogic<float>>();
            }
            return detail::make_transform_task<AudioGeneratorProceduralPCMTransformLogic<godot::Vector2>>();
        case AudioTransformLogicId::POLYPHONIC_STREAM_TRIGGER:
            return detail::make_transform_task<AudioPolyphonicStreamTriggerTransformLogic<godot::Vector4>>();
        case AudioTransformLogicId::SPECTRUM_ANALYZER_CAPTURE:
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_transform_task<AudioSpectrumAnalyzerCaptureTransformLogic<godot::Vector2>>();
            }
            return detail::make_transform_task<AudioSpectrumAnalyzerCaptureTransformLogic<float>>();
        case AudioTransformLogicId::SPATIAL_ATTENUATION_AND_DOPPLER:
            return detail::make_transform_task<SpatialAudioAttenuationAndDopplerTransformLogic<godot::Vector4>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_audio_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<AudioQueryLogicId>(p_logic_id)) {
        case AudioQueryLogicId::PEAK_AND_ONSET_TRANSIENT:
            if (type_id == MemoryTypes::VECTOR2) {
                return detail::make_query_task<AudioPeakAndOnsetTransientQueryLogic<godot::Vector2>>(p_op_id);
            }
            return detail::make_query_task<AudioPeakAndOnsetTransientQueryLogic<float>>(p_op_id);
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_audio_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    const auto type_id = static_cast<MemoryTypes>(p_type_id);

    switch (static_cast<AudioMetadataLogicId>(p_logic_id)) {
        case AudioMetadataLogicId::FREQUENCY_OCTAVE_BAND:
            if (type_id == MemoryTypes::INT32) {
                return detail::make_metadata_task<AudioFrequencyOctaveBandMetadataLogic<int32_t>>();
            }
            return detail::make_metadata_task<AudioFrequencyOctaveBandMetadataLogic<float>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_audio_task_domain() {
    detail::register_spatial_task_domain(
        AUDIO_TASK_DOMAIN_NAME,
        "Audio",
        AUDIO_TASK_MANIFEST_PATH,
        AUDIO_TASK_MANIFEST_VERSION,
        &generate_audio_query_ui,
        &generate_audio_transform_ui,
        &generate_audio_metadata_ui,
        &create_audio_transform_task,
        &create_audio_query_task,
        &create_audio_metadata_task
    );
}

void unregister_audio_task_domain() {
    detail::unregister_spatial_task_domain(AUDIO_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext

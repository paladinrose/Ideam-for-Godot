#pragma once

/**
 * @file audio_task_registration.h
 * @brief ADR 0003 domain task factory & UI manifest registration for `IdeamAudio` (`ideam_presentation`).
 *
 * Registers the `"IdeamAudio"` `TaskDomainPack` (`1` Metadata, `1` Query, `5` Transform = `7`
 * absorbed legacy audio DSP, spectrum, polyphonic, procedural PCM, and spatial Doppler tasks)
 * with `IdeamTaskRegistry` at scene init.
 */

#include <cstdint>

namespace ideam::godot_ext {

inline constexpr const char *AUDIO_TASK_DOMAIN_NAME   = "IdeamAudio";
inline constexpr const char *AUDIO_TASK_MANIFEST_PATH = "res://addons/ideam_presentation/resources/audio_task_manifest.tres";
inline constexpr int AUDIO_TASK_MANIFEST_VERSION      = 1;

enum class AudioTransformLogicId : uint32_t {
    BUS_VOLUME_AND_EFFECT_SYNC        = 0,
    GENERATOR_PROCEDURAL_PCM          = 1,
    POLYPHONIC_STREAM_TRIGGER         = 2,
    SPECTRUM_ANALYZER_CAPTURE         = 3,
    SPATIAL_ATTENUATION_AND_DOPPLER   = 4,
    COUNT                             = 5
};

enum class AudioQueryLogicId : uint32_t {
    PEAK_AND_ONSET_TRANSIENT = 0,
    COUNT                    = 1
};

enum class AudioMetadataLogicId : uint32_t {
    FREQUENCY_OCTAVE_BAND = 0,
    COUNT                 = 1
};

void register_audio_task_domain();
void unregister_audio_task_domain();

} // namespace ideam::godot_ext

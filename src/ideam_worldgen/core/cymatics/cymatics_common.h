#pragma once

/**
 * @file cymatics_common.h
 * @brief Pure C++26 PODs and enums for `IdeamCymatics` (`src/ideam_worldgen/core/cymatics/`).
 */

#include <cstdint>
#include <type_traits>

namespace ideam::core {

/** @brief Active acoustic field synthesis mode. */
enum class CymaticWaveMode : uint8_t {
    MODE_FDTD_WAVE       = 0, ///< 2D/3D finite-difference time-domain acoustic pressure wave.
    MODE_CHLADNI_PLATE   = 1, ///< Analytic rectangular Chladni eigenmode standing-wave field.
    MODE_BESSEL_CIRCULAR = 2, ///< Circular Bessel drumhead eigenmode standing-wave field.
    MODE_HYBRID          = 3  ///< Equal-weight blend of Chladni plate and circular Bessel eigenmodes.
};

/** @brief Acoustic line-of-sight / diffraction classification per grid cell. */
enum class AcousticShadowClass : uint8_t {
    DIRECT_LOS          = 0, ///< Unoccluded high-energy direct path from source.
    DIFFRACTED_RIM      = 1, ///< Single-obstacle diffracted boundary cell with residual energy.
    REVERBERANT_CHAMBER = 2, ///< Indirect reverberant zone with moderate acoustic energy.
    ACOUSTIC_SHADOW     = 3  ///< Deeply occluded low-energy acoustic shadow.
};

/** @brief Playlist progression behavior for `JukeboxResource`. */
enum class JukeboxLoopMode : int32_t {
    LOOP_ALL    = 0, ///< Wrap around to the first track after the final track.
    LOOP_SINGLE = 1, ///< Repeat the currently selected track indefinitely.
    LOOP_NONE   = 2  ///< Stop at the end of the playlist without wrapping.
};

/**
 * @brief 64-byte cache-aligned cymatic grid and modal synthesis configuration POD.
 */
struct alignas(64) CymaticGridConfigPOD {
    uint32_t width       = 32;
    uint32_t height      = 32;
    uint32_t depth       = 1;
    float cell_size      = 1.0f;
    float wave_speed     = 1.0f;
    float damping        = 0.985f;
    float dt             = 0.016f;
    float chladni_m      = 3.0f;
    float chladni_n      = 5.0f;
    float chladni_a      = 1.0f;
    float chladni_b      = -1.0f;
    float bessel_order   = 2.0f;
    float bessel_root    = 5.1356f; // First non-trivial root of J_2
    uint8_t wave_mode    = static_cast<uint8_t>(CymaticWaveMode::MODE_HYBRID);
    uint8_t reserved[11] = {0};
};
static_assert(sizeof(CymaticGridConfigPOD) == 64, "CymaticGridConfigPOD must be 64 bytes!");
static_assert(std::is_trivially_copyable_v<CymaticGridConfigPOD>, "CymaticGridConfigPOD must be trivially copyable!");

/**
 * @brief 32-byte aligned point acoustic emitter descriptor POD.
 */
struct alignas(32) AcousticSourcePOD {
    float pos_x        = 0.0f;
    float pos_y        = 0.0f;
    float pos_z        = 0.0f;
    float frequency_hz = 440.0f;
    float amplitude    = 1.0f;
    float phase        = 0.0f;
    int32_t category   = 0;
    uint32_t active    = 1u;
};
static_assert(sizeof(AcousticSourcePOD) == 32, "AcousticSourcePOD must be 32 bytes!");
static_assert(std::is_trivially_copyable_v<AcousticSourcePOD>, "AcousticSourcePOD must be trivially copyable!");

/**
 * @brief 16-byte aligned directional acoustic sector reduction output POD.
 */
struct alignas(16) CymaticSectorPOD {
    float energy              = 0.0f;
    float peak_hold           = 0.0f;
    int32_t dominant_category = 0;
    float azimuth_rad         = 0.0f;
};
static_assert(sizeof(CymaticSectorPOD) == 16, "CymaticSectorPOD must be 16 bytes!");
static_assert(std::is_trivially_copyable_v<CymaticSectorPOD>, "CymaticSectorPOD must be trivially copyable!");

} // namespace ideam::core

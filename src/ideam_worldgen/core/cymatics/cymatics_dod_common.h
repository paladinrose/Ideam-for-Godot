#pragma once

/**
 * @file cymatics_dod_common.h
 * @brief DOD stage bitmasks for `IdeamCymatics` (`src/ideam_worldgen/core/cymatics/`).
 */

#include "core/cymatics/cymatics_common.h"

#include <cstdint>

namespace ideam::core {

/** @brief Pipeline stage flags for `CymaticsDOD::execute_pipeline()`. */
enum CymaticsStageFlags : uint32_t {
    CYM_STAGE_WAVE_PROPAGATE  = 1u << 0, ///< CYM1: 2D/3D FDTD wave propagation.
    CYM_STAGE_CHLADNI_MODAL   = 1u << 1, ///< CYM2: Chladni/Bessel modal field evaluation.
    CYM_STAGE_NODAL_DRIFT     = 1u << 2, ///< CYM3: Nodal particle drift advection.
    CYM_STAGE_MESH_RESONANCE  = 1u << 3, ///< CYM4: 3D mesh resonance displacement.
    CYM_STAGE_SECTOR_REDUCE   = 1u << 4, ///< CYM5: Listener directional sector reduction.
    CYM_STAGE_SHADOW_ZONE     = 1u << 5, ///< CYM6: Acoustic shadow-zone classification.
    CYM_STAGE_DEFAULT_MASK    = CYM_STAGE_WAVE_PROPAGATE | CYM_STAGE_CHLADNI_MODAL |
                                CYM_STAGE_SECTOR_REDUCE | CYM_STAGE_SHADOW_ZONE
};

} // namespace ideam::core

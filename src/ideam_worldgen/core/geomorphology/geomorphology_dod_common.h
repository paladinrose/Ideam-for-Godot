#pragma once

/**
 * @file geomorphology_dod_common.h
 * @brief Buffer slots, capacities, manifests, and pipeline stage masks for `GeomorphologyDOD`
 *        (`src/ideam_worldgen/core/geomorphology/`).
 *
 * @note Layer Isolation: Zero `godot_cpp` includes; reuses `core/worldgen_dod_common.h`.
 */

#include "core/geomorphology/geomorphology_core.h"
#include "core/worldgen_dod_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core {

/**
 * @brief Canonical buffer slot indices for `GeomorphologyDOD` arena allocations.
 */
enum class GeomorphologyBufferSlot : uint32_t {
    SEED_PROFILE_POD         = 0,
    LITHOLOGY_CATALOG_POD    = 1,
    TECTONIC_PLATE_POD       = 2,
    TECTONIC_CELL_POD        = 3,
    STRATIGRAPHIC_COLUMN_POD = 4,
    HYDROLOGY_CELL_POD       = 5,
    SURFACE_ELEVATION_FLOAT  = 6,
    HAZARD_RESOURCE_MASK_U32 = 7,
    COUNT                    = 8
};

/**
 * @brief Bitflags selecting active stages of the Geomorphology DOD pipeline.
 */
enum class GeomorphologyStageFlags : uint32_t {
    NONE                  = 0u,
    TECTONIC_UPLIFT       = 1u << 0,
    SHALLOW_WATER_HYDRO   = 1u << 1,
    FLUVIAL_TALUS_EROSION = 1u << 2,
    KARST_PEDOGENESIS     = 1u << 3,
    DRAINAGE_STRAHLER     = 1u << 4,
    HAZARD_RESOURCE_QUERY = 1u << 5,
    ALL_STAGES            = 0x3Fu
};

/**
 * @brief Configurable grid and catalog capacities for `GeomorphologyDOD`.
 */
struct GeomorphologyBufferCapacities {
    uint32_t grid_width      = 64u;
    uint32_t grid_height     = 64u;
    size_t   max_plates      = 16u;
    size_t   max_lithologies = 16u;

    /** @brief Returns total terrain grid cell count (`grid_width * grid_height`). */
    [[nodiscard]] constexpr size_t cell_count() const noexcept {
        return static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
    }
};

/**
 * @brief Contiguous buffer-ID manifest for `GeomorphologyDOD` built atop `DomainBufferManifest`.
 */
struct GeomorphologyBufferManifest : DomainBufferManifest<GeomorphologyBufferSlot> {
    using DomainBufferManifest<GeomorphologyBufferSlot>::DomainBufferManifest;

    /** @brief Returns `true` when all primary simulation buffers have valid IDs. */
    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return has(GeomorphologyBufferSlot::LITHOLOGY_CATALOG_POD) &&
               has(GeomorphologyBufferSlot::TECTONIC_CELL_POD) &&
               has(GeomorphologyBufferSlot::STRATIGRAPHIC_COLUMN_POD) &&
               has(GeomorphologyBufferSlot::HYDROLOGY_CELL_POD) &&
               has(GeomorphologyBufferSlot::SURFACE_ELEVATION_FLOAT);
    }
};

} // namespace ideam::core

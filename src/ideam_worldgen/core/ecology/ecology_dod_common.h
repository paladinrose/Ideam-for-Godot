#pragma once

/**
 * @file ecology_dod_common.h
 * @brief Shared buffer slot constants, capacities, manifests, and stage masks for
 *        `EcologyDOD` (`src/ideam_worldgen/core/ecology/`).
 *
 * @note Layer Isolation: Zero `godot_cpp` includes; reuses `core/worldgen_dod_common.h`.
 */

#include "core/ecology/ecology_types.h"
#include "core/worldgen_dod_common.h"

#include <cstddef>
#include <cstdint>

namespace ideam::core {

/**
 * @enum EcologyBufferSlot
 * @brief Canonical buffer slots used by Ecology Tasks (`ECO_T1..T4`, `ECO_M1`, `ECO_Q1`).
 */
enum class EcologyBufferSlot : uint16_t {
    SEED_PROFILE_BUFFER       = 0, ///< `EcologySeedProfilePOD` (1 element)
    GUILD_CATALOG_BUFFER      = 1, ///< `FloraGuildArchetypePOD` (`active_guild_count`)
    ECOLOGICAL_CELL_BUFFER    = 2, ///< `EcologicalCellStatePOD` (`grid_width * grid_height`)
    BIOGEO_TROPHIC_BUFFER     = 3, ///< `BiogeochemicalAndTrophicCellPOD` (`grid_width * grid_height`)
    HARVEST_HAZARD_OUT_BUFFER = 4, ///< `EcologyHarvestAndDisturbanceSamplePOD` (`grid_width * grid_height`)
    COUNT                     = 5
};

/**
 * @enum EcologyStageFlags
 * @brief Bitmask flags controlling which ecological stages execute in a step.
 */
enum class EcologyStageFlags : uint32_t {
    NONE                           = 0u,
    WHITTAKER_CANOPY_PRODUCTIVITY  = 1u << 0, ///< ECO_T1: Whittaker niche, Beer-Lambert light & NPP
    BIOGEOCHEMICAL_SUCCESSION      = 1u << 1, ///< ECO_T2: Soil C/N/P stoichiometry & seral succession
    ROTHERMEL_WILDFIRE_DISTURBANCE = 1u << 2, ///< ECO_T3: Rothermel wildfire contagion & windthrow
    LOTKA_VOLTERRA_TROPHIC_WEB     = 1u << 3, ///< ECO_T4: Multi-guild herbivore/predator/pollinator web
    HOLDRIDGE_SERAL_PARTITION      = 1u << 4, ///< ECO_M1: Holdridge life-zone & seral stage partitioning
    HARVEST_WILDFIRE_HAZARD_QUERY  = 1u << 5, ///< ECO_Q1: Timber/forage/alchemical yield & wildfire risk
    ALL_STAGES                     = 0x3Fu
};

/**
 * @brief Configurable grid and guild capacities for `EcologyDOD`.
 */
struct EcologyBufferCapacities {
    uint32_t grid_width        = 64u;
    uint32_t grid_height       = 64u;
    size_t   active_guild_count = DEFAULT_ECOLOGY_GUILD_COUNT;

    [[nodiscard]] constexpr size_t cell_count() const noexcept {
        return static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
    }
};

/**
 * @brief Contiguous buffer-ID manifest for `EcologyDOD` built atop `DomainBufferManifest`.
 */
struct EcologyBufferManifest : DomainBufferManifest<EcologyBufferSlot> {
    using DomainBufferManifest<EcologyBufferSlot>::DomainBufferManifest;

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return has(EcologyBufferSlot::GUILD_CATALOG_BUFFER) &&
               has(EcologyBufferSlot::ECOLOGICAL_CELL_BUFFER) &&
               has(EcologyBufferSlot::BIOGEO_TROPHIC_BUFFER) &&
               has(EcologyBufferSlot::HARVEST_HAZARD_OUT_BUFFER);
    }
};

} // namespace ideam::core

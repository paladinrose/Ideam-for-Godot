#pragma once

/**
 * @file data_oriented_geomorphology.h
 * @brief Godot-facing Data-Oriented container for high-throughput `IdeamGeomorphology` simulation.
 *
 * Bridges `GeomorphologyTerrainResource` into the `GeomorphologyDOD` execution pipeline
 * without heap allocations on worker slices.
 */

#include "export.h"
#include "godot/geomorphology/geomorphology_dod.h"
#include "godot/geomorphology/geomorphology_terrain_resource.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief `RefCounted` DOD execution wrapper driving `GeomorphologyDOD` over a bound `GeomorphologyTerrainResource`.
 */
class IDEAM_WORLDGEN_API DataOrientedGeomorphology : public godot::RefCounted {
    GDCLASS(DataOrientedGeomorphology, godot::RefCounted)

private:
    godot::Ref<GeomorphologyTerrainResource> active_terrain_;
    uint32_t stage_mask_ = static_cast<uint32_t>(core::GeomorphologyStageFlags::ALL_STAGES);

protected:
    static void _bind_methods();

public:
    DataOrientedGeomorphology() = default;
    ~DataOrientedGeomorphology() override = default;

    /** @brief Binds a `GeomorphologyTerrainResource` to this DOD runner. */
    void bind_terrain_resource(const godot::Ref<GeomorphologyTerrainResource> &p_terrain);
    /** @brief Returns the currently bound `GeomorphologyTerrainResource`. */
    [[nodiscard]] godot::Ref<GeomorphologyTerrainResource> get_bound_terrain_resource() const;

    void set_stage_mask(int p_mask);
    [[nodiscard]] int get_stage_mask() const;

    /** @brief Initializes plates, crust, strata, and drainage on the bound terrain from seed. */
    void initialize_from_seed();
    /** @brief Executes one synchronous step of the selected geomorphology stages. */
    void execute_pipeline_step(float p_dt_geological_myr, float p_dt_hydrological_sec, float p_precipitation_rate);
    /** @brief Returns summary telemetry from the bound terrain resource. */
    [[nodiscard]] godot::Dictionary get_pipeline_telemetry() const;
};

} // namespace ideam::godot_ext

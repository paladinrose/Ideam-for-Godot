#pragma once

/**
 * @file geomorphology_task_host.h
 * @brief Scene-tree `Node` host that orchestrates `DataOrientedGeomorphology` in `ideam_worldgen`.
 *
 * @note CDO-safe: `dod_geomorphology_` is lazily instantiated on first access via `_ensure_dod()`.
 */

#include "export.h"
#include "godot/geomorphology/data_oriented_geomorphology.h"

#include <godot_cpp/classes/node.hpp>

namespace ideam::godot_ext {

/**
 * @brief Scene-tree `Node` driving `DataOrientedGeomorphology` simulation ticks.
 */
class IDEAM_WORLDGEN_API GeomorphologyTaskHost : public godot::Node {
    GDCLASS(GeomorphologyTaskHost, godot::Node)

private:
    mutable godot::Ref<DataOrientedGeomorphology> dod_geomorphology_;
    godot::Ref<GeomorphologyTerrainResource> terrain_resource_;
    bool auto_step_in_process_          = false;
    float geological_dt_per_step_myr_   = 0.01f;
    float hydrological_dt_per_step_sec_ = 0.20f;
    float precipitation_rate_           = 0.015f;

    void _ensure_dod() const;

protected:
    static void _bind_methods();

public:
    GeomorphologyTaskHost() = default;
    ~GeomorphologyTaskHost() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_terrain_resource(const godot::Ref<GeomorphologyTerrainResource> &p_terrain);
    [[nodiscard]] godot::Ref<GeomorphologyTerrainResource> get_terrain_resource() const;

    /** @brief Returns the lazily instantiated `DataOrientedGeomorphology` runner. */
    [[nodiscard]] godot::Ref<DataOrientedGeomorphology> get_dod_geomorphology() const;

    void set_auto_step_in_process(bool p_enabled);
    [[nodiscard]] bool get_auto_step_in_process() const;

    void set_geological_dt_per_step_myr(float p_dt);
    [[nodiscard]] float get_geological_dt_per_step_myr() const;

    void set_hydrological_dt_per_step_sec(float p_dt);
    [[nodiscard]] float get_hydrological_dt_per_step_sec() const;

    void set_precipitation_rate(float p_rate);
    [[nodiscard]] float get_precipitation_rate() const;

    /** @brief Executes one geomorphology simulation step using the configured timestep parameters. */
    void step_once();
};

} // namespace ideam::godot_ext

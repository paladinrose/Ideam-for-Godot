#pragma once

/**
 * @file climatology_task_host.h
 * @brief Scene-tree `Node` host that orchestrates `DataOrientedClimatology` within `ideam_worldgen`.
 *
 * @note CDO-safe: `dod_climatology_` is lazily instantiated on first access via `_ensure_dod()`.
 */

#include "export.h"
#include "godot/climatology/data_oriented_climatology.h"

#include <godot_cpp/classes/node.hpp>

namespace ideam::godot_ext {

/**
 * @brief Scene-tree `Node` driving `DataOrientedClimatology` simulation ticks.
 */
class IDEAM_WORLDGEN_API ClimatologyTaskHost : public godot::Node {
    GDCLASS(ClimatologyTaskHost, godot::Node)

private:
    mutable godot::Ref<DataOrientedClimatology> dod_climatology_;
    godot::Ref<ClimatologyAtmosphereResource> atmosphere_resource_;
    bool auto_step_in_process_       = false;
    float synoptic_dt_per_step_sec_  = 30.0f;
    float vortex_dt_per_step_sec_    = 10.0f;

    void _ensure_dod() const;

protected:
    static void _bind_methods();

public:
    ClimatologyTaskHost() = default;
    ~ClimatologyTaskHost() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_atmosphere_resource(const godot::Ref<ClimatologyAtmosphereResource> &p_atmosphere);
    [[nodiscard]] godot::Ref<ClimatologyAtmosphereResource> get_atmosphere_resource() const;

    /** @brief Returns the lazily instantiated `DataOrientedClimatology` runner. */
    [[nodiscard]] godot::Ref<DataOrientedClimatology> get_dod_climatology() const;

    void set_auto_step_in_process(bool p_enabled);
    [[nodiscard]] bool get_auto_step_in_process() const;

    void set_synoptic_dt_per_step_sec(float p_dt);
    [[nodiscard]] float get_synoptic_dt_per_step_sec() const;

    void set_vortex_dt_per_step_sec(float p_dt);
    [[nodiscard]] float get_vortex_dt_per_step_sec() const;

    /** @brief Executes one climatology simulation step using the configured timestep parameters. */
    void step_once();
};

} // namespace ideam::godot_ext

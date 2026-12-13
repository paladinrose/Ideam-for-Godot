#pragma once

/**
 * @file data_oriented_climatology.h
 * @brief Godot-facing Data-Oriented container for high-throughput Climatology simulation (`ideam_worldgen`).
 *
 * Bridges `ClimatologyAtmosphereResource` into the `IdeamTasks` DOD execution pipeline.
 */

#include "export.h"
#include "core/climatology/climatology_dod_common.h"
#include "godot/climatology/climatology_dod.h"
#include "godot/climatology/climatology_weather_resource.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

/**
 * @brief High-throughput DOD pipeline runner operating on a bound `ClimatologyAtmosphereResource`.
 */
class IDEAM_WORLDGEN_API DataOrientedClimatology : public godot::RefCounted {
    GDCLASS(DataOrientedClimatology, godot::RefCounted)

private:
    godot::Ref<ClimatologyAtmosphereResource> active_atmosphere_;
    uint32_t stage_mask_ = static_cast<uint32_t>(core::ClimatologyStageFlags::ALL_STAGES);

protected:
    static void _bind_methods();

public:
    DataOrientedClimatology() = default;
    ~DataOrientedClimatology() override = default;

    void bind_atmosphere_resource(const godot::Ref<ClimatologyAtmosphereResource> &p_atmosphere);
    [[nodiscard]] godot::Ref<ClimatologyAtmosphereResource> get_bound_atmosphere_resource() const;

    void set_stage_mask(int p_mask);
    [[nodiscard]] int get_stage_mask() const;

    void initialize_from_seed();
    void execute_pipeline_step(float p_dt_synoptic_sec, float p_dt_vortex_sec);
    [[nodiscard]] godot::Dictionary get_pipeline_telemetry() const;
};

} // namespace ideam::godot_ext

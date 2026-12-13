#pragma once

/**
 * @file climatology_weather_gizmo.h
 * @brief Trans-environment `IdeamGizmo` for `ClimatologyWeatherNode3D` (`ideam_worldgen`).
 *
 * Visualizes atmospheric domain footprint and 3D sampled wind-velocity vector arrows.
 */

#include "export.h"
#include "godot/climatology/climatology_weather_resource.h"
#include "godot/gizmos/ideam_gizmo.h"

namespace ideam::godot_ext {

/**
 * @brief Viewport gizmo drawing atmospheric bounding extents and a 5x5 grid of 3D wind vector cones.
 */
class IDEAM_WORLDGEN_API ClimatologyWeatherGizmo : public IdeamGizmo {
    GDCLASS(ClimatologyWeatherGizmo, IdeamGizmo)

protected:
    static void _bind_methods() {}

public:
    ClimatologyWeatherGizmo() = default;
    ~ClimatologyWeatherGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "ClimatologyWeatherGizmo"; }
    [[nodiscard]] int32_t get_priority() const override { return 0; }

    void build_draw_list(
        godot::Node3D *p_target,
        IdeamGizmoDrawList &r_out,
        const GizmoViewState &p_view
    ) const override;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file ecology_biosphere_gizmo.h
 * @brief Trans-environment `IdeamGizmo` for `EcologyBiosphereNode3D` (`ideam_worldgen`).
 *
 * Visualizes biosphere quadrat domain extents and sampled canopy-height columns.
 */

#include "export.h"
#include "godot/ecology/ecology_biosphere_resource.h"
#include "godot/gizmos/ideam_gizmo.h"

namespace ideam::godot_ext {

/**
 * @brief Viewport gizmo drawing biosphere quadrat extents and a 6x6 grid of sampled canopy-height columns.
 */
class IDEAM_WORLDGEN_API EcologyBiosphereGizmo : public IdeamGizmo {
    GDCLASS(EcologyBiosphereGizmo, IdeamGizmo)

protected:
    static void _bind_methods() {}

public:
    EcologyBiosphereGizmo() = default;
    ~EcologyBiosphereGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "EcologyBiosphereGizmo"; }
    [[nodiscard]] int32_t get_priority() const override { return 0; }

    void build_draw_list(
        godot::Node3D *p_target,
        IdeamGizmoDrawList &r_out,
        const GizmoViewState &p_view
    ) const override;
};

} // namespace ideam::godot_ext

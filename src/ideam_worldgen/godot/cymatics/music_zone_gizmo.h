#pragma once

/**
 * @file music_zone_gizmo.h
 * @brief Trans-Environment `IdeamGizmo` for `MusicZoneNode3D` (`src/ideam_worldgen/godot/cymatics/`).
 */

#include "export.h"
#include "godot/cymatics/jukebox_resource.h"
#include "godot/gizmos/ideam_gizmo.h"

namespace ideam::godot_ext {

/**
 * @brief Renders concentric harmonic acoustic zone rings and priority indicator for `MusicZoneNode3D`.
 */
class IDEAM_WORLDGEN_API MusicZoneGizmo : public IdeamGizmo {
    GDCLASS(MusicZoneGizmo, IdeamGizmo)

protected:
    static void _bind_methods() {}

public:
    MusicZoneGizmo()           = default;
    ~MusicZoneGizmo() override = default;

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "MusicZoneGizmo"; }
    [[nodiscard]] int32_t get_priority() const override { return 0; }

    void build_draw_list(
        godot::Node3D *p_target,
        IdeamGizmoDrawList &r_out,
        const GizmoViewState &p_view
    ) const override;
};

} // namespace ideam::godot_ext

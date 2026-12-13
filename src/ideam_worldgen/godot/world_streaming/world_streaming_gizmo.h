#pragma once

/**
 * @file world_streaming_gizmo.h
 * @brief Trans-environment `IdeamGizmo` for `WorldStreamingNode` (`ideam_worldgen`).
 *
 * Visualizes streaming cell residency tiers, active HLOD proxy clusters, and target
 * velocity prefetch vectors across Editor and Runtime 3D viewports.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo.h"

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Viewport gizmo drawing cell AABBs color-coded by residency state/tier,
 *        active HLOD clusters, and target velocity prefetch vectors.
 */
class IDEAM_WORLDGEN_API WorldStreamingGizmo : public IdeamGizmo {
    GDCLASS(WorldStreamingGizmo, IdeamGizmo)

private:
    int inspected_channel_id_ = 0;

protected:
    static void _bind_methods();

public:
    WorldStreamingGizmo() = default;
    ~WorldStreamingGizmo() override = default;

    void set_inspected_channel_id(int p_channel_id);
    [[nodiscard]] int get_inspected_channel_id() const noexcept { return inspected_channel_id_; }

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override { return "WorldStreamingGizmo"; }
    [[nodiscard]] int32_t get_priority() const override { return 10; }

    void build_draw_list(
        godot::Node3D *p_target,
        IdeamGizmoDrawList &r_out,
        const GizmoViewState &p_view
    ) const override;
};

} // namespace ideam::godot_ext

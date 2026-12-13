#include "godot/world_streaming/world_streaming_gizmo.h"

#include "godot/world_streaming/data_oriented_world_streaming.h"
#include "godot/world_streaming/world_streaming_dod.h"
#include "godot/world_streaming/world_streaming_node.h"

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

void WorldStreamingGizmo::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_inspected_channel_id", "channel_id"), &WorldStreamingGizmo::set_inspected_channel_id);
    ClassDB::bind_method(D_METHOD("get_inspected_channel_id"), &WorldStreamingGizmo::get_inspected_channel_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "inspected_channel_id", PROPERTY_HINT_RANGE, "0,15,1"), "set_inspected_channel_id", "get_inspected_channel_id");
}

void WorldStreamingGizmo::set_inspected_channel_id(int p_channel_id) {
    inspected_channel_id_ = std::max(0, p_channel_id);
    emit_signal("redraw_requested");
}

bool WorldStreamingGizmo::can_handle(godot::Node3D *p_target) const {
    return godot::Object::cast_to<WorldStreamingNode>(p_target) != nullptr;
}

void WorldStreamingGizmo::build_draw_list(
    godot::Node3D *p_target,
    IdeamGizmoDrawList &r_out,
    const GizmoViewState &p_view
) const {
    (void)p_view;
    auto *node = godot::Object::cast_to<WorldStreamingNode>(p_target);
    if (!node) return;

    godot::Ref<DataOrientedWorldStreaming> res = node->get_dod_streaming();
    if (res.is_null() || !res->get_dod_engine()) return;

    const core::WorldStreamingDOD *dod = res->get_dod_engine();
    std::vector<core::StreamingCellRecordPOD> cells;
    std::vector<core::StreamingCellChannelStatePOD> states;
    std::vector<core::HLODClusterPOD> clusters;
    dod->read_cell_records(cells);
    dod->read_channel_states(static_cast<uint32_t>(inspected_channel_id_), states);
    dod->read_hlod_clusters(clusters);

    const godot::Transform3D inv_xform = node->get_global_transform().affine_inverse();
    const godot::Basis local_basis     = inv_xform.basis;

    constexpr size_t kMaxDrawCells = 512u;
    size_t drawn = 0u;
    for (size_t i = 0u; i < cells.size() && drawn < kMaxDrawCells; ++i) {
        const core::StreamingCellRecordPOD &c = cells[i];
        if ((c.cell_flags & core::WS_CELL_FLAG_ACTIVE) == 0u) continue;

        GizmoSemanticRole role = GIZMO_LINE_CLEARANCE;
        if (i < states.size()) {
            const auto st = static_cast<core::StreamingCellState>(states[i].state);
            if (st == core::StreamingCellState::RESIDENT) {
                role = (states[i].current_tier == 0u)
                    ? GIZMO_PLUMB_BALANCED
                    : ((states[i].current_tier == 1u) ? GIZMO_SNAP_PREVIEW : GIZMO_LINE_RULER);
            } else if (st == core::StreamingCellState::PROXY) {
                role = GIZMO_HANDLE_FEATURE_MAJOR;
            } else if (st == core::StreamingCellState::QUEUED_LOAD || st == core::StreamingCellState::LOADING) {
                role = GIZMO_HANDLE_SPLINE_ANCHOR;
            } else if (st == core::StreamingCellState::QUEUED_UNLOAD || st == core::StreamingCellState::EVICTING) {
                role = GIZMO_PLUMB_UNBALANCED;
            }
        }

        const godot::Vector3 world_center(
            0.5f * (c.aabb_min[0] + c.aabb_max[0]),
            0.5f * (c.aabb_min[1] + c.aabb_max[1]),
            0.5f * (c.aabb_min[2] + c.aabb_max[2])
        );
        const godot::Vector3 half_ext(
            0.5f * (c.aabb_max[0] - c.aabb_min[0]),
            0.5f * (c.aabb_max[1] - c.aabb_min[1]),
            0.5f * (c.aabb_max[2] - c.aabb_min[2])
        );
        r_out.add_wire_box(inv_xform.xform(world_center), half_ext, local_basis, role);
        ++drawn;
    }

    for (const core::HLODClusterPOD &cl : clusters) {
        if (cl.state != core::WS_HLOD_STATE_ACTIVE_PROXY) continue;
        const godot::Vector3 world_center(
            0.5f * (cl.aabb_min[0] + cl.aabb_max[0]),
            0.5f * (cl.aabb_min[1] + cl.aabb_max[1]),
            0.5f * (cl.aabb_min[2] + cl.aabb_max[2])
        );
        const godot::Vector3 half_ext(
            0.5f * (cl.aabb_max[0] - cl.aabb_min[0]),
            0.5f * (cl.aabb_max[1] - cl.aabb_min[1]),
            0.5f * (cl.aabb_max[2] - cl.aabb_min[2])
        );
        r_out.add_wire_box(inv_xform.xform(world_center), half_ext, local_basis, GIZMO_HANDLE_FEATURE_MAJOR);
    }

    const float prefetch_sec = dod->kernel().config().prefetch_seconds;
    for (const core::StreamingTargetPOD &tgt : dod->kernel().targets()) {
        if (tgt.weight <= 0.0f) continue;
        const godot::Vector3 pos_w(tgt.value[0], tgt.value[1], tgt.value[2]);
        const godot::Vector3 vel_w(tgt.velocity[0], tgt.velocity[1], tgt.velocity[2]);
        const godot::Vector3 pos_l = inv_xform.xform(pos_w);
        if (vel_w.length_squared() > 0.01f && prefetch_sec > 0.0f) {
            const godot::Vector3 pred_l = inv_xform.xform(pos_w + vel_w * prefetch_sec);
            r_out.add_segment(pos_l, pred_l, GIZMO_LINE_AXIS_NORMAL);
        }
    }
}

} // namespace ideam::godot_ext

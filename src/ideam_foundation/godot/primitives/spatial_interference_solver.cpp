#include "godot/primitives/spatial_interference_solver.h"

namespace ideam::godot_ext {

void SpatialInterferenceSolver::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;

    ClassDB::bind_method(D_METHOD("add_zone", "zone"), &SpatialInterferenceSolver::add_zone);
    ClassDB::bind_method(D_METHOD("remove_zone", "zone_id"), &SpatialInterferenceSolver::remove_zone);
    ClassDB::bind_method(D_METHOD("clear_zones"), &SpatialInterferenceSolver::clear_zones);
    ClassDB::bind_method(D_METHOD("get_zone_count"), &SpatialInterferenceSolver::get_zone_count);

    ClassDB::bind_method(
            D_METHOD("is_point_reserved", "point", "channel_mask", "requester_priority", "ignore_zone_id"),
            &SpatialInterferenceSolver::is_point_reserved,
            DEFVAL(static_cast<int>(SpatialZone::CHANNEL_EXCLUSION)),
            DEFVAL(0),
            DEFVAL(int64_t(0)));

    ClassDB::bind_method(
            D_METHOD("evaluate_interference", "point", "channel_mask", "ignore_zone_id"),
            &SpatialInterferenceSolver::evaluate_interference,
            DEFVAL(int64_t(0)));

    ClassDB::bind_method(
            D_METHOD("evaluate_quiet_zone_multipliers", "point"),
            &SpatialInterferenceSolver::evaluate_quiet_zone_multipliers);

    ClassDB::bind_method(
            D_METHOD("query_sightline_clear", "origin", "target", "blocking_channels", "min_priority", "ignore_zone_id"),
            &SpatialInterferenceSolver::query_sightline_clear,
            DEFVAL(static_cast<int>(SpatialZone::CHANNEL_VISUAL | SpatialZone::CHANNEL_EXCLUSION)),
            DEFVAL(0),
            DEFVAL(int64_t(0)));

    ClassDB::bind_method(
            D_METHOD("evaluate_aperture_framing", "viewer", "aperture_center", "aperture_normal", "aperture_radius", "focal_target"),
            &SpatialInterferenceSolver::evaluate_aperture_framing);
}

void SpatialInterferenceSolver::add_zone(const godot::Ref<SpatialZone> &p_zone) {
    if (p_zone.is_null()) {
        return;
    }
    const int64_t id = p_zone->get_zone_id();
    if (id != 0) {
        for (int i = 0; i < zones_.size(); ++i) {
            const godot::Ref<SpatialZone> existing = zones_[i];
            if (existing.is_valid() && existing->get_zone_id() == id) {
                zones_[i] = p_zone;
                return;
            }
        }
    }
    zones_.push_back(p_zone);
}

bool SpatialInterferenceSolver::remove_zone(int64_t p_zone_id) {
    bool removed = false;
    for (int i = zones_.size() - 1; i >= 0; --i) {
        const godot::Ref<SpatialZone> z = zones_[i];
        if (z.is_valid() && z->get_zone_id() == p_zone_id) {
            zones_.remove_at(i);
            removed = true;
        }
    }
    return removed;
}

void SpatialInterferenceSolver::clear_zones() {
    zones_.clear();
}

int SpatialInterferenceSolver::get_zone_count() const {
    return static_cast<int>(zones_.size());
}

std::vector<ideam::core::primitives::SpatialZonePOD> SpatialInterferenceSolver::compile_pods() const {
    std::vector<ideam::core::primitives::SpatialZonePOD> pods;
    pods.reserve(static_cast<size_t>(zones_.size()));
    for (int i = 0; i < zones_.size(); ++i) {
        const godot::Ref<SpatialZone> z = zones_[i];
        if (z.is_valid()) {
            pods.push_back(z->to_pod());
        }
    }
    return pods;
}

bool SpatialInterferenceSolver::is_point_reserved(
        const godot::Vector3 &p_point,
        int p_channel_mask,
        int p_requester_priority,
        int64_t p_ignore_zone_id) const {
    const auto pods = compile_pods();
    return ideam::core::primitives::is_point_reserved_in_zones(
            pods,
            p_point.x,
            p_point.y,
            p_point.z,
            static_cast<uint32_t>(p_channel_mask),
            static_cast<int32_t>(p_requester_priority),
            static_cast<uint32_t>(p_ignore_zone_id));
}

float SpatialInterferenceSolver::evaluate_interference(
        const godot::Vector3 &p_point,
        int p_channel_mask,
        int64_t p_ignore_zone_id) const {
    const auto pods = compile_pods();
    return ideam::core::primitives::compute_channel_interference(
            pods,
            p_point.x,
            p_point.y,
            p_point.z,
            static_cast<uint32_t>(p_channel_mask),
            static_cast<uint32_t>(p_ignore_zone_id));
}

godot::Vector2 SpatialInterferenceSolver::evaluate_quiet_zone_multipliers(const godot::Vector3 &p_point) const {
    const auto pods = compile_pods();
    float density = 1.0f;
    float contrast = 1.0f;
    ideam::core::primitives::evaluate_quiet_zone_multipliers(pods, p_point.x, p_point.y, p_point.z, density, contrast);
    return godot::Vector2(density, contrast);
}

bool SpatialInterferenceSolver::query_sightline_clear(
        const godot::Vector3 &p_origin,
        const godot::Vector3 &p_target,
        int p_blocking_channels,
        int p_min_priority,
        int64_t p_ignore_zone_id) const {
    const auto pods = compile_pods();
    const float o[3] = {p_origin.x, p_origin.y, p_origin.z};
    const float t[3] = {p_target.x, p_target.y, p_target.z};
    return ideam::core::primitives::query_sightline_clear_in_zones(
            pods,
            o,
            t,
            static_cast<uint32_t>(p_blocking_channels),
            static_cast<int32_t>(p_min_priority),
            static_cast<uint32_t>(p_ignore_zone_id));
}

godot::Dictionary SpatialInterferenceSolver::evaluate_aperture_framing(
        const godot::Vector3 &p_viewer,
        const godot::Vector3 &p_aperture_center,
        const godot::Vector3 &p_aperture_normal,
        float p_aperture_radius,
        const godot::Vector3 &p_focal_target) const {
    const float v[3] = {p_viewer.x, p_viewer.y, p_viewer.z};
    const float c[3] = {p_aperture_center.x, p_aperture_center.y, p_aperture_center.z};
    const float n[3] = {p_aperture_normal.x, p_aperture_normal.y, p_aperture_normal.z};
    const float f[3] = {p_focal_target.x, p_focal_target.y, p_focal_target.z};
    float score = 0.0f;
    const bool framed = ideam::core::primitives::evaluate_aperture_framing_alignment(v, c, n, p_aperture_radius, f, score);
    godot::Dictionary out;
    out["framed"] = framed;
    out["alignment_score"] = score;
    return out;
}

} // namespace ideam::godot_ext

#include "godot/splines/spline_3d/spline_zone_3d.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void SplineZone3D::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Spline Corridor Zone 3D", "");

    ClassDB::bind_method(D_METHOD("set_spline_3d", "spline"), &SplineZone3D::set_spline_3d);
    ClassDB::bind_method(D_METHOD("get_spline_3d"), &SplineZone3D::get_spline_3d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "spline_3d", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"),
        "set_spline_3d",
        "get_spline_3d"
    );

    ClassDB::bind_method(D_METHOD("set_spline_4d", "spline"), &SplineZone3D::set_spline_4d);
    ClassDB::bind_method(D_METHOD("get_spline_4d"), &SplineZone3D::get_spline_4d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "spline_4d", PROPERTY_HINT_RESOURCE_TYPE, "Spline4DResource"),
        "set_spline_4d",
        "get_spline_4d"
    );

    ClassDB::bind_method(D_METHOD("set_radius_envelope_1d", "envelope"), &SplineZone3D::set_radius_envelope_1d);
    ClassDB::bind_method(D_METHOD("get_radius_envelope_1d"), &SplineZone3D::get_radius_envelope_1d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "radius_envelope_1d", PROPERTY_HINT_RESOURCE_TYPE, "Spline1DResource"),
        "set_radius_envelope_1d",
        "get_radius_envelope_1d"
    );

    ClassDB::bind_method(D_METHOD("set_falloff_curve_1d", "falloff"), &SplineZone3D::set_falloff_curve_1d);
    ClassDB::bind_method(D_METHOD("get_falloff_curve_1d"), &SplineZone3D::get_falloff_curve_1d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "falloff_curve_1d", PROPERTY_HINT_RESOURCE_TYPE, "Spline1DResource"),
        "set_falloff_curve_1d",
        "get_falloff_curve_1d"
    );

    ClassDB::bind_method(D_METHOD("set_base_corridor_radius", "radius"), &SplineZone3D::set_base_corridor_radius);
    ClassDB::bind_method(D_METHOD("get_base_corridor_radius"), &SplineZone3D::get_base_corridor_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_corridor_radius"), "set_base_corridor_radius", "get_base_corridor_radius");

    ClassDB::bind_method(D_METHOD("set_axial_flow_speed", "speed"), &SplineZone3D::set_axial_flow_speed);
    ClassDB::bind_method(D_METHOD("get_axial_flow_speed"), &SplineZone3D::get_axial_flow_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "axial_flow_speed"), "set_axial_flow_speed", "get_axial_flow_speed");

    ClassDB::bind_method(D_METHOD("set_radial_pull_speed", "speed"), &SplineZone3D::set_radial_pull_speed);
    ClassDB::bind_method(D_METHOD("get_radial_pull_speed"), &SplineZone3D::get_radial_pull_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "radial_pull_speed"), "set_radial_pull_speed", "get_radial_pull_speed");

    ClassDB::bind_method(D_METHOD("set_swirl_angular_speed", "speed"), &SplineZone3D::set_swirl_angular_speed);
    ClassDB::bind_method(D_METHOD("get_swirl_angular_speed"), &SplineZone3D::get_swirl_angular_speed);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "swirl_angular_speed"), "set_swirl_angular_speed", "get_swirl_angular_speed");

    ClassDB::bind_method(D_METHOD("set_search_samples", "samples"), &SplineZone3D::set_search_samples);
    ClassDB::bind_method(D_METHOD("get_search_samples"), &SplineZone3D::get_search_samples);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "search_samples"), "set_search_samples", "get_search_samples");

    ClassDB::bind_method(
        D_METHOD("sample_corridor_radius_at_percent", "percent"),
        &SplineZone3D::sample_corridor_radius_at_percent
    );
    ClassDB::bind_method(D_METHOD("is_world_point_inside", "world_pos"), &SplineZone3D::is_world_point_inside);
    ClassDB::bind_method(D_METHOD("query_zone_at_world_pos", "world_pos"), &SplineZone3D::query_zone_at_world_pos);
    ClassDB::bind_method(
        D_METHOD("sample_flow_velocity_at_world_pos", "world_pos"),
        &SplineZone3D::sample_flow_velocity_at_world_pos
    );

    ClassDB::bind_method(D_METHOD("_on_dependency_changed"), &SplineZone3D::_on_dependency_changed);
}

SplineZone3D::~SplineZone3D() {
    const godot::Callable cb(this, "_on_dependency_changed");
    if (spline_3d_.is_valid() && spline_3d_->is_connected("changed", cb)) spline_3d_->disconnect("changed", cb);
    if (spline_4d_.is_valid() && spline_4d_->is_connected("changed", cb)) spline_4d_->disconnect("changed", cb);
    if (radius_envelope_1d_.is_valid() && radius_envelope_1d_->is_connected("changed", cb)) radius_envelope_1d_->disconnect("changed", cb);
    if (falloff_curve_1d_.is_valid() && falloff_curve_1d_->is_connected("changed", cb)) falloff_curve_1d_->disconnect("changed", cb);
}

void SplineZone3D::_on_dependency_changed() {
    update_gizmos();
}

void SplineZone3D::set_spline_3d(const godot::Ref<Spline3DResource> &p_spline) {
    if (spline_3d_ == p_spline) return;
    const godot::Callable cb(this, "_on_dependency_changed");
    if (spline_3d_.is_valid() && spline_3d_->is_connected("changed", cb)) spline_3d_->disconnect("changed", cb);
    spline_3d_ = p_spline;
    if (spline_3d_.is_valid() && !spline_3d_->is_connected("changed", cb)) spline_3d_->connect("changed", cb);
    update_gizmos();
}

void SplineZone3D::set_spline_4d(const godot::Ref<Spline4DResource> &p_spline) {
    if (spline_4d_ == p_spline) return;
    const godot::Callable cb(this, "_on_dependency_changed");
    if (spline_4d_.is_valid() && spline_4d_->is_connected("changed", cb)) spline_4d_->disconnect("changed", cb);
    spline_4d_ = p_spline;
    if (spline_4d_.is_valid() && !spline_4d_->is_connected("changed", cb)) spline_4d_->connect("changed", cb);
    update_gizmos();
}

void SplineZone3D::set_radius_envelope_1d(const godot::Ref<Spline1DResource> &p_envelope) {
    if (radius_envelope_1d_ == p_envelope) return;
    const godot::Callable cb(this, "_on_dependency_changed");
    if (radius_envelope_1d_.is_valid() && radius_envelope_1d_->is_connected("changed", cb)) radius_envelope_1d_->disconnect("changed", cb);
    radius_envelope_1d_ = p_envelope;
    if (radius_envelope_1d_.is_valid() && !radius_envelope_1d_->is_connected("changed", cb)) radius_envelope_1d_->connect("changed", cb);
    update_gizmos();
}

void SplineZone3D::set_falloff_curve_1d(const godot::Ref<Spline1DResource> &p_falloff) {
    if (falloff_curve_1d_ == p_falloff) return;
    const godot::Callable cb(this, "_on_dependency_changed");
    if (falloff_curve_1d_.is_valid() && falloff_curve_1d_->is_connected("changed", cb)) falloff_curve_1d_->disconnect("changed", cb);
    falloff_curve_1d_ = p_falloff;
    if (falloff_curve_1d_.is_valid() && !falloff_curve_1d_->is_connected("changed", cb)) falloff_curve_1d_->connect("changed", cb);
}

void SplineZone3D::set_base_corridor_radius(real_t p_radius) {
    base_corridor_radius_ = std::max(static_cast<real_t>(0.05), p_radius);
    update_gizmos();
}

void SplineZone3D::set_axial_flow_speed(real_t p_speed) {
    axial_flow_speed_ = p_speed;
    update_gizmos();
}

void SplineZone3D::set_radial_pull_speed(real_t p_speed) {
    radial_pull_speed_ = p_speed;
}

void SplineZone3D::set_swirl_angular_speed(real_t p_speed) {
    swirl_angular_speed_ = p_speed;
}

void SplineZone3D::set_search_samples(int p_samples) {
    search_samples_ = std::clamp(p_samples, 4, 128);
}

real_t SplineZone3D::sample_corridor_radius_at_percent(real_t p_percent) const {
    real_t r = base_corridor_radius_;
    if (spline_4d_.is_valid() && spline_4d_->get_point_count() >= 2) {
        r = std::max(static_cast<real_t>(0.05), spline_4d_->sample_w(p_percent, false) * base_corridor_radius_);
    }
    if (radius_envelope_1d_.is_valid() && radius_envelope_1d_->get_point_count() > 0) {
        r *= std::max(static_cast<real_t>(0.01), radius_envelope_1d_->sample(p_percent, true));
    }
    return r;
}

godot::Dictionary SplineZone3D::query_zone_at_world_pos(const godot::Vector3 &p_world_pos) const {
    using namespace godot;
    Dictionary out;
    const bool use_4d = spline_4d_.is_valid() && spline_4d_->get_point_count() >= 2;
    const bool use_3d = !use_4d && spline_3d_.is_valid() && spline_3d_->get_point_count() >= 2;
    if (!use_4d && !use_3d) {
        out["is_inside"] = false;
        return out;
    }

    const Transform3D gxf     = get_global_transform();
    const Transform3D inv_gxf = gxf.affine_inverse();
    const Vector3 local_pos   = inv_gxf.xform(p_world_pos);

    const real_t closest_t = use_4d
        ? spline_4d_->get_closest_percent_on_spline_3d(local_pos, search_samples_, false)
        : spline_3d_->get_closest_percent_on_spline(local_pos, search_samples_, false);

    const Vector3 closest_local = use_4d
        ? spline_4d_->sample_3d(closest_t, false)
        : spline_3d_->sample(closest_t, false);
    const Vector3 local_tan = use_4d
        ? spline_4d_->get_tangent_3d(closest_t, false)
        : spline_3d_->get_tangent(closest_t, false);

    const Vector3 closest_world = gxf.xform(closest_local);
    const Vector3 world_tan     = gxf.basis.xform(local_tan).normalized();
    const real_t dist           = static_cast<real_t>(p_world_pos.distance_to(closest_world));
    const real_t radius         = sample_corridor_radius_at_percent(closest_t);
    const bool inside           = dist <= radius;

    real_t falloff = inside ? (static_cast<real_t>(1.0) - (dist / std::max(static_cast<real_t>(1e-4), radius))) : static_cast<real_t>(0.0);
    if (inside && falloff_curve_1d_.is_valid() && falloff_curve_1d_->get_point_count() > 0) {
        falloff = std::clamp(falloff_curve_1d_->sample(dist / std::max(static_cast<real_t>(1e-4), radius), true), static_cast<real_t>(0.0), static_cast<real_t>(1.0));
    }

    out["is_inside"]           = inside;
    out["closest_percent"]     = closest_t;
    out["closest_world_point"] = closest_world;
    out["world_tangent"]       = world_tan;
    out["distance"]            = dist;
    out["corridor_radius"]     = radius;
    out["falloff_weight"]      = falloff;
    return out;
}

bool SplineZone3D::is_world_point_inside(const godot::Vector3 &p_world_pos) const {
    const godot::Dictionary q = query_zone_at_world_pos(p_world_pos);
    return q.has("is_inside") && static_cast<bool>(q["is_inside"]);
}

godot::Vector3 SplineZone3D::sample_flow_velocity_at_world_pos(const godot::Vector3 &p_world_pos) const {
    using namespace godot;
    const Dictionary q = query_zone_at_world_pos(p_world_pos);
    if (!q.has("is_inside") || !static_cast<bool>(q["is_inside"])) {
        return Vector3();
    }

    const Vector3 closest_w  = q["closest_world_point"];
    const Vector3 tan_w      = q["world_tangent"];
    const float weight       = static_cast<float>(q["falloff_weight"]);
    const Vector3 radial_vec = p_world_pos - closest_w;
    const Vector3 pull_dir   = (radial_vec.length_squared() > 1e-6f) ? (-radial_vec.normalized()) : Vector3();
    const Vector3 swirl_dir  = tan_w.cross(radial_vec);

    return (tan_w * static_cast<float>(axial_flow_speed_) +
            pull_dir * static_cast<float>(radial_pull_speed_) +
            swirl_dir * static_cast<float>(swirl_angular_speed_)) * weight;
}

} // namespace ideam::godot_ext

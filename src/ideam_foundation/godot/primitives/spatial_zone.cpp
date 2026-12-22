#include "godot/primitives/spatial_zone.h"

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

namespace {
constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
} // namespace

void SpatialZone::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(SHAPE_SPHERE);
    BIND_ENUM_CONSTANT(SHAPE_BOX);
    BIND_ENUM_CONSTANT(SHAPE_CONE);

    BIND_ENUM_CONSTANT(CHANNEL_NONE);
    BIND_ENUM_CONSTANT(CHANNEL_ACOUSTIC);
    BIND_ENUM_CONSTANT(CHANNEL_VISUAL);
    BIND_ENUM_CONSTANT(CHANNEL_TRAFFIC);
    BIND_ENUM_CONSTANT(CHANNEL_EXCLUSION);
    BIND_ENUM_CONSTANT(CHANNEL_QUIET_ZONE);
    BIND_ENUM_CONSTANT(CHANNEL_ALL);

    ClassDB::bind_method(D_METHOD("set_zone_name", "name"), &SpatialZone::set_zone_name);
    ClassDB::bind_method(D_METHOD("get_zone_name"), &SpatialZone::get_zone_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "zone_name"), "set_zone_name", "get_zone_name");

    ClassDB::bind_method(D_METHOD("set_zone_id", "id"), &SpatialZone::set_zone_id);
    ClassDB::bind_method(D_METHOD("get_zone_id"), &SpatialZone::get_zone_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "zone_id"), "set_zone_id", "get_zone_id");

    ClassDB::bind_method(D_METHOD("set_shape", "shape"), &SpatialZone::set_shape);
    ClassDB::bind_method(D_METHOD("get_shape"), &SpatialZone::get_shape);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "shape", godot::PROPERTY_HINT_ENUM, "Sphere:0,Box:1,Cone:2"), "set_shape", "get_shape");

    ClassDB::bind_method(D_METHOD("set_channel_mask", "mask"), &SpatialZone::set_channel_mask);
    ClassDB::bind_method(D_METHOD("get_channel_mask"), &SpatialZone::get_channel_mask);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "channel_mask", godot::PROPERTY_HINT_FLAGS, "Acoustic,Visual,Traffic,Exclusion,QuietZone"),
            "set_channel_mask",
            "get_channel_mask");

    ClassDB::bind_method(D_METHOD("set_priority", "priority"), &SpatialZone::set_priority);
    ClassDB::bind_method(D_METHOD("get_priority"), &SpatialZone::get_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");

    ClassDB::bind_method(D_METHOD("set_center", "center"), &SpatialZone::set_center);
    ClassDB::bind_method(D_METHOD("get_center"), &SpatialZone::get_center);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "center"), "set_center", "get_center");

    ClassDB::bind_method(D_METHOD("set_radius", "radius"), &SpatialZone::set_radius);
    ClassDB::bind_method(D_METHOD("get_radius"), &SpatialZone::get_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "radius"), "set_radius", "get_radius");

    ClassDB::bind_method(D_METHOD("set_half_extents", "extents"), &SpatialZone::set_half_extents);
    ClassDB::bind_method(D_METHOD("get_half_extents"), &SpatialZone::get_half_extents);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "half_extents"), "set_half_extents", "get_half_extents");

    ClassDB::bind_method(D_METHOD("set_direction", "direction"), &SpatialZone::set_direction);
    ClassDB::bind_method(D_METHOD("get_direction"), &SpatialZone::get_direction);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "direction"), "set_direction", "get_direction");

    ClassDB::bind_method(D_METHOD("set_cone_half_angle_deg", "degrees"), &SpatialZone::set_cone_half_angle_deg);
    ClassDB::bind_method(D_METHOD("get_cone_half_angle_deg"), &SpatialZone::get_cone_half_angle_deg);
    ADD_PROPERTY(
            PropertyInfo(Variant::FLOAT, "cone_half_angle_deg", godot::PROPERTY_HINT_RANGE, "1.0,89.0,0.5"),
            "set_cone_half_angle_deg",
            "get_cone_half_angle_deg");

    ClassDB::bind_method(D_METHOD("set_falloff_radius", "falloff"), &SpatialZone::set_falloff_radius);
    ClassDB::bind_method(D_METHOD("get_falloff_radius"), &SpatialZone::get_falloff_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "falloff_radius"), "set_falloff_radius", "get_falloff_radius");

    ClassDB::bind_method(D_METHOD("set_density_multiplier", "multiplier"), &SpatialZone::set_density_multiplier);
    ClassDB::bind_method(D_METHOD("get_density_multiplier"), &SpatialZone::get_density_multiplier);
    ADD_PROPERTY(
            PropertyInfo(Variant::FLOAT, "density_multiplier", godot::PROPERTY_HINT_RANGE, "0.0,1.0,0.01"),
            "set_density_multiplier",
            "get_density_multiplier");

    ClassDB::bind_method(D_METHOD("set_contrast_multiplier", "multiplier"), &SpatialZone::set_contrast_multiplier);
    ClassDB::bind_method(D_METHOD("get_contrast_multiplier"), &SpatialZone::get_contrast_multiplier);
    ADD_PROPERTY(
            PropertyInfo(Variant::FLOAT, "contrast_multiplier", godot::PROPERTY_HINT_RANGE, "0.0,1.0,0.01"),
            "set_contrast_multiplier",
            "get_contrast_multiplier");

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &SpatialZone::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &SpatialZone::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("evaluate_membership", "point"), &SpatialZone::evaluate_membership);
    ClassDB::bind_method(D_METHOD("contains_point", "point"), &SpatialZone::contains_point);
}

void SpatialZone::set_zone_name(const godot::String &p_name) { zone_name_ = p_name; emit_changed(); }
void SpatialZone::set_zone_id(int64_t p_id) { zone_id_ = p_id; emit_changed(); }
void SpatialZone::set_shape(int p_shape) { shape_ = std::clamp(p_shape, 0, 2); emit_changed(); }
void SpatialZone::set_channel_mask(int p_mask) { channel_mask_ = p_mask; emit_changed(); }
void SpatialZone::set_priority(int p_priority) { priority_ = p_priority; emit_changed(); }
void SpatialZone::set_center(const godot::Vector3 &p_center) { center_ = p_center; emit_changed(); }
void SpatialZone::set_radius(float p_radius) { radius_ = std::max(0.0f, p_radius); emit_changed(); }
void SpatialZone::set_half_extents(const godot::Vector3 &p_extents) { half_extents_ = p_extents; emit_changed(); }
void SpatialZone::set_direction(const godot::Vector3 &p_dir) {
    direction_ = (p_dir.length_squared() > 1e-8f) ? p_dir.normalized() : godot::Vector3(0.0f, 0.0f, -1.0f);
    emit_changed();
}
void SpatialZone::set_cone_half_angle_deg(float p_deg) { cone_half_angle_deg_ = std::clamp(p_deg, 1.0f, 89.0f); emit_changed(); }
void SpatialZone::set_falloff_radius(float p_falloff) { falloff_radius_ = std::max(0.0f, p_falloff); emit_changed(); }
void SpatialZone::set_density_multiplier(float p_mult) { density_multiplier_ = std::clamp(p_mult, 0.0f, 1.0f); emit_changed(); }
void SpatialZone::set_contrast_multiplier(float p_mult) { contrast_multiplier_ = std::clamp(p_mult, 0.0f, 1.0f); emit_changed(); }
void SpatialZone::set_enabled(bool p_enabled) { enabled_ = p_enabled; emit_changed(); }

ideam::core::primitives::SpatialZonePOD SpatialZone::to_pod() const {
    using namespace ideam::core::primitives;
    SpatialZonePOD pod;
    pod.center[0] = center_.x;
    pod.center[1] = center_.y;
    pod.center[2] = center_.z;
    pod.radius = std::max(0.0f, radius_);
    if (shape_ == SHAPE_CONE) {
        const godot::Vector3 dir = (direction_.length_squared() > 1e-8f) ? direction_.normalized() : godot::Vector3(0.0f, 0.0f, -1.0f);
        pod.half_extents[0] = dir.x;
        pod.half_extents[1] = dir.y;
        pod.half_extents[2] = dir.z;
    } else {
        pod.half_extents[0] = std::max(0.0f, half_extents_.x);
        pod.half_extents[1] = std::max(0.0f, half_extents_.y);
        pod.half_extents[2] = std::max(0.0f, half_extents_.z);
    }
    pod.falloff_radius = std::max(0.0f, falloff_radius_);
    pod.cos_half_angle = static_cast<float>(std::cos(static_cast<double>(cone_half_angle_deg_) * kDegToRad));
    pod.density_multiplier = std::clamp(density_multiplier_, 0.0f, 1.0f);
    pod.contrast_multiplier = std::clamp(contrast_multiplier_, 0.0f, 1.0f);
    pod.channel_mask = static_cast<uint32_t>(channel_mask_);
    pod.zone_id = static_cast<uint32_t>(zone_id_);
    pod.priority = static_cast<int32_t>(priority_);
    pod.shape = static_cast<uint8_t>(std::clamp(shape_, 0, 2));
    pod.flags = enabled_ ? kSpatialZoneFlagActive : 0u;
    return pod;
}

float SpatialZone::evaluate_membership(const godot::Vector3 &p_point) const {
    return ideam::core::primitives::evaluate_zone_membership(to_pod(), p_point.x, p_point.y, p_point.z);
}

bool SpatialZone::contains_point(const godot::Vector3 &p_point) const {
    return evaluate_membership(p_point) > 0.0f;
}

} // namespace ideam::godot_ext

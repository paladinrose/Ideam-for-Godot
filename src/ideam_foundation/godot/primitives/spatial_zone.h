#pragma once

/**
 * @file spatial_zone.h
 * @brief Tier 0 Godot `Resource` describing a priority spatial reservation, interference,
 *        sightline, or quiet-zone volume (`SPHERE`, `BOX`, or `CONE`).
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate on the Godot main thread; `to_pod()` produces a trivially copyable value POD.
 */

#include "export.h"
#include "core/primitives/spatial_zone_core.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable volume descriptor consumed by `SpatialInterferenceSolver` and `PerturbationProfileResource`.
 */
class IDEAM_FOUNDATION_API SpatialZone : public godot::Resource {
    GDCLASS(SpatialZone, godot::Resource)

public:
    enum ZoneShape : int32_t {
        SHAPE_SPHERE = 0, ///< Isotropic sphere centered at `center` with `radius`.
        SHAPE_BOX    = 1, ///< Axis-aligned box centered at `center` with `half_extents`.
        SHAPE_CONE   = 2  ///< Sightline/attention cone originating at `center` along `direction` with length `radius`.
    };

    enum ZoneChannel : int32_t {
        CHANNEL_NONE       = 0,
        CHANNEL_ACOUSTIC   = 1 << 0,
        CHANNEL_VISUAL     = 1 << 1,
        CHANNEL_TRAFFIC    = 1 << 2,
        CHANNEL_EXCLUSION  = 1 << 3,
        CHANNEL_QUIET_ZONE = 1 << 4,
        CHANNEL_ALL        = 31
    };

private:
    godot::String zone_name_ = "Spatial Zone";
    int64_t zone_id_ = 0;
    int shape_ = SHAPE_SPHERE;
    int channel_mask_ = CHANNEL_EXCLUSION;
    int priority_ = 0;
    godot::Vector3 center_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    float radius_ = 2.0f;
    godot::Vector3 half_extents_ = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 direction_ = godot::Vector3(0.0f, 0.0f, -1.0f);
    float cone_half_angle_deg_ = 30.0f;
    float falloff_radius_ = 0.0f;
    float density_multiplier_ = 1.0f;
    float contrast_multiplier_ = 1.0f;
    bool enabled_ = true;

protected:
    static void _bind_methods();

public:
    SpatialZone() = default;
    ~SpatialZone() override = default;

    void set_zone_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_zone_name() const { return zone_name_; }

    void set_zone_id(int64_t p_id);
    [[nodiscard]] int64_t get_zone_id() const { return zone_id_; }

    void set_shape(int p_shape);
    [[nodiscard]] int get_shape() const { return shape_; }

    void set_channel_mask(int p_mask);
    [[nodiscard]] int get_channel_mask() const { return channel_mask_; }

    void set_priority(int p_priority);
    [[nodiscard]] int get_priority() const { return priority_; }

    void set_center(const godot::Vector3 &p_center);
    [[nodiscard]] godot::Vector3 get_center() const { return center_; }

    void set_radius(float p_radius);
    [[nodiscard]] float get_radius() const { return radius_; }

    void set_half_extents(const godot::Vector3 &p_extents);
    [[nodiscard]] godot::Vector3 get_half_extents() const { return half_extents_; }

    void set_direction(const godot::Vector3 &p_dir);
    [[nodiscard]] godot::Vector3 get_direction() const { return direction_; }

    void set_cone_half_angle_deg(float p_deg);
    [[nodiscard]] float get_cone_half_angle_deg() const { return cone_half_angle_deg_; }

    void set_falloff_radius(float p_falloff);
    [[nodiscard]] float get_falloff_radius() const { return falloff_radius_; }

    void set_density_multiplier(float p_mult);
    [[nodiscard]] float get_density_multiplier() const { return density_multiplier_; }

    void set_contrast_multiplier(float p_mult);
    [[nodiscard]] float get_contrast_multiplier() const { return contrast_multiplier_; }

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const { return enabled_; }

    /** @brief Returns smooth membership weight `[0.0, 1.0]` for `p_point`. */
    [[nodiscard]] float evaluate_membership(const godot::Vector3 &p_point) const;
    /** @brief Returns `true` when `evaluate_membership(p_point) > 0.0`. */
    [[nodiscard]] bool contains_point(const godot::Vector3 &p_point) const;

    /** @brief Converts this zone resource into a 64-byte `SpatialZonePOD`. */
    [[nodiscard]] ideam::core::primitives::SpatialZonePOD to_pod() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SpatialZone::ZoneShape);
VARIANT_ENUM_CAST(ideam::godot_ext::SpatialZone::ZoneChannel);

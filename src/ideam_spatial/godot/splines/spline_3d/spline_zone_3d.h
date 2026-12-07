#pragma once

/**
 * @file spline_zone_3d.h
 * @brief 3D Capture Corridor, AI Patrol Lane, Camera Rail & Vector-Field Swirl Zone (`SplineZone3D`).
 *
 * Queries closest-point containment against a `Spline3DResource` or `Spline4DResource`
 * corridor modulated by `radius_envelope_1d` and `falloff_curve_1d`, and computes axial,
 * radial, and azimuthal vortex flow velocities.
 *
 * @note Thread-safety: SceneTree transform queries must execute on the Godot main thread.
 */

#include "export.h"
#include "godot/splines/spline_1d/spline_1d_resource.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree 3D spline corridor containment and vector-field flow zone.
 */
class IDEAM_SPATIAL_API SplineZone3D : public godot::Node3D {
    GDCLASS(SplineZone3D, godot::Node3D)

private:
    godot::Ref<Spline3DResource> spline_3d_;
    godot::Ref<Spline4DResource> spline_4d_;
    godot::Ref<Spline1DResource> radius_envelope_1d_;
    godot::Ref<Spline1DResource> falloff_curve_1d_;

    real_t base_corridor_radius_ = static_cast<real_t>(2.0);
    real_t axial_flow_speed_     = static_cast<real_t>(5.0);
    real_t radial_pull_speed_    = static_cast<real_t>(2.0);
    real_t swirl_angular_speed_  = static_cast<real_t>(0.0);
    int search_samples_          = 16;

    void _on_dependency_changed();

protected:
    static void _bind_methods();

public:
    SplineZone3D() = default;
    ~SplineZone3D() override;

    void set_spline_3d(const godot::Ref<Spline3DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline3DResource> get_spline_3d() const { return spline_3d_; }

    void set_spline_4d(const godot::Ref<Spline4DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline4DResource> get_spline_4d() const { return spline_4d_; }

    void set_radius_envelope_1d(const godot::Ref<Spline1DResource> &p_envelope);
    [[nodiscard]] godot::Ref<Spline1DResource> get_radius_envelope_1d() const { return radius_envelope_1d_; }

    void set_falloff_curve_1d(const godot::Ref<Spline1DResource> &p_falloff);
    [[nodiscard]] godot::Ref<Spline1DResource> get_falloff_curve_1d() const { return falloff_curve_1d_; }

    void set_base_corridor_radius(real_t p_radius);
    [[nodiscard]] real_t get_base_corridor_radius() const noexcept { return base_corridor_radius_; }

    void set_axial_flow_speed(real_t p_speed);
    [[nodiscard]] real_t get_axial_flow_speed() const noexcept { return axial_flow_speed_; }

    void set_radial_pull_speed(real_t p_speed);
    [[nodiscard]] real_t get_radial_pull_speed() const noexcept { return radial_pull_speed_; }

    void set_swirl_angular_speed(real_t p_speed);
    [[nodiscard]] real_t get_swirl_angular_speed() const noexcept { return swirl_angular_speed_; }

    void set_search_samples(int p_samples);
    [[nodiscard]] int get_search_samples() const noexcept { return search_samples_; }

    [[nodiscard]] real_t sample_corridor_radius_at_percent(real_t p_percent) const;
    [[nodiscard]] bool is_world_point_inside(const godot::Vector3 &p_world_pos) const;

    /**
     * @brief Queries the closest point on the corridor spline to `p_world_pos`, returning
     *        `is_inside`, `closest_percent`, `closest_world_point`, `world_tangent`,
     *        `distance`, `corridor_radius`, and `falloff_weight`.
     */
    [[nodiscard]] godot::Dictionary query_zone_at_world_pos(const godot::Vector3 &p_world_pos) const;

    /**
     * @brief Evaluates the 3D vector-field flow and swirl velocity at `p_world_pos`.
     */
    [[nodiscard]] godot::Vector3 sample_flow_velocity_at_world_pos(const godot::Vector3 &p_world_pos) const;
};

} // namespace ideam::godot_ext

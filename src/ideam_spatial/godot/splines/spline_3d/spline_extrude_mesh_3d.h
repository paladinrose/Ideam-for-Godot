#pragma once

/**
 * @file spline_extrude_mesh_3d.h
 * @brief 3D Bishop-Frame swept tube/ribbon mesh node (`SplineExtrudeMesh3D`).
 *
 * Sweeps a `Spline2DResource` cross-section (or circular fallback) along a `Spline3DResource`
 * or `Spline4DResource` using twist-free Wang Double-Reflection Bishop frames, with optional
 * 1D taper, 4D vertex-color gradient, end caps, and concave collision baking.
 *
 * @note Thread-safety: Mesh rebuilds and RenderingServer updates must run on the main thread.
 */

#include "export.h"
#include "godot/splines/spline_1d/spline_1d_resource.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Controls how `Spline4DResource` `W` modulates swept cross-sections.
 */
enum SplineExtrudeWMode : int32_t {
    EXTRUDE_W_RADIUS_SCALE = 0, ///< `W` scales cross-section radius.
    EXTRUDE_W_ROLL_RADIANS = 1, ///< `W` rotates cross-section in radians.
    EXTRUDE_W_IGNORE       = 2  ///< Ignore `W` channel.
};

/**
 * @brief SceneTree node generating swept 3D tube and ribbon meshes along 3D/4D splines.
 */
class IDEAM_SPATIAL_API SplineExtrudeMesh3D : public godot::Node3D {
    GDCLASS(SplineExtrudeMesh3D, godot::Node3D)

private:
    godot::Ref<Spline3DResource> path_spline_3d_;
    godot::Ref<Spline4DResource> path_spline_4d_;
    godot::Ref<Spline2DResource> profile_spline_2d_;
    godot::Ref<Spline1DResource> taper_curve_1d_;
    godot::Ref<Spline4DResource> color_gradient_4d_;

    SplineExtrudeWMode w_channel_mode_ = EXTRUDE_W_RADIUS_SCALE;
    godot::Vector2 profile_scale_      = godot::Vector2(0.5f, 0.5f);
    real_t total_twist_radians_        = static_cast<real_t>(0.0);
    int path_subdivisions_             = 12;
    int profile_subdivisions_          = 8;
    bool cap_ends_                     = true;
    godot::Vector2 uv_scale_           = godot::Vector2(1.0f, 1.0f);
    godot::Color base_color_           = godot::Color(0.85f, 0.90f, 0.98f, 1.0f);

    godot::Ref<godot::Material> material_override_;
    godot::Ref<godot::ArrayMesh> extruded_mesh_;
    godot::RID mesh_instance_rid_;

    void _on_dependency_changed();
    [[nodiscard]] godot::PackedVector2Array _resolve_profile_ring_2d() const;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SplineExtrudeMesh3D();
    ~SplineExtrudeMesh3D() override;

    void set_path_spline_3d(const godot::Ref<Spline3DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline3DResource> get_path_spline_3d() const { return path_spline_3d_; }

    void set_path_spline_4d(const godot::Ref<Spline4DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline4DResource> get_path_spline_4d() const { return path_spline_4d_; }

    void set_profile_spline_2d(const godot::Ref<Spline2DResource> &p_profile);
    [[nodiscard]] godot::Ref<Spline2DResource> get_profile_spline_2d() const { return profile_spline_2d_; }

    void set_taper_curve_1d(const godot::Ref<Spline1DResource> &p_taper);
    [[nodiscard]] godot::Ref<Spline1DResource> get_taper_curve_1d() const { return taper_curve_1d_; }

    void set_color_gradient_4d(const godot::Ref<Spline4DResource> &p_gradient);
    [[nodiscard]] godot::Ref<Spline4DResource> get_color_gradient_4d() const { return color_gradient_4d_; }

    void set_w_channel_mode(SplineExtrudeWMode p_mode);
    [[nodiscard]] SplineExtrudeWMode get_w_channel_mode() const noexcept { return w_channel_mode_; }

    void set_profile_scale(const godot::Vector2 &p_scale);
    [[nodiscard]] godot::Vector2 get_profile_scale() const noexcept { return profile_scale_; }

    void set_total_twist_radians(real_t p_twist);
    [[nodiscard]] real_t get_total_twist_radians() const noexcept { return total_twist_radians_; }

    void set_path_subdivisions(int p_subdivs);
    [[nodiscard]] int get_path_subdivisions() const noexcept { return path_subdivisions_; }

    void set_profile_subdivisions(int p_subdivs);
    [[nodiscard]] int get_profile_subdivisions() const noexcept { return profile_subdivisions_; }

    void set_cap_ends(bool p_cap);
    [[nodiscard]] bool get_cap_ends() const noexcept { return cap_ends_; }

    void set_uv_scale(const godot::Vector2 &p_uv_scale);
    [[nodiscard]] godot::Vector2 get_uv_scale() const noexcept { return uv_scale_; }

    void set_base_color(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_base_color() const noexcept { return base_color_; }

    void set_material_override(const godot::Ref<godot::Material> &p_material);
    [[nodiscard]] godot::Ref<godot::Material> get_material_override() const { return material_override_; }

    [[nodiscard]] godot::Ref<godot::ArrayMesh> get_extruded_mesh() const { return extruded_mesh_; }
    [[nodiscard]] godot::Ref<godot::ConcavePolygonShape3D> bake_concave_collision_shape() const;

    void rebuild_mesh();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SplineExtrudeWMode);

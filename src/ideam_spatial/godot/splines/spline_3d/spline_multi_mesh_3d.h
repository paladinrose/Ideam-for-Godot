#pragma once

/**
 * @file spline_multi_mesh_3d.h
 * @brief Spline-driven 3D `MultiMesh` scatter/populator node (`SplineMultiMesh3D`).
 *
 * Populates a `MultiMesh` either along a `Spline3DResource` path with lateral jitter and
 * Bishop frame alignment, or inside a closed `Spline2DResource` polygon region on the XZ plane.
 *
 * @note Thread-safety: MultiMesh rebuilds and RenderingServer updates run on the main thread.
 */

#include "export.h"
#include "godot/splines/spline_1d/spline_1d_resource.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Scatter placement topology mode for `SplineMultiMesh3D`.
 */
enum SplineMultiMeshPlacementMode : int32_t {
    SCATTER_ALONG_PATH_3D    = 0,
    SCATTER_INSIDE_REGION_2D = 1
};

/**
 * @brief SceneTree node populating a `MultiMesh` along a 3D spline or inside a 2D spline region.
 */
class IDEAM_SPATIAL_API SplineMultiMesh3D : public godot::Node3D {
    GDCLASS(SplineMultiMesh3D, godot::Node3D)

private:
    godot::Ref<Spline3DResource> path_spline_3d_;
    godot::Ref<Spline2DResource> region_spline_2d_;
    godot::Ref<Spline1DResource> scale_curve_1d_;
    godot::Ref<Spline4DResource> color_gradient_4d_;

    godot::Ref<godot::Mesh> instance_mesh_;
    godot::Ref<godot::Material> material_override_;
    godot::Ref<godot::MultiMesh> multimesh_;
    godot::RID multimesh_instance_rid_;

    SplineMultiMeshPlacementMode placement_mode_ = SCATTER_ALONG_PATH_3D;
    int instance_count_                          = 24;
    real_t scatter_width_                        = static_cast<real_t>(0.0);
    real_t random_yaw_radians_                   = static_cast<real_t>(0.0);
    real_t random_scale_jitter_                  = static_cast<real_t>(0.0);
    bool align_to_spline_frame_                  = true;
    bool use_weighted_distribution_              = false;
    int64_t random_seed_                         = 1337;

    void _on_dependency_changed();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SplineMultiMesh3D();
    ~SplineMultiMesh3D() override;

    void set_path_spline_3d(const godot::Ref<Spline3DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline3DResource> get_path_spline_3d() const { return path_spline_3d_; }

    void set_region_spline_2d(const godot::Ref<Spline2DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline2DResource> get_region_spline_2d() const { return region_spline_2d_; }

    void set_scale_curve_1d(const godot::Ref<Spline1DResource> &p_curve);
    [[nodiscard]] godot::Ref<Spline1DResource> get_scale_curve_1d() const { return scale_curve_1d_; }

    void set_color_gradient_4d(const godot::Ref<Spline4DResource> &p_gradient);
    [[nodiscard]] godot::Ref<Spline4DResource> get_color_gradient_4d() const { return color_gradient_4d_; }

    void set_instance_mesh(const godot::Ref<godot::Mesh> &p_mesh);
    [[nodiscard]] godot::Ref<godot::Mesh> get_instance_mesh() const { return instance_mesh_; }

    void set_material_override(const godot::Ref<godot::Material> &p_material);
    [[nodiscard]] godot::Ref<godot::Material> get_material_override() const { return material_override_; }

    void set_placement_mode(SplineMultiMeshPlacementMode p_mode);
    [[nodiscard]] SplineMultiMeshPlacementMode get_placement_mode() const noexcept { return placement_mode_; }

    void set_instance_count(int p_count);
    [[nodiscard]] int get_instance_count() const noexcept { return instance_count_; }

    void set_scatter_width(real_t p_width);
    [[nodiscard]] real_t get_scatter_width() const noexcept { return scatter_width_; }

    void set_random_yaw_radians(real_t p_yaw);
    [[nodiscard]] real_t get_random_yaw_radians() const noexcept { return random_yaw_radians_; }

    void set_random_scale_jitter(real_t p_jitter);
    [[nodiscard]] real_t get_random_scale_jitter() const noexcept { return random_scale_jitter_; }

    void set_align_to_spline_frame(bool p_align);
    [[nodiscard]] bool get_align_to_spline_frame() const noexcept { return align_to_spline_frame_; }

    void set_use_weighted_distribution(bool p_weighted);
    [[nodiscard]] bool get_use_weighted_distribution() const noexcept { return use_weighted_distribution_; }

    void set_random_seed(int64_t p_seed);
    [[nodiscard]] int64_t get_random_seed() const noexcept { return random_seed_; }

    [[nodiscard]] godot::Ref<godot::MultiMesh> get_multimesh() const { return multimesh_; }
    void rebuild_instances();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SplineMultiMeshPlacementMode);

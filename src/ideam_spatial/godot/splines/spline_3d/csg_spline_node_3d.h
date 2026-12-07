#pragma once

/**
 * @file csg_spline_node_3d.h
 * @brief SceneTree hierarchical 3D spline CSG builder (`CSGSplineNode3D`).
 *
 * Compiles parent/child hierarchies of `SplineCageVolumeResource`, swept `Spline3DResource`
 * tubes, and `ISurfaceQuadMeshProvider` / `Mesh` proxies into a flat postfix `CSGSplineTree3D<real_t>`
 * with zero compile-time includes from `godot/surfaces/`.
 *
 * @note Thread-safety: SceneTree compilation and dirty propagation run on the Godot main thread;
 *       read-only queries on the compiled tree (`evaluate_sdf`, `evaluate_normal`) are thread-safe
 *       after compilation.
 */

#include "export.h"
#include "core/splines/csg_spline_3d.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_cage_volume_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief 3D boolean combination mode for `CSGSplineNode3D` operands.
 */
enum CSGSplineOperation : int32_t {
    CSG_SPLINE_UNION             = 0,
    CSG_SPLINE_INTERSECTION      = 1,
    CSG_SPLINE_DIFFERENCE        = 2,
    CSG_SPLINE_XOR               = 3,
    CSG_SPLINE_SMOOTH_UNION      = 4,
    CSG_SPLINE_SMOOTH_DIFFERENCE = 5
};

/**
 * @brief Hierarchical 3D SDF CSG builder combining spline cages, swept tubes, and surface proxies.
 */
class IDEAM_SPATIAL_API CSGSplineNode3D : public godot::Node3D {
    GDCLASS(CSGSplineNode3D, godot::Node3D)

private:
    CSGSplineOperation csg_operation_ = CSG_SPLINE_UNION;
    real_t smooth_blend_radius_       = static_cast<real_t>(0.08);
    bool csg_enabled_                 = true;
    bool invert_volume_               = false;

    godot::Ref<SplineCageVolumeResource> spline_cage_resource_;
    godot::Ref<Spline3DResource> spline_3d_resource_;
    real_t tube_radius_              = static_cast<real_t>(0.15);
    int sample_subdivisions_         = 10;
    godot::Ref<godot::Resource> surface_network_resource_;

    godot::Ref<godot::Resource> output_surface_network_;
    bool sync_to_output_resource_    = false;

    bool draw_editor_preview_        = true;
    bool show_intersection_seams_    = true;
    int seam_preview_resolution_     = 16;

    mutable core::CSGSplineTree3D<real_t> compiled_tree_;
    mutable bool cache_dirty_ = true;

    void _connect_resource(const godot::Ref<godot::Resource> &p_res);
    void _disconnect_resource(const godot::Ref<godot::Resource> &p_res);
    void _on_operand_changed();
    void _mark_dirty_and_propagate();
    void _rebuild_if_dirty() const;

    [[nodiscard]] core::CSGSplineNodeDesc<real_t> _build_node_desc(const godot::Transform3D &p_local_to_root) const;
    [[nodiscard]] static glm::mat<4, 4, real_t> _gd_xform_to_glm(const godot::Transform3D &p_xf) noexcept;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    CSGSplineNode3D();
    ~CSGSplineNode3D() override;

    void set_csg_operation(CSGSplineOperation p_op);
    [[nodiscard]] CSGSplineOperation get_csg_operation() const noexcept { return csg_operation_; }

    void set_smooth_blend_radius(real_t p_radius);
    [[nodiscard]] real_t get_smooth_blend_radius() const noexcept { return smooth_blend_radius_; }

    void set_csg_enabled(bool p_enabled);
    [[nodiscard]] bool get_csg_enabled() const noexcept { return csg_enabled_; }

    void set_invert_volume(bool p_invert);
    [[nodiscard]] bool get_invert_volume() const noexcept { return invert_volume_; }

    void set_spline_cage_resource(const godot::Ref<SplineCageVolumeResource> &p_cage);
    [[nodiscard]] godot::Ref<SplineCageVolumeResource> get_spline_cage_resource() const { return spline_cage_resource_; }

    void set_spline_3d_resource(const godot::Ref<Spline3DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline3DResource> get_spline_3d_resource() const { return spline_3d_resource_; }

    void set_tube_radius(real_t p_radius);
    [[nodiscard]] real_t get_tube_radius() const noexcept { return tube_radius_; }

    void set_sample_subdivisions(int p_subdivs);
    [[nodiscard]] int get_sample_subdivisions() const noexcept { return sample_subdivisions_; }

    void set_surface_network_resource(const godot::Ref<godot::Resource> &p_net);
    [[nodiscard]] godot::Ref<godot::Resource> get_surface_network_resource() const { return surface_network_resource_; }

    void set_output_surface_network(const godot::Ref<godot::Resource> &p_output);
    [[nodiscard]] godot::Ref<godot::Resource> get_output_surface_network() const { return output_surface_network_; }

    void set_sync_to_output_resource(bool p_sync);
    [[nodiscard]] bool get_sync_to_output_resource() const noexcept { return sync_to_output_resource_; }

    void set_draw_editor_preview(bool p_draw);
    [[nodiscard]] bool get_draw_editor_preview() const noexcept { return draw_editor_preview_; }

    void set_show_intersection_seams(bool p_show);
    [[nodiscard]] bool get_show_intersection_seams() const noexcept { return show_intersection_seams_; }

    void set_seam_preview_resolution(int p_res);
    [[nodiscard]] int get_seam_preview_resolution() const noexcept { return seam_preview_resolution_; }

    void rebuild_csg();
    [[nodiscard]] bool is_csg_root() const;
    [[nodiscard]] const core::CSGSplineTree3D<real_t> &get_compiled_tree() const;

    [[nodiscard]] real_t evaluate_sdf(const godot::Vector3 &p_local_pos) const;
    [[nodiscard]] godot::Vector3 evaluate_normal(const godot::Vector3 &p_local_pos) const;
    [[nodiscard]] bool is_point_inside(const godot::Vector3 &p_local_pos) const;
    [[nodiscard]] godot::AABB get_evaluated_aabb() const;
    [[nodiscard]] int get_leaf_count() const;
    [[nodiscard]] int get_op_count() const;
    [[nodiscard]] godot::PackedVector3Array get_intersection_seam_segments() const;
    [[nodiscard]] godot::Dictionary get_hierarchy_summary() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::CSGSplineOperation);

#pragma once

/**
 * @file spline_cage_node_3d.h
 * @brief Standalone 3D Multi-Spline Cage Volume SceneTree Node (`SplineCageNode3D`).
 *
 * Hosts a `Ref<SplineCageVolumeResource>`, tessellates and renders it via `RenderingServer`,
 * and provides concave collision baking and world-space curvilinear frame sampling.
 *
 * @note Thread-safety: RenderingServer and SceneTree updates must run on the Godot main thread.
 */

#include "export.h"
#include "godot/splines/spline_3d/spline_cage_volume_resource.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/transform3d.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree host rendering and exposing a `SplineCageVolumeResource` mesh.
 */
class IDEAM_SPATIAL_API SplineCageNode3D : public godot::Node3D {
    GDCLASS(SplineCageNode3D, godot::Node3D)

private:
    godot::Ref<SplineCageVolumeResource> cage_volume_;
    int u_subdivisions_     = 16;
    int v_subdivisions_     = 12;
    int gizmo_subdivisions_ = 12;
    bool show_cage_handles_ = true;

    godot::Ref<godot::Material> material_override_;
    godot::Ref<godot::ArrayMesh> built_mesh_;
    godot::RID mesh_instance_rid_;

    void _on_cage_changed();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SplineCageNode3D();
    ~SplineCageNode3D() override;

    void set_cage_volume(const godot::Ref<SplineCageVolumeResource> &p_cage);
    [[nodiscard]] godot::Ref<SplineCageVolumeResource> get_cage_volume() const { return cage_volume_; }

    void set_u_subdivisions(int p_subdivs);
    [[nodiscard]] int get_u_subdivisions() const noexcept { return u_subdivisions_; }

    void set_v_subdivisions(int p_subdivs);
    [[nodiscard]] int get_v_subdivisions() const noexcept { return v_subdivisions_; }

    void set_gizmo_subdivisions(int p_subdivs);
    [[nodiscard]] int get_gizmo_subdivisions() const noexcept { return gizmo_subdivisions_; }

    void set_show_cage_handles(bool p_show);
    [[nodiscard]] bool get_show_cage_handles() const noexcept { return show_cage_handles_; }

    void set_material_override(const godot::Ref<godot::Material> &p_material);
    [[nodiscard]] godot::Ref<godot::Material> get_material_override() const { return material_override_; }

    [[nodiscard]] godot::Ref<godot::ArrayMesh> get_built_mesh() const { return built_mesh_; }
    [[nodiscard]] godot::Ref<godot::ConcavePolygonShape3D> bake_concave_collision_shape() const;
    [[nodiscard]] godot::Transform3D sample_world_frame(real_t p_u, real_t p_v) const;

    void rebuild_mesh();
};

} // namespace ideam::godot_ext

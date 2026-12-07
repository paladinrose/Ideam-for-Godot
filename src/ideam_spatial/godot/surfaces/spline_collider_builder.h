#pragma once

/**
 * @file spline_collider_builder.h
 * @brief Multi-strategy physics collider generator (`SplineColliderBuilder`).
 *
 * Generates Godot `Shape3D` colliders from meshes, `CSGSplineNode3D` hierarchies, and
 * skeleton export plans or neutral scaffold resources with zero compile-time coupling to
 * `godot/design/`:
 *   0. `COLLIDER_CONCAVE_TRIMESH`: Exact `ConcavePolygonShape3D` for static environments.
 *   1. `COLLIDER_CONVEX_HULL`: Fast `ConvexPolygonShape3D` for single dynamic rigid bodies.
 *   2. `COLLIDER_COMPOUND_HIERARCHY`: Per-positive-leaf convex hulls across a `CSGSplineNode3D` tree.
 *   3. `COLLIDER_RAGDOLL_PHYSICAL_BONES`: Bone-aligned capsules / spline-cage convex hulls + joint limits.
 *
 * @note Thread-safety: Creates Godot `Shape3D` resources and mutates `PhysicsBody3D` children;
 *       `sync_descriptors_to_physics_body` and `CSGSplineNode3D` traversal must run on the main thread.
 */

#include "export.h"
#include "godot/splines/spline_3d/csg_spline_node_3d.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/physics_body3d.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/shape3d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Strategy selector used by `SurfaceMeshNode3D` and `SplineColliderBuilder`.
 */
enum SplineColliderBakeMode : int32_t {
    COLLIDER_CONCAVE_TRIMESH        = 0,
    COLLIDER_CONVEX_HULL            = 1,
    COLLIDER_COMPOUND_HIERARCHY     = 2,
    COLLIDER_RAGDOLL_PHYSICAL_BONES = 3
};

/**
 * @brief Static helper class building Godot physics shapes and syncing `CollisionShape3D` nodes.
 */
class IDEAM_SPATIAL_API SplineColliderBuilder : public godot::RefCounted {
    GDCLASS(SplineColliderBuilder, godot::RefCounted)

protected:
    static void _bind_methods();

private:
    static void _collect_csg_leaf_colliders(
        const CSGSplineNode3D *p_node,
        const godot::Transform3D &p_local_to_root,
        godot::TypedArray<godot::Dictionary> &r_out
    );

public:
    SplineColliderBuilder() = default;
    ~SplineColliderBuilder() override = default;

    [[nodiscard]] static godot::Ref<godot::ConcavePolygonShape3D> build_trimesh_from_mesh(
        const godot::Ref<godot::ArrayMesh> &p_mesh
    );

    [[nodiscard]] static godot::Ref<godot::ConvexPolygonShape3D> build_convex_from_mesh(
        const godot::Ref<godot::ArrayMesh> &p_mesh,
        bool p_clean = true,
        bool p_simplify = true
    );

    /**
     * @brief Walks a `CSGSplineNode3D` hierarchy returning `{ "name", "shape", "transform" }`
     *        dictionaries for every positive CSG operand leaf.
     */
    [[nodiscard]] static godot::TypedArray<godot::Dictionary> build_compound_from_csg_hierarchy(
        const CSGSplineNode3D *p_root
    );

    /**
     * @brief Builds bone-aligned ragdoll collider descriptors from a data-driven skeleton plan
     *        array (entries may include optional `"spline_cage"` `SplineCageVolumeResource` or
     *        `"collider_half_extents"` fallback dimensions).
     */
    [[nodiscard]] static godot::TypedArray<godot::Dictionary> build_ragdoll_from_plan(
        const godot::TypedArray<godot::Dictionary> &p_skeleton_plan
    );

    /**
     * @brief Cycle-free dynamic bridge accepting a neutral `Resource` implementing
     *        `build_skeleton_export_plan()` (and optional `is_node_spline_cage` / `get_node_spline_cage`).
     */
    [[nodiscard]] static godot::TypedArray<godot::Dictionary> build_ragdoll_from_scaffold(
        const godot::Ref<godot::Resource> &p_scaffold
    );

    /**
     * @brief Replaces `ideam_collider_managed` `CollisionShape3D` children on `p_body` using
     *        the supplied collider descriptor dictionaries.
     * @return Number of `CollisionShape3D` children added.
     */
    static int sync_descriptors_to_physics_body(
        godot::PhysicsBody3D *p_body,
        const godot::TypedArray<godot::Dictionary> &p_descriptors
    );
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SplineColliderBakeMode);

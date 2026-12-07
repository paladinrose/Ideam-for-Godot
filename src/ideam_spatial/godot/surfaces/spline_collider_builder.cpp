#include "godot/surfaces/spline_collider_builder.h"

#include "godot/surfaces/surface_network_resource.h"
#include "godot/surfaces/surface_patch_resource.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void SplineColliderBuilder::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(COLLIDER_CONCAVE_TRIMESH);
    BIND_ENUM_CONSTANT(COLLIDER_CONVEX_HULL);
    BIND_ENUM_CONSTANT(COLLIDER_COMPOUND_HIERARCHY);
    BIND_ENUM_CONSTANT(COLLIDER_RAGDOLL_PHYSICAL_BONES);

    ClassDB::bind_static_method(
        "SplineColliderBuilder",
        D_METHOD("build_trimesh_from_mesh", "mesh"),
        &SplineColliderBuilder::build_trimesh_from_mesh
    );
    ClassDB::bind_static_method(
        "SplineColliderBuilder",
        D_METHOD("build_convex_from_mesh", "mesh", "clean", "simplify"),
        &SplineColliderBuilder::build_convex_from_mesh,
        DEFVAL(true),
        DEFVAL(true)
    );
    ClassDB::bind_static_method(
        "SplineColliderBuilder",
        D_METHOD("build_compound_from_csg_hierarchy", "root"),
        &SplineColliderBuilder::build_compound_from_csg_hierarchy
    );
    ClassDB::bind_static_method(
        "SplineColliderBuilder",
        D_METHOD("build_ragdoll_from_plan", "skeleton_plan"),
        &SplineColliderBuilder::build_ragdoll_from_plan
    );
    ClassDB::bind_static_method(
        "SplineColliderBuilder",
        D_METHOD("build_ragdoll_from_scaffold", "scaffold"),
        &SplineColliderBuilder::build_ragdoll_from_scaffold
    );
    ClassDB::bind_static_method(
        "SplineColliderBuilder",
        D_METHOD("sync_descriptors_to_physics_body", "body", "descriptors"),
        &SplineColliderBuilder::sync_descriptors_to_physics_body
    );
}

godot::Ref<godot::ConcavePolygonShape3D> SplineColliderBuilder::build_trimesh_from_mesh(
    const godot::Ref<godot::ArrayMesh> &p_mesh
) {
    if (p_mesh.is_null() || p_mesh->get_surface_count() == 0) {
        return godot::Ref<godot::ConcavePolygonShape3D>();
    }
    return p_mesh->create_trimesh_shape();
}

godot::Ref<godot::ConvexPolygonShape3D> SplineColliderBuilder::build_convex_from_mesh(
    const godot::Ref<godot::ArrayMesh> &p_mesh,
    bool p_clean,
    bool p_simplify
) {
    if (p_mesh.is_null() || p_mesh->get_surface_count() == 0) {
        return godot::Ref<godot::ConvexPolygonShape3D>();
    }
    return p_mesh->create_convex_shape(p_clean, p_simplify);
}

void SplineColliderBuilder::_collect_csg_leaf_colliders(
    const CSGSplineNode3D *p_node,
    const godot::Transform3D &p_local_to_root,
    godot::TypedArray<godot::Dictionary> &r_out
) {
    if (!p_node || !p_node->get_csg_enabled()) return;

    const CSGSplineOperation op = p_node->get_csg_operation();
    const bool is_subtractive   = (op == CSG_SPLINE_DIFFERENCE || op == CSG_SPLINE_SMOOTH_DIFFERENCE);

    if (!is_subtractive) {
        godot::Ref<godot::Shape3D> shape;
        if (auto cage = p_node->get_spline_cage_resource(); cage.is_valid()) {
            godot::Ref<godot::ArrayMesh> leaf_mesh = cage->build_array_mesh(10, 8);
            shape = build_convex_from_mesh(leaf_mesh, true, true);
        } else if (auto sp = p_node->get_spline_3d_resource(); sp.is_valid() && sp->get_point_count() >= 2) {
            godot::PackedVector3Array pts;
            const real_t r = p_node->get_tube_radius();
            constexpr int kSamples = 10;
            for (int i = 0; i <= kSamples; ++i) {
                const real_t t = static_cast<real_t>(i) / static_cast<real_t>(kSamples);
                const godot::Vector3 c = sp->sample(t, false);
                pts.append(c + godot::Vector3( r, 0, 0));
                pts.append(c + godot::Vector3(-r, 0, 0));
                pts.append(c + godot::Vector3(0,  r, 0));
                pts.append(c + godot::Vector3(0, -r, 0));
                pts.append(c + godot::Vector3(0, 0,  r));
                pts.append(c + godot::Vector3(0, 0, -r));
            }
            godot::Ref<godot::ConvexPolygonShape3D> hull;
            hull.instantiate();
            hull->set_points(pts);
            shape = hull;
        } else if (auto surf_res = p_node->get_surface_network_resource(); surf_res.is_valid()) {
            if (const auto *net = godot::Object::cast_to<SurfaceNetworkResource>(surf_res.ptr())) {
                shape = build_convex_from_mesh(net->build_array_mesh(2), true, true);
            } else if (const auto *patch = godot::Object::cast_to<SurfacePatchResource>(surf_res.ptr())) {
                shape = build_convex_from_mesh(patch->build_array_mesh(2), true, true);
            }
        }

        if (shape.is_valid()) {
            godot::Dictionary d;
            d["name"]      = godot::String(p_node->get_name()) + "_Collider";
            d["shape"]     = shape;
            d["transform"] = p_local_to_root;
            r_out.append(d);
        }
    }

    const int cc = p_node->get_child_count();
    for (int i = 0; i < cc; ++i) {
        if (auto *child = godot::Object::cast_to<CSGSplineNode3D>(p_node->get_child(i))) {
            _collect_csg_leaf_colliders(child, p_local_to_root * child->get_transform(), r_out);
        }
    }
}

godot::TypedArray<godot::Dictionary> SplineColliderBuilder::build_compound_from_csg_hierarchy(
    const CSGSplineNode3D *p_root
) {
    godot::TypedArray<godot::Dictionary> out;
    if (!p_root) return out;
    _collect_csg_leaf_colliders(p_root, godot::Transform3D(), out);
    return out;
}

namespace {

[[nodiscard]] godot::Dictionary make_ragdoll_descriptor_entry(
    const godot::Dictionary &p_entry,
    const godot::Ref<SplineCageVolumeResource> &p_override_cage
) {
    const godot::Vector3 ext = p_entry.get("collider_half_extents", godot::Vector3(0.1f, 0.15f, 0.1f));

    godot::Ref<godot::Shape3D> shape;
    godot::Ref<SplineCageVolumeResource> cage = p_override_cage;
    if (cage.is_null() && p_entry.has("spline_cage")) {
        cage = p_entry["spline_cage"];
    }
    if (cage.is_valid()) {
        shape = SplineColliderBuilder::build_convex_from_mesh(cage->build_array_mesh(10, 8), true, true);
    }
    if (shape.is_null()) {
        godot::Ref<godot::CapsuleShape3D> cap;
        cap.instantiate();
        const real_t radius = std::max(static_cast<real_t>(0.02), static_cast<real_t>((ext.x + ext.z) * 0.5));
        const real_t height = std::max(radius * static_cast<real_t>(2.02), static_cast<real_t>(ext.y * 2.0));
        cap->set_radius(radius);
        cap->set_height(height);
        shape = cap;
    }

    godot::Dictionary desc;
    desc["name"]                  = godot::String(p_entry.get("bone_name", "Bone")) + "_Collider";
    desc["bone_name"]             = p_entry.get("bone_name", "Bone");
    desc["shape"]                 = shape;
    desc["transform"]             = p_entry.get("rest_world_transform", godot::Transform3D());
    desc["mass_kg"]               = p_entry.get("mass_kg", 1.0);
    desc["joint_limit_lower_deg"] = p_entry.get("joint_limit_lower_deg", -45.0);
    desc["joint_limit_upper_deg"] = p_entry.get("joint_limit_upper_deg", 45.0);
    desc["joint_axis_index"]      = p_entry.get("joint_axis_index", 0);
    return desc;
}

} // namespace

godot::TypedArray<godot::Dictionary> SplineColliderBuilder::build_ragdoll_from_plan(
    const godot::TypedArray<godot::Dictionary> &p_skeleton_plan
) {
    godot::TypedArray<godot::Dictionary> out;
    for (int64_t i = 0; i < p_skeleton_plan.size(); ++i) {
        const godot::Dictionary b = p_skeleton_plan[i];
        out.append(make_ragdoll_descriptor_entry(b, godot::Ref<SplineCageVolumeResource>()));
    }
    return out;
}

godot::TypedArray<godot::Dictionary> SplineColliderBuilder::build_ragdoll_from_scaffold(
    const godot::Ref<godot::Resource> &p_scaffold
) {
    godot::TypedArray<godot::Dictionary> out;
    if (p_scaffold.is_null() || !p_scaffold->has_method("build_skeleton_export_plan")) {
        return out;
    }

    const godot::Variant plan_var = p_scaffold->call("build_skeleton_export_plan");
    if (plan_var.get_type() != godot::Variant::ARRAY) {
        return out;
    }
    const godot::Array plan = plan_var;

    const bool has_cage_query = p_scaffold->has_method("is_node_spline_cage") && p_scaffold->has_method("get_node_spline_cage");
    for (int64_t i = 0; i < plan.size(); ++i) {
        const godot::Dictionary b = plan[i];
        godot::Ref<SplineCageVolumeResource> cage;
        if (has_cage_query) {
            const int node_id = static_cast<int>(static_cast<int64_t>(b.get("node_id", -1)));
            if (bool(p_scaffold->call("is_node_spline_cage", node_id))) {
                cage = p_scaffold->call("get_node_spline_cage", node_id);
            }
        }
        out.append(make_ragdoll_descriptor_entry(b, cage));
    }
    return out;
}

int SplineColliderBuilder::sync_descriptors_to_physics_body(
    godot::PhysicsBody3D *p_body,
    const godot::TypedArray<godot::Dictionary> &p_descriptors
) {
    if (!p_body) return 0;

    // Remove previously managed CollisionShape3D children without touching user-authored ones.
    for (int i = p_body->get_child_count() - 1; i >= 0; --i) {
        godot::Node *c = p_body->get_child(i);
        if (c && c->has_meta("ideam_collider_managed")) {
            p_body->remove_child(c);
            c->queue_free();
        }
    }

    int created = 0;
    for (int64_t i = 0; i < p_descriptors.size(); ++i) {
        const godot::Dictionary d = p_descriptors[i];
        godot::Ref<godot::Shape3D> shape = d.get("shape", godot::Variant());
        if (shape.is_null()) continue;

        auto *col = memnew(godot::CollisionShape3D);
        col->set_name(godot::String(d.get("name", "IdeamCollider")));
        col->set_shape(shape);
        col->set_transform(godot::Transform3D(d.get("transform", godot::Transform3D())));
        col->set_meta("ideam_collider_managed", true);
        p_body->add_child(col);
        if (p_body->get_owner()) {
            col->set_owner(p_body->get_owner());
        }
        ++created;
    }
    return created;
}

} // namespace ideam::godot_ext

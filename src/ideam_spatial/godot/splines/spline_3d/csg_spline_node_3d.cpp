#include "godot/splines/spline_3d/csg_spline_node_3d.h"

#include "godot/mesh/surface_mesh_upload.h"
#include "godot/mesh/surface_quad_mesh_provider.h"

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] core::SurfaceQuadMesh3D<real_t> extract_quad_mesh_from_godot_mesh(const godot::Mesh *p_mesh) {
    core::SurfaceQuadMesh3D<real_t> out;
    if (!p_mesh || p_mesh->get_surface_count() <= 0) {
        return out;
    }

    const godot::Array arrays = p_mesh->surface_get_arrays(0);
    if (arrays.size() <= godot::Mesh::ARRAY_VERTEX) {
        return out;
    }

    const godot::PackedVector3Array verts = arrays[godot::Mesh::ARRAY_VERTEX];
    if (verts.is_empty()) {
        return out;
    }

    out.positions.reserve(static_cast<size_t>(verts.size()));
    for (int64_t i = 0; i < verts.size(); ++i) {
        out.positions.push_back(SurfaceMeshUpload::to_glm<real_t>(verts[i]));
    }

    if (arrays.size() > godot::Mesh::ARRAY_INDEX && arrays[godot::Mesh::ARRAY_INDEX].get_type() == godot::Variant::PACKED_INT32_ARRAY) {
        const godot::PackedInt32Array indices = arrays[godot::Mesh::ARRAY_INDEX];
        const int64_t tri_count = indices.size() / 3;
        out.quads.reserve(static_cast<size_t>(tri_count));
        for (int64_t t = 0; t + 2 < indices.size(); t += 3) {
            const uint32_t i0 = static_cast<uint32_t>(std::max<int32_t>(0, indices[t]));
            const uint32_t i1 = static_cast<uint32_t>(std::max<int32_t>(0, indices[t + 1]));
            const uint32_t i2 = static_cast<uint32_t>(std::max<int32_t>(0, indices[t + 2]));
            out.quads.emplace_back(i0, i1, i2, i2);
        }
    } else {
        const int64_t tri_count = verts.size() / 3;
        out.quads.reserve(static_cast<size_t>(tri_count));
        for (int64_t t = 0; t + 2 < verts.size(); t += 3) {
            const uint32_t i0 = static_cast<uint32_t>(t);
            const uint32_t i1 = static_cast<uint32_t>(t + 1);
            const uint32_t i2 = static_cast<uint32_t>(t + 2);
            out.quads.emplace_back(i0, i1, i2, i2);
        }
    }

    return out;
}

} // namespace

void CSGSplineNode3D::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(CSG_SPLINE_UNION);
    BIND_ENUM_CONSTANT(CSG_SPLINE_INTERSECTION);
    BIND_ENUM_CONSTANT(CSG_SPLINE_DIFFERENCE);
    BIND_ENUM_CONSTANT(CSG_SPLINE_XOR);
    BIND_ENUM_CONSTANT(CSG_SPLINE_SMOOTH_UNION);
    BIND_ENUM_CONSTANT(CSG_SPLINE_SMOOTH_DIFFERENCE);

    // --- CSG Operation & State ---
    ClassDB::bind_method(D_METHOD("set_csg_operation", "operation"), &CSGSplineNode3D::set_csg_operation);
    ClassDB::bind_method(D_METHOD("get_csg_operation"), &CSGSplineNode3D::get_csg_operation);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "csg_operation",
            PROPERTY_HINT_ENUM,
            "Combine (Union),Intersection,Subtract (Difference),Non-Intersection (XOR),Smooth Union,Smooth Subtract"
        ),
        "set_csg_operation",
        "get_csg_operation"
    );

    ClassDB::bind_method(D_METHOD("set_smooth_blend_radius", "radius"), &CSGSplineNode3D::set_smooth_blend_radius);
    ClassDB::bind_method(D_METHOD("get_smooth_blend_radius"), &CSGSplineNode3D::get_smooth_blend_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "smooth_blend_radius", PROPERTY_HINT_RANGE, "0.0,2.0,0.005"), "set_smooth_blend_radius", "get_smooth_blend_radius");

    ClassDB::bind_method(D_METHOD("set_csg_enabled", "enabled"), &CSGSplineNode3D::set_csg_enabled);
    ClassDB::bind_method(D_METHOD("get_csg_enabled"), &CSGSplineNode3D::get_csg_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "csg_enabled"), "set_csg_enabled", "get_csg_enabled");

    ClassDB::bind_method(D_METHOD("set_invert_volume", "invert"), &CSGSplineNode3D::set_invert_volume);
    ClassDB::bind_method(D_METHOD("get_invert_volume"), &CSGSplineNode3D::get_invert_volume);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "invert_volume"), "set_invert_volume", "get_invert_volume");

    // --- Operand Sources ---
    ADD_GROUP("Operand Source", "");

    ClassDB::bind_method(D_METHOD("set_spline_cage_resource", "cage"), &CSGSplineNode3D::set_spline_cage_resource);
    ClassDB::bind_method(D_METHOD("get_spline_cage_resource"), &CSGSplineNode3D::get_spline_cage_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "spline_cage_resource", PROPERTY_HINT_RESOURCE_TYPE, "SplineCageVolumeResource"),
        "set_spline_cage_resource",
        "get_spline_cage_resource"
    );

    ClassDB::bind_method(D_METHOD("set_spline_3d_resource", "spline"), &CSGSplineNode3D::set_spline_3d_resource);
    ClassDB::bind_method(D_METHOD("get_spline_3d_resource"), &CSGSplineNode3D::get_spline_3d_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "spline_3d_resource", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"),
        "set_spline_3d_resource",
        "get_spline_3d_resource"
    );

    ClassDB::bind_method(D_METHOD("set_tube_radius", "radius"), &CSGSplineNode3D::set_tube_radius);
    ClassDB::bind_method(D_METHOD("get_tube_radius"), &CSGSplineNode3D::get_tube_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tube_radius", PROPERTY_HINT_RANGE, "0.005,5.0,0.005"), "set_tube_radius", "get_tube_radius");

    ClassDB::bind_method(D_METHOD("set_sample_subdivisions", "subdivisions"), &CSGSplineNode3D::set_sample_subdivisions);
    ClassDB::bind_method(D_METHOD("get_sample_subdivisions"), &CSGSplineNode3D::get_sample_subdivisions);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "sample_subdivisions", PROPERTY_HINT_RANGE, "6,24,1"), "set_sample_subdivisions", "get_sample_subdivisions");

    ClassDB::bind_method(D_METHOD("set_surface_network_resource", "network"), &CSGSplineNode3D::set_surface_network_resource);
    ClassDB::bind_method(D_METHOD("get_surface_network_resource"), &CSGSplineNode3D::get_surface_network_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "surface_network_resource", PROPERTY_HINT_RESOURCE_TYPE, "Resource"),
        "set_surface_network_resource",
        "get_surface_network_resource"
    );

    // --- Decoupled Output Bridge ---
    ADD_GROUP("Output Bridge", "");

    ClassDB::bind_method(D_METHOD("set_output_surface_network", "output"), &CSGSplineNode3D::set_output_surface_network);
    ClassDB::bind_method(D_METHOD("get_output_surface_network"), &CSGSplineNode3D::get_output_surface_network);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "output_surface_network", PROPERTY_HINT_RESOURCE_TYPE, "Resource"),
        "set_output_surface_network",
        "get_output_surface_network"
    );

    ClassDB::bind_method(D_METHOD("set_sync_to_output_resource", "sync"), &CSGSplineNode3D::set_sync_to_output_resource);
    ClassDB::bind_method(D_METHOD("get_sync_to_output_resource"), &CSGSplineNode3D::get_sync_to_output_resource);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "sync_to_output_resource"), "set_sync_to_output_resource", "get_sync_to_output_resource");

    // --- Editor Preview ---
    ADD_GROUP("Editor Preview", "preview_");

    ClassDB::bind_method(D_METHOD("set_draw_editor_preview", "draw"), &CSGSplineNode3D::set_draw_editor_preview);
    ClassDB::bind_method(D_METHOD("get_draw_editor_preview"), &CSGSplineNode3D::get_draw_editor_preview);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "preview_enabled"), "set_draw_editor_preview", "get_draw_editor_preview");

    ClassDB::bind_method(D_METHOD("set_show_intersection_seams", "show"), &CSGSplineNode3D::set_show_intersection_seams);
    ClassDB::bind_method(D_METHOD("get_show_intersection_seams"), &CSGSplineNode3D::get_show_intersection_seams);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "preview_show_seams"), "set_show_intersection_seams", "get_show_intersection_seams");

    ClassDB::bind_method(D_METHOD("set_seam_preview_resolution", "res"), &CSGSplineNode3D::set_seam_preview_resolution);
    ClassDB::bind_method(D_METHOD("get_seam_preview_resolution"), &CSGSplineNode3D::get_seam_preview_resolution);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "preview_seam_resolution", PROPERTY_HINT_RANGE, "6,32,1"), "set_seam_preview_resolution", "get_seam_preview_resolution");

    // --- Evaluation API ---
    ClassDB::bind_method(D_METHOD("rebuild_csg"), &CSGSplineNode3D::rebuild_csg);
    ClassDB::bind_method(D_METHOD("is_csg_root"), &CSGSplineNode3D::is_csg_root);
    ClassDB::bind_method(D_METHOD("evaluate_sdf", "local_pos"), &CSGSplineNode3D::evaluate_sdf);
    ClassDB::bind_method(D_METHOD("evaluate_normal", "local_pos"), &CSGSplineNode3D::evaluate_normal);
    ClassDB::bind_method(D_METHOD("is_point_inside", "local_pos"), &CSGSplineNode3D::is_point_inside);
    ClassDB::bind_method(D_METHOD("get_evaluated_aabb"), &CSGSplineNode3D::get_evaluated_aabb);
    ClassDB::bind_method(D_METHOD("get_leaf_count"), &CSGSplineNode3D::get_leaf_count);
    ClassDB::bind_method(D_METHOD("get_op_count"), &CSGSplineNode3D::get_op_count);
    ClassDB::bind_method(D_METHOD("get_intersection_seam_segments"), &CSGSplineNode3D::get_intersection_seam_segments);
    ClassDB::bind_method(D_METHOD("get_hierarchy_summary"), &CSGSplineNode3D::get_hierarchy_summary);

    ClassDB::bind_method(D_METHOD("_on_operand_changed"), &CSGSplineNode3D::_on_operand_changed);

    ADD_SIGNAL(MethodInfo("csg_rebuilt"));
}

CSGSplineNode3D::CSGSplineNode3D() {
    set_notify_transform(true);
}

CSGSplineNode3D::~CSGSplineNode3D() {
    _disconnect_resource(spline_cage_resource_);
    _disconnect_resource(spline_3d_resource_);
    _disconnect_resource(surface_network_resource_);
}

void CSGSplineNode3D::_connect_resource(const godot::Ref<godot::Resource> &p_res) {
    if (p_res.is_null()) return;
    const godot::Callable cb(this, "_on_operand_changed");
    if (!p_res->is_connected("changed", cb)) {
        p_res->connect("changed", cb);
    }
}

void CSGSplineNode3D::_disconnect_resource(const godot::Ref<godot::Resource> &p_res) {
    if (p_res.is_null()) return;
    const godot::Callable cb(this, "_on_operand_changed");
    if (p_res->is_connected("changed", cb)) {
        p_res->disconnect("changed", cb);
    }
}

void CSGSplineNode3D::_on_operand_changed() {
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::_mark_dirty_and_propagate() {
    cache_dirty_ = true;
    update_gizmos();

    godot::Node *parent = get_parent();
    while (parent) {
        if (auto *csg_parent = godot::Object::cast_to<CSGSplineNode3D>(parent)) {
            csg_parent->cache_dirty_ = true;
            csg_parent->update_gizmos();
        } else {
            break;
        }
        parent = parent->get_parent();
    }
}

void CSGSplineNode3D::_notification(int p_what) {
    switch (p_what) {
        case NOTIFICATION_TRANSFORM_CHANGED:
        case NOTIFICATION_CHILD_ORDER_CHANGED:
        case NOTIFICATION_ENTER_TREE:
        case NOTIFICATION_EXIT_TREE:
            _mark_dirty_and_propagate();
            break;
        default:
            break;
    }
}

glm::mat<4, 4, real_t> CSGSplineNode3D::_gd_xform_to_glm(const godot::Transform3D &p_xf) noexcept {
    glm::mat<4, 4, real_t> m(static_cast<real_t>(1));
    const godot::Vector3 c0 = p_xf.basis.get_column(0);
    const godot::Vector3 c1 = p_xf.basis.get_column(1);
    const godot::Vector3 c2 = p_xf.basis.get_column(2);
    const godot::Vector3 o  = p_xf.origin;
    m[0] = glm::vec<4, real_t>(c0.x, c0.y, c0.z, static_cast<real_t>(0));
    m[1] = glm::vec<4, real_t>(c1.x, c1.y, c1.z, static_cast<real_t>(0));
    m[2] = glm::vec<4, real_t>(c2.x, c2.y, c2.z, static_cast<real_t>(0));
    m[3] = glm::vec<4, real_t>(o.x,  o.y,  o.z,  static_cast<real_t>(1));
    return m;
}

core::CSGSplineNodeDesc<real_t> CSGSplineNode3D::_build_node_desc(const godot::Transform3D &p_local_to_root) const {
    core::CSGSplineNodeDesc<real_t> desc{};
    desc.operation           = static_cast<core::CSGSplineOperation3D>(csg_operation_);
    desc.smooth_blend_radius = smooth_blend_radius_;
    desc.enabled             = csg_enabled_;
    desc.invert_volume       = invert_volume_;
    desc.local_to_root       = _gd_xform_to_glm(p_local_to_root);
    desc.sample_subdivisions = static_cast<uint32_t>(std::clamp(sample_subdivisions_, 6, 24));
    desc.tube_radius         = tube_radius_;

    if (spline_cage_resource_.is_valid() && spline_cage_resource_->get_meridian_count() >= 2) {
        desc.has_own_operand = true;
        desc.leaf_kind       = core::CSGSplineLeafKind::SPLINE_CAGE;
        desc.cage            = spline_cage_resource_->get_core_cage();
    } else if (spline_3d_resource_.is_valid() && spline_3d_resource_->get_point_count() >= 2) {
        desc.has_own_operand = true;
        desc.leaf_kind       = core::CSGSplineLeafKind::SWEPT_TUBE;
        desc.tube_spline     = spline_3d_resource_->get_core_spline();
    } else if (surface_network_resource_.is_valid()) {
        if (const auto *provider = dynamic_cast<const ISurfaceQuadMeshProvider *>(surface_network_resource_.ptr())) {
            if (provider->has_surface_quad_mesh()) {
                desc.has_own_operand = true;
                desc.leaf_kind       = core::CSGSplineLeafKind::SURFACE_MESH_PROXY;
                desc.mesh_proxy      = provider->build_surface_quad_mesh(1u);
            }
        } else if (const auto *mesh = godot::Object::cast_to<godot::Mesh>(surface_network_resource_.ptr())) {
            core::SurfaceQuadMesh3D<real_t> qmesh = extract_quad_mesh_from_godot_mesh(mesh);
            if (!qmesh.positions.empty() && !qmesh.quads.empty()) {
                desc.has_own_operand = true;
                desc.leaf_kind       = core::CSGSplineLeafKind::SURFACE_MESH_PROXY;
                desc.mesh_proxy      = std::move(qmesh);
            }
        }
    }

    const int child_count = get_child_count();
    for (int i = 0; i < child_count; ++i) {
        if (auto *child_csg = godot::Object::cast_to<CSGSplineNode3D>(get_child(i))) {
            if (!child_csg->get_csg_enabled()) continue;
            const godot::Transform3D child_to_root = p_local_to_root * child_csg->get_transform();
            desc.children.push_back(child_csg->_build_node_desc(child_to_root));
        }
    }

    return desc;
}

void CSGSplineNode3D::_rebuild_if_dirty() const {
    if (!cache_dirty_) return;
    const core::CSGSplineNodeDesc<real_t> root_desc = _build_node_desc(godot::Transform3D());
    compiled_tree_.compile(root_desc);
    cache_dirty_ = false;
}

void CSGSplineNode3D::rebuild_csg() {
    cache_dirty_ = true;
    _rebuild_if_dirty();
    update_gizmos();
    emit_signal("csg_rebuilt");
}

bool CSGSplineNode3D::is_csg_root() const {
    return godot::Object::cast_to<CSGSplineNode3D>(get_parent()) == nullptr;
}

const core::CSGSplineTree3D<real_t> &CSGSplineNode3D::get_compiled_tree() const {
    _rebuild_if_dirty();
    return compiled_tree_;
}

void CSGSplineNode3D::set_csg_operation(CSGSplineOperation p_op) {
    csg_operation_ = p_op;
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_smooth_blend_radius(real_t p_radius) {
    smooth_blend_radius_ = std::max(static_cast<real_t>(0.0), p_radius);
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_csg_enabled(bool p_enabled) {
    csg_enabled_ = p_enabled;
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_invert_volume(bool p_invert) {
    invert_volume_ = p_invert;
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_spline_cage_resource(const godot::Ref<SplineCageVolumeResource> &p_cage) {
    _disconnect_resource(spline_cage_resource_);
    spline_cage_resource_ = p_cage;
    _connect_resource(spline_cage_resource_);
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_spline_3d_resource(const godot::Ref<Spline3DResource> &p_spline) {
    _disconnect_resource(spline_3d_resource_);
    spline_3d_resource_ = p_spline;
    _connect_resource(spline_3d_resource_);
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_tube_radius(real_t p_radius) {
    tube_radius_ = std::max(static_cast<real_t>(0.005), p_radius);
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_sample_subdivisions(int p_subdivs) {
    sample_subdivisions_ = std::clamp(p_subdivs, 6, 24);
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_surface_network_resource(const godot::Ref<godot::Resource> &p_net) {
    _disconnect_resource(surface_network_resource_);
    surface_network_resource_ = p_net;
    _connect_resource(surface_network_resource_);
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_output_surface_network(const godot::Ref<godot::Resource> &p_output) {
    output_surface_network_ = p_output;
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_sync_to_output_resource(bool p_sync) {
    sync_to_output_resource_ = p_sync;
    _mark_dirty_and_propagate();
}

void CSGSplineNode3D::set_draw_editor_preview(bool p_draw) {
    draw_editor_preview_ = p_draw;
    update_gizmos();
}

void CSGSplineNode3D::set_show_intersection_seams(bool p_show) {
    show_intersection_seams_ = p_show;
    update_gizmos();
}

void CSGSplineNode3D::set_seam_preview_resolution(int p_res) {
    seam_preview_resolution_ = std::clamp(p_res, 6, 32);
    update_gizmos();
}

real_t CSGSplineNode3D::evaluate_sdf(const godot::Vector3 &p_local_pos) const {
    _rebuild_if_dirty();
    return compiled_tree_.evaluate_sdf(
        glm::vec<3, real_t>(static_cast<real_t>(p_local_pos.x), static_cast<real_t>(p_local_pos.y), static_cast<real_t>(p_local_pos.z))
    );
}

godot::Vector3 CSGSplineNode3D::evaluate_normal(const godot::Vector3 &p_local_pos) const {
    _rebuild_if_dirty();
    const auto n = compiled_tree_.evaluate_gradient(
        glm::vec<3, real_t>(static_cast<real_t>(p_local_pos.x), static_cast<real_t>(p_local_pos.y), static_cast<real_t>(p_local_pos.z))
    );
    return godot::Vector3(static_cast<float>(n.x), static_cast<float>(n.y), static_cast<float>(n.z));
}

bool CSGSplineNode3D::is_point_inside(const godot::Vector3 &p_local_pos) const {
    return evaluate_sdf(p_local_pos) <= static_cast<real_t>(0.0);
}

godot::AABB CSGSplineNode3D::get_evaluated_aabb() const {
    _rebuild_if_dirty();
    if (!compiled_tree_.has_bounds()) {
        return godot::AABB();
    }
    const auto bmin = compiled_tree_.get_bounds_min();
    const auto bmax = compiled_tree_.get_bounds_max();
    const godot::Vector3 pos(static_cast<float>(bmin.x), static_cast<float>(bmin.y), static_cast<float>(bmin.z));
    const godot::Vector3 size(
        static_cast<float>(bmax.x - bmin.x),
        static_cast<float>(bmax.y - bmin.y),
        static_cast<float>(bmax.z - bmin.z)
    );
    return godot::AABB(pos, size);
}

int CSGSplineNode3D::get_leaf_count() const {
    _rebuild_if_dirty();
    return static_cast<int>(compiled_tree_.get_leaf_count());
}

int CSGSplineNode3D::get_op_count() const {
    _rebuild_if_dirty();
    return static_cast<int>(compiled_tree_.get_op_count());
}

godot::PackedVector3Array CSGSplineNode3D::get_intersection_seam_segments() const {
    _rebuild_if_dirty();
    const auto segs = compiled_tree_.extract_intersection_seam_segments(static_cast<uint32_t>(seam_preview_resolution_));
    godot::PackedVector3Array out;
    out.resize(static_cast<int64_t>(segs.size()) * 2);
    int64_t w = 0;
    for (const auto &s : segs) {
        out.set(w++, godot::Vector3(static_cast<float>(s.first.x),  static_cast<float>(s.first.y),  static_cast<float>(s.first.z)));
        out.set(w++, godot::Vector3(static_cast<float>(s.second.x), static_cast<float>(s.second.y), static_cast<float>(s.second.z)));
    }
    return out;
}

godot::Dictionary CSGSplineNode3D::get_hierarchy_summary() const {
    _rebuild_if_dirty();
    godot::Dictionary d;
    d["is_root"]     = is_csg_root();
    d["leaf_count"]  = static_cast<int64_t>(compiled_tree_.get_leaf_count());
    d["op_count"]    = static_cast<int64_t>(compiled_tree_.get_op_count());
    d["aabb"]        = get_evaluated_aabb();
    d["is_valid"]    = compiled_tree_.is_valid();
    return d;
}

} // namespace ideam::godot_ext

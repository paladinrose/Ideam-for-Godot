#include "godot/geometry/resources/sdf_field_resource.h"
#include "core/geometry/sdf_mesh_baker.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

namespace ideam::godot_ext {

core::SDFOpCode SDFFieldResource::_to_opcode(int p_mode) noexcept {
    switch (p_mode) {
        case COMBINE_UNION:               return core::SDFOpCode::OP_UNION;
        case COMBINE_SUBTRACTION:         return core::SDFOpCode::OP_SUBTRACTION;
        case COMBINE_INTERSECTION:        return core::SDFOpCode::OP_INTERSECTION;
        case COMBINE_XOR:                 return core::SDFOpCode::OP_XOR;
        case COMBINE_SMOOTH_UNION:        return core::SDFOpCode::OP_SMOOTH_UNION;
        case COMBINE_SMOOTH_SUBTRACTION:  return core::SDFOpCode::OP_SMOOTH_SUBTRACTION;
        case COMBINE_SMOOTH_INTERSECTION: return core::SDFOpCode::OP_SMOOTH_INTERSECTION;
        default:                          return core::SDFOpCode::OP_UNION;
    }
}

void SDFFieldResource::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(COMBINE_UNION);
    BIND_ENUM_CONSTANT(COMBINE_SUBTRACTION);
    BIND_ENUM_CONSTANT(COMBINE_INTERSECTION);
    BIND_ENUM_CONSTANT(COMBINE_XOR);
    BIND_ENUM_CONSTANT(COMBINE_SMOOTH_UNION);
    BIND_ENUM_CONSTANT(COMBINE_SMOOTH_SUBTRACTION);
    BIND_ENUM_CONSTANT(COMBINE_SMOOTH_INTERSECTION);

    ClassDB::bind_method(D_METHOD("clear_field"), &SDFFieldResource::clear_field);
    ClassDB::bind_method(
        D_METHOD("add_sphere_3d", "center", "radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_sphere_3d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_box_3d", "center", "half_extents", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_box_3d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_rounded_box_3d", "center", "half_extents", "rounding", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_rounded_box_3d,
        DEFVAL(0.05f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_capsule_3d", "a", "b", "radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_capsule_3d,
        DEFVAL(0.1f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_torus_3d", "center", "major_radius", "minor_radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_torus_3d,
        DEFVAL(0.5f), DEFVAL(0.15f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_cylinder_3d", "center", "radius", "half_height", "rounding", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_cylinder_3d,
        DEFVAL(0.3f), DEFVAL(0.5f), DEFVAL(0.0f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_ellipsoid_3d", "center", "radii", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_ellipsoid_3d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_circle_2d", "center", "radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_circle_2d,
        DEFVAL(0.5f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_box_2d", "center", "half_extents", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_box_2d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("combine_last", "combine", "smooth_k", "style_slot"),
        &SDFFieldResource::combine_last,
        DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f), DEFVAL(0)
    );

    // 4-Domain Emitters
    ClassDB::bind_method(
        D_METHOD("compile_from_polygon_2d", "polygon", "rounding", "style_slot"),
        &SDFFieldResource::compile_from_polygon_2d,
        DEFVAL(0.0f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_vector_graphic", "graphic"),
        &SDFFieldResource::compile_from_vector_graphic
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_spline_2d", "spline", "radius", "closed_polygon", "style_slot", "subdivisions"),
        &SDFFieldResource::compile_from_spline_2d,
        DEFVAL(0.05f), DEFVAL(true), DEFVAL(0), DEFVAL(12)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_spline_3d", "spline", "radius", "style_slot", "subdivisions", "smooth_k"),
        &SDFFieldResource::compile_from_spline_3d,
        DEFVAL(0.1f), DEFVAL(0), DEFVAL(12), DEFVAL(0.02f)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_csg_spline_node", "node", "style_slot"),
        &SDFFieldResource::compile_from_csg_spline_node,
        DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_wallpaper_tiling", "tiling", "style_slot", "subdivisions", "with_wallpaper_fold"),
        &SDFFieldResource::compile_from_wallpaper_tiling,
        DEFVAL(0), DEFVAL(8), DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_form_scaffold", "scaffold", "smooth_k"),
        &SDFFieldResource::compile_from_form_scaffold,
        DEFVAL(0.04f)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_metamorphic_scaffold", "scaffold", "mutation", "phase", "smooth_k"),
        &SDFFieldResource::compile_from_metamorphic_scaffold,
        DEFVAL(1.0f), DEFVAL(0.04f)
    );
    ClassDB::bind_method(
        D_METHOD("subtract_aperture_cutout", "local_center", "half_extents", "wall_thickness", "arch_crown_radius", "wall_transform", "style_slot"),
        &SDFFieldResource::subtract_aperture_cutout,
        DEFVAL(0.30f), DEFVAL(0.0f), DEFVAL(Transform3D()), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_blueprint", "blueprint", "wall_style_slot"),
        &SDFFieldResource::compile_from_blueprint,
        DEFVAL(0)
    );

    // Appendable Deltas
    ClassDB::bind_method(
        D_METHOD("append_delta_carve_sphere", "center", "radius", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_carve_sphere,
        DEFVAL(0.25f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("append_delta_carve_box", "center", "half_extents", "rounding", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_carve_box,
        DEFVAL(0.02f), DEFVAL(0.0f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("append_delta_carve_capsule", "a", "b", "radius", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_carve_capsule,
        DEFVAL(0.15f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("append_delta_union_sphere", "center", "radius", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_union_sphere,
        DEFVAL(0.25f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("clear_deltas"), &SDFFieldResource::clear_deltas);

    // Evaluation & Introspection
    ClassDB::bind_method(D_METHOD("evaluate_sdf_3d", "pos"), &SDFFieldResource::evaluate_sdf_3d);
    ClassDB::bind_method(D_METHOD("evaluate_sample_3d", "pos"), &SDFFieldResource::evaluate_sample_3d);
    ClassDB::bind_method(
        D_METHOD("evaluate_gradient_3d", "pos", "epsilon"),
        &SDFFieldResource::evaluate_gradient_3d,
        DEFVAL(0.001f)
    );
    ClassDB::bind_method(D_METHOD("evaluate_sdf_2d", "pos"), &SDFFieldResource::evaluate_sdf_2d);
    ClassDB::bind_method(D_METHOD("get_bounds_3d"), &SDFFieldResource::get_bounds_3d);
    ClassDB::bind_method(D_METHOD("get_base_op_count"), &SDFFieldResource::get_base_op_count);
    ClassDB::bind_method(D_METHOD("get_delta_op_count"), &SDFFieldResource::get_delta_op_count);
    ClassDB::bind_method(D_METHOD("get_payload_count"), &SDFFieldResource::get_payload_count);
    ClassDB::bind_method(D_METHOD("get_revision"), &SDFFieldResource::get_revision);

    // GPU Packing & Baking
    ClassDB::bind_method(D_METHOD("pack_instructions_ssbo"), &SDFFieldResource::pack_instructions_ssbo);
    ClassDB::bind_method(D_METHOD("pack_payloads_ssbo"), &SDFFieldResource::pack_payloads_ssbo);
    ClassDB::bind_method(D_METHOD("build_instruction_texture_image"), &SDFFieldResource::build_instruction_texture_image);
    ClassDB::bind_method(D_METHOD("build_payload_texture_image"), &SDFFieldResource::build_payload_texture_image);
    ClassDB::bind_method(
        D_METHOD("bake_array_mesh", "resolution", "bounds_override"),
        &SDFFieldResource::bake_array_mesh,
        DEFVAL(24), DEFVAL(AABB())
    );
    ClassDB::bind_method(
        D_METHOD("bake_to_sdf_grid_2d", "resolution", "bounds"),
        &SDFFieldResource::bake_to_sdf_grid_2d,
        DEFVAL(Vector2i(64, 64)), DEFVAL(Rect2(-2.0f, -2.0f, 4.0f, 4.0f))
    );
    ClassDB::bind_method(
        D_METHOD("bake_3d_distance_field_bytes", "resolution", "bounds"),
        &SDFFieldResource::bake_3d_distance_field_bytes,
        DEFVAL(Vector3i(16, 16, 16)), DEFVAL(AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2)))
    );
}

godot::Rect2 SDFFieldResource::get_bounds_2d() const {
    const auto &s = compiler_.get_stream();
    const glm::vec3 mn = s.bounds_min();
    const glm::vec3 mx = s.bounds_max();
    return godot::Rect2(mn.x, mn.y, std::max(0.01f, mx.x - mn.x), std::max(0.01f, mx.y - mn.y));
}

godot::Dictionary SDFFieldResource::get_snapshot_state() const {
    godot::Dictionary d;
    d["base_op_count"]  = get_base_op_count();
    d["delta_op_count"] = get_delta_op_count();
    d["payload_count"]  = get_payload_count();
    d["bounds_3d"]      = get_bounds_3d();
    d["instructions"]   = pack_instructions_ssbo();
    d["payloads"]       = pack_payloads_ssbo();
    return d;
}

void SDFFieldResource::apply_snapshot_state(const godot::Dictionary &/*p_state*/) {
    emit_changed();
}

void SDFFieldResource::clear_field() {
    compiler_.clear();
    emit_changed();
}

void SDFFieldResource::add_sphere_3d(const godot::Vector3 &p_center, float p_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_sphere_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_box_3d(const godot::Vector3 &p_center, const godot::Vector3 &p_half_extents, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_box_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_rounded_box_3d(const godot::Vector3 &p_center, const godot::Vector3 &p_half_extents, float p_rounding, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_rounded_box_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z),
        p_rounding,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_capsule_3d(const godot::Vector3 &p_a, const godot::Vector3 &p_b, float p_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_capsule_3d(
        glm::vec3(p_a.x, p_a.y, p_a.z),
        glm::vec3(p_b.x, p_b.y, p_b.z),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_torus_3d(const godot::Vector3 &p_center, float p_major_radius, float p_minor_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_torus_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_major_radius,
        p_minor_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_cylinder_3d(const godot::Vector3 &p_center, float p_radius, float p_half_height, float p_rounding, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_cylinder_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        p_half_height,
        p_rounding,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_ellipsoid_3d(const godot::Vector3 &p_center, const godot::Vector3 &p_radii, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_ellipsoid_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_radii.x, p_radii.y, p_radii.z),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_circle_2d(const godot::Vector2 &p_center, float p_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_circle_2d(
        glm::vec2(p_center.x, p_center.y),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_box_2d(const godot::Vector2 &p_center, const godot::Vector2 &p_half_extents, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_box_2d(
        glm::vec2(p_center.x, p_center.y),
        glm::vec2(p_half_extents.x, p_half_extents.y),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::combine_last(int p_combine, float p_smooth_k, int p_style_slot) {
    compiler_.emit_combine(_to_opcode(p_combine), p_smooth_k, static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)));
    emit_changed();
}

void SDFFieldResource::compile_from_polygon_2d(const godot::Ref<Polygon2DResource> &p_polygon, float p_rounding, int p_style_slot) {
    if (p_polygon.is_null()) {
        return;
    }
    const auto verts = p_polygon->get_vertices_span();
    if (verts.size() < 3u) {
        return;
    }
    std::vector<glm::vec2> pts;
    pts.reserve(verts.size());
    for (const auto &v : verts) {
        pts.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
    }
    compiler_.emit_polygon_2d(pts, p_rounding, static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)));
    emit_changed();
}

void SDFFieldResource::compile_from_vector_graphic(const godot::Ref<VectorGraphicResource> &p_graphic) {
    if (p_graphic.is_null()) {
        return;
    }
    compiler_.emit_vector_graphic(p_graphic->get_core_graphic());
    emit_changed();
}

void SDFFieldResource::compile_from_spline_2d(
    const godot::Ref<Spline2DResource> &p_spline,
    float p_radius,
    bool p_closed_polygon,
    int p_style_slot,
    int p_subdivisions
) {
    if (p_spline.is_null()) {
        return;
    }
    compiler_.emit_spline_2d(
        p_spline->get_core_spline(),
        p_radius,
        p_closed_polygon,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        std::max(1, p_subdivisions)
    );
    emit_changed();
}

void SDFFieldResource::compile_from_spline_3d(
    const godot::Ref<Spline3DResource> &p_spline,
    float p_radius,
    int p_style_slot,
    int p_subdivisions,
    float p_smooth_k
) {
    if (p_spline.is_null()) {
        return;
    }
    compiler_.emit_spline_3d_tube(
        p_spline->get_core_spline(),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        std::max(1, p_subdivisions),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::compile_from_csg_spline_node(CSGSplineNode3D *p_node, int p_style_slot) {
    if (!p_node) {
        return;
    }
    p_node->rebuild_csg();
    compiler_.emit_csg_spline_tree(p_node->get_compiled_tree(), static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)));
    emit_changed();
}

void SDFFieldResource::compile_from_wallpaper_tiling(
    const godot::Ref<WallpaperTilingResource> &p_tiling,
    int p_style_slot,
    int p_subdivisions,
    bool p_with_wallpaper_fold
) {
    if (p_tiling.is_null()) {
        return;
    }
    compiler_.emit_prototile_sdf_2d(
        p_tiling->get_core_tiling(),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        std::max(1, p_subdivisions),
        p_with_wallpaper_fold
    );
    emit_changed();
}

void SDFFieldResource::compile_from_form_scaffold(const godot::Ref<FormScaffoldResource> &p_scaffold, float p_smooth_k) {
    if (p_scaffold.is_null()) {
        return;
    }
    compiler_.emit_form_scaffold(p_scaffold->get_core_scaffold(), p_smooth_k);
    emit_changed();
}

void SDFFieldResource::compile_from_blueprint(const godot::Ref<BlueprintResource> &p_blueprint, int p_wall_style_slot) {
    if (p_blueprint.is_null()) {
        return;
    }
    compiler_.emit_blueprint_walls(
        p_blueprint->get_core_blueprint(),
        static_cast<uint8_t>(std::clamp(p_wall_style_slot, 0, 255))
    );
    emit_changed();
}

void SDFFieldResource::append_delta_carve_sphere(const godot::Vector3 &p_center, float p_radius, float p_smooth_k, int p_style_slot) {
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION;
    compiler_.append_delta_sphere_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    emit_changed();
}

void SDFFieldResource::append_delta_carve_box(
    const godot::Vector3 &p_center,
    const godot::Vector3 &p_half_extents,
    float p_rounding,
    float p_smooth_k,
    int p_style_slot
) {
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION;
    compiler_.append_delta_box_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z),
        p_rounding,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    emit_changed();
}

void SDFFieldResource::append_delta_carve_capsule(
    const godot::Vector3 &p_a,
    const godot::Vector3 &p_b,
    float p_radius,
    float p_smooth_k,
    int p_style_slot
) {
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION;
    compiler_.append_delta_capsule_3d(
        glm::vec3(p_a.x, p_a.y, p_a.z),
        glm::vec3(p_b.x, p_b.y, p_b.z),
        p_radius,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    emit_changed();
}

void SDFFieldResource::append_delta_union_sphere(const godot::Vector3 &p_center, float p_radius, float p_smooth_k, int p_style_slot) {
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_UNION : core::SDFOpCode::OP_UNION;
    compiler_.append_delta_sphere_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    emit_changed();
}

void SDFFieldResource::clear_deltas() {
    compiler_.clear_deltas();
    emit_changed();
}

float SDFFieldResource::evaluate_sdf_3d(const godot::Vector3 &p_pos) const {
    return compiler_.get_stream().evaluate_sdf_3d(glm::vec3(p_pos.x, p_pos.y, p_pos.z));
}

godot::Dictionary SDFFieldResource::evaluate_sample_3d(const godot::Vector3 &p_pos) const {
    const core::SDFSamplePOD s = compiler_.get_stream().evaluate_sample_3d(glm::vec3(p_pos.x, p_pos.y, p_pos.z));
    godot::Dictionary d;
    d["distance"] = s.distance;
    d["style_a"]  = static_cast<int>(s.style_a);
    d["style_b"]  = static_cast<int>(s.style_b);
    d["blend"]    = s.blend;
    return d;
}

godot::Vector3 SDFFieldResource::evaluate_gradient_3d(const godot::Vector3 &p_pos, float p_epsilon) const {
    const glm::vec3 g = compiler_.get_stream().evaluate_gradient_3d(glm::vec3(p_pos.x, p_pos.y, p_pos.z), p_epsilon);
    return godot::Vector3(g.x, g.y, g.z);
}

float SDFFieldResource::evaluate_sdf_2d(const godot::Vector2 &p_pos) const {
    return compiler_.get_stream().evaluate_sdf_2d(glm::vec2(p_pos.x, p_pos.y));
}

godot::AABB SDFFieldResource::get_bounds_3d() const {
    const auto &s = compiler_.get_stream();
    const glm::vec3 mn = s.bounds_min();
    const glm::vec3 mx = s.bounds_max();
    return godot::AABB(godot::Vector3(mn.x, mn.y, mn.z), godot::Vector3(std::max(0.01f, mx.x - mn.x), std::max(0.01f, mx.y - mn.y), std::max(0.01f, mx.z - mn.z)));
}

int SDFFieldResource::get_base_op_count() const {
    return static_cast<int>(compiler_.get_stream().base_op_count());
}

int SDFFieldResource::get_delta_op_count() const {
    return static_cast<int>(compiler_.get_stream().delta_op_count());
}

int SDFFieldResource::get_payload_count() const {
    return static_cast<int>(compiler_.get_stream().payload_count());
}

int SDFFieldResource::get_revision() const {
    return static_cast<int>(compiler_.get_stream().revision());
}

godot::PackedByteArray SDFFieldResource::pack_instructions_ssbo() const {
    const std::vector<uint8_t> raw = compiler_.get_stream().pack_instructions_ssbo();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(raw.size()));
    if (!raw.empty()) {
        std::memcpy(out.ptrw(), raw.data(), raw.size());
    }
    return out;
}

godot::PackedByteArray SDFFieldResource::pack_payloads_ssbo() const {
    const std::vector<uint8_t> raw = compiler_.get_stream().pack_payloads_ssbo();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(raw.size()));
    if (!raw.empty()) {
        std::memcpy(out.ptrw(), raw.data(), raw.size());
    }
    return out;
}

godot::Ref<godot::Image> SDFFieldResource::build_instruction_texture_image() const {
    const std::vector<float> rgba = compiler_.get_stream().pack_instructions_rgba32f();
    const int32_t width = std::max<int32_t>(1, static_cast<int32_t>(rgba.size() / 4u));
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgba.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), rgba.data(), rgba.size() * sizeof(float));
    return godot::Image::create_from_data(width, 1, false, godot::Image::FORMAT_RGBAF, bytes);
}

godot::Ref<godot::Image> SDFFieldResource::build_payload_texture_image() const {
    const std::vector<float> rgba = compiler_.get_stream().pack_payloads_rgba32f();
    const int32_t width = std::max<int32_t>(1, static_cast<int32_t>(rgba.size() / 4u));
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgba.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), rgba.data(), rgba.size() * sizeof(float));
    return godot::Image::create_from_data(width, 1, false, godot::Image::FORMAT_RGBAF, bytes);
}

godot::Ref<SDFGrid2DResource> SDFFieldResource::bake_to_sdf_grid_2d(
    const godot::Vector2i &p_resolution,
    const godot::Rect2 &p_bounds
) const {
    const uint32_t w = static_cast<uint32_t>(std::max(2, p_resolution.x));
    const uint32_t h = static_cast<uint32_t>(std::max(2, p_resolution.y));
    const glm::vec2 mn(p_bounds.position.x, p_bounds.position.y);
    const glm::vec2 mx(p_bounds.position.x + p_bounds.size.x, p_bounds.position.y + p_bounds.size.y);
    const std::vector<float> vals = compiler_.get_stream().bake_grid_2d(w, h, mn, mx);

    godot::Ref<SDFGrid2DResource> grid;
    grid.instantiate();
    grid->set_resolution(godot::Vector2i(static_cast<int32_t>(w), static_cast<int32_t>(h)));
    grid->set_world_bounds(p_bounds);
    godot::PackedFloat32Array arr;
    arr.resize(static_cast<int64_t>(vals.size()));
    if (!vals.empty()) {
        std::memcpy(arr.ptrw(), vals.data(), vals.size() * sizeof(float));
    }
    grid->set_grid_values(arr);
    return grid;
}

godot::PackedByteArray SDFFieldResource::bake_3d_distance_field_bytes(
    const godot::Vector3i &p_resolution,
    const godot::AABB &p_bounds
) const {
    const uint32_t w = static_cast<uint32_t>(std::max(2, p_resolution.x));
    const uint32_t h = static_cast<uint32_t>(std::max(2, p_resolution.y));
    const uint32_t d = static_cast<uint32_t>(std::max(2, p_resolution.z));
    const glm::vec3 mn(p_bounds.position.x, p_bounds.position.y, p_bounds.position.z);
    const glm::vec3 mx(p_bounds.position.x + p_bounds.size.x, p_bounds.position.y + p_bounds.size.y, p_bounds.position.z + p_bounds.size.z);
    const std::vector<float> vals = compiler_.get_stream().bake_grid_3d(w, h, d, mn, mx);

    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(vals.size() * sizeof(float)));
    if (!vals.empty()) {
        std::memcpy(bytes.ptrw(), vals.data(), vals.size() * sizeof(float));
    }
    return bytes;
}

void SDFFieldResource::compile_from_metamorphic_scaffold(
    const godot::Ref<FormScaffoldResource> &p_scaffold,
    const godot::Ref<MetamorphicMutationResource> &p_mutation,
    float p_phase,
    float p_smooth_k
) {
    if (p_scaffold.is_null() || p_mutation.is_null()) {
        return;
    }
    compiler_.emit_metamorphic_scaffold(
        p_scaffold->get_core_scaffold(),
        p_mutation->get_core(),
        p_phase,
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::subtract_aperture_cutout(
    const godot::Vector3 &p_local_center,
    const godot::Vector3 &p_half_extents,
    float p_wall_thickness,
    float p_arch_crown_radius,
    const godot::Transform3D &p_wall_transform,
    int p_style_slot
) {
    core::ApertureCutoutPod pod{};
    pod.local_center_on_wall = glm::vec3(p_local_center.x, p_local_center.y, p_local_center.z);
    pod.cutout_half_extents  = glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z);
    pod.wall_thickness       = std::max(0.05f, p_wall_thickness);
    pod.arch_crown_radius    = std::max(0.0f, p_arch_crown_radius);

    glm::mat4 xf(1.0f);
    const godot::Basis &b = p_wall_transform.basis;
    const godot::Vector3 &o = p_wall_transform.origin;
    xf[0] = glm::vec4(b.rows[0].x, b.rows[1].x, b.rows[2].x, 0.0f);
    xf[1] = glm::vec4(b.rows[0].y, b.rows[1].y, b.rows[2].y, 0.0f);
    xf[2] = glm::vec4(b.rows[0].z, b.rows[1].z, b.rows[2].z, 0.0f);
    xf[3] = glm::vec4(o.x, o.y, o.z, 1.0f);

    compiler_.emit_aperture_cutouts(
        std::span<const core::ApertureCutoutPod>(&pod, 1u),
        xf,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    emit_changed();
}

godot::Ref<godot::ArrayMesh> SDFFieldResource::bake_array_mesh(
    int p_resolution,
    const godot::AABB &p_bounds_override
) const {
    godot::AABB bounds = p_bounds_override;
    if (bounds.size.x <= 1.0e-5f || bounds.size.y <= 1.0e-5f || bounds.size.z <= 1.0e-5f) {
        bounds = get_bounds_3d().grow(0.15f);
    }
    const glm::vec3 bmin(bounds.position.x, bounds.position.y, bounds.position.z);
    const glm::vec3 bmax(
        bounds.position.x + bounds.size.x,
        bounds.position.y + bounds.size.y,
        bounds.position.z + bounds.size.z
    );
    const core::SDFBakedMeshData data = core::extract_sdf_surface_mesh(
        compiler_.get_stream(),
        bmin,
        bmax,
        std::clamp(p_resolution, 4, 64),
        0.0f
    );
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    if (data.empty()) {
        return mesh;
    }

    const int64_t vc = static_cast<int64_t>(data.positions.size());
    const int64_t ic = static_cast<int64_t>(data.indices.size());
    godot::PackedVector3Array verts;
    godot::PackedVector3Array norms;
    godot::PackedVector2Array uvs;
    godot::PackedInt32Array indices;
    verts.resize(vc);
    norms.resize(vc);
    uvs.resize(vc);
    indices.resize(ic);

    for (int64_t i = 0; i < vc; ++i) {
        const auto &p = data.positions[static_cast<size_t>(i)];
        const auto &n = data.normals[static_cast<size_t>(i)];
        const auto &t = data.uvs[static_cast<size_t>(i)];
        verts.set(i, godot::Vector3(p.x, p.y, p.z));
        norms.set(i, godot::Vector3(n.x, n.y, n.z));
        uvs.set(i, godot::Vector2(t.x, t.y));
    }
    std::memcpy(indices.ptrw(), data.indices.data(), static_cast<size_t>(ic) * sizeof(int32_t));

    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = verts;
    arrays[godot::Mesh::ARRAY_NORMAL] = norms;
    arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
    arrays[godot::Mesh::ARRAY_INDEX]  = indices;
    mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
    return mesh;
}

} // namespace ideam::godot_ext

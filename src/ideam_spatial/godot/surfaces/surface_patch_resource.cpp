#include "godot/surfaces/surface_patch_resource.h"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void SurfacePatchResource::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(SURFACE_EDGE_NORTH_V0);
    BIND_ENUM_CONSTANT(SURFACE_EDGE_SOUTH_V1);
    BIND_ENUM_CONSTANT(SURFACE_EDGE_WEST_U0);
    BIND_ENUM_CONSTANT(SURFACE_EDGE_EAST_U1);

    ADD_GROUP("Surface Patch", "");

    ClassDB::bind_method(D_METHOD("set_patch_name", "name"), &SurfacePatchResource::set_patch_name);
    ClassDB::bind_method(D_METHOD("get_patch_name"), &SurfacePatchResource::get_patch_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "patch_name"), "set_patch_name", "get_patch_name");

    ClassDB::bind_method(D_METHOD("set_base_u_divs", "divs"), &SurfacePatchResource::set_base_u_divs);
    ClassDB::bind_method(D_METHOD("get_base_u_divs"), &SurfacePatchResource::get_base_u_divs);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "base_u_divs", PROPERTY_HINT_RANGE, "2,128,2"), "set_base_u_divs", "get_base_u_divs");

    ClassDB::bind_method(D_METHOD("set_base_v_divs", "divs"), &SurfacePatchResource::set_base_v_divs);
    ClassDB::bind_method(D_METHOD("get_base_v_divs"), &SurfacePatchResource::get_base_v_divs);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "base_v_divs", PROPERTY_HINT_RANGE, "2,128,2"), "set_base_v_divs", "get_base_v_divs");

    ClassDB::bind_method(D_METHOD("set_uv_scale", "scale"), &SurfacePatchResource::set_uv_scale);
    ClassDB::bind_method(D_METHOD("get_uv_scale"), &SurfacePatchResource::get_uv_scale);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "uv_scale"), "set_uv_scale", "get_uv_scale");

    ClassDB::bind_method(D_METHOD("set_base_color", "color"), &SurfacePatchResource::set_base_color);
    ClassDB::bind_method(D_METHOD("get_base_color"), &SurfacePatchResource::get_base_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "base_color"), "set_base_color", "get_base_color");

    ADD_GROUP("Tools & Tutorials", "");

    ClassDB::bind_method(D_METHOD("set_help_topic_id", "topic_id"), &SurfacePatchResource::set_help_topic_id);
    ClassDB::bind_method(D_METHOD("get_help_topic_id"), &SurfacePatchResource::get_help_topic_id);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "help_topic_id"), "set_help_topic_id", "get_help_topic_id");

    ClassDB::bind_method(D_METHOD("set_semantic_tags", "tags"), &SurfacePatchResource::set_semantic_tags);
    ClassDB::bind_method(D_METHOD("get_semantic_tags"), &SurfacePatchResource::get_semantic_tags);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "semantic_tags"), "set_semantic_tags", "get_semantic_tags");

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &SurfacePatchResource::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &SurfacePatchResource::get_undo_redo);

    ClassDB::bind_method(D_METHOD("is_patch_valid"), &SurfacePatchResource::is_patch_valid);
    ClassDB::bind_method(D_METHOD("get_patch_type_label"), &SurfacePatchResource::get_patch_type_label);
    ClassDB::bind_method(D_METHOD("sample_position", "u", "v"), &SurfacePatchResource::sample_position);
    ClassDB::bind_method(D_METHOD("sample_normal", "u", "v"), &SurfacePatchResource::sample_normal);
    ClassDB::bind_method(D_METHOD("sample_frame", "u", "v"), &SurfacePatchResource::sample_frame);
    ClassDB::bind_method(
        D_METHOD("offset_from_frame", "u", "v", "d_normal", "d_tangent_u", "d_tangent_v"),
        &SurfacePatchResource::offset_from_frame,
        DEFVAL(0.0),
        DEFVAL(0.0)
    );
    ClassDB::bind_method(D_METHOD("build_array_mesh", "lod_level"), &SurfacePatchResource::build_array_mesh, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("export_quad_mesh_data", "lod_level"), &SurfacePatchResource::export_quad_mesh_data, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("get_resolved_lod_divs", "lod_level"), &SurfacePatchResource::get_resolved_lod_divs, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("get_snapshot_state"), &SurfacePatchResource::get_snapshot_state);
    ClassDB::bind_method(D_METHOD("apply_snapshot_state", "state"), &SurfacePatchResource::apply_snapshot_state);
}

godot::Transform3D SurfacePatchResource::_frame_to_transform(const core::SurfaceFrame3DPOD<real_t> &p_frame) noexcept {
    return SurfaceMeshUpload::frame_to_transform(p_frame);
}

godot::Ref<godot::ArrayMesh> SurfacePatchResource::_quad_mesh_to_array_mesh(
    const core::SurfaceQuadMesh3D<real_t> &p_mesh,
    const godot::Vector2 &p_uv_scale,
    const godot::Color &p_color
) {
    SurfaceMeshUploadConfig cfg;
    cfg.uv_scale          = p_uv_scale;
    cfg.base_color        = p_color;
    cfg.use_vertex_colors = false;
    return SurfaceMeshUpload::build_array_mesh(p_mesh, cfg);
}

godot::Dictionary SurfacePatchResource::_quad_mesh_to_dictionary(
    const core::SurfaceQuadMesh3D<real_t> &p_mesh
) {
    return SurfaceMeshUpload::export_quad_mesh_dictionary(p_mesh, false);
}

void SurfacePatchResource::set_patch_name(const godot::String &p_name) {
    patch_name_ = p_name;
    emit_changed();
}

void SurfacePatchResource::set_base_u_divs(int p_divs) {
    base_u_divs_ = std::clamp(p_divs, 2, 128);
    emit_changed();
}

void SurfacePatchResource::set_base_v_divs(int p_divs) {
    base_v_divs_ = std::clamp(p_divs, 2, 128);
    emit_changed();
}

void SurfacePatchResource::set_uv_scale(const godot::Vector2 &p_scale) {
    uv_scale_ = p_scale;
    emit_changed();
}

void SurfacePatchResource::set_base_color(const godot::Color &p_color) {
    base_color_ = p_color;
    emit_changed();
}

godot::StringName SurfacePatchResource::get_help_topic_id() const {
    if (help_topic_id_ != godot::StringName()) {
        return help_topic_id_;
    }
    return godot::StringName(get_class());
}

void SurfacePatchResource::set_semantic_tags(const godot::PackedStringArray &p_tags) {
    semantic_tags_ = p_tags;
    emit_changed();
}

godot::Vector3 SurfacePatchResource::sample_position(real_t p_u, real_t p_v) const {
    return _to_godot(sample_core_frame(p_u, p_v, 0u).position);
}

godot::Vector3 SurfacePatchResource::sample_normal(real_t p_u, real_t p_v) const {
    return _to_godot(sample_core_frame(p_u, p_v, 0u).normal);
}

godot::Transform3D SurfacePatchResource::sample_frame(real_t p_u, real_t p_v) const {
    return _frame_to_transform(sample_core_frame(p_u, p_v, 0u));
}

godot::Vector3 SurfacePatchResource::offset_from_frame(
    real_t p_u,
    real_t p_v,
    real_t p_d_normal,
    real_t p_d_tangent_u,
    real_t p_d_tangent_v
) const {
    const auto f = sample_core_frame(p_u, p_v, 0u);
    return _to_godot(f.offset_point(p_d_normal, p_d_tangent_u, p_d_tangent_v));
}

godot::Ref<godot::ArrayMesh> SurfacePatchResource::build_array_mesh(int p_lod_level) const {
    const auto quad_mesh = tessellate_core_quad_mesh(p_lod_level, 0u);
    return _quad_mesh_to_array_mesh(quad_mesh, uv_scale_, base_color_);
}

godot::Dictionary SurfacePatchResource::export_quad_mesh_data(int p_lod_level) const {
    const auto quad_mesh = tessellate_core_quad_mesh(p_lod_level, 0u);
    return _quad_mesh_to_dictionary(quad_mesh);
}

godot::Vector2i SurfacePatchResource::get_resolved_lod_divs(int p_lod_level) const {
    const uint8_t lod = static_cast<uint8_t>(std::clamp(p_lod_level, 0, 3));
    return godot::Vector2i(
        static_cast<int32_t>(core::resolve_surface_lod_divs(static_cast<uint32_t>(base_u_divs_), lod)),
        static_cast<int32_t>(core::resolve_surface_lod_divs(static_cast<uint32_t>(base_v_divs_), lod))
    );
}

} // namespace ideam::godot_ext

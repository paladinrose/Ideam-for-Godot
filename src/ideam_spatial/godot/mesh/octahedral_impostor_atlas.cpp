#include "godot/mesh/octahedral_impostor_atlas.h"

#include "core/memory/memory_grant_pod.h"
#include "core/mesh/transform_logic/impostor_angle_pack_transform_logic.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

namespace ideam::godot_ext {

void OctahedralImpostorAtlas::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(
        D_METHOD("bake_from_sdf_field", "field", "grid_dim", "tile_size_px", "hemisphere_only"),
        &OctahedralImpostorAtlas::bake_from_sdf_field,
        DEFVAL(8), DEFVAL(32), DEFVAL(true)
    );
    ClassDB::bind_method(D_METHOD("bake_from_source"), &OctahedralImpostorAtlas::bake_from_source);
    ClassDB::bind_method(D_METHOD("save_binary_res", "path"), &OctahedralImpostorAtlas::save_binary_res);

    ClassDB::bind_method(D_METHOD("set_source_sdf_field", "field"), &OctahedralImpostorAtlas::set_source_sdf_field);
    ClassDB::bind_method(D_METHOD("get_source_sdf_field"), &OctahedralImpostorAtlas::get_source_sdf_field);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "source_sdf_field", PROPERTY_HINT_RESOURCE_TYPE, "SDFFieldResource"), "set_source_sdf_field", "get_source_sdf_field");

    ClassDB::bind_method(D_METHOD("set_grid_dim", "grid_dim"), &OctahedralImpostorAtlas::set_grid_dim);
    ClassDB::bind_method(D_METHOD("get_grid_dim"), &OctahedralImpostorAtlas::get_grid_dim);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "grid_dim", PROPERTY_HINT_RANGE, "2,32,1"), "set_grid_dim", "get_grid_dim");

    ClassDB::bind_method(D_METHOD("set_tile_size_px", "tile_size_px"), &OctahedralImpostorAtlas::set_tile_size_px);
    ClassDB::bind_method(D_METHOD("get_tile_size_px"), &OctahedralImpostorAtlas::get_tile_size_px);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "tile_size_px", PROPERTY_HINT_RANGE, "8,256,1"), "set_tile_size_px", "get_tile_size_px");

    ClassDB::bind_method(D_METHOD("set_hemisphere_only", "hemisphere_only"), &OctahedralImpostorAtlas::set_hemisphere_only);
    ClassDB::bind_method(D_METHOD("is_hemisphere_only"), &OctahedralImpostorAtlas::is_hemisphere_only);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "hemisphere_only"), "set_hemisphere_only", "is_hemisphere_only");

    ClassDB::bind_method(D_METHOD("set_albedo_image", "image"), &OctahedralImpostorAtlas::set_albedo_image);
    ClassDB::bind_method(D_METHOD("get_albedo_image"), &OctahedralImpostorAtlas::get_albedo_image);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "albedo_image", PROPERTY_HINT_RESOURCE_TYPE, "Image", PROPERTY_USAGE_STORAGE), "set_albedo_image", "get_albedo_image");

    ClassDB::bind_method(D_METHOD("set_normal_depth_image", "image"), &OctahedralImpostorAtlas::set_normal_depth_image);
    ClassDB::bind_method(D_METHOD("get_normal_depth_image"), &OctahedralImpostorAtlas::get_normal_depth_image);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "normal_depth_image", PROPERTY_HINT_RESOURCE_TYPE, "Image", PROPERTY_USAGE_STORAGE), "set_normal_depth_image", "get_normal_depth_image");

    ClassDB::bind_method(D_METHOD("get_albedo_texture"), &OctahedralImpostorAtlas::get_albedo_texture);
    ClassDB::bind_method(D_METHOD("get_normal_depth_texture"), &OctahedralImpostorAtlas::get_normal_depth_texture);
    ClassDB::bind_method(D_METHOD("get_bounding_radius"), &OctahedralImpostorAtlas::get_bounding_radius);
    ClassDB::bind_method(D_METHOD("get_cell_rect_for_direction", "view_dir"), &OctahedralImpostorAtlas::get_cell_rect_for_direction);
    ClassDB::bind_method(D_METHOD("encode_direction_uv", "direction"), &OctahedralImpostorAtlas::encode_direction_uv);
    ClassDB::bind_method(D_METHOD("decode_uv_direction", "uv"), &OctahedralImpostorAtlas::decode_uv_direction);
    ClassDB::bind_method(
        D_METHOD("pack_instance_angles", "positions", "camera_pos"),
        &OctahedralImpostorAtlas::pack_instance_angles
    );
    ClassDB::bind_method(D_METHOD("create_shader_material"), &OctahedralImpostorAtlas::create_shader_material);
}

bool OctahedralImpostorAtlas::bake_from_sdf_field(
    const godot::Ref<SDFFieldResource> &p_field,
    int p_grid_dim,
    int p_tile_size_px,
    bool p_hemisphere_only
) {
    if (p_field.is_null() || (p_field->get_base_op_count() + p_field->get_delta_op_count()) <= 0) {
        return false;
    }
    const godot::AABB bounds = p_field->get_bounds_3d();
    const godot::Vector3 center = bounds.get_center();
    const godot::Vector3 half = bounds.size * 0.5f;
    const float radius = std::max(0.05f, half.length());

    config_.grid_dim        = static_cast<uint32_t>(std::clamp(p_grid_dim, 1, 32));
    config_.tile_size_px    = static_cast<uint32_t>(std::clamp(p_tile_size_px, 2, 256));
    config_.hemisphere_only = p_hemisphere_only ? 1u : 0u;
    config_.bounding_radius = radius;
    config_.aabb_center[0]  = center.x;
    config_.aabb_center[1]  = center.y;
    config_.aabb_center[2]  = center.z;
    config_.aabb_extent     = radius;
    source_sdf_field_       = p_field;

    std::vector<float> albedo_f;
    std::vector<float> normal_f;
    core::bake_sdf_impostor_atlas(p_field->get_stream(), config_, albedo_f, normal_f);

    const int32_t dim = static_cast<int32_t>(config_.grid_dim * config_.tile_size_px);
    const size_t n_bytes_count = static_cast<size_t>(dim) * static_cast<size_t>(dim) * 4u;
    godot::PackedByteArray a_bytes;
    godot::PackedByteArray n_bytes;
    a_bytes.resize(static_cast<int64_t>(n_bytes_count));
    n_bytes.resize(static_cast<int64_t>(n_bytes_count));
    uint8_t *a_dst = a_bytes.ptrw();
    uint8_t *n_dst = n_bytes.ptrw();
    for (size_t i = 0; i < n_bytes_count; ++i) {
        const float av = (i < albedo_f.size()) ? albedo_f[i] : 0.0f;
        const float nv = (i < normal_f.size()) ? normal_f[i] : 0.0f;
        a_dst[i] = static_cast<uint8_t>(std::clamp(av, 0.0f, 1.0f) * 255.0f + 0.5f);
        n_dst[i] = static_cast<uint8_t>(std::clamp(nv, 0.0f, 1.0f) * 255.0f + 0.5f);
    }

    albedo_image_       = godot::Image::create_from_data(dim, dim, false, godot::Image::FORMAT_RGBA8, a_bytes);
    normal_depth_image_ = godot::Image::create_from_data(dim, dim, false, godot::Image::FORMAT_RGBA8, n_bytes);
    albedo_texture_     = godot::ImageTexture::create_from_image(albedo_image_);
    normal_depth_texture_ = godot::ImageTexture::create_from_image(normal_depth_image_);
    emit_changed();
    return true;
}

bool OctahedralImpostorAtlas::bake_from_source() {
    if (source_sdf_field_.is_null()) {
        return false;
    }
    return bake_from_sdf_field(
        source_sdf_field_,
        static_cast<int>(config_.grid_dim),
        static_cast<int>(config_.tile_size_px),
        config_.hemisphere_only != 0u
    );
}

bool OctahedralImpostorAtlas::save_binary_res(const godot::String &p_path) {
    godot::String out_path = p_path.strip_edges();
    if (out_path.is_empty()) {
        return false;
    }
    const godot::String lower = out_path.to_lower();
    if (lower.ends_with(".tres")) {
        out_path = out_path.substr(0, out_path.length() - 5) + ".res";
    } else if (!lower.ends_with(".res")) {
        out_path += ".res";
    }
    godot::ResourceSaver *rs = godot::ResourceSaver::get_singleton();
    if (!rs) {
        return false;
    }
    const godot::Error err = rs->save(
        godot::Ref<godot::Resource>(this),
        out_path,
        godot::ResourceSaver::FLAG_COMPRESS
    );
    if (err == godot::OK) {
        take_over_path(out_path);
        ToolRegistry::get_singleton().clear_external_resource_dirty(godot::Ref<godot::Resource>(this));
        return true;
    }
    return false;
}

void OctahedralImpostorAtlas::set_source_sdf_field(const godot::Ref<SDFFieldResource> &p_field) {
    source_sdf_field_ = p_field;
    emit_changed();
}

void OctahedralImpostorAtlas::set_grid_dim(int p_grid_dim) {
    config_.grid_dim = static_cast<uint32_t>(std::clamp(p_grid_dim, 2, 32));
    emit_changed();
}

void OctahedralImpostorAtlas::set_tile_size_px(int p_tile_size_px) {
    config_.tile_size_px = static_cast<uint32_t>(std::clamp(p_tile_size_px, 8, 256));
    emit_changed();
}

void OctahedralImpostorAtlas::set_hemisphere_only(bool p_hemisphere_only) {
    config_.hemisphere_only = p_hemisphere_only ? 1u : 0u;
    emit_changed();
}

void OctahedralImpostorAtlas::set_albedo_image(const godot::Ref<godot::Image> &p_image) {
    albedo_image_ = p_image;
    if (albedo_image_.is_valid() && !albedo_image_->is_empty()) {
        albedo_texture_ = godot::ImageTexture::create_from_image(albedo_image_);
    } else {
        albedo_texture_.unref();
    }
    emit_changed();
}

void OctahedralImpostorAtlas::set_normal_depth_image(const godot::Ref<godot::Image> &p_image) {
    normal_depth_image_ = p_image;
    if (normal_depth_image_.is_valid() && !normal_depth_image_->is_empty()) {
        normal_depth_texture_ = godot::ImageTexture::create_from_image(normal_depth_image_);
    } else {
        normal_depth_texture_.unref();
    }
    emit_changed();
}

godot::Rect2 OctahedralImpostorAtlas::get_cell_rect_for_direction(const godot::Vector3 &p_view_dir) const {
    const uint32_t g = std::max(1u, config_.grid_dim);
    const core::ImpostorCustomDataPOD cd = core::pack_impostor_custom_data_for_dir(
        glm::vec3(p_view_dir.x, p_view_dir.y, p_view_dir.z),
        g,
        config_.hemisphere_only != 0u
    );
    const float tile_px = static_cast<float>(std::max(1u, config_.tile_size_px));
    const float atlas_px = tile_px * static_cast<float>(g);
    return godot::Rect2(cd.cell_u * atlas_px, cd.cell_v * atlas_px, tile_px, tile_px);
}

godot::Vector2 OctahedralImpostorAtlas::encode_direction_uv(const godot::Vector3 &p_dir) const {
    const glm::vec3 d(p_dir.x, p_dir.y, p_dir.z);
    const glm::vec2 uv = (config_.hemisphere_only != 0u) ? core::oct_encode_hemi(d) : core::oct_encode_full(d);
    return godot::Vector2(uv.x, uv.y);
}

godot::Vector3 OctahedralImpostorAtlas::decode_uv_direction(const godot::Vector2 &p_uv) const {
    const glm::vec2 uv(p_uv.x, p_uv.y);
    const glm::vec3 d = (config_.hemisphere_only != 0u) ? core::oct_decode_hemi(uv) : core::oct_decode_full(uv);
    return godot::Vector3(d.x, d.y, d.z);
}

godot::PackedColorArray OctahedralImpostorAtlas::pack_instance_angles(
    const godot::PackedVector3Array &p_positions,
    const godot::Vector3 &p_camera_pos
) const {
    using namespace ideam::core;

    const int64_t count = p_positions.size();
    godot::PackedColorArray out;
    out.resize(count);
    if (count <= 0) {
        return out;
    }

    MemoryGrantPOD grant{};
    grant.parts[0].buffer_id      = 1u;
    grant.parts[0].raw_base_ptr   = reinterpret_cast<uint8_t *>(out.ptrw());
    grant.parts[0].capacity_bytes = static_cast<uint32_t>(count * static_cast<int64_t>(sizeof(godot::Color)));
    grant.parts[0].element_stride = sizeof(godot::Color);
    grant.parts[0].access_mode    = BufferAccessMode::WRITE;
    grant.parts[0].is_contiguous  = true;
    grant.parts[0].selection.mode          = SelectionMode::RANGE;
    grant.parts[0].selection.start_index   = 0;
    grant.parts[0].selection.element_count = count;
    grant.parts[0].selection.capacity      = count;

    grant.parts[1].buffer_id      = 2u;
    grant.parts[1].raw_base_ptr   = reinterpret_cast<uint8_t *>(const_cast<godot::Vector3 *>(p_positions.ptr()));
    grant.parts[1].capacity_bytes = static_cast<uint32_t>(count * static_cast<int64_t>(sizeof(godot::Vector3)));
    grant.parts[1].element_stride = sizeof(godot::Vector3);
    grant.parts[1].access_mode    = BufferAccessMode::READ;
    grant.parts[1].is_contiguous  = true;
    grant.part_count              = 2u;
    grant.active                  = true;

    TaskContextPOD ctx{};
    ctx.grant = &grant;

    ImpostorAnglePackTransformLogic<godot::Color> logic;
    logic.target_custom_data_buffer_id = 1u;
    logic.position_buffer_id           = 2u;
    logic.grid_dim                     = std::max(1u, config_.grid_dim);
    logic.camera_x                     = p_camera_pos.x;
    logic.camera_y                     = p_camera_pos.y;
    logic.camera_z                     = p_camera_pos.z;
    logic.hemisphere_only              = config_.hemisphere_only;

    FlatStrategy strat{};
    SingleElementView<godot::Color, FlatStrategy> view{};
    view.head_ptr         = out.ptrw();
    view.grant            = &grant;
    view.grant_part_index = 0u;
    view.strategy         = strat;
    logic.execute_range<decltype(view), FlatStrategy>(ctx, view, 0, count);
    return out;
}

godot::Ref<godot::ShaderMaterial> OctahedralImpostorAtlas::create_shader_material() const {
    godot::Ref<godot::ShaderMaterial> mat;
    mat.instantiate();
    godot::Ref<godot::Shader> shader = godot::ResourceLoader::get_singleton()->load(
        "res://addons/ideam/shaders/sdf/ideam_octahedral_impostor.gdshader"
    );
    if (shader.is_valid()) {
        mat->set_shader(shader);
    }
    if (albedo_texture_.is_valid()) {
        mat->set_shader_parameter("albedo_atlas", albedo_texture_);
    }
    if (normal_depth_texture_.is_valid()) {
        mat->set_shader_parameter("normal_depth_atlas", normal_depth_texture_);
    }
    mat->set_shader_parameter("impostor_radius", config_.bounding_radius);
    return mat;
}

} // namespace ideam::godot_ext

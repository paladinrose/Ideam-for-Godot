#pragma once

/**
 * @file octahedral_impostor_atlas.h
 * @brief Godot `Resource` baking `SDFFieldResource` assets into octahedral impostor atlases
 *        and packing per-instance `INSTANCE_CUSTOM` angle buffers via `ImpostorAnglePackTransformLogic`.
 */

#include "export.h"
#include "core/mesh/octahedral_impostor_core.h"
#include "godot/geometry/resources/sdf_field_resource.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Baked octahedral impostor albedo + normal/depth atlas ready for MultiMesh HLOD batches.
 */
class IDEAM_SPATIAL_API OctahedralImpostorAtlas : public godot::Resource {
    GDCLASS(OctahedralImpostorAtlas, godot::Resource)

private:
    core::ImpostorAtlasConfigPOD config_{};
    godot::Ref<SDFFieldResource> source_sdf_field_;
    godot::Ref<godot::Image> albedo_image_;
    godot::Ref<godot::Image> normal_depth_image_;
    godot::Ref<godot::ImageTexture> albedo_texture_;
    godot::Ref<godot::ImageTexture> normal_depth_texture_;

protected:
    static void _bind_methods();

public:
    OctahedralImpostorAtlas() = default;
    ~OctahedralImpostorAtlas() override = default;

    /** @brief Bakes an `SDFFieldResource` into octahedral albedo + normal/depth atlas images. */
    bool bake_from_sdf_field(
        const godot::Ref<SDFFieldResource> &p_field,
        int p_grid_dim = 8,
        int p_tile_size_px = 32,
        bool p_hemisphere_only = true
    );
    /** @brief Bakes using `source_sdf_field`, `grid_dim`, `tile_size_px`, and `hemisphere_only`. */
    bool bake_from_source();

    /** @brief Saves this atlas as a compressed binary `.res` file (normalizing `.tres` -> `.res`). */
    bool save_binary_res(const godot::String &p_path);

    void set_source_sdf_field(const godot::Ref<SDFFieldResource> &p_field);
    [[nodiscard]] godot::Ref<SDFFieldResource> get_source_sdf_field() const { return source_sdf_field_; }

    void set_grid_dim(int p_grid_dim);
    [[nodiscard]] int get_grid_dim() const noexcept { return static_cast<int>(config_.grid_dim); }

    void set_tile_size_px(int p_tile_size_px);
    [[nodiscard]] int get_tile_size_px() const noexcept { return static_cast<int>(config_.tile_size_px); }

    void set_hemisphere_only(bool p_hemisphere_only);
    [[nodiscard]] bool is_hemisphere_only() const noexcept { return config_.hemisphere_only != 0u; }

    void set_albedo_image(const godot::Ref<godot::Image> &p_image);
    [[nodiscard]] godot::Ref<godot::Image> get_albedo_image() const { return albedo_image_; }

    void set_normal_depth_image(const godot::Ref<godot::Image> &p_image);
    [[nodiscard]] godot::Ref<godot::Image> get_normal_depth_image() const { return normal_depth_image_; }

    [[nodiscard]] godot::Ref<godot::ImageTexture> get_albedo_texture() const { return albedo_texture_; }
    [[nodiscard]] godot::Ref<godot::ImageTexture> get_normal_depth_texture() const { return normal_depth_texture_; }

    [[nodiscard]] float get_bounding_radius() const noexcept { return config_.bounding_radius; }
    /** @brief Returns the pixel rectangle of the atlas cell matching `p_view_dir`. */
    [[nodiscard]] godot::Rect2 get_cell_rect_for_direction(const godot::Vector3 &p_view_dir) const;

    /** @brief Encodes a 3D view direction into normalized octahedral atlas UV `[0, 1]^2`. */
    [[nodiscard]] godot::Vector2 encode_direction_uv(const godot::Vector3 &p_dir) const;
    /** @brief Decodes a normalized octahedral UV `[0, 1]^2` back into a unit 3D direction. */
    [[nodiscard]] godot::Vector3 decode_uv_direction(const godot::Vector2 &p_uv) const;

    /** @brief Runs `ImpostorAnglePackTransformLogic::execute_range()` to emit `INSTANCE_CUSTOM` values. */
    [[nodiscard]] godot::PackedColorArray pack_instance_angles(
        const godot::PackedVector3Array &p_positions,
        const godot::Vector3 &p_camera_pos
    ) const;

    /** @brief Creates and binds a `ShaderMaterial` using `ideam_octahedral_impostor.gdshader`. */
    [[nodiscard]] godot::Ref<godot::ShaderMaterial> create_shader_material() const;
};

} // namespace ideam::godot_ext

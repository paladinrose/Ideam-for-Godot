#pragma once

/**
 * @file materializer.h
 * @brief PBR texture-set directory scanner, ORM packer, `IdeamImages` manifest ingestor,
 *        and `material_override` migration utility (`Materializer`).
 *
 * Replaces legacy `Materializer`, `Material_Tools`, and `Override_To_Surface_Tool` with
 * C++26 batch scanning and delegates image-channel packing/inversion to Tier 1 `ImageBufferBridge`.
 *
 * @note Thread-safety: Uses `ResourceLoader`, `ResourceSaver`, `PackedScene`, and `DirAccess`;
 *       run on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Batch PBR texture-set scanner, `ORMMaterial3D`/`StandardMaterial3D` builder, and `IdeamImages` ingestor.
 */
class IDEAM_PRESENTATION_API Materializer : public godot::RefCounted {
    GDCLASS(Materializer, godot::RefCounted)

private:
    bool combine_orm_textures_           = true;
    bool convert_specular_to_roughness_  = true;
    bool prefer_orm_material_            = true;
    bool overwrite_existing_materials_   = true;
    godot::Ref<godot::ShaderMaterial> template_shader_material_;
    godot::PackedStringArray texture_extensions_;

    [[nodiscard]] bool _has_supported_extension(const godot::String &p_ext_lower) const;
    [[nodiscard]] godot::String _find_map_for_suffixes(
        const godot::String &p_dir,
        const godot::String &p_base_stem,
        const char *const *p_suffixes,
        int32_t p_suffix_count
    ) const;

protected:
    static void _bind_methods();

public:
    Materializer();
    ~Materializer() override = default;

    void set_combine_orm_textures(bool p_enabled);
    [[nodiscard]] bool get_combine_orm_textures() const noexcept { return combine_orm_textures_; }

    void set_convert_specular_to_roughness(bool p_enabled);
    [[nodiscard]] bool get_convert_specular_to_roughness() const noexcept { return convert_specular_to_roughness_; }

    void set_prefer_orm_material(bool p_enabled);
    [[nodiscard]] bool get_prefer_orm_material() const noexcept { return prefer_orm_material_; }

    void set_overwrite_existing_materials(bool p_enabled);
    [[nodiscard]] bool get_overwrite_existing_materials() const noexcept { return overwrite_existing_materials_; }

    void set_template_shader_material(const godot::Ref<godot::ShaderMaterial> &p_material);
    [[nodiscard]] godot::Ref<godot::ShaderMaterial> get_template_shader_material() const {
        return template_shader_material_;
    }

    void set_texture_extensions(const godot::PackedStringArray &p_extensions);
    [[nodiscard]] godot::PackedStringArray get_texture_extensions() const { return texture_extensions_; }

    /**
     * @brief Discovers unique PBR material sets inside `p_source_dir`, deduplicating auxiliary map suffixes.
     */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> scan_texture_sets(
        const godot::String &p_source_dir,
        bool p_recursive = true
    ) const;

    /**
     * @brief Resolves sibling PBR map paths (both legacy and `IdeamImages` suffixes) around `p_texture_path`.
     */
    [[nodiscard]] godot::Dictionary build_texture_set(const godot::String &p_texture_path) const;

    /**
     * @brief Packs AO (R), Roughness (G), and Metallic (B) images into an RGBA8 ORM texture via `ImageBufferBridge`.
     */
    [[nodiscard]] static godot::Ref<godot::Image> pack_orm_image(
        const godot::Ref<godot::Image> &p_ao,
        const godot::Ref<godot::Image> &p_roughness,
        const godot::Ref<godot::Image> &p_metallic
    );

    /**
     * @brief Inverts RGB channels of a specular map to produce a roughness `Image` via `ImageBufferBridge`.
     */
    [[nodiscard]] static godot::Ref<godot::Image> invert_specular_to_roughness_image(
        const godot::Ref<godot::Image> &p_specular
    );

    /**
     * @brief Constructs an `ORMMaterial3D`, `StandardMaterial3D`, or `template_shader_material` duplicate
     *        from a `build_texture_set()` dictionary.
     */
    [[nodiscard]] godot::Ref<godot::Material> build_material_from_texture_set(
        const godot::Dictionary &p_texture_set,
        const godot::String &p_orm_output_dir = ""
    ) const;

    /**
     * @brief Scans `p_source_dir` and saves `.tres` materials under `p_destination_dir`.
     * @return Summary dictionary (`success`, `created_count`, `packed_orm_count`, `saved_paths`, `errors`).
     */
    godot::Dictionary materialize_directory(
        const godot::String &p_source_dir,
        const godot::String &p_destination_dir,
        bool p_recursive = true
    ) const;

    /**
     * @brief Consumes an `ImageProcessingAssetResource::export_for_materializer()` manifest dictionary
     *        (invoked by `"ideam.materials.materializer_ingest"`).
     */
    godot::Dictionary ingest_manifest(const godot::Dictionary &p_manifest) const;

    /**
     * @brief Moves `MeshInstance3D::material_override` onto surface `p_surface_index`.
     */
    static bool migrate_material_override_to_surface(
        godot::MeshInstance3D *p_mesh,
        int32_t p_surface_index = 0,
        bool p_replace_existing = false
    );

    /**
     * @brief Batch-migrates `material_override` -> surface material across all `.tscn` scenes in `p_folder_path`.
     */
    godot::Dictionary migrate_material_overrides_in_folder(
        const godot::String &p_folder_path,
        int32_t p_surface_index = 0,
        bool p_recursive = true,
        bool p_replace_existing = false
    ) const;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file image_processing_asset_resource.h
 * @brief Serializable non-destructive image filter stack & Materializer PBR export asset
 *        (`ImageProcessingAssetResource`) for `ideam_spatial/godot/images/`.
 *
 * Stores a source texture/image path, an ordered list of `ImagePipelineStepResource` steps,
 * optional ORM channel sources (`ao_source_texture`, `roughness_source_texture`,
 * `metallic_source_texture`), and Materializer export settings (`material_set_name`,
 * `target_slot`, `export_directory`, `export_format`, `auto_generate_normal_map`).
 *
 * @note Thread-safety: `ImageProcessingAssetResource` is a Godot `Resource`; evaluation,
 *       step mutations, and filesystem exports must run on the Godot main thread.
 */

#include "export.h"
#include "godot/images/image_pipeline_step_resource.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Non-destructive image processing pipeline asset designed to feed PBR textures
 *        into `IdeamMaterials`'s Materializer directory scanner.
 */
class IDEAM_SPATIAL_API ImageProcessingAssetResource : public godot::Resource {
    GDCLASS(ImageProcessingAssetResource, godot::Resource)

public:
    /**
     * @brief Canonical PBR texture slot suffix used by `IdeamMaterials`'s Materializer.
     */
    enum PbrChannelSlot : int32_t {
        SLOT_ALBEDO    = 0,
        SLOT_NORMAL    = 1,
        SLOT_HEIGHT    = 2,
        SLOT_ROUGHNESS = 3,
        SLOT_METALLIC  = 4,
        SLOT_AO        = 5,
        SLOT_ORM       = 6,
        SLOT_MASK      = 7
    };

private:
    godot::String asset_name_ = "Untitled Image Asset";
    godot::Ref<godot::Texture2D> source_texture_;
    godot::String source_image_path_;
    godot::TypedArray<ImagePipelineStepResource> steps_;

    PbrChannelSlot target_slot_      = SLOT_ALBEDO;
    godot::String material_set_name_ = "material_01";
    godot::String export_directory_  = "res://textures";
    godot::String export_format_     = "png";
    bool auto_generate_normal_map_   = false;
    float normal_bump_strength_      = 4.0f;

    godot::Ref<godot::Texture2D> ao_source_texture_;
    godot::Ref<godot::Texture2D> roughness_source_texture_;
    godot::Ref<godot::Texture2D> metallic_source_texture_;

    void _connect_steps();
    void _disconnect_steps();
    void _notify_pipeline_changed();

protected:
    static void _bind_methods();

public:
    ImageProcessingAssetResource() = default;
    ~ImageProcessingAssetResource() override;

    void _on_step_changed();

    // --- Asset & Pipeline Properties ---
    void set_asset_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_asset_name() const { return asset_name_; }

    void set_source_texture(const godot::Ref<godot::Texture2D> &p_texture);
    [[nodiscard]] godot::Ref<godot::Texture2D> get_source_texture() const { return source_texture_; }

    void set_source_image_path(const godot::String &p_path);
    [[nodiscard]] godot::String get_source_image_path() const { return source_image_path_; }

    void set_steps(const godot::TypedArray<ImagePipelineStepResource> &p_steps);
    [[nodiscard]] godot::TypedArray<ImagePipelineStepResource> get_steps() const { return steps_; }

    // --- Materializer Export Settings ---
    void set_target_slot(PbrChannelSlot p_slot);
    [[nodiscard]] PbrChannelSlot get_target_slot() const noexcept { return target_slot_; }

    void set_material_set_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_material_set_name() const { return material_set_name_; }

    void set_export_directory(const godot::String &p_dir);
    [[nodiscard]] godot::String get_export_directory() const { return export_directory_; }

    void set_export_format(const godot::String &p_fmt);
    [[nodiscard]] godot::String get_export_format() const { return export_format_; }

    void set_auto_generate_normal_map(bool p_enabled);
    [[nodiscard]] bool get_auto_generate_normal_map() const noexcept { return auto_generate_normal_map_; }

    void set_normal_bump_strength(float p_strength);
    [[nodiscard]] float get_normal_bump_strength() const noexcept { return normal_bump_strength_; }

    void set_ao_source_texture(const godot::Ref<godot::Texture2D> &p_texture);
    [[nodiscard]] godot::Ref<godot::Texture2D> get_ao_source_texture() const { return ao_source_texture_; }

    void set_roughness_source_texture(const godot::Ref<godot::Texture2D> &p_texture);
    [[nodiscard]] godot::Ref<godot::Texture2D> get_roughness_source_texture() const { return roughness_source_texture_; }

    void set_metallic_source_texture(const godot::Ref<godot::Texture2D> &p_texture);
    [[nodiscard]] godot::Ref<godot::Texture2D> get_metallic_source_texture() const { return metallic_source_texture_; }

    // --- Pipeline Step Management & Evaluation ---
    int64_t add_step(const godot::Ref<ImagePipelineStepResource> &p_step);
    bool remove_step(int64_t p_index);
    bool move_step(int64_t p_from_index, int64_t p_to_index);
    void clear_steps();

    /** @brief Resolves the input `Image` from `source_texture` or `source_image_path`. */
    [[nodiscard]] godot::Ref<godot::Image> resolve_source_image() const;

    /** @brief Evaluates all enabled pipeline steps sequentially on `resolve_source_image()`. */
    [[nodiscard]] godot::Ref<godot::Image> evaluate_pipeline() const;

    /** @brief Packs bound AO/Roughness/Metallic channel textures into an ORM `FORMAT_RGBAF` image. */
    [[nodiscard]] godot::Ref<godot::Image> build_orm_packed_image() const;

    /** @brief Builds the canonical Materializer manifest `Dictionary` without touching disk. */
    [[nodiscard]] godot::Dictionary build_materializer_manifest(const godot::String &p_dir_override = "") const;

    /**
     * @brief Evaluates the pipeline and writes Materializer-compatible PBR texture files to disk.
     * @return Manifest `Dictionary` enriched with `"success"` (`bool`) and `"saved_files"` (`PackedStringArray`).
     */
    godot::Dictionary export_for_materializer(const godot::String &p_dir_override = "") const;

    /** @brief Returns the canonical Materializer filename suffix for `p_slot`. */
    [[nodiscard]] static godot::String get_slot_suffix(PbrChannelSlot p_slot);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ImageProcessingAssetResource::PbrChannelSlot);

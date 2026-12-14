#pragma once

/**
 * @file material_theme_resource.h
 * @brief Material theme catalog unified with Tier 0 `Theme3DResource` (`MaterialThemeResource`).
 *
 * Replaces legacy `Material_Theme` (`material_theme.gd`) by inheriting `Theme3DResource`
 * for CSS-like `!important > layer > priority > specificity` resolution over `MaterialStyle3DResource`
 * rules while preserving keyed `(type, name, channel)` color and texture palettes.
 *
 * @note Thread-safety: Resource mutations and tree traversal must run on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/materials/material_style_3d_resource.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Cascaded 3D material theme resource combining palette lookups with `Theme3DResource` rules.
 */
class IDEAM_PRESENTATION_API MaterialThemeResource : public Theme3DResource {
    GDCLASS(MaterialThemeResource, Theme3DResource)

private:
    godot::String theme_name_ = "DefaultMaterialTheme";
    godot::Dictionary palette_colors_;   ///< `"type|name|channel" -> Color`
    godot::Dictionary palette_textures_; ///< `"type|name|channel" -> Ref<Texture2D>`

    [[nodiscard]] static godot::String _make_palette_key(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel
    );

protected:
    static void _bind_methods();

public:
    MaterialThemeResource() = default;
    ~MaterialThemeResource() override = default;

    void set_theme_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_theme_name() const { return theme_name_; }

    void set_palette_colors(const godot::Dictionary &p_colors);
    [[nodiscard]] godot::Dictionary get_palette_colors() const { return palette_colors_; }

    void set_palette_textures(const godot::Dictionary &p_textures);
    [[nodiscard]] godot::Dictionary get_palette_textures() const { return palette_textures_; }

    // --- Legacy Material_Theme Keyed Palette API (Clean Dictionary Implementation) ---
    void set_material_color(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel,
        const godot::Color &p_color
    );
    [[nodiscard]] godot::Color get_material_color(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel,
        const godot::Color &p_fallback = godot::Color(1.0f, 0.0f, 1.0f, 1.0f)
    ) const;
    [[nodiscard]] bool has_material_color(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel
    ) const;
    bool remove_material_color(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel
    );

    void set_material_texture(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel,
        const godot::Ref<godot::Texture2D> &p_texture
    );
    [[nodiscard]] godot::Ref<godot::Texture2D> get_material_texture(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel
    ) const;
    [[nodiscard]] bool has_material_texture(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel
    ) const;
    bool remove_material_texture(
        const godot::String &p_type,
        const godot::String &p_name,
        const godot::String &p_channel
    );

    // --- Unified Theme3DResource Cascade Application ---

    /**
     * @brief Resolves the highest-precedence `MaterialStyle3DResource` matching the candidate role/tags.
     */
    [[nodiscard]] godot::Ref<MaterialStyle3DResource> resolve_material_style(
        int32_t p_candidate_role_id,
        int32_t p_parent_role_id = 0,
        const godot::Ref<godot::Resource> &p_candidate_tags = godot::Ref<godot::Resource>()
    ) const;

    /**
     * @brief Resolves a cascaded rule for `p_candidate_role_id` and applies it to `p_material`.
     */
    bool apply_theme_to_material(
        const godot::Ref<godot::Material> &p_material,
        int32_t p_candidate_role_id,
        int32_t p_parent_role_id = 0,
        const godot::Ref<godot::Resource> &p_candidate_tags = godot::Ref<godot::Resource>()
    ) const;

    /**
     * @brief Recursively resolves and applies theme styling across all `MeshInstance3D` nodes under `p_root`.
     * @return Total number of `MeshInstance3D` surfaces updated.
     */
    int32_t apply_theme_to_subtree(
        godot::Node *p_root,
        int32_t p_candidate_role_id,
        int32_t p_parent_role_id = 0,
        const godot::Ref<godot::Resource> &p_candidate_tags = godot::Ref<godot::Resource>()
    ) const;
};

} // namespace ideam::godot_ext

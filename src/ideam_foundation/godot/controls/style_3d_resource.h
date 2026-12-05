#pragma once

/**
 * @file style_3d_resource.h
 * @brief Base Tier 0 `Style3DResource` and `Theme3DResource` interfaces for 3D CSS cascade styling.
 *
 * Provides the shared `ideam_foundation` styling contract consumed by `ToolContext`,
 * `IdeamGizmoStyleResolver`, `IdeamDesign` (`DesignStyle3DResource`), and `IdeamMaterials`
 * without introducing upward dependencies across packs.
 *
 * @note Thread-safety: `Resource` mutations and Godot property access must occur on the main thread.
 *       `Theme3DResource::register_semantic_tag_extractor()` and `extract_semantic_tag_masks()`
 *       use atomic function-pointer dispatch and are safe to query from read-only contexts.
 */

#include "export.h"
#include "core/ui/style_3d_cascade.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Base 3D style rule resource pairing a semantic role bitpath with visual and cascade metadata.
 */
class IDEAM_FOUNDATION_API Style3DResource : public godot::Resource {
    GDCLASS(Style3DResource, godot::Resource)

private:
    uint32_t semantic_role_id_              = core::SEMANTIC_ROLE_NONE;
    uint32_t parent_role_selector_          = core::SEMANTIC_ROLE_NONE;
    core::StyleCascadeLayer cascade_layer_  = core::StyleCascadeLayer::LAYER_ARCHETYPE_DEFAULT;
    int priority_                           = 0;
    bool is_important_                      = false;
    godot::Vector3 target_extents_scale_    = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Ref<godot::Mesh> mesh_asset_;
    godot::Ref<godot::Material> material_override_;
    godot::Ref<godot::Resource> semantic_tags_;
    uint32_t nuclear_seme_mask_             = 0u;
    uint32_t peripheral_seme_mask_          = 0u;

protected:
    static void _bind_methods();

public:
    Style3DResource() = default;
    ~Style3DResource() override = default;

    /** @brief Sets the 32-bit hierarchical semantic role selector matched by this rule. */
    void set_semantic_role_id(int p_role_id);
    /** @brief Returns the 32-bit hierarchical semantic role selector matched by this rule. */
    [[nodiscard]] int get_semantic_role_id() const noexcept { return static_cast<int>(semantic_role_id_); }

    /** @brief Sets an optional parent semantic role selector (`0` matches any parent). */
    void set_parent_role_selector(int p_role_id);
    /** @brief Returns the parent semantic role selector (`0` if unconstrained). */
    [[nodiscard]] int get_parent_role_selector() const noexcept { return static_cast<int>(parent_role_selector_); }

    /** @brief Sets the `@layer` cascade precedence (`0..5`, clamped). */
    void set_cascade_layer(int p_layer);
    /** @brief Returns the `@layer` cascade precedence (`0..5`). */
    [[nodiscard]] int get_cascade_layer() const noexcept { return static_cast<int>(cascade_layer_); }

    /** @brief Sets the intra-layer tie-breaking priority (`[-32768, 32767]`, clamped). */
    void set_priority(int p_priority);
    /** @brief Returns the intra-layer tie-breaking priority. */
    [[nodiscard]] int get_priority() const noexcept { return priority_; }

    /** @brief Marks this rule as `!important`, overriding lower cascade layers. */
    void set_is_important(bool p_important);
    /** @brief Returns `true` if this rule carries `!important` precedence. */
    [[nodiscard]] bool get_is_important() const noexcept { return is_important_; }

    /** @brief Sets the 3D scale multiplier applied to styled meshes or gizmo handles. */
    void set_target_extents_scale(const godot::Vector3 &p_scale);
    /** @brief Returns the 3D scale multiplier applied to styled meshes or gizmo handles. */
    [[nodiscard]] godot::Vector3 get_target_extents_scale() const noexcept { return target_extents_scale_; }

    /** @brief Sets the optional replacement `Mesh` asset for styled nodes or handles. */
    void set_mesh_asset(const godot::Ref<godot::Mesh> &p_mesh);
    /** @brief Returns the optional replacement `Mesh` asset. */
    [[nodiscard]] godot::Ref<godot::Mesh> get_mesh_asset() const { return mesh_asset_; }

    /** @brief Sets the optional `Material` override for styled nodes or handles. */
    void set_material_override(const godot::Ref<godot::Material> &p_mat);
    /** @brief Returns the optional `Material` override. */
    [[nodiscard]] godot::Ref<godot::Material> get_material_override() const { return material_override_; }

    /** @brief Sets an opaque semantic tag resource (e.g., `SemanticTagSetResource` from Tier 3). */
    void set_semantic_tags(const godot::Ref<godot::Resource> &p_tags);
    /** @brief Returns the opaque semantic tag resource attached to this style rule. */
    [[nodiscard]] godot::Ref<godot::Resource> get_semantic_tags() const { return semantic_tags_; }

    /** @brief Sets explicit 32-bit nuclear seme flags required by this rule. */
    void set_nuclear_seme_mask(int p_mask);
    /** @brief Returns explicit 32-bit nuclear seme flags required by this rule. */
    [[nodiscard]] int get_nuclear_seme_mask() const noexcept { return static_cast<int>(nuclear_seme_mask_); }

    /** @brief Sets explicit 32-bit peripheral seme flags required by this rule. */
    void set_peripheral_seme_mask(int p_mask);
    /** @brief Returns explicit 32-bit peripheral seme flags required by this rule. */
    [[nodiscard]] int get_peripheral_seme_mask() const noexcept { return static_cast<int>(peripheral_seme_mask_); }

    /**
     * @brief Compiles this rule into a 32-byte `Style3DCascadeKeyPod` for deterministic cascade sorting.
     * @param p_rule_id Caller-assigned rule index preserved in the output POD.
     * @return Populated cascade key with computed specificity.
     */
    [[nodiscard]] virtual core::Style3DCascadeKeyPod to_cascade_key_pod(uint32_t p_rule_id = 0u) const;

    /**
     * @brief Evaluates whether this rule matches a candidate role, parent role, and seme masks.
     * @param p_candidate_role_id Candidate semantic role bitpath.
     * @param p_parent_role_id Candidate parent semantic role bitpath (`0` if none).
     * @param p_candidate_nuclear_mask Candidate nuclear seme bitmask.
     * @param p_candidate_peripheral_mask Candidate peripheral seme bitmask.
     * @param p_candidate_tags Optional opaque semantic tag resource from the candidate.
     * @return `true` if all selector constraints match.
     */
    [[nodiscard]] virtual bool matches_candidate(
        uint32_t p_candidate_role_id,
        uint32_t p_parent_role_id,
        uint32_t p_candidate_nuclear_mask,
        uint32_t p_candidate_peripheral_mask,
        const godot::Ref<godot::Resource> &p_candidate_tags
    ) const;

    /**
     * @brief Commits `semantic_role_id` through `p_undo_redo` when valid, or applies directly.
     */
    void commit_set_semantic_role_id(
        int p_role_id,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );

    /**
     * @brief Commits `mesh_asset` through `p_undo_redo` when valid, or applies directly.
     */
    void commit_set_mesh_asset(
        const godot::Ref<godot::Mesh> &p_mesh,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );

    /**
     * @brief Commits `material_override` through `p_undo_redo` when valid, or applies directly.
     */
    void commit_set_material_override(
        const godot::Ref<godot::Material> &p_mat,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );
};

/**
 * @brief Base 3D theme resource evaluating CSS-like specificity cascades over `Style3DResource` rules.
 */
class IDEAM_FOUNDATION_API Theme3DResource : public godot::Resource {
    GDCLASS(Theme3DResource, godot::Resource)

public:
    /**
     * @brief Callback signature for extracting low-32-bit nuclear/peripheral seme masks from an opaque tag `Resource`.
     * @param p_tags Opaque `Resource` pointer (may be `nullptr`).
     * @param r_nuclear_lo32 Output nuclear seme mask bits.
     * @param r_peripheral_lo32 Output peripheral seme mask bits.
     * @return `true` if `p_tags` was recognized and extracted.
     */
    using SemeMaskExtractorFn = bool (*)(
        const godot::Resource *p_tags,
        uint32_t &r_nuclear_lo32,
        uint32_t &r_peripheral_lo32
    );

private:
    godot::Dictionary role_to_style_map_;
    godot::TypedArray<Style3DResource> cascade_rules_;
    int default_layer_ = static_cast<int>(core::StyleCascadeLayer::LAYER_THEME_ERA);

protected:
    static void _bind_methods();

public:
    Theme3DResource() = default;
    ~Theme3DResource() override = default;

    /**
     * @brief Registers a neutral extractor hook (e.g., from Tier 3 `ideam_narrative_ai`) to read
     *        seme masks from opaque `semantic_tags` resources without creating upward DLL dependencies.
     * @param p_fn Extractor callback, or `nullptr` to clear during module teardown.
     */
    static void register_semantic_tag_extractor(SemeMaskExtractorFn p_fn) noexcept;

    /**
     * @brief Extracts nuclear and peripheral seme masks from `p_tags` using the registered hook.
     * @param p_tags Opaque semantic tag resource (may be `nullptr`).
     * @param r_nuclear_lo32 Output low-32-bit nuclear mask (`0` when no extractor handles `p_tags`).
     * @param r_peripheral_lo32 Output low-32-bit peripheral mask (`0` when no extractor handles `p_tags`).
     */
    static void extract_semantic_tag_masks(
        const godot::Resource *p_tags,
        uint32_t &r_nuclear_lo32,
        uint32_t &r_peripheral_lo32
    );

    /** @brief Sets the default cascade layer index (`0..5`, clamped). */
    void set_default_layer(int p_layer);
    /** @brief Returns the default cascade layer index (`0..5`). */
    [[nodiscard]] int get_default_layer() const noexcept { return default_layer_; }

    /** @brief Replaces the ordered list of `Style3DResource` rules evaluated during resolution. */
    void set_cascade_rules(const godot::TypedArray<Style3DResource> &p_rules);
    /** @brief Returns the ordered list of `Style3DResource` rules. */
    [[nodiscard]] godot::TypedArray<Style3DResource> get_cascade_rules() const { return cascade_rules_; }

    /** @brief Appends a `Style3DResource` rule and caches it in the role lookup map. */
    void add_style_rule(const godot::Ref<Style3DResource> &p_style);
    /** @brief Clears all cascade rules and cached role mappings. */
    void clear_style_rules();

    /** @brief Associates a direct style rule with `p_semantic_role_id` and adds it to `cascade_rules`. */
    void set_style_for_role(int p_semantic_role_id, const godot::Ref<Style3DResource> &p_style);
    /** @brief Returns a directly mapped style for `p_semantic_role_id`, or falls back to cascade resolution. */
    [[nodiscard]] godot::Ref<Style3DResource> get_style_for_role(int p_semantic_role_id) const;

    /**
     * @brief Evaluates `!important > layer > priority > specificity` across `cascade_rules`
     *        for a candidate role, optional parent role, and optional semantic tag resource.
     * @param p_candidate_role_id Candidate 32-bit semantic role bitpath.
     * @param p_parent_role_id Optional parent 32-bit semantic role bitpath (`0` if none).
     * @param p_candidate_tags Optional opaque semantic tag resource.
     * @return Highest-precedence matching `Style3DResource`, or null `Ref` if none matched.
     */
    [[nodiscard]] virtual godot::Ref<Style3DResource> resolve_cascaded_style(
        int p_candidate_role_id,
        int p_parent_role_id = 0,
        const godot::Ref<godot::Resource> &p_candidate_tags = godot::Ref<godot::Resource>()
    ) const;
};

} // namespace ideam::godot_ext

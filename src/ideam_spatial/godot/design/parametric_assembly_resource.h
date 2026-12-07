#pragma once

/**
 * @file parametric_assembly_resource.h
 * @brief `ParametricAssemblyRecipeResource` and `ParametricAssemblyNode3D`
 *        (`src/ideam_spatial/godot/design/`).
 *
 * @note Thread-safety: Resource and SceneTree operations must occur on the Godot main thread.
 */

#include "export.h"
#include "core/design/parametric_assembly_core.h"
#include "godot/design/container_3d.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable recipe resource wrapping `core::ParametricAssemblyRecipe`.
 */
class IDEAM_SPATIAL_API ParametricAssemblyRecipeResource : public godot::Resource {
    GDCLASS(ParametricAssemblyRecipeResource, godot::Resource)

private:
    godot::String preset_archetype_ = "Chair";
    int root_semantic_role_id_      = static_cast<int>(core::SEMANTIC_ROLE_SURFACE_CHAIR);
    int nuclear_seme_mask_          = 0x0F;
    int peripheral_seme_mask_       = 0xF0;
    godot::Dictionary parameter_overrides_;
    core::ParametricAssemblyRecipe core_recipe_;

    void _rebuild_core_recipe();

protected:
    static void _bind_methods();

public:
    ParametricAssemblyRecipeResource();
    ~ParametricAssemblyRecipeResource() override = default;

    /** @brief Selects a built-in archetype preset (`Chair`, `Table`, `OrganicTree`, `GeologicOutcrop`). */
    void set_preset_archetype(const godot::String &p_preset);
    /** @brief Returns the active archetype preset name. */
    [[nodiscard]] godot::String get_preset_archetype() const { return preset_archetype_; }

    /** @brief Sets the root assembly `SemanticRoleID` bitpath. */
    void set_root_semantic_role_id(int p_role);
    /** @brief Returns the root assembly `SemanticRoleID` bitpath. */
    [[nodiscard]] int get_root_semantic_role_id() const noexcept { return root_semantic_role_id_; }

    /** @brief Sets the root 32-bit nuclear seme mask. */
    void set_nuclear_seme_mask(int p_mask);
    /** @brief Returns the root 32-bit nuclear seme mask. */
    [[nodiscard]] int get_nuclear_seme_mask() const noexcept { return nuclear_seme_mask_; }

    /** @brief Sets the root 32-bit peripheral seme mask. */
    void set_peripheral_seme_mask(int p_mask);
    /** @brief Returns the root 32-bit peripheral seme mask. */
    [[nodiscard]] int get_peripheral_seme_mask() const noexcept { return peripheral_seme_mask_; }

    /** @brief Sets parameter override dictionary (`param_name -> float`). */
    void set_parameter_overrides(const godot::Dictionary &p_overrides);
    /** @brief Returns parameter override dictionary. */
    [[nodiscard]] godot::Dictionary get_parameter_overrides() const { return parameter_overrides_; }

    /** @brief Updates a single named assembly parameter and emits `changed`. */
    void set_parameter_value(const godot::String &p_param_name, float p_value);
    /** @brief Queries a named assembly parameter value, returning `p_default` if absent. */
    [[nodiscard]] float get_parameter_value(const godot::String &p_param_name, float p_default = 0.0f) const;

    /** @brief Commits `preset_archetype` through `p_undo_redo` or `ToolRegistry` undo manager. */
    void commit_set_preset_archetype(
        const godot::String &p_new_preset,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );
    /** @brief Commits a parameter override edit through `p_undo_redo` or `ToolRegistry` undo manager. */
    void commit_set_parameter_value(
        const godot::String &p_param_name,
        float p_new_value,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );

    /** @brief Returns a read-only reference to the underlying `core::ParametricAssemblyRecipe`. */
    [[nodiscard]] const core::ParametricAssemblyRecipe &get_core_recipe() const noexcept { return core_recipe_; }
};

/**
 * @brief `SemanticStructure3D` node synthesizing parametric child subtrees from a `ParametricAssemblyRecipeResource`.
 */
class IDEAM_SPATIAL_API ParametricAssemblyNode3D : public SemanticStructure3D {
    GDCLASS(ParametricAssemblyNode3D, SemanticStructure3D)

private:
    godot::Ref<ParametricAssemblyRecipeResource> recipe_;
    float dream_morph_factor_   = 0.0f;
    int random_seed_            = 1337;
    bool auto_rebuild_children_ = true;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    ParametricAssemblyNode3D() = default;
    ~ParametricAssemblyNode3D() override = default;

    /** @brief Binds the `ParametricAssemblyRecipeResource` driving child synthesis. */
    void set_recipe(const godot::Ref<ParametricAssemblyRecipeResource> &p_recipe);
    /** @brief Returns the bound `ParametricAssemblyRecipeResource`. */
    [[nodiscard]] godot::Ref<ParametricAssemblyRecipeResource> get_recipe() const { return recipe_; }

    /** @brief Sets the normalized dream-morph factor (`0.0..1.0`). */
    void set_dream_morph_factor(float p_factor);
    /** @brief Returns the normalized dream-morph factor. */
    [[nodiscard]] float get_dream_morph_factor() const noexcept { return dream_morph_factor_; }

    /** @brief Sets the deterministic synthesis seed. */
    void set_random_seed(int p_seed);
    /** @brief Returns the deterministic synthesis seed. */
    [[nodiscard]] int get_random_seed() const noexcept { return random_seed_; }

    /** @brief Enables or disables automatic child rebuilding on property changes. */
    void set_auto_rebuild_children(bool p_auto);
    /** @brief Returns `true` if property changes automatically rebuild children. */
    [[nodiscard]] bool get_auto_rebuild_children() const noexcept { return auto_rebuild_children_; }

    /** @brief Updates a named parameter on `recipe_` and rebuilds if enabled. */
    void set_assembly_parameter(const godot::String &p_name, float p_value);
    /** @brief Reads a named parameter value from `recipe_`. */
    [[nodiscard]] float get_assembly_parameter(const godot::String &p_name) const;

    /** @brief Clears generated parts and synthesizes fresh `SemanticStructure3D` children from `recipe_`. */
    void rebuild_assembly();
    /** @brief Solves `recipe_` into a temporary solver and returns node/socket count diagnostics. */
    [[nodiscard]] godot::Dictionary get_solved_assembly_snapshot() const;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file response_catalog_resource.h
 * @brief Tier 0 Godot `Resource` composing `ConstraintMatrixResource`,
 *        `BudgetDistributionResource`, and `ParametricModifierSchema` for dial-modulated
 *        response/reaction selection with acknowledgment-mode and register filtering.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate and query on the Godot main thread.
 */

#include "export.h"
#include "godot/primitives/budget_distribution_resource.h"
#include "godot/primitives/constraint_matrix_resource.h"
#include "godot/primitives/parametric_modifier_schema.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Reusable catalog of dial-modulated responses filtered by stimulus, archetype,
 *        acknowledgment mode, register tier, and `ConstraintMatrixResource` tag gates.
 */
class IDEAM_FOUNDATION_API ResponseCatalogResource : public godot::Resource {
    GDCLASS(ResponseCatalogResource, godot::Resource)

public:
    enum AcknowledgmentMode : int32_t {
        ACK_NONE       = 0, ///< Unfiltered or silent acknowledgment.
        ACK_YES_AND    = 1, ///< Amplify or play along with the disruption.
        ACK_NO_BECAUSE = 2, ///< Grounded pushback anchored to character stakes/rules.
        ACK_DEFLECT    = 3  ///< Redirect attention or deflect the disruption.
    };

    enum ResponseRegister : int32_t {
        REGISTER_GROUNDED   = 0, ///< Realistic, low-key reaction.
        REGISTER_THEATRICAL = 1, ///< Stagey, expressive reaction.
        REGISTER_CARTOON    = 2  ///< Exaggerated vaudeville/cartoon escalation.
    };

private:
    godot::String catalog_name_ = "Default Response Catalog";
    godot::Ref<ConstraintMatrixResource> constraint_matrix_;
    godot::Ref<BudgetDistributionResource> category_distribution_;
    godot::Ref<ParametricModifierSchema> modifier_schema_;
    godot::Array responses_;

protected:
    static void _bind_methods();

public:
    ResponseCatalogResource() = default;
    ~ResponseCatalogResource() override = default;

    // --- Properties ---
    void set_catalog_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_catalog_name() const { return catalog_name_; }

    void set_constraint_matrix(const godot::Ref<ConstraintMatrixResource> &p_matrix);
    [[nodiscard]] godot::Ref<ConstraintMatrixResource> get_constraint_matrix() const { return constraint_matrix_; }

    void set_category_distribution(const godot::Ref<BudgetDistributionResource> &p_dist);
    [[nodiscard]] godot::Ref<BudgetDistributionResource> get_category_distribution() const { return category_distribution_; }

    void set_modifier_schema(const godot::Ref<ParametricModifierSchema> &p_schema);
    [[nodiscard]] godot::Ref<ParametricModifierSchema> get_modifier_schema() const { return modifier_schema_; }

    void set_responses(const godot::Array &p_responses);
    [[nodiscard]] godot::Array get_responses() const { return responses_; }

    // --- Entry Authoring ---
    /** @brief Adds or updates a response entry in this catalog. */
    void add_response(
            const godot::StringName &p_id,
            const godot::StringName &p_stimulus_category,
            const godot::StringName &p_archetype = godot::StringName(),
            int p_acknowledgment_mode = ACK_YES_AND,
            int p_register_level = REGISTER_GROUNDED,
            float p_base_weight = 1.0f,
            const godot::PackedStringArray &p_tags = godot::PackedStringArray(),
            const godot::Dictionary &p_dial_affinities = godot::Dictionary(),
            const godot::Dictionary &p_payload = godot::Dictionary(),
            const godot::StringName &p_budget_category = godot::StringName());

    /** @brief Removes a response entry by ID; returns `true` if removed. */
    bool remove_response(const godot::StringName &p_id);
    /** @brief Clears all entries from this catalog. */
    void clear_responses();
    /** @brief Returns the number of response entries configured. */
    [[nodiscard]] int get_response_count() const;
    /** @brief Returns ordered response IDs. */
    [[nodiscard]] godot::PackedStringArray get_response_ids() const;

    // --- Scoring & Selection ---
    /** @brief Filters, scores, and sorts matching candidates descending by `modulated_weight`. */
    [[nodiscard]] godot::Array score_candidates(
            const godot::StringName &p_stimulus_category,
            const godot::StringName &p_archetype = godot::StringName(),
            const godot::Dictionary &p_dial_overrides = godot::Dictionary(),
            const godot::PackedStringArray &p_matrix_coords = godot::PackedStringArray(),
            int p_required_ack_mode = -1,
            int p_min_register = -1,
            int p_max_register = -1) const;

    /** @brief Deterministically selects one matching response candidate via modulated weighted sampling. */
    [[nodiscard]] godot::Dictionary select_response(
            const godot::StringName &p_stimulus_category,
            const godot::StringName &p_archetype = godot::StringName(),
            const godot::Dictionary &p_dial_overrides = godot::Dictionary(),
            int64_t p_seed = 0,
            const godot::PackedStringArray &p_matrix_coords = godot::PackedStringArray(),
            int p_required_ack_mode = -1,
            int p_min_register = -1,
            int p_max_register = -1) const;

    /** @brief Convenience wrapper returning only the winning response's `id` (or empty `StringName`). */
    [[nodiscard]] godot::StringName select_response_id(
            const godot::StringName &p_stimulus_category,
            const godot::StringName &p_archetype = godot::StringName(),
            const godot::Dictionary &p_dial_overrides = godot::Dictionary(),
            int64_t p_seed = 0,
            const godot::PackedStringArray &p_matrix_coords = godot::PackedStringArray(),
            int p_required_ack_mode = -1,
            int p_min_register = -1,
            int p_max_register = -1) const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ResponseCatalogResource::AcknowledgmentMode);
VARIANT_ENUM_CAST(ideam::godot_ext::ResponseCatalogResource::ResponseRegister);

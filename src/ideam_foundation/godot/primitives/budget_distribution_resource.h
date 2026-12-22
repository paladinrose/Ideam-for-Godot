#pragma once

/**
 * @file budget_distribution_resource.h
 * @brief Tier 0 Godot `Resource` wrapping `BudgetCategoryPOD` for arbitrary N-category
 *        normalized distributions, exact stratified batch quotas, and seeded weighted sampling.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate and invoke bound methods on the Godot main thread;
 *       the compiled `BudgetCategoryPOD` vector is safe for lock-free worker reads.
 */

#include "export.h"
#include "core/primitives/budget_distribution_core.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Serializable N-category budget distribution supporting both exact stratified quotas
 *        and deterministic weighted seeded sampling.
 */
class IDEAM_FOUNDATION_API BudgetDistributionResource : public godot::Resource {
    GDCLASS(BudgetDistributionResource, godot::Resource)

public:
    enum FocusTier : int32_t {
        FOCUS_BACKGROUND   = 0, ///< Ambient/uniform backdrop elements.
        FOCUS_SECONDARY    = 1, ///< Local variance, supporting props, and transition bands.
        FOCUS_FOCAL        = 2, ///< Primary landmarks, vignettes, and active stations.
        FOCUS_HERO_OUTLIER = 3  ///< Hero characters, quest-givers, and intentional outliers.
    };

private:
    godot::String distribution_name_ = "Default Budget";
    godot::Array categories_;

protected:
    static void _bind_methods();

public:
    BudgetDistributionResource() = default;
    ~BudgetDistributionResource() override = default;

    /** @brief Sets the human-readable distribution label. */
    void set_distribution_name(const godot::String &p_name);
    /** @brief Returns the human-readable distribution label. */
    [[nodiscard]] godot::String get_distribution_name() const { return distribution_name_; }

    /** @brief Replaces the raw category dictionary array. */
    void set_categories(const godot::Array &p_categories);
    /** @brief Returns the raw category dictionary array. */
    [[nodiscard]] godot::Array get_categories() const { return categories_; }

    /** @brief Adds or updates a named category entry (`p_max_quota < 0` means unbounded). */
    void add_category(
            const godot::StringName &p_name,
            float p_weight,
            int p_focus_tier = FOCUS_BACKGROUND,
            const godot::PackedStringArray &p_tags = godot::PackedStringArray(),
            int p_min_quota = 0,
            int p_max_quota = -1);

    /** @brief Removes a category by name; returns `true` if removed. */
    bool remove_category(const godot::StringName &p_name);
    /** @brief Updates a category's raw weight; returns `true` if found. */
    bool set_category_weight(const godot::StringName &p_name, float p_weight);
    /** @brief Removes all categories from this distribution. */
    void clear_categories();

    /** @brief Returns the total number of configured categories. */
    [[nodiscard]] int get_category_count() const;
    /** @brief Returns ordered category names. */
    [[nodiscard]] godot::PackedStringArray get_category_names() const;
    /** @brief Returns normalized weights summing to `1.0`. */
    [[nodiscard]] godot::PackedFloat32Array get_normalized_weights() const;
    /** @brief Returns normalized percentages summing to `100.0`. */
    [[nodiscard]] godot::PackedFloat32Array get_normalized_percentages() const;
    /** @brief Returns semantic tags associated with `p_name`. */
    [[nodiscard]] godot::PackedStringArray get_category_tags(const godot::StringName &p_name) const;
    /** @brief Returns the focus tier integer for `p_name` (or `FOCUS_BACKGROUND` if missing). */
    [[nodiscard]] int get_category_focus_tier(const godot::StringName &p_name) const;

    /** @brief Samples a single category index using pure weighted seeded sampling. */
    [[nodiscard]] int sample_index(int64_t p_seed) const;
    /** @brief Samples a single category name using pure weighted seeded sampling. */
    [[nodiscard]] godot::StringName sample_category(int64_t p_seed) const;

    /** @brief Computes exact stratified integer counts per category via the Hamilton method. */
    [[nodiscard]] godot::PackedInt32Array compute_stratified_quotas(int p_total_count, int64_t p_seed = 0) const;
    /** @brief Generates an exact stratified batch of category indices (optionally shuffled). */
    [[nodiscard]] godot::PackedInt32Array generate_stratified_batch(int p_total_count, int64_t p_seed = 0, bool p_shuffle = true) const;
    /** @brief Generates an exact stratified batch of category names (optionally shuffled). */
    [[nodiscard]] godot::PackedStringArray generate_stratified_names(int p_total_count, int64_t p_seed = 0, bool p_shuffle = true) const;

    /** @brief Compiles categories into a normalized pure C++26 `BudgetCategoryPOD` vector. */
    [[nodiscard]] std::vector<ideam::core::primitives::BudgetCategoryPOD> compile_pods() const;

    /** @brief Creates a starter 70 / 20 / 10 (Baseline / Variance / Outlier) preset. */
    static godot::Ref<BudgetDistributionResource> create_70_20_10_preset();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::BudgetDistributionResource::FocusTier);

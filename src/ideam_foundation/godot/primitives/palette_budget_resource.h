#pragma once

/**
 * @file palette_budget_resource.h
 * @brief Tier 0 Godot `Resource` combining an embedded `BudgetDistributionResource` for swatch
 *        role weighting with per-tier HSV/Value/Saturation clamp envelopes and pure C++ clamping.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate and invoke bound methods on the Godot main thread;
 *       `PaletteTierClampPOD` and `PaletteSwatchPOD` are safe for lock-free worker reads.
 */

#include "export.h"
#include "core/primitives/palette_budget_core.h"
#include "godot/primitives/budget_distribution_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Serializable chromatic budget resource ("Squint Test" envelopes + weighted swatches + focal bypass).
 */
class IDEAM_FOUNDATION_API PaletteBudgetResource : public godot::Resource {
    GDCLASS(PaletteBudgetResource, godot::Resource)

private:
    godot::String palette_name_ = "Default Palette Budget";
    godot::Ref<BudgetDistributionResource> swatch_distribution_;
    godot::Array swatches_;
    godot::Dictionary tier_clamps_;

    mutable godot::Ref<IdeamUndoRedo> undo_redo_;
    bool applying_undo_redo_ = false;
    bool undo_tx_active_     = false;
    bool undo_tx_dirty_      = false;
    godot::String undo_tx_name_;
    godot::Dictionary undo_tx_before_;

    [[nodiscard]] godot::Ref<IdeamUndoRedo> _resolve_undo_redo() const;
    [[nodiscard]] bool _should_record_undo() const;
    void _commit_mutation(
            const godot::String &p_action_name,
            const godot::Dictionary &p_before,
            godot::UndoRedo::MergeMode p_merge = godot::UndoRedo::MERGE_DISABLE);

protected:
    static void _bind_methods();

public:
    PaletteBudgetResource();
    ~PaletteBudgetResource() override = default;

    /** @brief Sets the human-readable palette budget label. */
    void set_palette_name(const godot::String &p_name);
    /** @brief Returns the human-readable palette budget label. */
    [[nodiscard]] godot::String get_palette_name() const { return palette_name_; }

    /** @brief Injects a custom `IdeamUndoRedo` instance (editor inspector or runtime test). */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    /** @brief Resolves and returns the active `IdeamUndoRedo` instance. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const;

    /** @brief Captures a serializable snapshot of palette name, swatches, distribution categories, and clamps. */
    [[nodiscard]] godot::Dictionary get_snapshot_state() const;
    /** @brief Restores a previously captured snapshot state without recording an undo entry. */
    void apply_snapshot_state(const godot::Dictionary &p_state);

    /** @brief Begins an atomic undo transaction grouping subsequent mutations into one step. */
    void begin_undo_transaction(const godot::String &p_action_name = "Edit Palette Budget");
    /** @brief Commits the active undo transaction as a single `IdeamUndoRedo` action. */
    void commit_undo_transaction();
    /** @brief Cancels the active undo transaction and restores the snapshot captured at begin. */
    void cancel_undo_transaction();

    /** @brief Sets the embedded swatch weight distribution resource. */
    void set_swatch_distribution(const godot::Ref<BudgetDistributionResource> &p_dist);
    /** @brief Returns the embedded swatch weight distribution resource. */
    [[nodiscard]] godot::Ref<BudgetDistributionResource> get_swatch_distribution() const { return swatch_distribution_; }

    /** @brief Replaces the swatch dictionary array. */
    void set_swatches(const godot::Array &p_swatches);
    /** @brief Returns the swatch dictionary array. */
    [[nodiscard]] godot::Array get_swatches() const { return swatches_; }

    /** @brief Replaces per-tier clamp envelope dictionaries keyed by focus tier integer. */
    void set_tier_clamps(const godot::Dictionary &p_clamps);
    /** @brief Returns per-tier clamp envelope dictionaries. */
    [[nodiscard]] godot::Dictionary get_tier_clamps() const { return tier_clamps_; }

    /** @brief Adds or updates a swatch role and synchronizes its weight into `swatch_distribution`. */
    void add_swatch(
            const godot::StringName &p_role,
            const godot::Color &p_color,
            float p_weight = 1.0f,
            int p_focus_tier = BudgetDistributionResource::FOCUS_BACKGROUND,
            bool p_is_accent = false,
            float p_hue_jitter = 0.02f,
            float p_val_jitter = 0.05f);

    /** @brief Removes a swatch role and its distribution entry; returns `true` if removed. */
    bool remove_swatch(const godot::StringName &p_role);
    /** @brief Clears all swatches and resets `swatch_distribution` categories. */
    void clear_swatches();
    /** @brief Returns the number of configured swatches. */
    [[nodiscard]] int get_swatch_count() const;
    /** @brief Returns base RGBA colors for all configured swatches. */
    [[nodiscard]] godot::PackedColorArray get_swatch_colors() const;
    /** @brief Returns normalized percentages summing to `100.0` aligned with `swatches`. */
    [[nodiscard]] godot::PackedFloat32Array get_swatch_percentages() const;
    /** @brief Updates the raw weight for swatch `p_index` inside `swatch_distribution`. */
    bool set_swatch_weight_at(int p_index, float p_weight);
    /** @brief Updates swatch `p_index` in-place and synchronizes `swatch_distribution`. */
    bool update_swatch_at(
            int p_index,
            const godot::StringName &p_role,
            const godot::Color &p_color,
            float p_weight,
            int p_focus_tier,
            bool p_is_accent,
            float p_hue_jitter = 0.02f,
            float p_val_jitter = 0.05f);
    /** @brief Populates a curated starter palette preset (`0..3`). */
    void apply_starter_preset(int p_preset_id = 0);

    /** @brief Configures the HSV/value/contrast clamp envelope for `p_focus_tier`. */
    void set_tier_clamp(
            int p_focus_tier,
            float p_min_sat,
            float p_max_sat,
            float p_min_val,
            float p_max_val,
            bool p_bypass_clamp = false,
            float p_contrast_scale = 1.0f,
            float p_hue_shift_limit = 0.08f);

    /** @brief Returns the clamp envelope dictionary for `p_focus_tier`. */
    [[nodiscard]] godot::Dictionary get_tier_clamp(int p_focus_tier) const;

    /** @brief Clamps a single `Color` via pure C++26 `ideam::core::primitives::clamp_color()`. */
    [[nodiscard]] godot::Color clamp_color(
            const godot::Color &p_color,
            int p_focus_tier = BudgetDistributionResource::FOCUS_BACKGROUND,
            bool p_force_bypass = false) const;

    /** @brief Clamps a batch of `Color` values via pure C++26 `clamp_color_batch()`. */
    [[nodiscard]] godot::PackedColorArray clamp_colors(
            const godot::PackedColorArray &p_colors,
            int p_focus_tier = BudgetDistributionResource::FOCUS_BACKGROUND,
            bool p_force_bypass = false) const;

    /** @brief Samples a weighted jittered swatch color clamped to `p_focus_tier`. */
    [[nodiscard]] godot::Color sample_color(
            int64_t p_seed,
            int p_focus_tier = BudgetDistributionResource::FOCUS_BACKGROUND,
            bool p_force_bypass = false) const;

    /** @brief Samples a batch of swatch colors using stratified quotas or pure weighted sampling. */
    [[nodiscard]] godot::PackedColorArray sample_color_batch(
            int p_count,
            int64_t p_seed,
            int p_focus_tier = BudgetDistributionResource::FOCUS_BACKGROUND,
            bool p_stratified = true,
            bool p_force_bypass = false) const;

    /** @brief Returns the compiled `PaletteTierClampPOD` for `p_tier`. */
    [[nodiscard]] ideam::core::primitives::PaletteTierClampPOD get_tier_clamp_pod(uint8_t p_tier) const;
    /** @brief Compiles configured swatches into a pure C++26 `PaletteSwatchPOD` vector. */
    [[nodiscard]] std::vector<ideam::core::primitives::PaletteSwatchPOD> compile_swatch_pods() const;
};

} // namespace ideam::godot_ext

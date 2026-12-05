#pragma once

/**
 * @file semantic_coverage_report.h
 * @brief Tier 4 (`WorkflowTool`) to Tier 5 (`AgentTool`) semantic coverage heatmap contract.
 *
 * Captures how strongly local project resources cover each prioritized tag in a
 * `SemanticStyleRubric`, identifies deficit tags below their priority-adjusted thresholds,
 * and exports normalized float arrays ready to visualize in `HeatmapGrid`.
 *
 * @note Thread-safety: `SemanticCoverageReport` is a Godot `Resource`; mutations and queries
 *       must occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable coverage heatmap measuring how well local assets satisfy a `SemanticStyleRubric`.
 */
class IDEAM_FOUNDATION_API SemanticCoverageReport : public godot::Resource {
    GDCLASS(SemanticCoverageReport, godot::Resource)

private:
    godot::StringName rubric_id_;
    godot::PackedStringArray ordered_tags_;
    godot::Dictionary tag_scores_;            ///< tag (String) -> float [0.0, 1.0]
    godot::Dictionary tag_thresholds_;        ///< tag (String) -> float [0.0, 1.0]
    godot::Dictionary matched_assets_by_tag_; ///< tag (String) -> PackedStringArray of res:// paths
    godot::PackedStringArray deficit_tags_;
    float overall_coverage_ = 0.0f;

protected:
    static void _bind_methods();

public:
    SemanticCoverageReport() = default;
    ~SemanticCoverageReport() override = default;

    /** @brief Sets the source rubric identifier evaluated by this report. */
    void set_rubric_id(const godot::StringName &p_id) { rubric_id_ = p_id; }
    /** @brief Returns the source rubric identifier. */
    [[nodiscard]] godot::StringName get_rubric_id() const { return rubric_id_; }

    /** @brief Sets the ordered tag list defining heatmap cell alignment. */
    void set_ordered_tags(const godot::PackedStringArray &p_tags) { ordered_tags_ = p_tags; }
    /** @brief Returns the ordered tag list. */
    [[nodiscard]] godot::PackedStringArray get_ordered_tags() const { return ordered_tags_; }

    /** @brief Replaces the `tag -> score` dictionary. */
    void set_tag_scores(const godot::Dictionary &p_scores) { tag_scores_ = p_scores; }
    /** @brief Returns the `tag -> score` dictionary. */
    [[nodiscard]] godot::Dictionary get_tag_scores() const { return tag_scores_; }

    /** @brief Replaces the `tag -> threshold` dictionary. */
    void set_tag_thresholds(const godot::Dictionary &p_thresholds) { tag_thresholds_ = p_thresholds; }
    /** @brief Returns the `tag -> threshold` dictionary. */
    [[nodiscard]] godot::Dictionary get_tag_thresholds() const { return tag_thresholds_; }

    /** @brief Replaces the `tag -> PackedStringArray` matched asset map. */
    void set_matched_assets_by_tag(const godot::Dictionary &p_map) { matched_assets_by_tag_ = p_map; }
    /** @brief Returns the `tag -> PackedStringArray` matched asset map. */
    [[nodiscard]] godot::Dictionary get_matched_assets_by_tag() const { return matched_assets_by_tag_; }

    /** @brief Replaces the list of deficit tags falling below threshold. */
    void set_deficit_tags(const godot::PackedStringArray &p_deficits) { deficit_tags_ = p_deficits; }
    /** @brief Returns the list of deficit tags falling below threshold. */
    [[nodiscard]] godot::PackedStringArray get_deficit_tags() const { return deficit_tags_; }

    /** @brief Sets the aggregate normalized coverage score across all ordered tags. */
    void set_overall_coverage(float p_value) { overall_coverage_ = p_value; }
    /** @brief Returns the aggregate normalized coverage score (`[0.0, 1.0]`). */
    [[nodiscard]] float get_overall_coverage() const noexcept { return overall_coverage_; }

    /**
     * @brief Records clamped `[0.0, 1.0]` coverage for `p_tag` and recomputes deficits.
     * @param p_tag Rubric tag name.
     * @param p_score Observed coverage score (`[0.0, 1.0]`).
     * @param p_threshold Required minimum threshold (`[0.0, 1.0]`).
     * @param p_matched_assets Optional `res://` asset paths matching `p_tag`.
     */
    void record_tag_coverage(
            const godot::String &p_tag,
            float p_score,
            float p_threshold,
            const godot::PackedStringArray &p_matched_assets = godot::PackedStringArray());

    /** @brief Rebuilds `deficit_tags` and `overall_coverage` from `ordered_tags`, `tag_scores`, and `tag_thresholds`. */
    void recompute_deficits();
    /** @brief Returns `true` when `deficit_tags` is empty. */
    [[nodiscard]] bool meets_all_thresholds() const { return deficit_tags_.is_empty(); }
    /** @brief Exports normalized scores ordered by `ordered_tags` for `HeatmapGrid` rendering. */
    [[nodiscard]] godot::PackedFloat32Array to_heatmap_values() const;
    /** @brief Exports a summary `Dictionary` suitable for agent prompts and diagnostics. */
    [[nodiscard]] godot::Dictionary to_summary_dictionary() const;
};

} // namespace ideam::godot_ext

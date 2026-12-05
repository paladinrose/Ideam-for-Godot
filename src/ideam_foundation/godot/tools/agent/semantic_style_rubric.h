#pragma once

/**
 * @file semantic_style_rubric.h
 * @brief Tier 5 (`AgentTool`) prioritized semantic style rubric.
 *
 * Produced by an SLM/LLM agent from a natural-language brief (genres, inspirations,
 * disambiguated artifacts, exclusions) and passed down to a Tier 4 `WorkflowOrchestrator`
 * to generate a `SemanticCoverageReport` heatmap before gap-filling and generation.
 *
 * @note Thread-safety: `SemanticStyleRubric` is a Godot `Resource`; mutations and queries
 *       must occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable rubric specifying weighted semantic tags, coverage thresholds, exclusions, and provenance.
 */
class IDEAM_FOUNDATION_API SemanticStyleRubric : public godot::Resource {
    GDCLASS(SemanticStyleRubric, godot::Resource)

private:
    godot::StringName rubric_id_;
    godot::String prompt_summary_;
    godot::Dictionary prioritized_tags_;      ///< tag (String) -> priority weight float [0.0, 1.0]
    godot::Dictionary coverage_thresholds_;   ///< tag (String) -> minimum coverage float [0.0, 1.0]
    godot::Dictionary provenance_notes_;      ///< tag/concept (String) -> research rationale/source note
    godot::PackedStringArray excluded_tags_;  ///< Explicit negative constraints
    godot::Array candidate_external_sources_; ///< Array of Dictionaries (title, url, license, target_tags)

protected:
    static void _bind_methods();

public:
    SemanticStyleRubric() = default;
    ~SemanticStyleRubric() override = default;

    /** @brief Sets the unique identifier for this rubric. */
    void set_rubric_id(const godot::StringName &p_id) { rubric_id_ = p_id; }
    /** @brief Returns the unique identifier for this rubric. */
    [[nodiscard]] godot::StringName get_rubric_id() const { return rubric_id_; }

    /** @brief Sets the natural-language prompt/brief summary. */
    void set_prompt_summary(const godot::String &p_summary) { prompt_summary_ = p_summary; }
    /** @brief Returns the natural-language prompt/brief summary. */
    [[nodiscard]] godot::String get_prompt_summary() const { return prompt_summary_; }

    /** @brief Replaces the `tag -> priority weight [0.0, 1.0]` dictionary. */
    void set_prioritized_tags(const godot::Dictionary &p_tags) { prioritized_tags_ = p_tags; }
    /** @brief Returns the `tag -> priority weight` dictionary. */
    [[nodiscard]] godot::Dictionary get_prioritized_tags() const { return prioritized_tags_; }

    /** @brief Replaces the `tag -> minimum threshold [0.0, 1.0]` dictionary. */
    void set_coverage_thresholds(const godot::Dictionary &p_thresholds) { coverage_thresholds_ = p_thresholds; }
    /** @brief Returns the `tag -> minimum threshold` dictionary. */
    [[nodiscard]] godot::Dictionary get_coverage_thresholds() const { return coverage_thresholds_; }

    /** @brief Replaces the `tag -> provenance rationale` dictionary. */
    void set_provenance_notes(const godot::Dictionary &p_notes) { provenance_notes_ = p_notes; }
    /** @brief Returns the `tag -> provenance rationale` dictionary. */
    [[nodiscard]] godot::Dictionary get_provenance_notes() const { return provenance_notes_; }

    /** @brief Sets tags explicitly excluded by negative constraints. */
    void set_excluded_tags(const godot::PackedStringArray &p_tags) { excluded_tags_ = p_tags; }
    /** @brief Returns tags explicitly excluded by negative constraints. */
    [[nodiscard]] godot::PackedStringArray get_excluded_tags() const { return excluded_tags_; }

    /** @brief Sets candidate external reference source dictionaries (`title`, `url`, `license`, `target_tags`). */
    void set_candidate_external_sources(const godot::Array &p_sources) { candidate_external_sources_ = p_sources; }
    /** @brief Returns candidate external reference source dictionaries. */
    [[nodiscard]] godot::Array get_candidate_external_sources() const { return candidate_external_sources_; }

    /**
     * @brief Adds or updates a prioritized tag entry with clamped `[0.0, 1.0]` priority and threshold.
     * @param p_tag Tag name.
     * @param p_priority Priority weight (`[0.0, 1.0]`).
     * @param p_min_threshold Minimum acceptable coverage (`[0.0, 1.0]`).
     * @param p_provenance_note Optional research rationale or source citation.
     */
    void add_tag(
            const godot::String &p_tag,
            float p_priority = 0.75f,
            float p_min_threshold = 0.5f,
            const godot::String &p_provenance_note = "");

    /** @brief Serializes the rubric into a JSON-compatible `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_dictionary() const;
};

} // namespace ideam::godot_ext

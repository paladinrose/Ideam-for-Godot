#pragma once

/**
 * @file linguistic_object_profiler.h
 * @brief Harvests native Godot class hierarchy, UI text controls, properties, methods,
 *        signals, metadata, and `PackedScene` `SceneState` into `SemanticTagSetResource`
 *        and 64-byte `core::LinguisticProfilePOD` DOD descriptors.
 */

#include "export.h"

#include "core/linguistics/semantic_lexicon_core.h"
#include "godot/linguistics/metadata_linguistics_manager.h"
#include "godot/linguistics/semantic_prompt_parser.h"
#include "godot/linguistics/sememe_resource.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/scene_state.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>
#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Ingestion compiler bridging Godot reflection / UI / SceneState channels to DOD semantics.
 */
class IDEAM_NARRATIVE_AI_API LinguisticObjectProfiler : public godot::RefCounted {
    GDCLASS(LinguisticObjectProfiler, godot::RefCounted)

private:
    mutable godot::Ref<SemanticPromptParser> prompt_parser_;
    mutable godot::Ref<MetadataLinguisticsManager> metadata_manager_;

    uint32_t enabled_channels_mask_   = core::LING_SOURCE_ALL;
    int max_inheritance_depth_        = 5;
    int max_ui_items_to_sample_       = 16;
    bool include_engine_base_members_ = false;
    bool include_child_ui_labels_     = true;
    bool auto_cache_pod_in_metadata_  = true;

    void _ensure_helpers() const;

    void _harvest_class_hierarchy(
        const godot::Object *p_object,
        const godot::Ref<SemanticTagSetResource> &r_tag_set,
        godot::PackedStringArray &r_class_tokens
    ) const;

    void _harvest_names_and_groups(
        const godot::Object *p_object,
        const godot::Ref<SemanticTagSetResource> &r_tag_set,
        godot::PackedStringArray &r_name_tokens
    ) const;

    void _harvest_ui_text_controls(
        godot::Object *p_object,
        const godot::Ref<SemanticTagSetResource> &r_tag_set,
        godot::PackedStringArray &r_ui_texts,
        int p_child_depth = 0
    ) const;

    void _harvest_reflected_properties(
        const godot::Object *p_object,
        const godot::Ref<SemanticTagSetResource> &r_tag_set,
        godot::PackedStringArray &r_property_names,
        uint32_t &r_property_trait_mask
    ) const;

    void _harvest_reflected_methods(
        const godot::Object *p_object,
        const godot::Ref<SemanticTagSetResource> &r_tag_set,
        godot::PackedStringArray &r_method_verbs,
        uint32_t &r_method_trait_mask
    ) const;

    void _harvest_reflected_signals(
        const godot::Object *p_object,
        const godot::Ref<SemanticTagSetResource> &r_tag_set,
        godot::PackedStringArray &r_signal_events,
        uint32_t &r_signal_trait_mask
    ) const;

protected:
    static void _bind_methods();

public:
    LinguisticObjectProfiler() = default;
    ~LinguisticObjectProfiler() override = default;

    // --- Configuration Properties ---
    void set_prompt_parser(const godot::Ref<SemanticPromptParser> &p_parser) { prompt_parser_ = p_parser; }
    [[nodiscard]] godot::Ref<SemanticPromptParser> get_prompt_parser() const;

    void set_metadata_manager(const godot::Ref<MetadataLinguisticsManager> &p_mgr) { metadata_manager_ = p_mgr; }
    [[nodiscard]] godot::Ref<MetadataLinguisticsManager> get_metadata_manager() const;

    void set_enabled_channels_mask(int p_mask) { enabled_channels_mask_ = static_cast<uint32_t>(p_mask & 0xFFFF); }
    [[nodiscard]] int get_enabled_channels_mask() const noexcept { return static_cast<int>(enabled_channels_mask_); }

    void set_max_inheritance_depth(int p_depth) { max_inheritance_depth_ = std::clamp(p_depth, 1, 16); }
    [[nodiscard]] int get_max_inheritance_depth() const noexcept { return max_inheritance_depth_; }

    void set_max_ui_items_to_sample(int p_max_items) { max_ui_items_to_sample_ = std::clamp(p_max_items, 1, 128); }
    [[nodiscard]] int get_max_ui_items_to_sample() const noexcept { return max_ui_items_to_sample_; }

    void set_include_engine_base_members(bool p_inc) { include_engine_base_members_ = p_inc; }
    [[nodiscard]] bool get_include_engine_base_members() const noexcept { return include_engine_base_members_; }

    void set_include_child_ui_labels(bool p_inc) { include_child_ui_labels_ = p_inc; }
    [[nodiscard]] bool get_include_child_ui_labels() const noexcept { return include_child_ui_labels_; }

    void set_auto_cache_pod_in_metadata(bool p_cache) { auto_cache_pod_in_metadata_ = p_cache; }
    [[nodiscard]] bool get_auto_cache_pod_in_metadata() const noexcept { return auto_cache_pod_in_metadata_; }

    // --- Core Object & Subtree Profiling API ---
    [[nodiscard]] godot::Ref<SemanticTagSetResource> profile_object(
        godot::Object *p_object,
        bool p_use_cached_metadata_if_present = false
    ) const;

    [[nodiscard]] godot::Dictionary inspect_object_linguistic_breakdown(
        godot::Object *p_object
    ) const;

    [[nodiscard]] godot::Ref<SemanticTagSetResource> profile_node_subtree(
        godot::Node *p_root_node,
        int p_max_depth = 4
    ) const;

    // --- Zero-Instantiation `PackedScene` (`SceneState`) Profiling ---
    [[nodiscard]] godot::Ref<SemanticTagSetResource> profile_packed_scene(
        const godot::Ref<godot::PackedScene> &p_scene
    ) const;

    [[nodiscard]] godot::Ref<SemanticTagSetResource> profile_scene_state_node(
        const godot::Ref<godot::SceneState> &p_state,
        int p_node_idx
    ) const;

    // --- Similarity & Matching Between Live Godot Objects ---
    [[nodiscard]] float compute_semantic_similarity_between_objects(
        godot::Object *p_object_a,
        godot::Object *p_object_b,
        float p_nuclear_weight = 0.75f,
        float p_peripheral_weight = 0.25f
    ) const;

    [[nodiscard]] bool does_object_match_prompt(
        godot::Object *p_object,
        const godot::String &p_natural_language_prompt,
        float p_min_affinity = 0.35f
    ) const;

    // --- DOD Compilation Bridges ---
    [[nodiscard]] core::LinguisticProfilePOD compile_linguistic_profile_pod(
        godot::Object *p_object,
        bool p_cache_in_metadata = true
    ) const;

    [[nodiscard]] core::LinguisticReflectionSignaturePOD compile_reflection_signature_pod(
        const godot::Object *p_object
    ) const;

    [[nodiscard]] godot::Dictionary build_reflection_signature_dictionary(
        const godot::Object *p_object
    ) const;

    [[nodiscard]] godot::PackedByteArray profile_objects_to_dod_buffer(
        const godot::Array &p_objects,
        bool p_cache_in_metadata = true
    ) const;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file narreme.h
 * @brief Base `Resource` node (`Narreme`) for all Ideam interactive narrative entities.
 */

#include "export.h"

#include "godot/games/gameplay/gameplay_condition.h"
#include "godot/linguistics/sememe_resource.h"
#include "godot/narratives/narrative_metadata_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Base narrative atom (`Resource`) providing identity, traits, groups, 4D affinity, semantic tags, and condition reflection.
 */
class IDEAM_NARRATIVE_AI_API Narreme : public godot::Resource {
    GDCLASS(Narreme, godot::Resource)

protected:
    static void _bind_methods();

    godot::Ref<IdeamUndoRedo> undo_redo_;
    bool undo_redo_suppressed_ = false;
    bool _is_ready             = false;

    godot::String official_name;
    godot::Ref<NarrativeMetadataResource> metadata_;
    godot::PackedInt32Array traits;
    godot::PackedInt32Array narrative_groups;
    godot::Vector4 affinity = godot::Vector4(0.0f, 0.0f, 0.0f, 0.0f);
    godot::Ref<SemanticTagSetResource> semantic_tags_;
    godot::StringName help_topic_id_;

    struct ScopedNarremeUndoSuppress {
        bool &flag_ref;
        bool previous_value;
        explicit ScopedNarremeUndoSuppress(bool &p_flag) noexcept
            : flag_ref(p_flag), previous_value(p_flag) {
            flag_ref = true;
        }
        ~ScopedNarremeUndoSuppress() noexcept {
            flag_ref = previous_value;
        }
    };

    [[nodiscard]] bool _can_record_undo() const noexcept {
        return undo_redo_.is_valid() && !undo_redo_suppressed_;
    }

    static godot::Dictionary make_condition_descriptor(
        int p_id,
        const godot::String &p_canonical_key,
        const godot::String &p_display_fragment,
        const godot::String &p_frame_name,
        const godot::String &p_subject_role,
        const godot::String &p_object_role,
        const godot::PackedStringArray &p_semantic_tags = godot::PackedStringArray(),
        bool p_requires_object                          = false,
        const godot::String &p_expected_object_class    = godot::String()
    );

public:
    Narreme() = default;
    ~Narreme() override = default;

    /** @brief Initializes the Narreme runtime/editor wiring once. */
    virtual void initialize();

    /** @brief Assigns an optional `IdeamUndoRedo` history tracker. */
    virtual void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    void set_official_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_official_name() const { return official_name; }

    virtual void set_metadata(const godot::Ref<NarrativeMetadataResource> &p_metadata);
    [[nodiscard]] godot::Ref<NarrativeMetadataResource> get_metadata() const { return metadata_; }

    void set_traits(const godot::PackedInt32Array &p_traits);
    [[nodiscard]] godot::PackedInt32Array get_traits() const { return traits; }

    void set_narrative_groups(const godot::PackedInt32Array &p_groups);
    [[nodiscard]] godot::PackedInt32Array get_narrative_groups() const { return narrative_groups; }

    // Traits convenience API (integer ID & title-based)
    bool add_trait_id(int32_t p_trait_id);
    bool remove_trait_id(int32_t p_trait_id);
    [[nodiscard]] bool has_trait_id(int32_t p_trait_id) const;
    int32_t add_trait_by_name(const godot::String &p_title);
    bool remove_trait_by_name(const godot::String &p_title);
    [[nodiscard]] bool has_trait_by_name(const godot::String &p_title) const;
    [[nodiscard]] godot::PackedStringArray get_trait_names() const;

    // Narrative Groups convenience API (integer ID & title-based)
    bool add_narrative_group_id(int32_t p_group_id);
    bool remove_narrative_group_id(int32_t p_group_id);
    [[nodiscard]] bool has_narrative_group_id(int32_t p_group_id) const;
    int32_t add_narrative_group_by_name(const godot::String &p_title);
    bool remove_narrative_group_by_name(const godot::String &p_title);
    [[nodiscard]] bool has_narrative_group_by_name(const godot::String &p_title) const;
    [[nodiscard]] godot::PackedStringArray get_narrative_group_names() const;

    // Fast-path & cross-table comparison API
    [[nodiscard]] bool matches_trait_from(
        int32_t p_other_trait_id,
        const godot::Ref<NarrativeMetadataResource> &p_other_metadata
    ) const;
    [[nodiscard]] bool matches_narrative_group_from(
        int32_t p_other_group_id,
        const godot::Ref<NarrativeMetadataResource> &p_other_metadata
    ) const;
    [[nodiscard]] int32_t count_shared_traits(Narreme *p_other) const;
    [[nodiscard]] int32_t count_shared_narrative_groups(Narreme *p_other) const;

    void set_affinity(const godot::Vector4 &p_affinity);
    [[nodiscard]] godot::Vector4 get_affinity() const { return affinity; }

    void set_semantic_tags(const godot::Ref<SemanticTagSetResource> &p_tags);
    [[nodiscard]] godot::Ref<SemanticTagSetResource> get_semantic_tags() const { return semantic_tags_; }
    godot::Ref<SemanticTagSetResource> get_or_create_semantic_tags();

    void set_help_topic_id(const godot::StringName &p_topic_id);
    [[nodiscard]] godot::StringName get_help_topic_id() const;

    /** @brief Computes symbolic casting discrepancy score (lower is better fit) against another `Narreme`. */
    [[nodiscard]] virtual int score_similarity(Narreme *p_other) const;

    /** @brief Returns structured FrameNet/semantic condition descriptors compatible with `p_narreme`. */
    [[nodiscard]] virtual godot::TypedArray<godot::Dictionary> get_narrative_condition_descriptors(Narreme *p_narreme = nullptr) const;

    /** @brief Returns human-readable condition display fragments compatible with `p_narreme`. */
    [[nodiscard]] virtual godot::Array get_narrative_conditions(Narreme *p_narreme = nullptr) const;

    /** @brief Returns the structured descriptor for condition index `p_condition_id`. */
    [[nodiscard]] godot::Dictionary describe_narrative_condition(int p_condition_id, Narreme *p_narreme = nullptr) const;

    /** @brief Resolves a canonical semantic key (e.g. `character.located_at`) to its integer predicate ID, or `-1`. */
    [[nodiscard]] int find_condition_id_by_key(const godot::StringName &p_canonical_key, Narreme *p_narreme = nullptr) const;

    /** @brief Evaluates atomic narrative condition `p_condition_id` optionally against `p_conditional_narreme`. */
    [[nodiscard]] virtual NarremeConditionStatus check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme = nullptr) const;

    /** @brief Returns the concrete Narreme subclass name without Godot ClassDB string overhead. */
    [[nodiscard]] virtual godot::String get_class_name_str() const;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file narrative_condition.h
 * @brief Subject-Predicate-Object `Incident_Condition` querying `Narreme` states.
 */

#include "export.h"

#include "godot/linguistics/sememe_resource.h"
#include "godot/narratives/helpers/incident_condition.h"
#include "godot/narratives/narreme.h"
#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Atomic narrative condition evaluating a subject `Narreme` (and optional object `Narreme`) via predicate ID or canonical semantic key.
 */
class IDEAM_NARRATIVE_AI_API Narrative_Condition : public Incident_Condition {
    GDCLASS(Narrative_Condition, Incident_Condition)

protected:
    static void _bind_methods();

private:
    godot::Ref<IdeamResourceLink> _subject_link;
    int _condition = 0;
    godot::Ref<IdeamResourceLink> _object_link;
    bool subject_is_symbolic = false;
    bool object_is_symbolic  = false;
    godot::StringName semantic_predicate_key_;
    godot::Ref<SemanticFrameResource> semantic_frame_;

    void _apply_configuration_direct(
        const godot::Ref<Narreme> &p_subject,
        int p_condition,
        const godot::Ref<Narreme> &p_object,
        bool p_subject_symbolic,
        bool p_object_symbolic
    );

public:
    Narrative_Condition();
    ~Narrative_Condition() override;

    void initialize() override;
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) override;

    void set_subject_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_subject_link() const;

    void set_subject(const godot::Ref<Narreme> &p_subject);
    [[nodiscard]] godot::Ref<Narreme> get_subject() const;

    void set_object_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_object_link() const;

    void set_object(const godot::Ref<Narreme> &p_object);
    [[nodiscard]] godot::Ref<Narreme> get_object() const;

    void set_condition(int p_condition);
    [[nodiscard]] int get_condition() const;

    void set_subject_is_symbolic(bool p_val);
    [[nodiscard]] bool get_subject_is_symbolic() const;

    void set_object_is_symbolic(bool p_val);
    [[nodiscard]] bool get_object_is_symbolic() const;

    void set_semantic_predicate_key(const godot::StringName &p_key);
    [[nodiscard]] godot::StringName get_semantic_predicate_key() const { return semantic_predicate_key_; }

    void set_semantic_frame(const godot::Ref<SemanticFrameResource> &p_frame);
    [[nodiscard]] godot::Ref<SemanticFrameResource> get_semantic_frame() const { return semantic_frame_; }

    /** @brief Refreshes `semantic_predicate_key` from `_subject->describe_narrative_condition(...)`. */
    void sync_semantic_predicate_key();

    /** @brief Resolves and assigns the integer condition ID matching `p_canonical_key`. */
    bool set_condition_by_key(const godot::StringName &p_canonical_key);

    /** @brief Returns the FrameNet/semantic descriptor dictionary for the active subject/condition pair. */
    [[nodiscard]] godot::Dictionary get_semantic_descriptor() const;

    /** @brief Formats a readable English condition sentence from subject, predicate fragment, and object. */
    [[nodiscard]] godot::String format_sentence() const;

    /** @brief Atomically applies configuration with undo/redo support. */
    void commit_configuration(
        const godot::Ref<Narreme> &p_subject,
        int p_condition,
        const godot::Ref<Narreme> &p_object,
        bool p_subject_symbolic     = false,
        bool p_object_symbolic      = false,
        const godot::String &p_action_name = godot::String("Configure Narrative Condition")
    );

    /** @brief Evaluates `_subject->check_narrative_condition(_condition, _object.ptr())` and emits transition signals. */
    NarremeConditionStatus evaluate_condition() override;
};

} // namespace ideam::godot_ext

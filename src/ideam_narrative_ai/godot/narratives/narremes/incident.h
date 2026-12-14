#pragma once

/**
 * @file incident.h
 * @brief Discrete event `Narreme` (Incident / Moment) aggregating child `GameplayConditionBase` gates.
 */

#include "export.h"

#include "godot/games/gameplay/gameplay_condition.h"
#include "godot/linguistics/sememe_resource.h"
#include "godot/narratives/narreme.h"

#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

class Narrative_Condition;

/** @brief Execution state of an `Incident` narreme. */
enum IncidentStatus {
    HAS_NOT_HAPPENED = 0,
    HAS_HAPPENED     = 1,
    CANNOT_HAPPEN    = 2
};

/**
 * @brief Event atom (or symbolic Moment) triggered when all child `GameplayConditionBase` prerequisites are met.
 */
class IDEAM_NARRATIVE_AI_API Incident : public Narreme {
    GDCLASS(Incident, Narreme)

protected:
    static void _bind_methods();

private:
    IncidentStatus status = IncidentStatus::HAS_NOT_HAPPENED;
    godot::TypedArray<GameplayConditionBase> conditions;
    godot::Ref<SemanticFrameResource> semantic_frame_;

    void _set_semantic_frame_direct(const godot::Ref<SemanticFrameResource> &p_frame);
    void _insert_condition_at_direct(int p_index, const godot::Ref<GameplayConditionBase> &p_condition);
    void _remove_condition_at_direct(int p_index);
    void _connect_to_condition(const godot::Ref<GameplayConditionBase> &condition);
    void _disconnect_from_condition(const godot::Ref<GameplayConditionBase> &condition);

public:
    Incident();
    ~Incident() override;

    void initialize() override;

    void set_status(IncidentStatus p_status);
    [[nodiscard]] IncidentStatus get_status() const;

    void set_conditions(const godot::TypedArray<GameplayConditionBase> &p_conditions);
    [[nodiscard]] godot::TypedArray<GameplayConditionBase> get_conditions() const;

    void set_semantic_frame(const godot::Ref<SemanticFrameResource> &p_frame);
    [[nodiscard]] godot::Ref<SemanticFrameResource> get_semantic_frame() const { return semantic_frame_; }

    void commit_semantic_frame(
        const godot::Ref<SemanticFrameResource> &p_frame,
        const godot::String &p_action_name = godot::String("Set Incident Semantic Frame")
    );

    void evaluate_incident();
    void gather_conditions();
    int create_narrative_condition(const godot::Ref<Narreme> &object, int condition, const godot::Ref<Narreme> &subject = nullptr);
    int add_condition(const godot::Ref<GameplayConditionBase> &new_condition);
    [[nodiscard]] int get_condition_id(const godot::Ref<GameplayConditionBase> &condition) const;
    [[nodiscard]] bool has_condition(const godot::Ref<GameplayConditionBase> &condition) const;
    NarremeConditionStatus evaluate_condition(int id);
    bool remove_condition(const godot::Ref<GameplayConditionBase> &condition);
    bool remove_condition_at(int condition_ID);

    void _narcon_subject_change(const godot::Ref<Narrative_Condition> &narcon);
    void _narcon_object_change(const godot::Ref<Narrative_Condition> &narcon);
    void _narcon_condition_change(const godot::Ref<Narrative_Condition> &narcon);

    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_narrative_condition_descriptors(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] godot::Array get_narrative_conditions(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] NarremeConditionStatus check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme = nullptr) const override;
    [[nodiscard]] godot::String get_class_name_str() const override;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::IncidentStatus);

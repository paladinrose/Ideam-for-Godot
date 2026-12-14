#pragma once

/**
 * @file causal_condition.h
 * @brief Hierarchical composite `Incident_Condition` checking child `GameplayConditionBase` expectations.
 */

#include "export.h"

#include "godot/narratives/helpers/incident_condition.h"

#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Evaluates hierarchical causal trees over child `GameplayConditionBase` items and expected statuses.
 */
class IDEAM_NARRATIVE_AI_API Causal_Condition : public Incident_Condition {
    GDCLASS(Causal_Condition, Incident_Condition)

protected:
    static void _bind_methods();

private:
    godot::TypedArray<GameplayConditionBase> conditions;
    godot::TypedArray<int> causes;

    void _insert_condition_at_direct(int p_index, const godot::Ref<GameplayConditionBase> &p_condition, int p_cause);
    void _remove_condition_at_direct(int p_index);

public:
    Causal_Condition();
    ~Causal_Condition() override;

    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) override;

    void set_conditions(const godot::TypedArray<GameplayConditionBase> &p_conditions);
    [[nodiscard]] godot::TypedArray<GameplayConditionBase> get_conditions() const;

    void set_causes(const godot::TypedArray<int> &p_causes);
    [[nodiscard]] godot::TypedArray<int> get_causes() const;

    /** @brief Appends a child condition with its required `NarremeConditionStatus` expectation. */
    void add_condition(const godot::Ref<GameplayConditionBase> &condition, NarremeConditionStatus cause);

    /** @brief Removes the child condition and expected cause entry at `id`. */
    void remove_condition_at(int id);

    /** @brief Evaluates all child conditions against `causes` and emits transition signals. */
    NarremeConditionStatus evaluate_condition() override;
};

} // namespace ideam::godot_ext

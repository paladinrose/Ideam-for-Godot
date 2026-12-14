#pragma once

/**
 * @file incident_condition.h
 * @brief Base class (`Incident_Condition`) for Incident conditions inheriting `GameplayConditionBase`.
 */

#include "export.h"

#include "godot/games/gameplay/gameplay_condition.h"
#include "godot/utilities/ideam_undo_redo.h"

namespace ideam::godot_ext {

/**
 * @brief Narrative-domain condition base inheriting shared status/title/undo state from `GameplayConditionBase`.
 */
class IDEAM_NARRATIVE_AI_API Incident_Condition : public GameplayConditionBase {
    GDCLASS(Incident_Condition, GameplayConditionBase)

protected:
    static void _bind_methods();

    godot::Ref<IdeamUndoRedo> ic_undo_redo_;
    bool ic_undo_suppressed_ = false;
    bool _is_ready           = false;

    [[nodiscard]] bool _can_record_undo() const noexcept {
        return ic_undo_redo_.is_valid() && !ic_undo_suppressed_;
    }

public:
    Incident_Condition() = default;
    ~Incident_Condition() override = default;

    /** @brief Initializes the condition resource once. */
    void initialize() override;

    /** @brief Assigns an optional `IdeamUndoRedo` instance and mirrors it to `GameplayConditionBase`. */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) override;
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_ic_undo_redo() const { return ic_undo_redo_; }
};

} // namespace ideam::godot_ext

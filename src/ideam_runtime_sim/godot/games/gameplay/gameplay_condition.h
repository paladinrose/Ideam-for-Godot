#pragma once

/**
 * @file gameplay_condition.h
 * @brief Neutral Tier 2 gameplay condition interface (`GameplayConditionBase` and `GameplayCondition`)
 *        breaking the legacy `games <-> narratives` circular dependency.
 *
 * Tier 3 `ideam_narrative_ai` (`Incident_Condition`, `Narrative_Condition`, etc.) inherits
 * downward from `GameplayConditionBase` with zero upward coupling into `ideam_runtime_sim`.
 */

#include "export.h"
#include "core/games/games_common.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

using GameplayConditionStatus = ideam::core::GameplayConditionStatus;
using NarremeConditionStatus  = ideam::core::GameplayConditionStatus;

/**
 * @brief Abstract base `Resource` for evaluable gameplay and narrative conditions.
 */
class IDEAM_RUNTIME_SIM_API GameplayConditionBase : public godot::Resource {
    GDCLASS(GameplayConditionBase, godot::Resource)

private:
    godot::String title_;
    GameplayConditionStatus last_status_ = core::GameplayConditionStatus::UNKNOWN;

    void _set_title_direct(const godot::String &p_title);

protected:
    bool _is_ready = false;
    godot::Ref<IdeamUndoRedo> undo_redo_;
    bool undo_redo_suppressed_ = false;

    [[nodiscard]] bool _can_record_undo() const noexcept {
        return undo_redo_.is_valid() && !undo_redo_suppressed_;
    }

    static void _bind_methods();

public:
    GameplayConditionBase() = default;
    ~GameplayConditionBase() override = default;

    /** @brief Lazily initializes condition defaults (such as default title). */
    virtual void initialize();

    /** @brief Binds an `IdeamUndoRedo` instance for reversible condition edits. */
    virtual void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    /** @brief Returns the bound `IdeamUndoRedo` instance. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    /** @brief Temporarily suppresses undo/redo recording during composite operations. */
    void set_undo_redo_suppressed(bool p_suppressed) noexcept { undo_redo_suppressed_ = p_suppressed; }
    /** @brief Returns `true` if undo/redo recording is currently suppressed. */
    [[nodiscard]] bool is_undo_redo_suppressed() const noexcept { return undo_redo_suppressed_; }

    /** @brief Sets the human-readable title of this condition. */
    void set_title(const godot::String &p_title);
    /** @brief Returns the human-readable title of this condition. */
    [[nodiscard]] godot::String get_title() const;
    /** @brief Applies a title change through `IdeamUndoRedo` when available. */
    void commit_title(const godot::String &p_title, const godot::String &p_action_name = "Rename Condition");

    /** @brief Sets the cached last-evaluated `GameplayConditionStatus`. */
    void set_last_status(GameplayConditionStatus p_status);
    /** @brief Returns the cached last-evaluated `GameplayConditionStatus`. */
    [[nodiscard]] GameplayConditionStatus get_last_status() const;

    /**
     * @brief Evaluates the condition and returns its current `GameplayConditionStatus`.
     * @return Current `GameplayConditionStatus`.
     */
    virtual GameplayConditionStatus evaluate_condition();
};

/**
 * @brief Concrete gameplay-driven condition resource whose status can be mutated by game logic
 *        and inspected by `GameplayRule` or Tier 3 narrative systems.
 */
class IDEAM_RUNTIME_SIM_API GameplayCondition : public GameplayConditionBase {
    GDCLASS(GameplayCondition, GameplayConditionBase)

private:
    GameplayConditionStatus gameplay_status_ = core::GameplayConditionStatus::UNKNOWN;

protected:
    static void _bind_methods();

public:
    GameplayCondition() = default;
    ~GameplayCondition() override = default;

    /** @brief Sets the explicit gameplay status evaluated on the next check. */
    void set_gameplay_status(GameplayConditionStatus p_status);
    /** @brief Returns the explicit gameplay status. */
    [[nodiscard]] GameplayConditionStatus get_gameplay_status() const;

    /** @brief Transitions `gameplay_status` to `MET` (unless permanent/cannot-meet) and evaluates. */
    void set_condition_met();
    /** @brief Transitions `gameplay_status` to `NOT_MET` (unless permanent/cannot-meet) and evaluates. */
    void set_condition_not_met();
    /** @brief Transitions `gameplay_status` to `UNKNOWN` (unless permanent/cannot-meet) and evaluates. */
    void set_condition_unknown();
    /** @brief Transitions `gameplay_status` to `PERMANENT` (unless permanent/cannot-meet) and evaluates. */
    void set_condition_permanent();
    /** @brief Transitions `gameplay_status` to `CANNOT_MEET` (unless permanent/cannot-meet) and evaluates. */
    void set_condition_cannot_meet();

    /** @brief Evaluates status transitions and emits `met`, `unmet`, `cannot_meet`, or `became_unknown`. */
    GameplayConditionStatus evaluate_condition() override;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::core::GameplayConditionStatus);

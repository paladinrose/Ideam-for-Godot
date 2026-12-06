#pragma once

/**
 * @file tutorial_tool_dispatcher.h
 * @brief Co-Pilot Layer reversible tool-call dispatcher for interactive guidance.
 *
 * Implements the 5 bounded, reversible Co-Pilot tool calls:
 * 1. `point_to_control(selector, message)`
 * 2. `coach_value_entry(selector, property_name, recommended_value, rationale)`
 * 3. `generate_dynamic_checklist(title, steps_array)`
 * 4. `launch_smart_tool_or_wizard(tool_key, preset_dict)`
 * 5. `demonstrate_step_reversible(action_name, target_selector, property, value)`
 *
 * @note Thread-safety: Resolves `Control`s via `ObjectID` / `SceneTree` and dispatches
 *       `AgentToolBridge` Undo/Redo edits on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/agent/agent_tool_bridge.h"
#include "godot/tools/tool_context.h"
#include "godot/tutorials/resources/tutorial_resource.h"
#include "godot/tutorials/ui/tutorial_checklist_dock.h"
#include "godot/tutorials/ui/tutorial_spotlight_overlay.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

/**
 * @brief Dispatches reversible UI spotlights, dynamic checklists, and Undo/Redo demonstrations.
 */
class IDEAM_FOUNDATION_API TutorialToolDispatcher : public godot::RefCounted {
    GDCLASS(TutorialToolDispatcher, godot::RefCounted)

private:
    godot::ObjectID checklist_dock_id_;
    godot::ObjectID spotlight_overlay_id_;
    godot::Ref<ToolContext> tool_context_;
    godot::Ref<AgentToolBridge> agent_bridge_;

    void _ensure_defaults();
    [[nodiscard]] TutorialChecklistDock *_resolve_checklist_dock() const;
    [[nodiscard]] TutorialSpotlightOverlay *_resolve_spotlight_overlay() const;

protected:
    static void _bind_methods();

public:
    TutorialToolDispatcher() = default;
    ~TutorialToolDispatcher() override = default;

    /** @brief Binds the target `TutorialChecklistDock` (tracked safely by `ObjectID`). */
    void set_checklist_dock(TutorialChecklistDock *p_dock);
    /** @brief Returns the currently bound `TutorialChecklistDock`, or `nullptr` if detached/freed. */
    [[nodiscard]] TutorialChecklistDock *get_checklist_dock() const { return _resolve_checklist_dock(); }

    /** @brief Binds the target `TutorialSpotlightOverlay` (tracked safely by `ObjectID`). */
    void set_spotlight_overlay(TutorialSpotlightOverlay *p_overlay);
    /** @brief Returns the currently bound `TutorialSpotlightOverlay`, or `nullptr` if detached/freed. */
    [[nodiscard]] TutorialSpotlightOverlay *get_spotlight_overlay() const { return _resolve_spotlight_overlay(); }

    /** @brief Sets the session `ToolContext` supplying `IdeamUndoRedo` for demonstrations. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context) { tool_context_ = p_context; }
    /** @brief Returns the active `ToolContext` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context();

    /** @brief Sets the `AgentToolBridge` used to dispatch reversible property edits. */
    void set_agent_bridge(const godot::Ref<AgentToolBridge> &p_bridge) { agent_bridge_ = p_bridge; }
    /** @brief Returns the active `AgentToolBridge` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<AgentToolBridge> get_agent_bridge();

    /**
     * @brief Highlights the `Control` resolved by `p_selector` using `TutorialSpotlightOverlay`.
     * @param p_selector `ideam_ui_selector` metadata tag, node name, or relative `NodePath`.
     * @param p_message Instruction text displayed in the callout bubble.
     * @return `true` if both overlay and target control were found.
     */
    bool point_to_control(const godot::String &p_selector, const godot::String &p_message);

    /**
     * @brief Spotlights `p_selector` with a value-entry recommendation hint and rationale.
     * @param p_selector Target UI control selector.
     * @param p_property_name Property being coached.
     * @param p_recommended_value Recommended property value displayed as a coaching hint.
     * @param p_rationale Explanation shown in the callout body.
     * @return `true` if both overlay and target control were found.
     */
    bool coach_value_entry(
            const godot::String &p_selector,
            const godot::StringName &p_property_name,
            const godot::Variant &p_recommended_value,
            const godot::String &p_rationale);

    /**
     * @brief Constructs a dynamic `TutorialResource` from `p_steps_array` and loads it into the dock.
     * @param p_title Display title for the generated checklist tutorial.
     * @param p_steps_array Array of step titles (`String`) or step dictionaries (`title`, `body`, `selector`).
     * @return Newly generated `TutorialResource`.
     */
    godot::Ref<TutorialResource> generate_dynamic_checklist(
            const godot::String &p_title,
            const godot::Array &p_steps_array);

    /**
     * @brief Emits `tool_launch_requested` and invokes any matching `ToolRegistry` workspace launcher.
     * @param p_tool_key Workspace/tool identifier.
     * @param p_preset_dict Optional preset parameters (e.g. `"asset"` resource).
     * @return `true` if a registered `BridgeLauncher` handled the launch.
     */
    bool launch_smart_tool_or_wizard(
            const godot::StringName &p_tool_key,
            const godot::Dictionary &p_preset_dict = godot::Dictionary());

    /**
     * @brief Applies an Undo/Redo-backed property edit on the control resolved by `p_target_selector`.
     * @param p_action_name Human-readable Undo/Redo action label.
     * @param p_target_selector Selector resolving the target `Control`.
     * @param p_property Property name on the target `Control`.
     * @param p_value New value to apply reversibly.
     * @return `true` if the target was resolved and mutated via `AgentToolBridge`.
     */
    bool demonstrate_step_reversible(
            const godot::String &p_action_name,
            const godot::String &p_target_selector,
            const godot::StringName &p_property,
            const godot::Variant &p_value);
};

} // namespace ideam::godot_ext

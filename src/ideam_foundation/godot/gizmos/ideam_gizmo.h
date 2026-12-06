#pragma once

/**
 * @file ideam_gizmo.h
 * @brief Trans-environment 3D gizmo controller base class (`IdeamGizmo`).
 *
 * Domain gizmos inherit `IdeamGizmo` instead of `godot::EditorNode3DGizmoPlugin`,
 * emitting semantic draw commands into `IdeamGizmoDrawList` and receiving unified
 * handle drag, click, and modifier-key callbacks across all four authoring contexts:
 * 1. Godot Editor 3D Viewport (`IdeamEditorGizmoAdapter`)
 * 2. Custom Editor 3D SubViewport (`IdeamViewportGizmoBackend` / `IdeamViewport3DHost`)
 * 3. Runtime 3D Gameplay World (`IdeamGizmoSession`)
 * 4. Runtime Dedicated Avatar Creator / Modeler
 *
 * @note Thread-safety: `IdeamGizmo` is a `godot::RefCounted` object emitting Godot signals
 *       and interacting with `Node3D` targets; call only on the Godot main thread.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo_draw_list.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Trans-environment gizmo controller base class emitting semantic `IdeamGizmoDrawList` commands.
 */
class IDEAM_FOUNDATION_API IdeamGizmo : public godot::RefCounted {
    GDCLASS(IdeamGizmo, godot::RefCounted)

private:
    godot::Ref<ToolContext> tool_context_;
    godot::StringName active_tool_mode_;
    bool enabled_ = true;
    godot::BitField<godot::KeyModifierMask> current_modifiers_ = 0;

protected:
    static void _bind_methods();

    /**
     * @brief Returns the shared `IdeamUndoRedo` from `tool_context_` when available.
     * @return Active `IdeamUndoRedo` reference, or null `Ref` if unset.
     */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> resolve_undo_redo() const;

public:
    IdeamGizmo()           = default;
    ~IdeamGizmo() override = default;

    /** @brief Attaches the shared session `ToolContext` and requests a redraw when changed. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    /** @brief Returns the attached `ToolContext`. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    /** @brief Sets the active tool mode identifier and requests a redraw when changed. */
    void set_active_tool_mode(const godot::StringName &p_mode);
    /** @brief Returns the active tool mode identifier. */
    [[nodiscard]] godot::StringName get_active_tool_mode() const { return active_tool_mode_; }

    /** @brief Enables or disables gizmo rendering and interaction. */
    void set_enabled(bool p_enabled);
    /** @brief Returns `true` when this gizmo is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Returns the most recently observed modifier bitmask. */
    [[nodiscard]] godot::BitField<godot::KeyModifierMask> get_current_modifiers() const noexcept {
        return current_modifiers_;
    }

    // --- Virtual Domain Hooks ---

    /** @brief Returns `true` if this gizmo handles `p_target`. */
    [[nodiscard]] virtual bool can_handle(godot::Node3D *p_target) const {
        (void)p_target;
        return false;
    }

    /** @brief Returns the display name used for Godot editor gizmo registration and diagnostics. */
    [[nodiscard]] virtual godot::String get_gizmo_name() const { return "IdeamGizmo"; }

    /** @brief Returns the gizmo priority (higher values take precedence in the editor). */
    [[nodiscard]] virtual int32_t get_priority() const { return 0; }

    /**
     * @brief Populates `r_out` with target-local semantic draw commands for `p_target`.
     * @param p_target Active `Node3D` target.
     * @param r_out Command buffer to populate.
     * @param p_view Current camera, hover/drag, and tool-mode snapshot.
     */
    virtual void build_draw_list(
            godot::Node3D *p_target,
            IdeamGizmoDrawList &r_out,
            const GizmoViewState &p_view) const {
        (void)p_target;
        (void)r_out;
        (void)p_view;
    }

    /** @brief Returns the human-readable name for handle `p_handle_id`. */
    [[nodiscard]] virtual godot::String get_handle_name(
            godot::Node3D *p_target,
            int32_t p_handle_id,
            bool p_secondary) const {
        (void)p_target;
        (void)p_handle_id;
        (void)p_secondary;
        return "Handle";
    }

    /** @brief Returns the initial value snapshot for `p_handle_id` prior to dragging. */
    [[nodiscard]] virtual godot::Variant get_handle_value(
            godot::Node3D *p_target,
            int32_t p_handle_id,
            bool p_secondary) const {
        (void)p_target;
        (void)p_handle_id;
        (void)p_secondary;
        return godot::Variant();
    }

    /** @brief Invoked when dragging starts on `p_handle_id`. */
    virtual void on_handle_drag_begin(
            godot::Node3D *p_target,
            int32_t p_handle_id,
            const GizmoRay &p_ray) {
        (void)p_target;
        (void)p_handle_id;
        (void)p_ray;
    }

    /** @brief Invoked as the pointer or spatial ray moves while dragging `p_handle_id`. */
    virtual void on_handle_drag_update(
            godot::Node3D *p_target,
            int32_t p_handle_id,
            const GizmoRay &p_ray,
            godot::BitField<godot::KeyModifierMask> p_modifiers) {
        (void)p_target;
        (void)p_handle_id;
        (void)p_ray;
        (void)p_modifiers;
    }

    /** @brief Invoked when a drag ends, committing or cancelling edits for `p_handle_id`. */
    virtual void on_handle_drag_commit(
            godot::Node3D *p_target,
            int32_t p_handle_id,
            bool p_cancel) {
        (void)p_target;
        (void)p_handle_id;
        (void)p_cancel;
    }

    /**
     * @brief Called when modifier keys (e.g., Shift for focus mode) change while `p_target` is active.
     * @return `true` to request an immediate gizmo redraw.
     */
    virtual bool on_modifier_state_changed(
            godot::Node3D *p_target,
            godot::BitField<godot::KeyModifierMask> p_modifiers) {
        (void)p_target;
        if (current_modifiers_ == p_modifiers) {
            return false;
        }
        current_modifiers_ = p_modifiers;
        return false;
    }

    /**
     * @brief Called on a discrete handle click (press and release without dragging).
     * @return `true` if the click was consumed.
     */
    virtual bool on_handle_clicked(
            godot::Node3D *p_target,
            int32_t p_handle_id,
            godot::BitField<godot::KeyModifierMask> p_modifiers) {
        (void)p_target;
        (void)p_handle_id;
        (void)p_modifiers;
        return false;
    }

    /** @brief Emits `redraw_requested` to notify attached editor or runtime backends. */
    void request_redraw();
};

} // namespace ideam::godot_ext

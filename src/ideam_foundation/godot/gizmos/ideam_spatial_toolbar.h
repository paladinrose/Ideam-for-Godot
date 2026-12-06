#pragma once

/**
 * @file ideam_spatial_toolbar.h
 * @brief Reusable trans-environment 3D viewport toolbar (`IdeamSpatialToolbar`).
 *
 * Driven by a `ToolModeSpec` list supporting:
 * - Mutually exclusive tool modes (e.g., Scaffolding / Topology / Features)
 * - Persistent independent toggles (e.g., Details: ON/OFF)
 * - `ToolContext` synchronization and `ideam_ui_selector` tutorial metadata stamping
 *
 * Mounts across all authoring contexts:
 * 1. Godot Editor 3D Viewport (`EditorPlugin::CONTAINER_SPATIAL_EDITOR_MENU`)
 * 2. Custom Editor 3D SubViewport (`ToolWorkspace::ribbon_slot_`)
 * 3. Runtime 3D Gameplay HUD / Diegetic Panel
 * 4. Runtime Dedicated Avatar Creator / Modeler
 *
 * @note Thread-safety: Mutates `godot::Control` child buttons; call only on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/global_constants.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Declarative button specification for `IdeamSpatialToolbar`.
 */
struct ToolModeSpec {
    godot::StringName id;
    godot::String label;
    godot::String tooltip;
    bool is_toggle          = false; ///< `false` = exclusive mode button; `true` = independent toggle.
    bool default_toggled    = false;
    godot::Key shortcut_key = godot::KEY_NONE;
    godot::String ui_selector;
};

/**
 * @brief Reusable horizontal toolbar managing exclusive tool mode buttons and persistent toggles.
 */
class IDEAM_FOUNDATION_API IdeamSpatialToolbar : public godot::HBoxContainer {
    GDCLASS(IdeamSpatialToolbar, godot::HBoxContainer)

private:
    struct ButtonEntry {
        ToolModeSpec spec;
        godot::Button *button = nullptr;
    };

    godot::Ref<ToolContext> tool_context_;
    std::vector<ButtonEntry> entries_;
    godot::StringName active_mode_id_;
    bool updating_buttons_ = false;

    void _on_mode_button_pressed(const godot::StringName &p_id);
    void _on_toggle_button_toggled(bool p_pressed, const godot::StringName &p_id);

protected:
    static void _bind_methods();

public:
    IdeamSpatialToolbar();
    ~IdeamSpatialToolbar() override = default;

    /** @brief Attaches the shared session `ToolContext`. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    /** @brief Returns the attached `ToolContext`. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    /** @brief Removes all mode/toggle buttons and separators and clears `active_mode_id_`. */
    void clear_tools();

    /** @brief Appends a mode or toggle button described by `p_spec`. */
    void add_tool_spec(const ToolModeSpec &p_spec);

    /** @brief Appends a mutually exclusive mode button. */
    void add_mode_button(
            const godot::StringName &p_id,
            const godot::String &p_label,
            const godot::String &p_tooltip     = godot::String(),
            const godot::String &p_ui_selector = godot::String());

    /** @brief Appends an independent persistent toggle button. */
    void add_toggle_button(
            const godot::StringName &p_id,
            const godot::String &p_label,
            const godot::String &p_tooltip     = godot::String(),
            bool p_default_toggled             = true,
            const godot::String &p_ui_selector = godot::String());

    /** @brief Appends a `VSeparator` between button groups. */
    void add_separator();

    /** @brief Selects the active exclusive mode button and optionally emits `mode_changed`. */
    void set_active_mode(const godot::StringName &p_mode_id, bool p_emit_signal = true);
    /** @brief Returns the active exclusive mode identifier. */
    [[nodiscard]] godot::StringName get_active_mode() const { return active_mode_id_; }

    /** @brief Updates a toggle button's pressed state and optionally emits `toggle_changed`. */
    void set_toggle_state(const godot::StringName &p_toggle_id, bool p_pressed, bool p_emit_signal = true);
    /** @brief Returns the pressed state of `p_toggle_id`, or `false` if not found. */
    [[nodiscard]] bool get_toggle_state(const godot::StringName &p_toggle_id) const;
};

} // namespace ideam::godot_ext

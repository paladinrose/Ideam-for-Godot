#pragma once

/**
 * @file project_workspace.h
 * @brief Tier 2 orchestration workspace (`ToolWorkspace`) for Ideam Project Tools.
 *
 * Unifies:
 * - New Project Wizard (folders, templated `.gd` scripts, starter `Resource`s, `.tscn` scenes,
 *   and `ProjectSettings` / Autoload patches across active Ideam plugins).
 * - Blueprint and Module Manifest authoring via embedded `ProjectBlueprintEditor` controls.
 * - Cross-Tier-2 Handoff Strip launching newly scaffolded assets directly inside their owning
 *   sibling workspaces with shared `ToolContext`.
 * - Lazy `_ready()` UI construction and `ObjectID`-safe shared window tracking.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/project_tools/project_blueprint_resource.h"
#include "godot/project_tools/project_scaffold_engine.h"
#include "godot/project_tools/ui/class_picker_dialog.h"
#include "godot/project_tools/ui/project_blueprint_editor.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Tier 2 3-pane workspace for discovering, validating, authoring, and executing project blueprints.
 */
class IDEAM_FOUNDATION_API ProjectWorkspace : public ToolWorkspace {
    GDCLASS(ProjectWorkspace, ToolWorkspace)

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    godot::Ref<ProjectScaffoldEngine> engine_;
    godot::Ref<godot::Resource> selected_spec_;
    bool project_ui_initialized_ = false;

    godot::Button *discover_btn_      = nullptr;
    godot::OptionButton *mode_btn_    = nullptr;
    godot::CheckBox *overwrite_check_ = nullptr;
    godot::Button *validate_btn_      = nullptr;
    godot::Button *generate_btn_      = nullptr;

    godot::PanelContainer *handoff_panel_ = nullptr;
    godot::HBoxContainer *handoff_bar_    = nullptr;
    godot::Dictionary handoff_assets_by_workspace_;

    godot::ScrollContainer *spec_fields_scroll_ = nullptr;
    godot::VBoxContainer *spec_fields_box_      = nullptr;
    ClassPickerDialog *class_picker_       = nullptr;
    godot::LineEdit *class_picker_target_  = nullptr;

    void _ensure_project_ui();
    [[nodiscard]] ProjectBlueprintEditor *_get_active_blueprint_editor() const;
    [[nodiscard]] godot::Ref<ProjectBlueprintResource> _get_active_blueprint() const;
    void _rebuild_spec_inspector(const godot::Ref<godot::Resource> &p_spec);
    void _rebuild_handoff_strip(const godot::Dictionary &p_owner_workspaces);
    void _clear_handoff_strip();
    void _add_text_field(
            const godot::String &p_label,
            const godot::String &p_value,
            const godot::String &p_prop_name,
            bool p_with_class_picker        = false,
            const godot::String &p_base_filter = "");
    void _add_bool_field(const godot::String &p_label, bool p_value, const godot::String &p_prop_name);

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;
    void _on_active_asset_switched(const godot::Ref<godot::Resource> &p_asset) override;
    void _on_dirty_banner_action_pressed() override;

public:
    static constexpr const char *WORKSPACE_ID = "ProjectWorkspace";

    ProjectWorkspace() = default;
    ~ProjectWorkspace() override;

    /** @brief Initializes base `ToolWorkspace` UI and lazily mounts Project Tools controls. */
    void _ready() override;

    /** @brief Discovers active plugins/contributions, opens the assembled blueprint, and validates it. */
    void discover_and_open_active_blueprint();
    /** @brief Runs non-destructive dry-run validation on the active blueprint and updates status badges. */
    godot::Dictionary run_validation();
    /** @brief Executes scaffolding on the active blueprint and populates the cross-workspace handoff strip. */
    godot::Dictionary run_generation();
    /** @brief Launches generated assets belonging to `p_workspace_id` with shared `ToolContext`. */
    bool launch_handoff_workspace(const godot::String &p_workspace_id);

    void _on_discover_pressed();
    void _on_mode_selected(int p_index);
    void _on_validate_pressed();
    void _on_generate_pressed();
    void _on_handoff_workspace_pressed(const godot::String &p_workspace_id);
    void _on_editor_spec_selected(godot::Object *p_spec);
    void _on_editor_blueprint_modified();
    void _on_spec_text_changed(const godot::String &p_text, const godot::String &p_prop_name);
    void _on_spec_bool_toggled(bool p_pressed, const godot::String &p_prop_name);
    void _on_pick_class_pressed(godot::LineEdit *p_target, const godot::String &p_base_filter);
    void _on_class_picked(const godot::String &p_class_name);

    /** @brief Returns or creates the shared floating or embedded `ProjectWorkspace` instance. */
    static ProjectWorkspace *get_or_create_shared_workspace(godot::Control *p_owner = nullptr);
    /** @brief Opens `p_blueprint` inside the shared `ProjectWorkspace`. */
    static void open_blueprint(
            const godot::Ref<ProjectBlueprintResource> &p_blueprint,
            godot::Control *p_owner = nullptr);
    /** @brief Opens `p_manifest` inside the shared `ProjectWorkspace`. */
    static void open_manifest(
            const godot::Ref<ProjectModuleManifest> &p_manifest,
            godot::Control *p_owner = nullptr);
    /** @brief Hides and frees the shared floating `ProjectWorkspace` window if open. */
    static void close_shared_window();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

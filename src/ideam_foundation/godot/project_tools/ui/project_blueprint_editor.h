#pragma once

/**
 * @file project_blueprint_editor.h
 * @brief Reusable Tier 1 Control (`godot::VBoxContainer`) for inspecting and authoring
 *        `ProjectBlueprintResource` and `ProjectModuleManifest` assets.
 *
 * Registered in `ToolRegistry` for `ProjectWorkspace::WORKSPACE_ID`, supporting:
 * - Wizard checkbox toggling (`MODE_WIZARD`) and Authoring item addition (`MODE_AUTHOR`).
 * - Live dry-run validation status badges per scaffold item.
 * - Embedded Tier 1 `ToolRegistry` preview slot for selected `ProjectResourceSpec` entries.
 * - Lazy `_ready()` UI construction.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/project_tools/project_blueprint_resource.h"
#include "godot/project_tools/project_scaffold_engine.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/v_split_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 `VBoxContainer` editor for `ProjectBlueprintResource` and `ProjectModuleManifest`.
 */
class IDEAM_FOUNDATION_API ProjectBlueprintEditor : public godot::VBoxContainer {
    GDCLASS(ProjectBlueprintEditor, godot::VBoxContainer)

public:
    /** @brief Interaction mode controlling whether authoring buttons are displayed. */
    enum EditorMode : int32_t {
        MODE_WIZARD = 0, ///< Toggle modules and specs on/off via tree checkboxes.
        MODE_AUTHOR = 1  ///< Show `+ Folder`, `+ Script`, `+ Resource`, and `+ Scene` authoring controls.
    };

private:
    godot::Ref<ProjectBlueprintResource> blueprint_;
    godot::Ref<ProjectModuleManifest> single_manifest_;
    godot::Ref<ToolContext> tool_context_;
    godot::Ref<ProjectScaffoldEngine> engine_;
    EditorMode mode_    = MODE_WIZARD;
    bool ui_initialized_ = false;

    godot::HBoxContainer *header_bar_ = nullptr;
    godot::LineEdit *root_path_edit_  = nullptr;
    godot::HBoxContainer *author_bar_ = nullptr;
    godot::Button *add_folder_btn_    = nullptr;
    godot::Button *add_script_btn_    = nullptr;
    godot::Button *add_resource_btn_  = nullptr;
    godot::Button *add_scene_btn_     = nullptr;

    godot::VSplitContainer *main_split_   = nullptr;
    godot::Tree *scaffold_tree_           = nullptr;
    godot::PanelContainer *preview_panel_ = nullptr;
    godot::VBoxContainer *preview_vbox_   = nullptr;
    godot::Label *preview_header_label_   = nullptr;
    godot::Control *active_tier1_preview_ = nullptr;
    godot::Ref<godot::Resource> preview_resource_;

    godot::Dictionary last_validation_map_;

    void _ensure_ui();
    void _sync_header_visibility();
    void _rebuild_tree();
    void _populate_module_branch(godot::TreeItem *p_parent, const godot::Ref<ProjectModuleManifest> &p_mod);
    void _clear_tier1_preview();
    void _try_mount_tier1_preview(const godot::Ref<ProjectResourceSpec> &p_spec);
    [[nodiscard]] godot::Ref<ProjectModuleManifest> _get_target_module_for_authoring() const;

protected:
    static void _bind_methods();

public:
    ProjectBlueprintEditor() = default;
    ~ProjectBlueprintEditor() override = default;

    /** @brief Lazily builds the editor layout and populates the scaffold tree on tree entry. */
    void _ready() override;

    /** @brief Binds the shared `ToolContext` passed to embedded Tier 1 resource previews. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context) { tool_context_ = p_context; }

    /** @brief Opens a composite `ProjectBlueprintResource` for editing. */
    void set_blueprint(const godot::Ref<ProjectBlueprintResource> &p_blueprint);
    /** @brief Returns the active `ProjectBlueprintResource`, or null. */
    [[nodiscard]] godot::Ref<ProjectBlueprintResource> get_blueprint() const { return blueprint_; }

    /** @brief Opens a single `ProjectModuleManifest` for editing. */
    void set_manifest(const godot::Ref<ProjectModuleManifest> &p_manifest);
    /** @brief Returns the active `ProjectModuleManifest`, or null. */
    [[nodiscard]] godot::Ref<ProjectModuleManifest> get_manifest() const { return single_manifest_; }

    /** @brief Switches between `MODE_WIZARD` and `MODE_AUTHOR`. */
    void set_editor_mode(EditorMode p_mode);
    /** @brief Returns the current `EditorMode`. */
    [[nodiscard]] EditorMode get_editor_mode() const noexcept { return mode_; }

    /** @brief Applies diagnostics returned by `ProjectScaffoldEngine::validate_blueprint()` to tree status badges. */
    void apply_validation_result(const godot::Dictionary &p_validation_result);
    /** @brief Rebuilds the hierarchical scaffold tree from the bound blueprint or manifest. */
    void refresh();

    void _on_root_path_changed(const godot::String &p_new_path);
    void _on_tree_item_selected();
    void _on_tree_item_edited();
    void _on_add_folder_pressed();
    void _on_add_script_pressed();
    void _on_add_resource_pressed();
    void _on_add_scene_pressed();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ProjectBlueprintEditor::EditorMode);

#endif // TOOLS_ENABLED

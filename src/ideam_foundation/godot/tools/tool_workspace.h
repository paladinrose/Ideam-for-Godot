#pragma once

/**
 * @file tool_workspace.h
 * @brief Reusable Tier 2 (`BridgeTool`) / Tier 4 (`WorkflowTool`) 3-pane orchestration workspace base.
 *
 * Provides:
 * - Row 1 Command Bar: `ThemeSelector`, Save / Save All buttons, `UpdateCommitPolicy` selector,
 *   subclass `custom_actions_box_` slot, and `?` Help button.
 * - Row 2 Optional Ribbon / Dirty-Pipeline Banner slot (`ribbon_slot_`).
 * - Row 3 3-Pane Workspace: Left sidebar `TabContainer` of open-asset `ItemList`s with context menu,
 *   center `DomainTool` host (`ToolRegistry` factory or `_create_domain_control_for_asset()`), and
 *   right-hand `RuntimeInspector` pane (`inspector_vbox_`).
 * - Embeddable-first hosting via `set_chrome_visibility()`, shared `ToolContext`, and floating window
 *   creation (`create_workspace_window()`).
 *
 * @note Thread-safety: `ToolWorkspace` is a `godot::VBoxContainer` emitting Godot signals and
 *       mutating scene-tree children; all calls must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/runtime_inspector.h"
#include "godot/controls/theme_selector.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_split_container.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/v_split_container.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Reusable 3-pane workspace container orchestrating Tier 1 `DomainTool` controls over `ToolContext`.
 */
class IDEAM_FOUNDATION_API ToolWorkspace : public godot::VBoxContainer {
    GDCLASS(ToolWorkspace, godot::VBoxContainer)

public:
    /**
     * @brief Context menu action IDs for sidebar asset list items.
     */
    enum SidebarContextAction : int32_t {
        CTX_SAVE_ASSET  = 0, ///< Save the right-clicked asset.
        CTX_CLOSE_ASSET = 1, ///< Close the right-clicked asset.
        CTX_COPY_PATH   = 2, ///< Copy the asset's `res://` path to clipboard.
        CTX_COPY_UID    = 3  ///< Copy the asset's `uid://` identifier to clipboard.
    };

protected:
    /**
     * @brief Tracked open asset entry and its lazily instantiated center `DomainTool` control.
     */
    struct OpenAssetEntry {
        godot::Ref<godot::Resource> asset;
        godot::String sidebar_tab;
        godot::String display_name;
        godot::Control *domain_control = nullptr;
    };

    /**
     * @brief Sidebar tab bucket pairing a tab title with its `ItemList`.
     */
    struct SidebarTabBucket {
        godot::String tab_name;
        godot::ItemList *item_list = nullptr;
    };

    godot::StringName workspace_id_ = godot::StringName("ToolWorkspace");
    godot::StringName help_topic_id_;
    godot::String theme_registry_path_;
    godot::Ref<ToolContext> tool_context_;

    bool ui_initialized_              = false;
    bool command_bar_populated_       = false;
    bool theme_registry_loaded_       = false;
    bool auto_inspect_active_asset_   = false;
    bool auto_populate_registry_tabs_ = true;

    // Row 1: Command Bar
    godot::HBoxContainer *command_bar_        = nullptr;
    ThemeSelector *theme_selector_ui_         = nullptr;
    godot::OptionButton *update_policy_btn_   = nullptr;
    godot::Button *save_btn_                  = nullptr;
    godot::Button *save_all_btn_              = nullptr;
    godot::HBoxContainer *custom_actions_box_ = nullptr;
    godot::Button *help_btn_                  = nullptr;

    // Row 2: Optional Ribbon / Dirty-Pipeline Banner
    godot::PanelContainer *ribbon_slot_      = nullptr;
    godot::HBoxContainer *dirty_banner_box_  = nullptr;
    godot::Label *dirty_banner_label_        = nullptr;
    godot::Button *dirty_banner_action_btn_  = nullptr;

    // Row 3: 3-Pane Workspace (Left Sidebar | Center DomainTool Host | Right Inspector)
    godot::HSplitContainer *workspace_split_       = nullptr;
    godot::HSplitContainer *workspace_inner_split_ = nullptr;

    godot::TabContainer *sidebar_tabs_       = nullptr;
    godot::ScrollContainer *center_scroll_   = nullptr;
    godot::PanelContainer *center_host_      = nullptr;
    godot::Label *empty_state_label_         = nullptr;

    godot::PanelContainer *inspector_panel_  = nullptr;
    godot::VBoxContainer *inspector_vbox_    = nullptr;
    godot::Label *inspector_title_           = nullptr;
    RuntimeInspector *runtime_inspector_     = nullptr;

    godot::PopupMenu *sidebar_context_menu_  = nullptr;
    godot::Ref<godot::Resource> context_target_asset_;

    std::vector<SidebarTabBucket> sidebar_buckets_;
    std::vector<OpenAssetEntry> open_assets_;
    godot::Ref<godot::Resource> active_asset_;

    static void _bind_methods();

    // --- Internal Helpers ---
    void _ensure_ui();
    void _connect_context_signals();
    void _disconnect_context_signals();
    void _stamp_ui_selectors();
    SidebarTabBucket *_get_or_create_sidebar_bucket(const godot::String &p_tab_name);
    void _rebuild_sidebar_lists();
    void _show_asset_in_center(OpenAssetEntry &p_entry);
    void _clear_center_view();
    /** @brief Wraps `workspace_split_` inside a `VSplitContainer` beneath `p_top_panel` while keeping the workspace greedy. */
    godot::VSplitContainer *wrap_workspace_with_top_split(godot::Control *p_top_panel);
    [[nodiscard]] godot::String _resolve_asset_display_name(const godot::Ref<godot::Resource> &p_asset) const;
    [[nodiscard]] godot::String _resolve_sidebar_tab_for_asset(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::String &p_tab_override) const;

    // --- Subclass Customization Hooks ---

    /** @brief Subclass hook called once during `_ready()` to append custom actions into `p_custom_actions`. */
    virtual void _populate_command_bar(godot::HBoxContainer *p_custom_actions) { (void)p_custom_actions; }
    /** @brief Subclass hook creating a center `DomainTool` control (defaults to `ToolRegistry` factory lookup). */
    virtual godot::Control *_create_domain_control_for_asset(const godot::Ref<godot::Resource> &p_asset);
    /** @brief Subclass hook invoked after the active asset changes in `select_asset()`. */
    virtual void _on_active_asset_switched(const godot::Ref<godot::Resource> &p_asset) { (void)p_asset; }
    /** @brief Subclass hook updating the right-hand inspector pane when `p_asset` becomes active. */
    virtual void _refresh_inspector_for_asset(const godot::Ref<godot::Resource> &p_asset);
    /** @brief Subclass hook invoked when the dirty-pipeline banner action button is pressed. */
    virtual void _on_dirty_banner_action_pressed();

public:
    ToolWorkspace();
    ~ToolWorkspace() override;

    void _ready() override;
    void _input(const godot::Ref<godot::InputEvent> &p_event) override;

    // --- Identity, Tutorials & Configuration ---

    /** @brief Sets the workspace identifier, updates tutorial selectors, and creates registered sidebar tabs. */
    void set_workspace_id(const godot::StringName &p_id);
    /** @brief Returns the workspace identifier used for `ToolRegistry` lookups and tutorial selectors. */
    [[nodiscard]] godot::StringName get_workspace_id() const { return workspace_id_; }

    /** @brief Sets the Help/Tutorial topic identifier (falls back to `workspace_id` when empty). */
    void set_help_topic_id(const godot::StringName &p_topic_id) { help_topic_id_ = p_topic_id; }
    /** @brief Returns the Help/Tutorial topic identifier. */
    [[nodiscard]] godot::StringName get_help_topic_id() const { return help_topic_id_; }

    /**
     * @brief Emits `help_requested` and dispatches contextual help via `ToolContext` / `ToolRegistry`.
     * @param p_ui_selector Optional `ideam_ui_selector` metadata path (defaults to `workspace_id`).
     * @return `true` if a registered `ToolHelpHandler` consumed the request.
     */
    bool request_workspace_help(const godot::String &p_ui_selector = "");

    /**
     * @brief Configures the workspace `ThemeSelector` from a `ThemeRegistry` resource path.
     * @param p_registry_path Resource path to a `ThemeRegistry` `.tres` file.
     */
    void configure_theme_registry(const godot::String &p_registry_path);

    /**
     * @brief Ensures a sidebar `ItemList` tab named `p_tab_name` exists.
     * @param p_tab_name Tab title.
     */
    void ensure_sidebar_tab(const godot::String &p_tab_name);

    /**
     * @brief Enables or disables automatic `RuntimeInspector::inspect_object()` updates on asset switch.
     * @param p_enabled `true` to populate `RuntimeInspector` automatically for the active asset.
     */
    void set_auto_inspect_active_asset(bool p_enabled);
    /** @brief Returns `true` when `RuntimeInspector` auto-inspects the active asset. */
    [[nodiscard]] bool get_auto_inspect_active_asset() const noexcept { return auto_inspect_active_asset_; }

    // --- Shared Context & Multi-Tier Embeddability ---

    /** @brief Attaches a shared `ToolContext` (instantiates a default context if `p_context` is null). */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    /** @brief Returns the active `ToolContext`. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    /**
     * @brief Controls visibility of surrounding workspace chrome for embedded SmartTool / WorkflowTool hosting.
     * @param p_show_command_bar Show/hide Row 1 command bar.
     * @param p_show_sidebar Show/hide left sidebar `TabContainer`.
     * @param p_show_inspector Show/hide right inspector panel.
     * @param p_show_ribbon Show/hide Row 2 ribbon/dirty banner slot.
     */
    void set_chrome_visibility(
            bool p_show_command_bar,
            bool p_show_sidebar   = true,
            bool p_show_inspector = true,
            bool p_show_ribbon    = false);

    /**
     * @brief Shows or hides the Row 2 dirty-pipeline banner with optional message and action button caption.
     * @param p_visible Whether the banner row is visible.
     * @param p_message Optional status message (keeps existing message when empty).
     * @param p_action_label Action button caption (defaults to `"Rebuild"`).
     */
    void set_dirty_banner(
            bool p_visible,
            const godot::String &p_message      = "",
            const godot::String &p_action_label = "Rebuild");

    // --- Slot Accessors (for Subclasses & Embedded Hosts) ---

    /** @brief Returns the Row 1 command bar container (lazily initializing UI if needed). */
    [[nodiscard]] godot::HBoxContainer *get_command_bar();
    /** @brief Returns the command bar's subclass custom-actions container. */
    [[nodiscard]] godot::HBoxContainer *get_custom_actions_box();
    /** @brief Returns the Row 2 ribbon/banner `PanelContainer` slot. */
    [[nodiscard]] godot::PanelContainer *get_ribbon_slot();
    /** @brief Returns the right-hand inspector `VBoxContainer` slot. */
    [[nodiscard]] godot::VBoxContainer *get_inspector_vbox();
    /** @brief Returns the embedded `RuntimeInspector` widget. */
    [[nodiscard]] RuntimeInspector *get_runtime_inspector();

    // --- Asset Session Management ---

    /**
     * @brief Opens `p_asset` in the workspace (or selects it if already open).
     * @param p_asset Target `Resource` asset.
     * @param p_tab_override Optional sidebar tab name overriding `ToolRegistry` descriptor metadata.
     * @return `true` if `p_asset` is valid and open.
     */
    bool open_asset(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::String &p_tab_override = "");

    /** @brief Closes `p_asset`, frees its `DomainTool` control, and selects the next open asset if active. */
    void close_asset(const godot::Ref<godot::Resource> &p_asset);
    /** @brief Closes all open assets and resets the center and inspector panes. */
    void close_all_assets();
    /** @brief Switches focus to an already-open `p_asset` (or clears selection when null). */
    void select_asset(const godot::Ref<godot::Resource> &p_asset);
    /** @brief Returns the currently focused `Resource` asset, or null. */
    [[nodiscard]] godot::Ref<godot::Resource> get_active_asset() const { return active_asset_; }

    /**
     * @brief Saves `p_asset` (directly via `ResourceSaver` in editor builds, or emits `runtime_save_requested`).
     * @param p_asset Target `Resource` asset.
     * @return `true` if the save succeeded or was dispatched.
     */
    bool save_asset(const godot::Ref<godot::Resource> &p_asset);
    /** @brief Saves the currently active asset. */
    virtual bool save_active_asset();
    /** @brief Saves all open assets and returns the count successfully saved/dispatched. */
    int save_all_assets();

    // --- Signal Handlers ---
    void _on_theme_applied(const godot::Ref<godot::Theme> &p_theme, int p_index);
    void _on_context_theme_changed(const godot::Ref<godot::Theme> &p_theme, int p_index);
    void _on_update_policy_selected(int p_index);
    void _on_context_update_policy_changed(int p_policy);
    void _on_context_asset_dirty_changed(const godot::Ref<godot::Resource> &p_asset, bool p_dirty);
    virtual void _on_save_pressed();
    void _on_save_all_pressed();
    virtual void _on_help_pressed();
    void _on_sidebar_item_selected(int p_index, const godot::String &p_tab_name);
    void _on_sidebar_gui_input(const godot::Ref<godot::InputEvent> &p_event, const godot::String &p_tab_name);
    void _on_sidebar_context_action(int p_action_id);
    void _on_domain_commit_completed(const godot::String &p_action_name);

    // --- Window Hosting Helper ---

    /**
     * @brief Hosts `p_workspace` inside a floating non-transient `godot::Window` attached to the `SceneTree` root.
     * @param p_workspace Workspace control to mount (may be `nullptr`).
     * @param p_title Window title.
     * @param p_min_size Minimum and initial window dimensions.
     * @return Newly allocated `godot::Window`.
     */
    static godot::Window *create_workspace_window(
            ToolWorkspace *p_workspace,
            const godot::String &p_title,
            const godot::Vector2i &p_min_size = godot::Vector2i(1040, 680));
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ToolWorkspace::SidebarContextAction);

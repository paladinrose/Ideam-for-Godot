#pragma once

/**
 * @file memory_profiler.h
 * @brief Tier 2 DOD Memory Profiler workspace visualizing arenas, buffer schemas, managed pools, and grants.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_buffer_pod.h"
#include "godot/controls/circular_gauge.h"
#include "godot/controls/theme_selector.h"
#include "godot/memory/managed_buffer_view.h"
#include "godot/memory/memory_buffer_selection_view.h"
#include "godot/memory/memory_buffer_view.h"
#include "godot/memory/memory_grant_view.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/memory/memory_ribbon.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/confirmation_dialog.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_split_container.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/v_split_container.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/templates/vector.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive memory arena profiler combining `MemoryRibbon`, sidebar rosters, layout views, and grant inspectors.
 */
class IDEAM_FOUNDATION_API MemoryProfiler : public godot::VBoxContainer {
    GDCLASS(MemoryProfiler, godot::VBoxContainer)

private:
    static uint64_t shared_window_id_;

    bool ui_initialized_ = false;
    godot::Ref<MemoryManagerResource> active_resource;
    godot::Ref<IdeamUndoRedo> undo_redo;

    godot::PopupMenu* context_menu = nullptr;
    int context_menu_target_buffer_id = -1;
    godot::Vector<godot::StringName> context_menu_subscribers;

    // Row 1: Control Bar
    godot::HBoxContainer* control_bar = nullptr;
    ThemeSelector* theme_selector_ui = nullptr;
    godot::Button* save_btn = nullptr;
    CircularGauge* fragmentation_gauge = nullptr;
    godot::Label* telemetry_summary_label = nullptr;
    godot::Button* compact_btn = nullptr;
    godot::Button* help_btn = nullptr;

    // Row 2: Ribbon
    MemoryRibbon* memory_ribbon = nullptr;
    godot::VSplitContainer* ribbon_workspace_split = nullptr;
    godot::PanelContainer* ribbon_container = nullptr;

    // Row 3: Main Workspace
    godot::HSplitContainer* workspace_split = nullptr;
    godot::HSplitContainer* workspace_inner_split = nullptr;

    // Column A: Sidebar Tabs
    godot::TabContainer* sidebar_tabs = nullptr;
    godot::ItemList* memory_buffer_list = nullptr;
    godot::PackedInt32Array selected_buffer_ids;
    int last_clicked_buffer_index = -1;
    godot::PackedInt32Array clipboard_buffer_ids;
    bool is_cut_operation = false;

    godot::ItemList* managed_buffer_list = nullptr;
    godot::ItemList* memory_grant_list = nullptr;
    int hovered_grant_index = -1;

    // Column B: Primary Visualization
    godot::ScrollContainer* center_scroll = nullptr;
    godot::PanelContainer* view_container = nullptr;
    MemoryBufferView* memory_buffer_view = nullptr;
    ManagedBufferView* managed_buffer_view = nullptr;
    MemoryGrantView* memory_grant_view = nullptr;

    // Column C: Pseudo-Inspector
    godot::PanelContainer* inspector_panel = nullptr;
    godot::VBoxContainer* inspector_content = nullptr;
    godot::Label* inspector_title = nullptr;
    MemoryBufferSelectionView* current_selection_view = nullptr;

    godot::ConfirmationDialog* delete_confirm_dialog = nullptr;

    void _ensure_ui();
    void _update_buffer_selection(const godot::PackedInt32Array& p_selection);
    void _populate_ui();
    void _cycle_focus(bool p_reverse);

protected:
    static void _bind_methods();
    static godot::Window* create_profiler_window();

public:
    /** @brief Context-menu command identifiers for buffer authoring and selection filters. */
    enum ContextMenuAction {
        ACTION_NEW_BUFFER,
        ACTION_NEW_BUFFER_BEFORE,
        ACTION_NEW_BUFFER_AFTER,

        ACTION_CUT,
        ACTION_COPY,
        ACTION_PASTE,
        ACTION_DELETE,
        ACTION_SELECT_ALL,
        ACTION_INVERT_SELECTION,

        ACTION_SELECT_TYPE_FLAT,
        ACTION_SELECT_TYPE_AOS,
        ACTION_SELECT_TYPE_SOA,
        ACTION_SELECT_TYPE_SPARSE_SET,
        ACTION_SELECT_TYPE_TILED_SOA,
        ACTION_SELECT_TYPE_RING,
        ACTION_SELECT_TYPE_PAGED,
        ACTION_SELECT_TYPE_ANY_LINEAR,
        ACTION_SELECT_TYPE_ANY_PARALLEL,
        ACTION_SELECT_TYPE_ANY_SPATIAL,

        ACTION_COPY_PATH,
        ACTION_COPY_UID,

        ACTION_SELECT_MANAGED_BUFFERS,
        ACTION_SELECT_GRANTS,
        ACTION_SELECT_SUBSCRIBER_BASE = 1000
    };

    MemoryProfiler() = default;
    ~MemoryProfiler() override = default;

    /** @brief Lazily builds the profiler UI when entering the scene tree. */
    void _ready() override;
    void _input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds an `EditorUndoRedoManager` to the profiler's `IdeamUndoRedo` wrapper. */
    void set_editor_undo_redo(godot::EditorUndoRedoManager* p_manager);
    /** @brief Returns the profiler's `IdeamUndoRedo` stack. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo; }

    void _on_save_pressed();
    void _on_compact_pressed();
    void _on_help_pressed();
    /** @brief Refreshes fragmentation gauge and scale/rebase summary labels from `active_resource`. */
    void refresh_telemetry();
    void _show_context_menu(const godot::Vector2& p_global_pos, int p_buffer_id);
    void _on_context_menu_id_pressed(int p_id);

    void _on_buffer_item_selected(int p_index);
    void _on_buffer_list_gui_input(const godot::Ref<godot::InputEvent>& p_event);
    void _select_all_buffers();
    void _invert_buffer_selection();
    void _buffer_cut();
    void _buffer_copy();
    void _buffer_paste();
    void _on_delete_confirmed();
    void _request_delete_selection(bool p_bypass_confirm = false);
    void _execute_delete();
    void _clear_clipboard();
    void _on_ribbon_drag_initiated(int p_origin_buffer_id);
    void _on_ribbon_drop_paste_requested(int p_target_index);

    godot::Variant _on_buffer_list_get_drag_data(const godot::Vector2& p_at_position);
    bool _on_buffer_list_can_drop_data(const godot::Vector2& p_at_position, const godot::Variant& p_data) const;
    void _on_buffer_list_drop_data(const godot::Vector2& p_at_position, const godot::Variant& p_data);

    godot::Variant _on_managed_list_get_drag_data(const godot::Vector2& p_at_position);
    bool _on_managed_list_can_drop_data(const godot::Vector2& p_at_position, const godot::Variant& p_data) const;
    void _on_managed_list_drop_data(const godot::Vector2& p_at_position, const godot::Variant& p_data);

    void _copy_resource_path();
    void _copy_resource_uid();

    void _on_managed_buffer_item_selected(int p_index);
    void _on_grant_item_selected(int p_index);
    void _on_grant_list_gui_input(const godot::Ref<godot::InputEvent>& p_event);
    void _on_grant_list_mouse_exited();

    void _on_ribbon_inspection_requested(int p_block_type, int p_index, bool p_shift_pressed = false, bool p_ctrl_pressed = false);
    void _on_theme_applied(const godot::Ref<godot::Theme>& p_theme, int p_index);
    void _on_part_selection_inspection_requested(int p_part_index);
    void _on_resource_changed();

    /** @brief Opens `p_resource` in the profiler, syncing ribbon, sidebar lists, and telemetry. */
    void open_resource(godot::Ref<MemoryManagerResource> p_resource);
    /** @brief Closes the active `MemoryManagerResource` and clears all sub-views. */
    void close_resource();

    /** @brief Opens or focuses the profiler window/dock for `p_resource`. */
    static void profile_memory_manager(
            godot::Ref<MemoryManagerResource> p_resource,
            godot::Control* p_owner = nullptr,
            godot::EditorUndoRedoManager* p_undo_redo = nullptr);

    /** @brief Closes `p_resource` inside any open profiler matching `p_owner` or the shared window. */
    static void close_memory_profiler(
            godot::Ref<MemoryManagerResource> p_resource,
            godot::Control* p_owner = nullptr);

    /** @brief Closes and frees the shared floating profiler window if open (call on plugin exit). */
    static void close_shared_window();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

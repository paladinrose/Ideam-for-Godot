#pragma once

/**
 * @file tool_ui_helpers.h
 * @brief Shared UI layout, inspector, floating-window, and `#ifdef TOOLS_ENABLED` editor dock/inspector slot helpers.
 *
 * Consolidates repeated inspector row/section builders, workspace window/embed hosting (`WorkspaceHostSlot`),
 * and editor dock / bottom-panel / custom-container mount lifecycles across `ToolWorkspace` subclasses and
 * domain editor plugins.
 *
 * @note Thread-safety: All helpers construct or mutate `godot::Node` / `godot::Control` trees and
 *       `godot::EditorPlugin` / `godot::EditorInspectorPlugin` state; call only on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_inspector_plugin.hpp>
#include <godot_cpp/classes/editor_plugin.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

#include <cstdint>

namespace godot {
class Button;
class HBoxContainer;
class Node;
class PanelContainer;
class VBoxContainer;
} // namespace godot

namespace ideam::godot_ext::tool_ui {

// ============================================================================
// Trans-Environment Layout, Inspector & Window Helpers
// ============================================================================

/**
 * @brief Removes and schedules `queue_free()` on all direct children of `p_parent` in reverse order.
 * @param p_parent Parent node whose children should be cleared (safe if `nullptr`).
 */
IDEAM_FOUNDATION_API void clear_children(godot::Node *p_parent);

/**
 * @brief Creates a vertical inspector section with an optional heading `Label` and `HSeparator`.
 * @param p_parent Optional parent node to attach the created `VBoxContainer` to (may be `nullptr`).
 * @param p_title Optional section header text; omitted when empty.
 * @param p_ui_selector Optional `ideam_ui_selector` metadata key for tutorial spotlighting.
 * @return Newly allocated `godot::VBoxContainer`.
 */
IDEAM_FOUNDATION_API godot::VBoxContainer *create_inspector_section(
        godot::Node *p_parent,
        const godot::String &p_title,
        const godot::String &p_ui_selector = "");

/**
 * @brief Creates a horizontal labeled inspector row pairing a fixed-width `Label` with `p_control`.
 * @param p_parent Optional parent node to attach the row to (may be `nullptr`).
 * @param p_label_text Text displayed on the left-hand label.
 * @param p_control Right-hand editor control (expanded horizontally when non-null).
 * @param p_label_min_width Minimum pixel width reserved for the label column.
 * @param p_ui_selector Optional `ideam_ui_selector` metadata key stamped onto the row container.
 * @return Newly allocated `godot::HBoxContainer`.
 */
IDEAM_FOUNDATION_API godot::HBoxContainer *create_labeled_row(
        godot::Node *p_parent,
        const godot::String &p_label_text,
        godot::Control *p_control,
        float p_label_min_width            = 110.0f,
        const godot::String &p_ui_selector = "");

/**
 * @brief Creates a `godot::Button` with tooltip, optional `pressed` callback, and tutorial selector metadata.
 * @param p_parent Optional parent node to attach the button to (may be `nullptr`).
 * @param p_text Button caption.
 * @param p_tooltip Hover tooltip text.
 * @param p_pressed_cb Optional `Callable` connected to `"pressed"` when valid.
 * @param p_ui_selector Optional `ideam_ui_selector` metadata key.
 * @return Newly allocated `godot::Button`.
 */
IDEAM_FOUNDATION_API godot::Button *create_action_button(
        godot::Node *p_parent,
        const godot::String &p_text,
        const godot::String &p_tooltip,
        const godot::Callable &p_pressed_cb = godot::Callable(),
        const godot::String &p_ui_selector  = "");

/**
 * @brief Creates a vertically expanding `godot::PanelContainer` dock/pane slot.
 * @param p_parent Optional parent node to attach the panel to (may be `nullptr`).
 * @param p_name Optional Godot node name applied when non-empty.
 * @param p_min_size Minimum panel size.
 * @param p_ui_selector Optional `ideam_ui_selector` metadata key.
 * @return Newly allocated `godot::PanelContainer`.
 */
IDEAM_FOUNDATION_API godot::PanelContainer *create_dock_slot_panel(
        godot::Node *p_parent,
        const godot::String &p_name        = "",
        const godot::Vector2 &p_min_size   = godot::Vector2(240.0f, 0.0f),
        const godot::String &p_ui_selector = "");

/**
 * @brief Configuration payload for `create_inspector_header_bar()` and `add_inspector_header_bar()`.
 */
struct InspectorHeaderSpec {
    godot::String title;                ///< Header label text (expands to fill available width).
    godot::String header_selector;      ///< Optional `ideam_ui_selector` for the header bar container.
    godot::String open_button_text;     ///< Optional workspace launch button label (omitted when empty).
    godot::String open_button_tooltip;  ///< Tooltip for the workspace launch button.
    godot::String open_button_selector; ///< Optional `ideam_ui_selector` for the workspace launch button.
    godot::Callable on_open_pressed;    ///< Callback invoked on launch button press (required to show button).
    godot::String help_tooltip;         ///< Tooltip for the `?` help button.
    godot::String help_button_selector; ///< Optional `ideam_ui_selector` for the `?` help button.
    godot::Callable on_help_pressed;    ///< Callback invoked on `?` press (required to show help button).
};

/**
 * @brief Builds a standardized inspector header bar with title, optional workspace button, and optional `?` help button.
 * @param p_parent Optional parent node to attach the bar to (may be `nullptr`).
 * @param p_spec Header title, selectors, and callbacks.
 * @return Newly allocated `godot::HBoxContainer`.
 */
IDEAM_FOUNDATION_API godot::HBoxContainer *create_inspector_header_bar(
        godot::Node *p_parent,
        const InspectorHeaderSpec &p_spec);

/**
 * @brief Wraps `p_content` inside a full-rect auto-scrolling `godot::ScrollContainer` mounted into `p_window`.
 * @param p_window Target window receiving the scroll container (no-op when `nullptr`).
 * @param p_content Child control expanded inside the scroll container (no-op when `nullptr`).
 * @return Newly created `godot::ScrollContainer`, or `nullptr` if either argument is null.
 */
IDEAM_FOUNDATION_API godot::ScrollContainer *mount_window_content_scrollable(
        godot::Window *p_window,
        godot::Control *p_content);

/**
 * @brief Finds a mounted `ControlT` directly under `p_parent` or inside its direct `ScrollContainer` wrapper.
 * @tparam ControlT Control subclass to locate.
 * @param p_parent Window or container node to inspect.
 * @return Matching `ControlT*`, or `nullptr` if not found.
 */
template <typename ControlT>
inline ControlT *find_window_content(godot::Node *p_parent) {
    if (!p_parent) {
        return nullptr;
    }
    for (int i = 0; i < p_parent->get_child_count(); ++i) {
        godot::Node *child = p_parent->get_child(i);
        if (auto *direct = godot::Object::cast_to<ControlT>(child)) {
            return direct;
        }
        if (auto *scroll = godot::Object::cast_to<godot::ScrollContainer>(child)) {
            for (int j = 0; j < scroll->get_child_count(); ++j) {
                if (auto *nested = godot::Object::cast_to<ControlT>(scroll->get_child(j))) {
                    return nested;
                }
            }
        }
    }
    return nullptr;
}

/**
 * @brief Clears exclusive/transient flags on `p_window` so popup/dialog windows never clash with Godot editor modals.
 * @param p_window Target window or dialog (`ConfirmationDialog`, `FileDialog`, `AcceptDialog`, etc.).
 */
IDEAM_FOUNDATION_API void configure_non_modal_window(godot::Window *p_window);

/**
 * @brief Brings an already-visible `godot::Window` to front without re-triggering popup transition errors, or centers & shows it if hidden.
 * @param p_window Target window.
 */
IDEAM_FOUNDATION_API void focus_or_popup_window(godot::Window *p_window);

/**
 * @brief Hosts `p_content` inside a non-transient floating `godot::Window` attached to the active `SceneTree` root.
 * @param p_content Root control mounted into the window (may be `nullptr`).
 * @param p_title Window title.
 * @param p_min_size Initial and minimum window dimensions in pixels.
 * @return Newly allocated `godot::Window` (auto-freed on `close_requested`).
 */
IDEAM_FOUNDATION_API godot::Window *create_floating_window(
        godot::Control *p_content,
        const godot::String &p_title,
        const godot::Vector2i &p_min_size = godot::Vector2i(1040, 680));

/**
 * @brief Header-only shared workspace host slot supporting both embedded (`p_owner`) and floating-window modes.
 *
 * Kept header-only so `memnew(WorkspaceT)` and `queue_free()` execute inside the owning pack's DLL
 * rather than crossing DLL allocator boundaries.
 *
 * @tparam WorkspaceT Concrete `ToolWorkspace` subclass type.
 */
template <typename WorkspaceT>
struct WorkspaceHostSlot {
    WorkspaceT *shared_instance   = nullptr; ///< Active floating workspace instance (non-owning).
    godot::Window *shared_window  = nullptr; ///< Hosting floating window for `shared_instance` (non-owning).

    /**
     * @brief Returns an embedded child workspace under `p_owner`, or focuses/creates the shared floating window.
     * @param p_owner Optional parent `Control` for embedded mode; `nullptr` opens a floating `Window`.
     * @param p_window_title Title used when creating the floating window.
     * @param p_min_size Minimum and initial floating window size.
     * @return Active `WorkspaceT` instance.
     */
    WorkspaceT *get_or_create(
            godot::Control *p_owner,
            const godot::String &p_window_title,
            const godot::Vector2i &p_min_size = godot::Vector2i(1040, 680)) {
        if (p_owner) {
            for (int i = 0; i < p_owner->get_child_count(); ++i) {
                if (auto *existing = godot::Object::cast_to<WorkspaceT>(p_owner->get_child(i))) {
                    return existing;
                }
            }
            auto *embedded = memnew(WorkspaceT);
            p_owner->add_child(embedded);
            return embedded;
        }

        if (shared_instance && shared_window) {
            shared_window->show();
            shared_window->grab_focus();
            return shared_instance;
        }

        shared_instance = memnew(WorkspaceT);
        shared_window   = create_floating_window(shared_instance, p_window_title, p_min_size);
        return shared_instance;
    }

    /**
     * @brief Clears cached floating pointers when `p_instance` is destroyed (call from `~WorkspaceT()`).
     * @param p_instance Destructing workspace pointer.
     */
    void on_instance_destroyed(const WorkspaceT *p_instance) noexcept {
        if (shared_instance == p_instance) {
            shared_instance = nullptr;
            shared_window   = nullptr;
        }
    }

    /**
     * @brief Closes and frees the shared floating window if open.
     */
    void close_window() {
        godot::Window *win = shared_window;
        shared_instance    = nullptr;
        shared_window      = nullptr;
        if (win) {
            win->queue_free();
        }
    }
};

#ifdef TOOLS_ENABLED

// ============================================================================
// Editor-Only Dock, Container & Inspector Slot Helpers
// ============================================================================

/**
 * @brief Identifies which `EditorPlugin` slot owns a mounted editor control.
 */
enum class EditorMountKind : uint8_t {
    None        = 0,
    Dock        = 1,
    BottomPanel = 2,
    Container   = 3
};

/**
 * @brief Bookkeeping handle returned by `mount_in_*()` and consumed by `unmount_editor_slot()`.
 */
struct IDEAM_FOUNDATION_API EditorSlotMount {
    godot::Control *control                          = nullptr;
    godot::Button *bottom_panel_button               = nullptr;
    EditorMountKind kind                             = EditorMountKind::None;
    godot::EditorPlugin::DockSlot dock_slot          = godot::EditorPlugin::DOCK_SLOT_LEFT_UL;
    godot::EditorPlugin::CustomControlContainer container =
            godot::EditorPlugin::CONTAINER_SPATIAL_EDITOR_MENU;

    /** @brief Returns `true` when `control` is actively mounted in an editor slot. */
    [[nodiscard]] bool is_mounted() const noexcept {
        return control != nullptr && kind != EditorMountKind::None;
    }
};

/**
 * @brief Mounts `p_control` into an `EditorPlugin` dock slot.
 * @param p_plugin Owning `EditorPlugin`.
 * @param p_slot Target dock slot.
 * @param p_control Control to mount.
 * @return Populated `EditorSlotMount` tracking the mounted control.
 */
IDEAM_FOUNDATION_API EditorSlotMount mount_in_dock(
        godot::EditorPlugin *p_plugin,
        godot::EditorPlugin::DockSlot p_slot,
        godot::Control *p_control);

/**
 * @brief Mounts `p_control` into the `EditorPlugin` bottom panel under tab `p_title`.
 * @param p_plugin Owning `EditorPlugin`.
 * @param p_control Control to mount.
 * @param p_title Bottom panel tab label.
 * @return Populated `EditorSlotMount` containing the created toggle button.
 */
IDEAM_FOUNDATION_API EditorSlotMount mount_in_bottom_panel(
        godot::EditorPlugin *p_plugin,
        godot::Control *p_control,
        const godot::String &p_title);

/**
 * @brief Mounts `p_control` into an `EditorPlugin::CustomControlContainer` (e.g. spatial/canvas toolbar).
 * @param p_plugin Owning `EditorPlugin`.
 * @param p_container Target editor container enum.
 * @param p_control Control to mount.
 * @return Populated `EditorSlotMount` tracking the mounted control.
 */
IDEAM_FOUNDATION_API EditorSlotMount mount_in_container(
        godot::EditorPlugin *p_plugin,
        godot::EditorPlugin::CustomControlContainer p_container,
        godot::Control *p_control);

/**
 * @brief Unmounts a previously mounted control from `p_plugin` and optionally schedules `queue_free()`.
 * @param p_plugin Owning `EditorPlugin`.
 * @param p_mount Mount handle to tear down and reset.
 * @param p_queue_free When `true`, calls `queue_free()` on the unmounted control.
 */
IDEAM_FOUNDATION_API void unmount_editor_slot(
        godot::EditorPlugin *p_plugin,
        EditorSlotMount &p_mount,
        bool p_queue_free = true);

/**
 * @brief Allocates an inspector section `VBoxContainer` and adds it to `p_inspector_plugin` via `add_custom_control()`.
 * @param p_inspector_plugin Active `EditorInspectorPlugin` instance.
 * @param p_title Optional section header text.
 * @param p_ui_selector Optional `ideam_ui_selector` metadata key.
 * @return Added `godot::VBoxContainer`, or `nullptr` if `p_inspector_plugin` is null.
 */
IDEAM_FOUNDATION_API godot::VBoxContainer *add_inspector_slot(
        godot::EditorInspectorPlugin *p_inspector_plugin,
        const godot::String &p_title       = "",
        const godot::String &p_ui_selector = "");

/**
 * @brief Builds a standardized inspector header bar and adds it to `p_inspector_plugin` via `add_custom_control()`.
 * @param p_inspector_plugin Active `EditorInspectorPlugin` instance.
 * @param p_spec Header configuration.
 * @return Added `godot::HBoxContainer`, or `nullptr` if `p_inspector_plugin` is null.
 */
IDEAM_FOUNDATION_API godot::HBoxContainer *add_inspector_header_bar(
        godot::EditorInspectorPlugin *p_inspector_plugin,
        const InspectorHeaderSpec &p_spec);

/**
 * @brief Builds an action button and adds it to `p_inspector_plugin` via `add_custom_control()`.
 * @param p_inspector_plugin Active `EditorInspectorPlugin` instance.
 * @param p_text Button caption.
 * @param p_tooltip Hover tooltip text.
 * @param p_pressed_cb Callback connected to `"pressed"`.
 * @param p_ui_selector Optional `ideam_ui_selector` metadata key.
 * @return Added `godot::Button`, or `nullptr` if `p_inspector_plugin` is null.
 */
IDEAM_FOUNDATION_API godot::Button *add_inspector_action_button(
        godot::EditorInspectorPlugin *p_inspector_plugin,
        const godot::String &p_text,
        const godot::String &p_tooltip,
        const godot::Callable &p_pressed_cb,
        const godot::String &p_ui_selector = "");

/**
 * @brief Binds `p_plugin->get_undo_redo()` onto `p_context` when both are valid.
 * @param p_context Target session `ToolContext`.
 * @param p_plugin Active `EditorPlugin` providing `EditorUndoRedoManager`.
 */
IDEAM_FOUNDATION_API void bind_editor_undo_redo(
        const godot::Ref<ToolContext> &p_context,
        godot::EditorPlugin *p_plugin);

#endif // TOOLS_ENABLED

} // namespace ideam::godot_ext::tool_ui

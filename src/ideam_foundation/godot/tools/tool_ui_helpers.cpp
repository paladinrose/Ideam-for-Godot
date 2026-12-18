#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

#include <algorithm>

namespace ideam::godot_ext::tool_ui {

void clear_children(godot::Node *p_parent) {
    if (!p_parent) {
        return;
    }
    for (int i = p_parent->get_child_count() - 1; i >= 0; --i) {
        godot::Node *child = p_parent->get_child(i);
        p_parent->remove_child(child);
        if (child) {
            child->queue_free();
        }
    }
}

godot::VBoxContainer *create_inspector_section(
        godot::Node *p_parent,
        const godot::String &p_title,
        const godot::String &p_ui_selector) {
    auto *section = memnew(godot::VBoxContainer);
    section->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(section, p_ui_selector);

    if (!p_title.is_empty()) {
        auto *title = memnew(godot::Label);
        title->set_text(p_title);
        section->add_child(title);

        auto *sep = memnew(godot::HSeparator);
        section->add_child(sep);
    }

    if (p_parent) {
        p_parent->add_child(section);
    }
    return section;
}

godot::HBoxContainer *create_labeled_row(
        godot::Node *p_parent,
        const godot::String &p_label_text,
        godot::Control *p_control,
        float p_label_min_width,
        const godot::String &p_ui_selector) {
    auto *row = memnew(godot::HBoxContainer);
    row->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(row, p_ui_selector);

    auto *label = memnew(godot::Label);
    label->set_text(p_label_text);
    label->set_custom_minimum_size(godot::Vector2(p_label_min_width, 0.0f));
    row->add_child(label);

    if (p_control) {
        p_control->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        row->add_child(p_control);
    }

    if (p_parent) {
        p_parent->add_child(row);
    }
    return row;
}

godot::Button *create_action_button(
        godot::Node *p_parent,
        const godot::String &p_text,
        const godot::String &p_tooltip,
        const godot::Callable &p_pressed_cb,
        const godot::String &p_ui_selector) {
    auto *btn = memnew(godot::Button);
    btn->set_text(p_text);
    if (!p_tooltip.is_empty()) {
        btn->set_tooltip_text(p_tooltip);
    }
    domain_tool::stamp_ui_selector(btn, p_ui_selector);
    if (p_pressed_cb.is_valid()) {
        btn->connect("pressed", p_pressed_cb);
    }
    if (p_parent) {
        p_parent->add_child(btn);
    }
    return btn;
}

godot::PanelContainer *create_dock_slot_panel(
        godot::Node *p_parent,
        const godot::String &p_name,
        const godot::Vector2 &p_min_size,
        const godot::String &p_ui_selector) {
    auto *panel = memnew(godot::PanelContainer);
    if (!p_name.is_empty()) {
        panel->set_name(p_name);
    }
    panel->set_custom_minimum_size(p_min_size);
    panel->set_v_size_flags(godot::Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(panel, p_ui_selector);
    if (p_parent) {
        p_parent->add_child(panel);
    }
    return panel;
}

godot::HBoxContainer *create_inspector_header_bar(
        godot::Node *p_parent,
        const InspectorHeaderSpec &p_spec) {
    auto *bar = memnew(godot::HBoxContainer);
    bar->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(bar, p_spec.header_selector);

    auto *header = memnew(godot::Label);
    header->set_text(p_spec.title);
    header->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    bar->add_child(header);

    if (!p_spec.open_button_text.is_empty() && p_spec.on_open_pressed.is_valid()) {
        create_action_button(
                bar,
                p_spec.open_button_text,
                p_spec.open_button_tooltip,
                p_spec.on_open_pressed,
                p_spec.open_button_selector);
    }

    if (p_spec.on_help_pressed.is_valid()) {
        create_action_button(
                bar,
                "?",
                p_spec.help_tooltip.is_empty() ? godot::String("Open guided help") : p_spec.help_tooltip,
                p_spec.on_help_pressed,
                p_spec.help_button_selector);
    }

    if (p_parent) {
        p_parent->add_child(bar);
    }
    return bar;
}

godot::ScrollContainer *mount_window_content_scrollable(
        godot::Window *p_window,
        godot::Control *p_content) {
    if (!p_window || !p_content) {
        return nullptr;
    }
    auto *scroll = memnew(godot::ScrollContainer);
    scroll->set_anchors_and_offsets_preset(godot::Control::PRESET_FULL_RECT);
    scroll->set_horizontal_scroll_mode(godot::ScrollContainer::SCROLL_MODE_AUTO);
    scroll->set_vertical_scroll_mode(godot::ScrollContainer::SCROLL_MODE_AUTO);
    p_content->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    p_content->set_v_size_flags(godot::Control::SIZE_EXPAND_FILL);
    scroll->add_child(p_content);
    p_window->add_child(scroll);
    return scroll;
}

void configure_non_modal_window(godot::Window *p_window) {
    if (!p_window) {
        return;
    }
    p_window->set_exclusive(false);
    p_window->set_transient(false);
    p_window->set_transient_to_focused(false);
}

void focus_or_popup_window(godot::Window *p_window) {
    if (!p_window) {
        return;
    }
    if (p_window->is_visible()) {
        p_window->show();
        p_window->grab_focus();
    } else {
        p_window->popup_centered();
        p_window->grab_focus();
    }
}

godot::Window *create_floating_window(
        godot::Control *p_content,
        const godot::String &p_title,
        const godot::Vector2i &p_min_size) {
    auto *win = memnew(godot::Window);
    win->set_title(p_title);
    const godot::Vector2i compact_floor(
            std::min(p_min_size.x, 420),
            std::min(p_min_size.y, 280));
    win->set_min_size(compact_floor);
    win->set_size(p_min_size);
    configure_non_modal_window(win);
    win->set_wrap_controls(false);
    win->connect("close_requested", godot::Callable(win, "queue_free"));

    if (p_content) {
        mount_window_content_scrollable(win, p_content);
    }

    if (auto *tree = godot::Object::cast_to<godot::SceneTree>(godot::Engine::get_singleton()->get_main_loop())) {
        if (tree->get_root()) {
            tree->get_root()->add_child(win);
            win->popup_centered();
        }
    }
    return win;
}

#ifdef TOOLS_ENABLED

EditorSlotMount mount_in_dock(
        godot::EditorPlugin *p_plugin,
        godot::EditorPlugin::DockSlot p_slot,
        godot::Control *p_control) {
    EditorSlotMount mount;
    if (!p_plugin || !p_control) {
        return mount;
    }
    p_plugin->add_control_to_dock(p_slot, p_control);
    mount.control   = p_control;
    mount.kind      = EditorMountKind::Dock;
    mount.dock_slot = p_slot;
    return mount;
}

EditorSlotMount mount_in_bottom_panel(
        godot::EditorPlugin *p_plugin,
        godot::Control *p_control,
        const godot::String &p_title) {
    EditorSlotMount mount;
    if (!p_plugin || !p_control) {
        return mount;
    }
    mount.bottom_panel_button = p_plugin->add_control_to_bottom_panel(p_control, p_title);
    mount.control             = p_control;
    mount.kind                = EditorMountKind::BottomPanel;
    return mount;
}

EditorSlotMount mount_in_container(
        godot::EditorPlugin *p_plugin,
        godot::EditorPlugin::CustomControlContainer p_container,
        godot::Control *p_control) {
    EditorSlotMount mount;
    if (!p_plugin || !p_control) {
        return mount;
    }
    p_plugin->add_control_to_container(p_container, p_control);
    mount.control   = p_control;
    mount.kind      = EditorMountKind::Container;
    mount.container = p_container;
    return mount;
}

void unmount_editor_slot(
        godot::EditorPlugin *p_plugin,
        EditorSlotMount &p_mount,
        bool p_queue_free) {
    if (!p_mount.control) {
        p_mount = EditorSlotMount{};
        return;
    }

    if (p_plugin) {
        switch (p_mount.kind) {
            case EditorMountKind::Dock: {
                p_plugin->remove_control_from_docks(p_mount.control);
                break;
            }
            case EditorMountKind::BottomPanel: {
                p_plugin->remove_control_from_bottom_panel(p_mount.control);
                break;
            }
            case EditorMountKind::Container: {
                p_plugin->remove_control_from_container(p_mount.container, p_mount.control);
                break;
            }
            case EditorMountKind::None:
                break;
        }
    }

    if (p_queue_free) {
        p_mount.control->queue_free();
    }
    p_mount = EditorSlotMount{};
}

godot::VBoxContainer *add_inspector_slot(
        godot::EditorInspectorPlugin *p_inspector_plugin,
        const godot::String &p_title,
        const godot::String &p_ui_selector) {
    if (!p_inspector_plugin) {
        return nullptr;
    }
    godot::VBoxContainer *section = create_inspector_section(nullptr, p_title, p_ui_selector);
    p_inspector_plugin->add_custom_control(section);
    return section;
}

godot::HBoxContainer *add_inspector_header_bar(
        godot::EditorInspectorPlugin *p_inspector_plugin,
        const InspectorHeaderSpec &p_spec) {
    if (!p_inspector_plugin) {
        return nullptr;
    }
    godot::HBoxContainer *bar = create_inspector_header_bar(nullptr, p_spec);
    p_inspector_plugin->add_custom_control(bar);
    return bar;
}

godot::Button *add_inspector_action_button(
        godot::EditorInspectorPlugin *p_inspector_plugin,
        const godot::String &p_text,
        const godot::String &p_tooltip,
        const godot::Callable &p_pressed_cb,
        const godot::String &p_ui_selector) {
    if (!p_inspector_plugin) {
        return nullptr;
    }
    godot::Button *btn = create_action_button(nullptr, p_text, p_tooltip, p_pressed_cb, p_ui_selector);
    p_inspector_plugin->add_custom_control(btn);
    return btn;
}

void bind_editor_undo_redo(
        const godot::Ref<ToolContext> &p_context,
        godot::EditorPlugin *p_plugin) {
    if (p_context.is_null() || !p_plugin) {
        return;
    }
    if (godot::EditorUndoRedoManager *ed_ur = p_plugin->get_undo_redo()) {
        p_context->set_editor_undo_redo(ed_ur);
    }
}

#endif // TOOLS_ENABLED

} // namespace ideam::godot_ext::tool_ui

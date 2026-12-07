#ifdef TOOLS_ENABLED

#include "godot/memory/memory_block_button.h"
#include "godot/memory/memory_buffer_tooltip.h"

#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>

using namespace godot;

namespace ideam::godot_ext {

void MemoryBlockButton::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_buffer_id", "id"), &MemoryBlockButton::set_buffer_id);
    ClassDB::bind_method(D_METHOD("get_buffer_id"), &MemoryBlockButton::get_buffer_id);
    ClassDB::bind_method(D_METHOD("set_selected", "selected"), &MemoryBlockButton::set_selected);
    ClassDB::bind_method(D_METHOD("get_selected"), &MemoryBlockButton::get_selected);
    ClassDB::bind_method(D_METHOD("set_dimmed", "dimmed"), &MemoryBlockButton::set_dimmed);
    ClassDB::bind_method(D_METHOD("get_dimmed"), &MemoryBlockButton::get_dimmed);
    ClassDB::bind_method(D_METHOD("set_cut", "cut"), &MemoryBlockButton::set_cut);
    ClassDB::bind_method(D_METHOD("get_cut"), &MemoryBlockButton::get_cut);

    ADD_SIGNAL(MethodInfo("copy_requested"));
    ADD_SIGNAL(MethodInfo("cut_requested"));
    ADD_SIGNAL(MethodInfo("paste_requested"));
    ADD_SIGNAL(MethodInfo("cancel_requested"));
    ADD_SIGNAL(MethodInfo("select_all_requested"));
    ADD_SIGNAL(MethodInfo("invert_selection_requested"));
    ADD_SIGNAL(MethodInfo("drag_initiated", PropertyInfo(Variant::INT, "buffer_id")));
    ADD_SIGNAL(MethodInfo("delete_requested", PropertyInfo(Variant::BOOL, "bypass_confirm")));

    ADD_SIGNAL(MethodInfo(
            "block_selected",
            PropertyInfo(Variant::INT, "buffer_id"),
            PropertyInfo(Variant::BOOL, "shift_pressed"),
            PropertyInfo(Variant::BOOL, "ctrl_pressed")));

    ADD_SIGNAL(MethodInfo(
            "block_context_menu_requested",
            PropertyInfo(Variant::VECTOR2, "global_position"),
            PropertyInfo(Variant::INT, "buffer_id")));

    ADD_SIGNAL(MethodInfo(
            "block_navigated",
            PropertyInfo(Variant::INT, "buffer_id"),
            PropertyInfo(Variant::INT, "direction")));

    ADD_SIGNAL(MethodInfo(
            "tooltip_requested",
            PropertyInfo(Variant::INT, "buffer_id"),
            PropertyInfo(Variant::DICTIONARY, "out_data")));
}

MemoryBlockButton::MemoryBlockButton() {
    set_toggle_mode(false);
    set_focus_mode(FOCUS_ALL);
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_FILL);
    set_clip_text(true);

    grant_icon_container = memnew(HBoxContainer);
    grant_icon_container->set_mouse_filter(MOUSE_FILTER_PASS);
    grant_icon_container->set_alignment(BoxContainer::ALIGNMENT_END);
    grant_icon_container->set_anchors_preset(PRESET_FULL_RECT);
    add_child(grant_icon_container);
}

void MemoryBlockButton::set_buffer_id(int p_id) {
    buffer_id = p_id;
}

void MemoryBlockButton::set_selected(bool p_selected) {
    if (is_selected == p_selected) {
        return;
    }
    is_selected = p_selected;
    _update_visual_state();
}

void MemoryBlockButton::set_dimmed(bool p_dimmed) {
    if (is_dimmed == p_dimmed) {
        return;
    }
    is_dimmed = p_dimmed;
    _update_visual_state();
}

void MemoryBlockButton::set_cut(bool p_cut) {
    if (is_cut == p_cut) {
        return;
    }
    is_cut = p_cut;
    _update_visual_state();
}

void MemoryBlockButton::_update_visual_state() {
    if (is_dimmed) {
        set_self_modulate(Color(0.6f, 0.6f, 0.6f, 0.35f));
    } else if (is_cut) {
        set_self_modulate(Color(1.0f, 1.0f, 1.0f, 0.5f));
    } else {
        set_self_modulate(Color(1.0f, 1.0f, 1.0f, 1.0f));
    }

    if (is_selected) {
        set_modulate(Color(1.2f, 1.2f, 1.2f, 1.0f));
    } else {
        set_modulate(Color(1.0f, 1.0f, 1.0f, 1.0f));
    }
}

void MemoryBlockButton::_gui_input(const Ref<InputEvent>& p_event) {
    const Ref<InputEventMouseButton> mb = p_event;
    if (mb.is_valid() && mb->is_pressed()) {
        if (mb->get_button_index() == MouseButton::MOUSE_BUTTON_LEFT) {
            const bool shift = mb->is_shift_pressed();
            const bool ctrl = mb->is_command_or_control_pressed();
            emit_signal("block_selected", buffer_id, shift, ctrl);
            accept_event();
            return;
        }

        if (mb->get_button_index() == MouseButton::MOUSE_BUTTON_RIGHT) {
            emit_signal("block_context_menu_requested", mb->get_global_position(), buffer_id);
            accept_event();
            return;
        }
    }

    const Ref<InputEventKey> k = p_event;
    if (k.is_valid() && k->is_pressed()) {
        if (k->get_keycode() == Key::KEY_ESCAPE) {
            emit_signal("cancel_requested");
            accept_event();
            return;
        }

        if (k->get_keycode() == Key::KEY_DELETE) {
            emit_signal("delete_requested", k->is_shift_pressed());
            accept_event();
            return;
        }

        if (k->get_keycode() == Key::KEY_LEFT || k->get_keycode() == Key::KEY_UP) {
            emit_signal("block_navigated", buffer_id, -1);
            accept_event();
            return;
        }
        if (k->get_keycode() == Key::KEY_RIGHT || k->get_keycode() == Key::KEY_DOWN) {
            emit_signal("block_navigated", buffer_id, 1);
            accept_event();
            return;
        }

        if (k->is_command_or_control_pressed()) {
            if (k->get_keycode() == Key::KEY_A) {
                emit_signal("select_all_requested");
                accept_event();
                return;
            }
            if (k->get_keycode() == Key::KEY_I) {
                emit_signal("invert_selection_requested");
                accept_event();
                return;
            }
            if (k->get_keycode() == Key::KEY_C) {
                emit_signal("copy_requested");
                accept_event();
                return;
            }
            if (k->get_keycode() == Key::KEY_X) {
                emit_signal("cut_requested");
                accept_event();
                return;
            }
            if (k->get_keycode() == Key::KEY_V) {
                emit_signal("paste_requested");
                accept_event();
                return;
            }
        }
    }

    Button::_gui_input(p_event);
}

Variant MemoryBlockButton::_get_drag_data(const Vector2& p_at_position) {
    (void)p_at_position;

    Dictionary drag_payload;
    drag_payload["type"] = "memory_buffer_reorder";
    drag_payload["origin_buffer_id"] = buffer_id;

    emit_signal("drag_initiated", buffer_id);

    PanelContainer* preview_panel = memnew(PanelContainer);
    Label* preview_label = memnew(Label);
    preview_label->set_text(get_text() + "...");
    preview_panel->add_child(preview_label);

    set_drag_preview(preview_panel);

    return drag_payload;
}

Object* MemoryBlockButton::_make_custom_tooltip(const String& p_for_text) const {
    if (p_for_text.is_empty()) {
        return nullptr;
    }

    Dictionary tooltip_data;
    const_cast<MemoryBlockButton*>(this)->emit_signal("tooltip_requested", buffer_id, tooltip_data);

    if (tooltip_data.is_empty()) {
        return nullptr;
    }

    MemoryBufferTooltip* tooltip = memnew(MemoryBufferTooltip);
    tooltip->configure(tooltip_data);
    return tooltip;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

#pragma once

/**
 * @file grant_request_window.h
 * @brief Editor modal dialog for assembling `MemoryGrantResource` buffer requirements on a graph node.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Modal dialog allowing graph authors to select buffers and emit `grant_payload_submitted`.
 */
class IDEAM_FOUNDATION_API GrantRequestWindow : public godot::AcceptDialog {
    GDCLASS(GrantRequestWindow, godot::AcceptDialog)

private:
    godot::VBoxContainer* main_layout = nullptr;
    godot::ScrollContainer* parts_scroll = nullptr;
    godot::VBoxContainer* parts_container = nullptr;
    godot::Button* add_part_btn = nullptr;

    godot::TypedArray<godot::StringName> available_buffer_names;
    godot::TypedArray<godot::OptionButton> active_option_buttons;
    godot::StringName requesting_node_name;

    void _ensure_ui();

protected:
    static void _bind_methods();

    void _on_add_part_pressed();
    void _on_remove_part_pressed(godot::Node* p_row_container);
    void _on_confirmed();

public:
    GrantRequestWindow() = default;
    ~GrantRequestWindow() override = default;

    void _ready() override;

    /** @brief Resets existing part rows, populates buffer choices, and opens the dialog centered. */
    void clear_and_popup(const godot::StringName& p_node_name, const godot::TypedArray<godot::StringName>& p_buffer_names);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

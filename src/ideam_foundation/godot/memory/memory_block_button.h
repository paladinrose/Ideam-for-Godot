#pragma once

/**
 * @file memory_block_button.h
 * @brief Interactive ribbon block representing a `MemoryBufferResource` schema inside `MemoryRibbon`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Draggable, keyboard-navigable ribbon block displaying a buffer name, grant badges, and custom tooltip.
 */
class IDEAM_FOUNDATION_API MemoryBlockButton : public godot::Button {
    GDCLASS(MemoryBlockButton, godot::Button)

private:
    int buffer_id = -1;

    bool is_selected = false;
    bool is_dimmed = false;
    bool is_cut = false;

    godot::HBoxContainer* grant_icon_container = nullptr;

    void _update_visual_state();

protected:
    static void _bind_methods();

public:
    MemoryBlockButton();
    ~MemoryBlockButton() override = default;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;
    godot::Variant _get_drag_data(const godot::Vector2& p_at_position) override;
    godot::Object* _make_custom_tooltip(const godot::String& p_for_text) const override;

    /** @brief Assigns the backing buffer schema index. */
    void set_buffer_id(int p_id);
    /** @brief Returns the backing buffer schema index. */
    [[nodiscard]] int get_buffer_id() const { return buffer_id; }

    /** @brief Sets selection highlight state. */
    void set_selected(bool p_selected);
    /** @brief Returns `true` when selected. */
    [[nodiscard]] bool get_selected() const { return is_selected; }

    /** @brief Sets dimmed state (used when highlighting non-matching grant participants). */
    void set_dimmed(bool p_dimmed);
    /** @brief Returns `true` when dimmed. */
    [[nodiscard]] bool get_dimmed() const { return is_dimmed; }

    /** @brief Sets staged clipboard cut visual state. */
    void set_cut(bool p_cut);
    /** @brief Returns `true` when marked for cut. */
    [[nodiscard]] bool get_cut() const { return is_cut; }

    /** @brief Returns the right-aligned container hosting `BlockGrantBadge` children. */
    [[nodiscard]] godot::HBoxContainer* get_grant_icon_container() const { return grant_icon_container; }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

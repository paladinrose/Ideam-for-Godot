#pragma once

/**
 * @file memory_ribbon_button.h
 * @brief Generic non-buffer ribbon segment button (managed buffer, transient arena, or free-block gap).
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Ribbon segment button representing non-schema allocations inside `MemoryRibbon`.
 */
class IDEAM_FOUNDATION_API MemoryRibbonButton : public godot::Button {
    GDCLASS(MemoryRibbonButton, godot::Button)

private:
    int block_type = 0;
    int index = -1;

    bool is_selected = false;
    bool is_dimmed = false;

    void _update_visual_state();

protected:
    static void _bind_methods();

public:
    MemoryRibbonButton();
    ~MemoryRibbonButton() override = default;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;
    godot::Object* _make_custom_tooltip(const godot::String& p_for_text) const override;

    /** @brief Sets the ribbon block category (`MemoryRibbon::BlockType`). */
    void set_block_type(int p_type);
    /** @brief Returns the ribbon block category. */
    [[nodiscard]] int get_block_type() const { return block_type; }

    /** @brief Sets the item index within its block category. */
    void set_index(int p_index);
    /** @brief Returns the item index within its block category. */
    [[nodiscard]] int get_index() const { return index; }

    /** @brief Sets selection highlight state. */
    void set_selected(bool p_selected);
    /** @brief Returns `true` when selected. */
    [[nodiscard]] bool get_selected() const { return is_selected; }

    /** @brief Sets dimmed state. */
    void set_dimmed(bool p_dimmed);
    /** @brief Returns `true` when dimmed. */
    [[nodiscard]] bool get_dimmed() const { return is_dimmed; }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

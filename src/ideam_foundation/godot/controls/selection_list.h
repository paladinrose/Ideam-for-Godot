#pragma once

/**
 * @file selection_list.h
 * @brief Labeled dropdown selector widget combining a `Label`, `Button`, `PopupPanel`, and `ItemList`.
 *
 * @note Thread-safety: Scene-tree Control; must be instantiated and mutated on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace godot {
class Button;
class ItemList;
class Label;
class PopupPanel;
} // namespace godot

namespace ideam::godot_ext {

/**
 * @brief Composite horizontal selector widget exposing an index-based `selection_changed` signal.
 */
class IDEAM_FOUNDATION_API SelectionList : public godot::HBoxContainer {
    GDCLASS(SelectionList, godot::HBoxContainer)

protected:
    static void _bind_methods();

private:
    godot::Label *label = nullptr;
    godot::Button *selection_button = nullptr;
    godot::PopupPanel *list_popup = nullptr;
    godot::ItemList *list = nullptr;

    bool close_on_select = true;
    godot::String text = "";

    godot::TypedArray<godot::String> list_entries;
    godot::String selection_text = "<None>";

public:
    SelectionList() = default;
    ~SelectionList() override = default;

    void _ready() override;

    /** @brief Assigns the internal `Label` node reference. */
    void set_label(godot::Label *p_label);
    /** @brief Returns the internal `Label` node, if created/assigned. */
    [[nodiscard]] godot::Label *get_label() const;

    /** @brief Assigns the trigger `Button` node reference. */
    void set_selection_button(godot::Button *p_button);
    /** @brief Returns the trigger `Button` node, if created/assigned. */
    [[nodiscard]] godot::Button *get_selection_button() const;

    /** @brief Assigns the `PopupPanel` container hosting the item list. */
    void set_list_popup(godot::PopupPanel *p_popup);
    /** @brief Returns the `PopupPanel` node, if created/assigned. */
    [[nodiscard]] godot::PopupPanel *get_list_popup() const;

    /** @brief Assigns the backing `ItemList` node reference. */
    void set_list(godot::ItemList *p_list);
    /** @brief Returns the backing `ItemList` node, if created/assigned. */
    [[nodiscard]] godot::ItemList *get_list() const;

    /** @brief Sets whether selecting an entry automatically hides the popup. */
    void set_close_on_select(bool p_close);
    /** @brief Returns `true` if selecting an entry hides the popup. */
    [[nodiscard]] bool get_close_on_select() const;

    /** @brief Sets the prefix label text displayed next to the selection button. */
    void set_text(const godot::String &p_text);
    /** @brief Returns the prefix label text. */
    [[nodiscard]] godot::String get_text() const;

    /** @brief Ensures required child UI nodes exist and signals are connected. */
    void validate_list_elements();
    /** @brief Replaces the list entries and refreshes the `ItemList` items. */
    void build_list(const godot::TypedArray<godot::String> &entries);
    /** @brief Rebuilds the `ItemList` contents from the cached `list_entries`. */
    void rebuild_list();
    /** @brief Selects entry index `id` (`-1` selects `<None>`). */
    void set_selection(int id);
    /** @brief Internal callback invoked by `ItemList::item_selected`. */
    void _select(int id);
    /** @brief Opens the selection popup directly below the control. */
    void open_list();
};

} // namespace ideam::godot_ext

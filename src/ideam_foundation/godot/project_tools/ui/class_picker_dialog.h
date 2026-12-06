#pragma once

/**
 * @file class_picker_dialog.h
 * @brief Searchable class picker dialog for Ideam Project Tools.
 *
 * Mines `ToolRegistry`, `ProjectSettings::get_global_class_list()`, and `ClassDB`
 * into grouped instantiable categories with lazy `_ready()` UI construction.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/confirmation_dialog.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Searchable `ConfirmationDialog` listing Ideam tool classes, global scripts, and `ClassDB` types.
 */
class IDEAM_FOUNDATION_API ClassPickerDialog : public godot::ConfirmationDialog {
    GDCLASS(ClassPickerDialog, godot::ConfirmationDialog)

private:
    godot::VBoxContainer *root_vbox_ = nullptr;
    godot::LineEdit *search_edit_    = nullptr;
    godot::Tree *class_tree_         = nullptr;

    godot::String base_filter_;
    godot::String selected_class_;
    bool ui_initialized_ = false;

    void _ensure_ui();
    void _rebuild_tree();

protected:
    static void _bind_methods();

public:
    ClassPickerDialog() = default;
    ~ClassPickerDialog() override = default;

    /** @brief Lazily constructs the dialog widget hierarchy on tree entry. */
    void _ready() override;

    /** @brief Restricts displayed classes to subclasses of `p_base_class` (empty shows all). */
    void set_base_filter(const godot::String &p_base_class);
    /** @brief Returns the active base class filter. */
    [[nodiscard]] godot::String get_base_filter() const { return base_filter_; }
    /** @brief Returns the currently selected class name. */
    [[nodiscard]] godot::String get_selected_class() const { return selected_class_; }

    /** @brief Opens the dialog centered with an optional base class filter. */
    void popup_for_base(const godot::String &p_base_class = "");

    void _on_search_changed(const godot::String &p_text);
    void _on_item_selected();
    void _on_item_activated();
    void _on_confirmed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

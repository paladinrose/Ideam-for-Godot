#pragma once

/**
 * @file theme_selector.h
 * @brief Reusable toolbar widget for selecting, loading, and persisting 2D Godot `Theme` presets.
 *
 * @note Thread-safety: Scene-tree Control; must be mutated on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/theme_registry.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {
class Button;
class FileDialog;
class OptionButton;
class Theme;
} // namespace godot

namespace ideam::godot_ext {

/**
 * @brief Toolbar widget pairing a `ThemeRegistry`-backed dropdown with a theme file browser.
 */
class IDEAM_FOUNDATION_API ThemeSelector : public godot::HBoxContainer {
    GDCLASS(ThemeSelector, godot::HBoxContainer)

private:
    godot::OptionButton *dropdown_ = nullptr;
    godot::Button *load_btn_ = nullptr;
    godot::FileDialog *file_dialog_ = nullptr;

    godot::Ref<ThemeRegistry> registry_;
    godot::String registry_path_;

    void _ensure_ui();
    void _refresh_list();

protected:
    static void _bind_methods();

public:
    ThemeSelector() = default;
    ~ThemeSelector() override = default;

    void _ready() override;

    /**
     * @brief Loads or initializes the `ThemeRegistry` at `p_registry_path` and populates the dropdown.
     * @param p_registry_path Resource path to the tool-specific `ThemeRegistry`.
     */
    void setup(const godot::String &p_registry_path);

    /**
     * @brief Programmatically selects the theme entry at `p_index` and emits `theme_applied`.
     * @param p_index Dropdown item index.
     */
    void select_theme(int p_index);

    /** @brief Handles dropdown item selection and emits `theme_applied`. */
    void _on_theme_selected(int p_index);
    /** @brief Opens the theme file selection dialog. */
    void _on_load_pressed();
    /** @brief Registers a user-selected theme path, persists the registry, and applies it. */
    void _on_file_selected(const godot::String &p_path);
};

} // namespace ideam::godot_ext

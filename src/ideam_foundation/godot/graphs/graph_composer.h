#pragma once

/**
 * @file graph_composer.h
 * @brief Multi-tab graph editor composer hosting `IdeamGraphEdit` tabs, theme selection, and saving.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/controls/theme_selector.h"
#include "godot/graphs/ideam_graph_edit.h"
#include "godot/graphs/ideam_graph_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/window.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Tabbed workspace container managing active `IdeamGraphEdit` authoring sessions.
 */
class IDEAM_FOUNDATION_API GraphComposer : public godot::VBoxContainer {
    GDCLASS(GraphComposer, godot::VBoxContainer)

private:
    godot::HBoxContainer* header_bar = nullptr;
    ThemeSelector* theme_selector_ui = nullptr;
    godot::Button* save_btn = nullptr;
    godot::TabContainer* tab_container = nullptr;

    struct alignas(32) ActiveSession {
        const IdeamGraphResource* resource_key;
        IdeamGraphEdit* editor_node;
        int tab_index;
        int theme_index;
    };

    std::vector<ActiveSession> active_sessions;

    void _ensure_ui();

protected:
    static void _bind_methods();
    void _notification(int p_what);

    void _apply_default_composer_theme(const godot::Ref<godot::Theme>& p_theme);
    static godot::Window* create_runtime_composer_window();

public:
    GraphComposer() = default;
    ~GraphComposer() override = default;

    void _ready() override;

    /** @brief Synchronizes the theme selector when switching open graph tabs. */
    void _on_tab_changed(int p_tab);
    /** @brief Applies a selected theme to the composer or active graph tab. */
    void _on_theme_applied(const godot::Ref<godot::Theme>& p_theme, int p_index);
    /** @brief Saves the active tab's `IdeamGraphResource` blueprint and linked memory subresources. */
    void _on_save_pressed();

    /** @brief Opens `p_graph_edit` as a tab (or focuses the existing session for the same blueprint). */
    void open_graph(IdeamGraphEdit* p_graph_edit);
    /** @brief Closes and frees an open `IdeamGraphEdit` session tab. */
    void close_graph(IdeamGraphEdit* p_graph_edit);

    /** @brief Opens `p_graph_edit` inside `p_owner` or the shared editor `GraphComposer` window. */
    static void edit_ideam_graph(IdeamGraphEdit* p_graph_edit, godot::Control* p_owner = nullptr);
    /** @brief Closes `p_graph_edit` inside `p_owner` or the shared editor `GraphComposer` window. */
    static void close_ideam_graph(IdeamGraphEdit* p_graph_edit, godot::Control* p_owner = nullptr);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

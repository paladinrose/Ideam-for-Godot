#pragma once

/**
 * @file ideam_communications_plugin.h
 * @brief Editor plugin entry point for `IdeamCommunications` (`godot/communications/`).
 *
 * Registers `CommunicationsInspector`, activates the `"IdeamCommunications"` task domain,
 * and exposes ecosystem handshake queries for `IdeamLinguistics`, `IdeamMinds`,
 * `IdeamSplines`, `IdeamNarratives`, `IdeamGames`, and `IdeamTasks`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include "godot/communications/editor/communications_inspector.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin managing `"IdeamCommunications"` inspector tooling, task domain activation,
 *        and cross-plugin handshakes.
 */
class IDEAM_NARRATIVE_AI_API IdeamCommunicationsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamCommunicationsPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamCommunicationsPlugin *singleton;

    static constexpr std::string_view COMMUNICATIONS_SETTINGS_PATH =
        "res://addons/ideam_narrative_ai/resources/project_communications_settings.res";

    godot::Ref<CommunicationsInspector> communications_inspector_;

public:
    IdeamCommunicationsPlugin();
    ~IdeamCommunicationsPlugin() override;

    [[nodiscard]] static IdeamCommunicationsPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamCommunications");
    }

    [[nodiscard]] bool is_linguistics_handshake_available() const { return is_plugin_active("IdeamLinguistics"); }
    [[nodiscard]] bool is_minds_handshake_available() const { return is_plugin_active("IdeamMinds"); }
    [[nodiscard]] bool is_splines_handshake_available() const { return is_plugin_active("IdeamSplines"); }
    [[nodiscard]] bool is_narratives_handshake_available() const { return is_plugin_active("IdeamNarratives"); }
    [[nodiscard]] bool is_games_handshake_available() const { return is_plugin_active("IdeamGames"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

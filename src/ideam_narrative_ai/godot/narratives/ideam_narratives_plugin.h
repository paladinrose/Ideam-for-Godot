#pragma once

/**
 * @file ideam_narratives_plugin.h
 * @brief Editor plugin for `IdeamNarratives`, registering `NarrativesInspector`,
 *        `NarrativesComposer` tools, script templates, and ecosystem handshakes.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/narratives/editor/narratives_inspector.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Coordinates editor tooling, inspector plugins, undo/redo management, and
 *        script templates for the `IdeamNarratives` domain.
 */
class IDEAM_NARRATIVE_AI_API IdeamNarrativesPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamNarrativesPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamNarrativesPlugin *singleton;

    static constexpr std::string_view NARRATIVES_SETTINGS_PATH =
        "res://addons/ideam_narrative_ai/resources/project_narratives_settings.res";
    static constexpr const char *TOOLS_MENU_COMPOSER_ITEM = "Ideam/Narratives Composer";

    godot::Ref<NarrativesInspector> narratives_inspector_;

    void validate_narrative_script_templates();
    void _create_template(const godot::String &folder_name, const godot::String &default_file_name);
    void _register_tools_and_workspace();
    void _unregister_tools_and_workspace();

public:
    IdeamNarrativesPlugin();
    ~IdeamNarrativesPlugin() override;

    static IdeamNarrativesPlugin *get_singleton() { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Opens the shared `NarrativesComposer` floating workspace window. */
    void open_narratives_composer();

    // --- Cross-Plugin Core & Lateral Handshakes ---
    [[nodiscard]] godot::StringName get_task_domain_name() const { return godot::StringName("IdeamNarratives"); }
    void register_task_domain_pack();

    [[nodiscard]] bool is_linguistics_handshake_available() const { return is_plugin_active("IdeamLinguistics"); }
    [[nodiscard]] bool is_tutorials_handshake_available() const { return is_plugin_active("IdeamTutorials"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    // Static Undo / Redo API exposed to Godot & Narratives DomainTools
    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

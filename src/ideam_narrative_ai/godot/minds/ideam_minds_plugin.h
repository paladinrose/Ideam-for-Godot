#pragma once

/**
 * @file ideam_minds_plugin.h
 * @brief Editor plugin entry point for the `IdeamMinds` module.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include "godot/editor/ideam_editor_plugin.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin managing `"IdeamMinds"` handshake registration and UndoRedo helpers.
 */
class IDEAM_NARRATIVE_AI_API IdeamMindsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamMindsPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamMindsPlugin *singleton;

    static constexpr std::string_view MINDS_SETTINGS_PATH =
        "res://addons/ideam_narrative_ai/resources/project_minds_settings.res";

public:
    IdeamMindsPlugin();
    ~IdeamMindsPlugin() override;

    [[nodiscard]] static IdeamMindsPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamMinds"); }

    [[nodiscard]] bool is_narratives_handshake_available() const { return is_plugin_active("IdeamNarratives"); }
    [[nodiscard]] bool is_games_handshake_available() const { return is_plugin_active("IdeamGames"); }
    [[nodiscard]] bool is_geometry_handshake_available() const { return is_plugin_active("IdeamGeometry"); }
    [[nodiscard]] bool is_tiles_handshake_available() const { return is_plugin_active("IdeamTiles"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

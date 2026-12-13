#pragma once

/**
 * @file ideam_wave_function_collapse_plugin.h
 * @brief Editor plugin entry point for `IdeamWaveFunctionCollapse` (`IdeamWFC`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/utilities/ideam_undo_redo.h"
#include "godot/wave_function_collapse/editor/wfc_rule_tensor_inspector.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin registering `WFCRuleTensorInspector`, WFC `ProceduralComposer` panels, and WFC tasks.
 */
class IDEAM_WORLDGEN_API IdeamWaveFunctionCollapsePlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamWaveFunctionCollapsePlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamWaveFunctionCollapsePlugin *singleton;

    static constexpr std::string_view WFC_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_wave_function_collapse_settings.res";

    godot::Ref<WFCRuleTensorInspector> wfc_rule_tensor_inspector_;

public:
    IdeamWaveFunctionCollapsePlugin();
    ~IdeamWaveFunctionCollapsePlugin() override;

    [[nodiscard]] static IdeamWaveFunctionCollapsePlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamWaveFunctionCollapse");
    }

    [[nodiscard]] bool is_procedural_generation_handshake_available() const {
        return is_plugin_active("IdeamProceduralGeneration");
    }
    [[nodiscard]] bool is_linguistics_handshake_available() const {
        return is_plugin_active("IdeamLinguistics");
    }
    [[nodiscard]] bool is_tiles_handshake_available() const { return is_plugin_active("IdeamTiles"); }
    [[nodiscard]] bool is_design_handshake_available() const { return is_plugin_active("IdeamDesign"); }
    [[nodiscard]] bool is_narratives_handshake_available() const { return is_plugin_active("IdeamNarratives"); }
    [[nodiscard]] bool is_games_handshake_available() const { return is_plugin_active("IdeamGames"); }
    [[nodiscard]] bool is_quantum_darwinism_handshake_available() const {
        return is_plugin_active("IdeamQuantumDarwinism") || is_plugin_active("IdeamQD");
    }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

using IdeamWFCPlugin = IdeamWaveFunctionCollapsePlugin;

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

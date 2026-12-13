#pragma once

/**
 * @file ideam_procedural_generation_plugin.h
 * @brief Editor plugin entry point for `IdeamProceduralGeneration` (`ideam_worldgen`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/procedural_generation/editor/procedural_generator_inspector_base.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Editor plugin registering `ProceduralComposer`, `ProceduralGeneratorInspectorBase`, and `IdeamProceduralGeneration` tasks.
 */
class IDEAM_WORLDGEN_API IdeamProceduralGenerationPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamProceduralGenerationPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamProceduralGenerationPlugin *singleton;

    static constexpr std::string_view PROCGEN_SETTINGS_PATH =
        "res://addons/ideam_worldgen/resources/project_procedural_generation_settings.res";

    godot::Ref<ProceduralGeneratorInspectorBase> inspector_plugin_;

public:
    IdeamProceduralGenerationPlugin();
    ~IdeamProceduralGenerationPlugin() override;

    [[nodiscard]] static IdeamProceduralGenerationPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamProceduralGeneration");
    }

    [[nodiscard]] bool is_geometry_handshake_available() const { return is_plugin_active("IdeamGeometry"); }
    [[nodiscard]] bool is_splines_handshake_available() const { return is_plugin_active("IdeamSplines"); }
    [[nodiscard]] bool is_tiles_handshake_available() const { return is_plugin_active("IdeamTiles"); }
    [[nodiscard]] bool is_design_handshake_available() const { return is_plugin_active("IdeamDesign"); }
    [[nodiscard]] bool is_wfc_handshake_available() const {
        return is_plugin_active("IdeamWaveFunctionCollapse") || is_plugin_active("IdeamWFC");
    }
    [[nodiscard]] bool is_quantum_darwinism_handshake_available() const {
        return is_plugin_active("IdeamQuantumDarwinism") || is_plugin_active("IdeamQD");
    }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

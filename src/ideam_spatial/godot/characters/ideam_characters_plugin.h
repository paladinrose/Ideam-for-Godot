#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_characters_plugin.h
 * @brief Godot EditorPlugin entry point for `IdeamCharacters` (`ideam_spatial` pack).
 *
 * Capabilities:
 *   - Manages the `"IdeamCharacters"` active-plugin handshake in `.ideam_registry.cfg`.
 *   - Registers `IDEAM_EDITOR_UNDO_REDO_SERVICE_ID` and `"ideam.characters.workflow"` in `ToolRegistry`.
 *   - Registers `CharactersInspector`, the 4-tool `IdeamSpatialToolbar`, and all 3 trans-environment
 *     character gizmos (`CharacterScaffoldGizmo`, `CharacterTopologyGizmo`, `CharacterFeatureGizmo`).
 *   - Registers `CharacterModeler` workspace launcher, Tier 1 DomainTool controls, and `ToolDescriptor`
 *     catalog entries across `TOOL_TIER_WORKFLOW`, `TOOL_TIER_SMART`, and `TOOL_TIER_DOMAIN`.
 */

#include "export.h"
#include "godot/characters/character_feature_gizmo.h"
#include "godot/characters/character_scaffold_gizmo.h"
#include "godot/characters/character_topology_gizmo.h"
#include "godot/characters/character_workflow_orchestrator.h"
#include "godot/characters/editor/characters_inspector.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/gizmos/ideam_spatial_toolbar.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

class LoomisCharacterNode3D;

/**
 * @brief Editor plugin coordinating IdeamCharacters inspectors, gizmos, workflow services, and `CharacterModeler`.
 */
class IDEAM_SPATIAL_API IdeamCharactersPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamCharactersPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamCharactersPlugin *singleton;

    static constexpr std::string_view CHARACTERS_SETTINGS_PATH =
        "res://addons/ideam_spatial/resources/project_characters_settings.res";
    static constexpr const char *CHARACTERS_WORKFLOW_SERVICE_ID = "ideam.characters.workflow";
    static constexpr const char *TOOLS_MENU_MODELER_ITEM      = "Ideam/Character Modeler";

    godot::Ref<CharactersInspector> inspector_plugin_;
    godot::Ref<CharacterScaffoldGizmo> character_scaffold_gizmo_;
    godot::Ref<CharacterTopologyGizmo> character_topology_gizmo_;
    godot::Ref<CharacterFeatureGizmo> character_feature_gizmo_;
    godot::Ref<CharacterWorkflowOrchestrator> workflow_orchestrator_;
    IdeamSpatialToolbar *spatial_toolbar_ = nullptr;
    uint64_t selected_character_id_       = 0u;

    [[nodiscard]] LoomisCharacterNode3D *_resolve_selected_character() const;
    void _on_spatial_mode_changed(const godot::StringName &p_mode_id);
    void _on_spatial_toggle_changed(const godot::StringName &p_toggle_id, bool p_pressed);

    void _register_tools_and_workspace();
    void _unregister_tools_and_workspace();

public:
    IdeamCharactersPlugin();
    ~IdeamCharactersPlugin() override;

    [[nodiscard]] static IdeamCharactersPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    bool _handles(godot::Object *p_object) const override;
    void _edit(godot::Object *p_object) override;
    void _make_visible(bool p_visible) override;
    int32_t _forward_3d_gui_input(
        godot::Camera3D *p_viewport_camera,
        const godot::Ref<godot::InputEvent> &p_event
    ) override;

    void open_character_modeler();

    [[nodiscard]] godot::Ref<CharacterWorkflowOrchestrator> get_workflow_orchestrator() const {
        return workflow_orchestrator_;
    }

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamCharacters"); }

    [[nodiscard]] bool is_splines_handshake_available() const { return is_plugin_active("IdeamSplines"); }
    [[nodiscard]] bool is_surfaces_handshake_available() const { return is_plugin_active("IdeamSurfaces"); }
    [[nodiscard]] bool is_design_handshake_available() const { return is_plugin_active("IdeamDesign"); }
    [[nodiscard]] bool is_geometry_handshake_available() const { return is_plugin_active("IdeamGeometry"); }
    [[nodiscard]] bool is_linguistics_handshake_available() const { return is_plugin_active("IdeamLinguistics"); }
    [[nodiscard]] bool is_games_handshake_available() const { return is_plugin_active("IdeamGames"); }
    [[nodiscard]] bool is_tutorials_handshake_available() const { return is_plugin_active("IdeamTutorials"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

#pragma once

#ifdef TOOLS_ENABLED

#include "export.h"

#include "godot/editor/ideam_editor_plugin.h"
#include "godot/games/game_entities/game_agent.h"
#include "godot/games/editor/game_agent_editor_inspector_plugin.h"
#include "godot/games/editor/game_agent_action_editor_inspector_plugin.h"
#include "godot/games/editor/gameplay_rule_editor_inspector_plugin.h"
#include "godot/games/editor/gameplay_resource_editor_inspector_plugin.h"
#include "godot/games/editor/gameplay_style_cascade_dock.h"
#include "godot/games/editor/gameplay_editor_debugger_plugin.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

class IDEAM_RUNTIME_SIM_API IdeamGamesPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamGamesPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamGamesPlugin* singleton;

    // Entity & Action Inspector Plugins
    godot::Ref<GameAgentEditorInspectorPlugin> agent_editor;
    godot::Ref<GameAgentActionEditorInspectorPlugin> agent_action_editor;

    // Phase 4: Gameplay Cascade Inspector Plugins, Bottom Dock, and Debugger Plugin
    godot::Ref<GameplayRuleEditorInspectorPlugin> gameplay_rule_editor;
    godot::Ref<GameplayResourceEditorInspectorPlugin> gameplay_resource_editor;
    godot::Ref<GameplayEditorDebuggerPlugin> gameplay_debugger;
    GameplayStyleCascadeDock* cascade_dock = nullptr;
    godot::Button* cascade_dock_button = nullptr;

    godot::Control* agent_action_tool = nullptr;
    godot::Window* agent_action_tool_window = nullptr;

    GameAgent* _current_agent = nullptr;
    godot::Object* _current_editor = nullptr; // Using Object* to avoid circular include issues

    // C++ Constants
    const godot::String GAME_SETTINGS_PATH = "res://addons/ideam_runtime_sim/games/ideam_games_manifest.tres";
    const godot::String GAME_AGENT_ACTION_TOOL_PATH = "res://addons/ideam_runtime_sim/games/scenes/ui/game_agent_action_tool.tscn";

    // Helper functions
    void validate_game_script_templates();
    void _register_project_contribution();
    void _sync_cascade_dock_with_selection();

public:
    IdeamGamesPlugin();
    ~IdeamGamesPlugin();

    virtual void _enter_tree() override;
    virtual void _exit_tree() override;

    void open_agent_action_tool();
    void close_agent_action_tool();

    void _scene_change(godot::Node* new_root);
    void _on_editor_selection_changed();

    // --- Cross-Plugin Task Domain Handshake ---
    godot::StringName get_task_domain_name() const { return godot::StringName("IdeamGames"); }
    void register_task_domain_pack();
    
    // Accessors for DevTools
    GameplayStyleCascadeDock* get_cascade_dock() const { return cascade_dock; }
    godot::Ref<GameplayEditorDebuggerPlugin> get_gameplay_debugger() const { return gameplay_debugger; }

    // Static API exposed to Godot
    static godot::Window* open_action_tool_window(GameAgent* agent, godot::Object* editor);
    static godot::EditorUndoRedoManager* get_static_undo_redo();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

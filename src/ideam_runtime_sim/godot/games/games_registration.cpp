#include "godot/games/games_registration.h"

#include "core/streaming/streaming_contract_types.h"
#include "godot/games/agent_streaming_channel_handler.h"
#include "godot/games/data_oriented_game.h"
#include "godot/games/data_oriented_game_board.h"
#include "godot/games/game.h"
#include "godot/games/game_entities/actions/game_agent_action.h"
#include "godot/games/game_entities/actions/game_interaction.h"
#include "godot/games/game_entities/actions/game_piece_action.h"
#include "godot/games/game_entities/game_agent.h"
#include "godot/games/game_entities/game_board.h"
#include "godot/games/game_entities/game_piece.h"
#include "godot/games/game_entity.h"
#include "godot/games/game_hub.h"
#include "godot/games/game_player.h"
#include "godot/games/game_player_manager.h"
#include "godot/games/game_player_profile.h"
#include "godot/games/game_property.h"
#include "godot/games/game_property_modifier.h"
#include "godot/games/gameplay/gameplay_accessibility_option.h"
#include "godot/games/gameplay/gameplay_audio_option.h"
#include "godot/games/gameplay/gameplay_condition.h"
#include "godot/games/gameplay/gameplay_control_map.h"
#include "godot/games/gameplay/gameplay_difficulty.h"
#include "godot/games/gameplay/gameplay_graphics_option.h"
#include "godot/games/gameplay/gameplay_mode.h"
#include "godot/games/gameplay/gameplay_perspective.h"
#include "godot/games/gameplay/gameplay_resource.h"
#include "godot/games/gameplay/gameplay_rule.h"
#include "godot/games/gameplay/gameplay_style.h"
#include "godot/games/gameplay/xr_eye_effect_resource.h"
#include "godot/games/games_task_registration.h"
#include "godot/games/scene_transition.h"
#include "godot/games/ui/accessibility_live_preview_card.h"
#include "godot/games/ui/chapter_select.h"
#include "godot/games/ui/control_action_rebind_matrix.h"
#include "godot/games/ui/control_stick_deadzone_visualizer.h"
#include "godot/games/ui/cymatic_audio_compass.h"
#include "godot/games/ui/difficulty_profile_radar.h"
#include "godot/games/ui/game_agent_action_sequencer.h"
#include "godot/games/ui/game_agent_action_tool.h"
#include "godot/games/ui/game_hub_ui.h"
#include "godot/games/ui/game_menu.h"
#include "godot/games/ui/game_options_menu.h"
#include "godot/games/ui/game_pause_menu.h"
#include "godot/games/ui/game_property_gauge.h"
#include "godot/games/ui/gameplay_context_hud_indicator.h"
#include "godot/games/ui/perspective_frustum_visualizer.h"
#include "godot/tools/tool_registry.h"
#include "godot/vr/vr_locomotion_interface.h"

#ifdef TOOLS_ENABLED
#include "godot/games/editor/game_agent_action_editor_inspector_plugin.h"
#include "godot/games/editor/game_agent_editor_inspector_plugin.h"
#include "godot/games/editor/gameplay_editor_debugger_plugin.h"
#include "godot/games/editor/gameplay_resource_editor_inspector_plugin.h"
#include "godot/games/editor/gameplay_rule_editor_inspector_plugin.h"
#include "godot/games/editor/gameplay_style_cascade_dock.h"
#include "godot/games/ideam_games_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {

/**
 * @brief Tier 2 `IVRLocomotionProfileProvider` translating `GameplayControlMap` settings into
 *        Tier 0 `VRLocomotionProfilePOD` for `IdeamVRSpatialRig3D` with zero upward dependencies.
 */
class GamesVRLocomotionProvider final : public IVRLocomotionProfileProvider {
public:
    [[nodiscard]] bool resolve_locomotion_profile(
        const godot::Resource *p_control_map,
        VRLocomotionProfilePOD &r_out_profile
    ) const override {
        const auto *cmap = godot::Object::cast_to<GameplayControlMap>(p_control_map);
        if (!cmap) {
            return false;
        }
        r_out_profile.snap_turn_degrees     = cmap->get_vr_snap_turn_degrees();
        r_out_profile.smooth_turn_speed_deg = cmap->get_vr_smooth_turn_speed();
        r_out_profile.use_snap_turn         = (cmap->get_vr_turn_mode() == VRTurnMode::VR_TURN_SNAP) ? 1u : 0u;
        r_out_profile.right_hand_dominant   = (cmap->get_vr_dominant_hand() != 0) ? 1u : 0u;
        return true;
    }
};

GamesVRLocomotionProvider g_vr_locomotion_provider;

} // namespace

void register_games_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // --- Shared Gameplay Condition & Core Entities (Abstract First) ---
        GDREGISTER_ABSTRACT_CLASS(GameplayConditionBase);
        GDREGISTER_CLASS(GameplayCondition);
        GDREGISTER_ABSTRACT_CLASS(GameEntity);

        // --- Gameplay Resources & XR Eye Effects ---
        GDREGISTER_CLASS(GameplayResource);
        GDREGISTER_CLASS(GameplayAccessibilityOption);
        GDREGISTER_CLASS(GameplayAudioOption);
        GDREGISTER_CLASS(GameplayGraphicsOption);
        GDREGISTER_CLASS(GameplayDifficulty);
        GDREGISTER_CLASS(GameplayControlMap);
        GDREGISTER_CLASS(GameplayMode);
        GDREGISTER_CLASS(GameplayPerspective);
        GDREGISTER_CLASS(GameplayRule);
        GDREGISTER_CLASS(GameplayStyle);
        GDREGISTER_CLASS(XREyeEffectResource);
        GDREGISTER_CLASS(XREyeFXNode3D);

        // --- Core Game Hierarchy & DOD Coordinators ---
        GDREGISTER_CLASS(SceneTransition);
        GDREGISTER_CLASS(GamePropertyModifier);
        GDREGISTER_CLASS(GameProperty);
        GDREGISTER_CLASS(GameHub);
        GDREGISTER_CLASS(Game);
        GDREGISTER_CLASS(DataOrientedGame);
        GDREGISTER_CLASS(GamePlayerProfile);
        GDREGISTER_CLASS(GamePlayer);
        GDREGISTER_CLASS(GamePlayerManager);
        GDREGISTER_CLASS(GameBoard);
        GDREGISTER_CLASS(DataOrientedGameBoard);
        GDREGISTER_CLASS(GamePieceAction);
        GDREGISTER_CLASS(GamePiece);
        GDREGISTER_CLASS(GameAgentAction);
        GDREGISTER_CLASS(GameAgent);
        GDREGISTER_CLASS(GameInteraction);

        // --- Runtime UI & HUD Controls ---
        GDREGISTER_CLASS(ChapterSelect);
        GDREGISTER_CLASS(GameOptionsMenu);
        GDREGISTER_CLASS(GameMenu);
        GDREGISTER_CLASS(GamePauseMenu);
        GDREGISTER_CLASS(GameHubUI);
        GDREGISTER_CLASS(GamePropertyGauge);
        GDREGISTER_CLASS(GameAgentActionSequencer);
        GDREGISTER_CLASS(GameAgentActionTool);
        GDREGISTER_CLASS(GameplayContextHUDIndicator);
        GDREGISTER_CLASS(AccessibilityLivePreviewCard);
        GDREGISTER_CLASS(ControlActionRebindMatrix);
        GDREGISTER_CLASS(ControlStickDeadzoneVisualizer);
        GDREGISTER_CLASS(CymaticAudioCompass);
        GDREGISTER_CLASS(DifficultyProfileRadar);
        GDREGISTER_CLASS(PerspectiveFrustumVisualizer);

        // --- DOD Task Domain Registration ---
        register_games_task_domain();

        // --- Cross-Pack ToolRegistry Service Hooks (B3.1 VR + D1.5a2 Agent Streaming) ---
        auto &reg = ToolRegistry::get_singleton();

        ToolServiceHook vr_hook;
        vr_hook.service_id   = godot::StringName(VR_LOCOMOTION_SERVICE_ID);
        vr_hook.provider_id  = godot::StringName("IdeamGamesRuntime");
        vr_hook.service_ptr  = &g_vr_locomotion_provider;
        reg.register_service(std::move(vr_hook));

        ToolServiceHook agent_stream_hook;
        agent_stream_hook.service_id = godot::StringName(
            godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + "agents"
        );
        agent_stream_hook.provider_id  = godot::StringName("IdeamGamesRuntime");
        agent_stream_hook.service_ptr  = &AgentStreamingChannelHandler::get_singleton();
        reg.register_service(std::move(agent_stream_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(GameAgentEditorInspectorPlugin);
        GDREGISTER_CLASS(GameAgentActionEditorInspectorPlugin);
        GDREGISTER_CLASS(GameplayEditorDebuggerPlugin);
        GDREGISTER_CLASS(GameplayResourceEditorInspectorPlugin);
        GDREGISTER_CLASS(GameplayRuleEditorInspectorPlugin);
        GDREGISTER_CLASS(GameplayStyleCascadeDock);
        GDREGISTER_CLASS(IdeamGamesPlugin);
    }
#endif
}

void unregister_games_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_all_for_plugin(godot::StringName("IdeamGamesRuntime"));
        unregister_games_task_domain();
    }
}

} // namespace ideam::godot_ext

#pragma once

/**
 * @file ideam_linguistics_plugin.h
 * @brief Editor plugin entry point for `IdeamLinguistics`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include "godot/editor/ideam_editor_plugin.h"
#include "godot/linguistics/editor/linguistics_inspector.h"
#include "godot/linguistics/linguistic_object_profiler.h"
#include "godot/linguistics/metadata_linguistics_manager.h"
#include "godot/linguistics/semantic_prompt_parser.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin registering the `LinguisticsInspector` and shared linguistics services.
 */
class IDEAM_NARRATIVE_AI_API IdeamLinguisticsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamLinguisticsPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamLinguisticsPlugin *singleton;

    static constexpr std::string_view LINGUISTICS_SETTINGS_PATH =
        "res://addons/ideam_narrative_ai/resources/project_linguistics_settings.res";

    godot::Ref<LinguisticsInspector> linguistics_inspector_;
    mutable godot::Ref<LanguageAssetResource> default_language_asset_;
    mutable godot::Ref<SemanticPromptParser> default_prompt_parser_;
    mutable godot::Ref<MetadataLinguisticsManager> metadata_manager_;
    mutable godot::Ref<LinguisticObjectProfiler> object_profiler_;

    void _ensure_services_initialized() const;

public:
    IdeamLinguisticsPlugin();
    ~IdeamLinguisticsPlugin() override;

    [[nodiscard]] static IdeamLinguisticsPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    [[nodiscard]] godot::StringName get_plugin_domain_name() const {
        return godot::StringName("IdeamLinguistics");
    }

    // --- Ecosystem Lateral Handshake Queries ---
    [[nodiscard]] bool is_communications_handshake_available() const { return is_plugin_active("IdeamCommunications"); }
    [[nodiscard]] bool is_minds_handshake_available() const { return is_plugin_active("IdeamMinds"); }
    [[nodiscard]] bool is_narratives_handshake_available() const { return is_plugin_active("IdeamNarratives"); }
    [[nodiscard]] bool is_procedural_generation_handshake_available() const { return is_plugin_active("IdeamProceduralGeneration"); }
    [[nodiscard]] bool is_wfc_handshake_available() const {
        return is_plugin_active("IdeamWaveFunctionCollapse") || is_plugin_active("IdeamWFC");
    }
    [[nodiscard]] bool is_quantum_darwinism_handshake_available() const {
        return is_plugin_active("IdeamQuantumDarwinism") || is_plugin_active("IdeamQD");
    }
    [[nodiscard]] bool is_design_handshake_available() const { return is_plugin_active("IdeamDesign"); }
    [[nodiscard]] bool is_characters_handshake_available() const { return is_plugin_active("IdeamCharacters"); }
    [[nodiscard]] bool is_games_handshake_available() const { return is_plugin_active("IdeamGames"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    // --- Shared Linguistics Service Accessors ---
    [[nodiscard]] godot::Ref<LanguageAssetResource> get_default_language_asset() const;
    [[nodiscard]] godot::Ref<SemanticPromptParser> get_default_prompt_parser() const;
    [[nodiscard]] godot::Ref<MetadataLinguisticsManager> get_metadata_manager() const;
    [[nodiscard]] godot::Ref<LinguisticObjectProfiler> get_object_profiler() const;

    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

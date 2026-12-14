#pragma once

/**
 * @file linguistics_inspector.h
 * @brief EditorInspectorPlugin for `IdeamLinguistics` resources (`SememeResource`,
 *        `SemanticTagSetResource`, `SemanticFrameResource`, `GrammarRuleResource`,
 *        `LexiconResource`, `LanguageAssetResource`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include "godot/editor/ideam_editor_inspector_plugin.h"
#include "godot/linguistics/lexicon_resource.h"
#include "godot/linguistics/semantic_prompt_parser.h"
#include "godot/linguistics/sememe_resource.h"

#include <godot_cpp/core/object_id.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector plugin injecting `IdeamUndoRedo` and interactive NLP/MRL telemetry panels.
 */
class IDEAM_NARRATIVE_AI_API LinguisticsInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(LinguisticsInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;
    godot::ObjectID test_result_label_id_;

    void _refresh_summary_panel();
    void _on_populate_builtin_vocab_pressed();
    void _on_test_input_submitted(const godot::String &p_text);

protected:
    static void _bind_methods();

public:
    LinguisticsInspector() = default;
    ~LinguisticsInspector() override = default;

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
    bool _parse_property(
        godot::Object *p_object,
        godot::Variant::Type p_type,
        const godot::String &p_name,
        godot::PropertyHint p_hint_type,
        const godot::String &p_hint_string,
        godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
        bool p_wide
    ) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

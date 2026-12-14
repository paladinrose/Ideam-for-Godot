#pragma once

/**
 * @file narratives_inspector.h
 * @brief `EditorInspectorPlugin` for `IdeamNarratives` resources, injecting `IdeamUndoRedo`
 *        and rendering live summary telemetry and `NarrativesComposer` navigation actions.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"
#include "godot/games/gameplay/gameplay_condition.h"
#include "godot/narratives/helpers/incident_condition.h"
#include "godot/narratives/helpers/narrative_condition.h"
#include "godot/narratives/helpers/plot_event.h"
#include "godot/narratives/helpers/relationship.h"
#include "godot/narratives/narreme.h"
#include "godot/narratives/narremes/character.h"
#include "godot/narratives/narremes/incident.h"
#include "godot/narratives/narremes/location.h"
#include "godot/narratives/narremes/narrative.h"
#include "godot/narratives/narremes/plot.h"
#include "godot/narratives/narremes/prop.h"

#include <godot_cpp/core/object_id.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector header plugin for `Narreme`, `Relationship`, `GameplayConditionBase`,
 *        `Incident_Condition`, and `Plot_Event` assets.
 */
class IDEAM_NARRATIVE_AI_API NarrativesInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(NarrativesInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

    void _refresh_summary_panel();

protected:
    static void _bind_methods();

public:
    NarrativesInspector() = default;
    ~NarrativesInspector() override = default;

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

    void _on_open_in_composer_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

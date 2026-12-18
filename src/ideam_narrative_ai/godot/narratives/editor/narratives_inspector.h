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
#include "godot/narratives/narrative_metadata_resource.h"
#include "godot/narratives/narremes/character.h"
#include "godot/narratives/narremes/incident.h"
#include "godot/narratives/narremes/location.h"
#include "godot/narratives/narremes/narrative.h"
#include "godot/narratives/narremes/plot.h"
#include "godot/narratives/narremes/prop.h"

#include <godot_cpp/classes/editor_property.hpp>
#include <godot_cpp/core/object_id.hpp>

namespace godot {
class Button;
class HBoxContainer;
class Label;
class LineEdit;
class OptionButton;
class VBoxContainer;
} // namespace godot

namespace ideam::godot_ext {

/**
 * @brief Custom `EditorProperty` for `Narreme.traits` and `Narreme.narrative_groups`,
 *        editing integer IDs via human-readable titles from `NarrativeMetadataResource`.
 */
class IDEAM_NARRATIVE_AI_API NarremeTagListEditorProperty : public godot::EditorProperty {
    GDCLASS(NarremeTagListEditorProperty, godot::EditorProperty)

private:
    bool is_groups_ = false;
    bool updating_  = false;

    godot::VBoxContainer *root_box_        = nullptr;
    godot::VBoxContainer *tags_box_        = nullptr;
    godot::HBoxContainer *picker_row_      = nullptr;
    godot::OptionButton *existing_dropdown_ = nullptr;
    godot::Button *add_existing_btn_       = nullptr;
    godot::HBoxContainer *create_row_      = nullptr;
    godot::LineEdit *new_title_edit_       = nullptr;
    godot::Button *create_btn_             = nullptr;
    godot::HBoxContainer *no_metadata_row_ = nullptr;
    godot::Label *no_metadata_label_       = nullptr;
    godot::Button *create_metadata_btn_    = nullptr;

    godot::ObjectID bound_narreme_id_;
    godot::Ref<NarrativeMetadataResource> bound_metadata_;

    void _build_ui();
    void _sync_signal_listeners(Narreme *p_narreme);
    void _disconnect_signal_listeners();
    [[nodiscard]] godot::PackedInt32Array _read_current_ids();
    void _commit_ids(const godot::PackedInt32Array &p_ids);

    void _on_add_existing_pressed();
    void _on_create_new_pressed();
    void _on_new_title_submitted(const godot::String &p_text);
    void _on_remove_id_pressed(int32_t p_id);
    void _on_create_metadata_pressed();
    void _on_source_changed();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    NarremeTagListEditorProperty() = default;
    ~NarremeTagListEditorProperty() override = default;

    void setup(bool p_is_groups);
    void _update_property() override;
};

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

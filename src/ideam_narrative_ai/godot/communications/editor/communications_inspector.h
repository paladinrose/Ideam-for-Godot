#pragma once

/**
 * @file communications_inspector.h
 * @brief `EditorInspectorPlugin` for `IdeamCommunications` resources and nodes.
 *
 * Provides Inspector previews for `CommunicationMediumResource` (live SNR &
 * noise tier calculator), `UtteranceResource` (TCU / phoneme mask / rate summary),
 * `DiscourseResource` (participant & turn state summary), and Transceiver/SpeechBox nodes,
 * while injecting the shared `IdeamUndoRedo` stack via `IdeamEditorInspectorPlugin`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include "godot/communications/transceiver_nodes.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

namespace ideam::godot_ext {

/**
 * @brief Editor-only Inspector header plugin for `IdeamCommunications` assets and nodes.
 */
class IDEAM_NARRATIVE_AI_API CommunicationsInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(CommunicationsInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    CommunicationsInspector() = default;
    ~CommunicationsInspector() override = default;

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
    ) override {
        (void)p_object;
        (void)p_type;
        (void)p_name;
        (void)p_hint_type;
        (void)p_hint_string;
        (void)p_usage_flags;
        (void)p_wide;
        return false;
    }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

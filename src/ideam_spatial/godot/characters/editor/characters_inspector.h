#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file characters_inspector.h
 * @brief EditorInspectorPlugin for `IdeamCharacters` (`BodyPlanResource`, `LoomisCharacter3DResource`,
 *        `CharacterGalleryBankResource`, `LoomisCharacterNode3D`, `CharacterApparelResource`,
 *        `DataOrientedCharacters`, and `CharacterWorkflowOrchestrator`) in `ideam_spatial`.
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Inspector header plugin surfacing `CharacterModeler` launch and tutorial help actions.
 */
class IDEAM_SPATIAL_API CharactersInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(CharactersInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    CharactersInspector() = default;
    ~CharactersInspector() override = default;

    void _on_open_in_character_modeler(const godot::Ref<godot::Resource> &p_resource);
    void _on_help_pressed(const godot::StringName &p_topic_id);

    godot::EditorUndoRedoManager *get_undo_redo() const override;

    bool _can_handle(godot::Object *p_object) const override;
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

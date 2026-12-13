#pragma once

/**
 * @file procedural_generator_inspector_base.h
 * @brief Shared base `EditorInspectorPlugin` for `IdeamProceduralGeneration`,
 *        `IdeamWaveFunctionCollapse`, and `IdeamQuantumDarwinism`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/resource.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor-only inspector base adding `ProceduralComposer` launch headers and rule summaries.
 */
class IDEAM_WORLDGEN_API ProceduralGeneratorInspectorBase : public IdeamEditorInspectorPlugin {
    GDCLASS(ProceduralGeneratorInspectorBase, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    ProceduralGeneratorInspectorBase()           = default;
    ~ProceduralGeneratorInspectorBase() override = default;

    /** @brief Opens `p_resource` inside `ProceduralComposer`. */
    void _on_open_in_procedural_composer(const godot::Ref<godot::Resource> &p_resource);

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

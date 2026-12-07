#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file design_inspector.h
 * @brief `IdeamEditorInspectorPlugin` for `IdeamDesign` resources and 3D nodes.
 *
 * Injects shared `IdeamUndoRedo` into inspected design resources, displays a domain
 * header strip stamped with `ideam_ui_selector` metadata, and offers "Open in DesignComposer"
 * and `?` Help routing without directly coupling to `IdeamDesignPlugin`.
 */

#include "export.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/design/blueprint_resource.h"
#include "godot/design/container_3d.h"
#include "godot/design/design_style_3d_resource.h"
#include "godot/design/form_scaffold_node_3d.h"
#include "godot/design/form_scaffold_resource.h"
#include "godot/design/metamorphic_container_3d.h"
#include "godot/design/parametric_assembly_resource.h"
#include "godot/design/proportion_ruler_resource.h"
#include "godot/design/socket_3d.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor inspector plugin surfacing IdeamDesign undo/redo injection and workspace shortcuts.
 */
class IDEAM_SPATIAL_API DesignInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(DesignInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    DesignInspector() = default;
    ~DesignInspector() override = default;

    void _on_open_in_design_composer(const godot::Ref<godot::Resource> &p_resource);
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

#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file surfaces_inspector.h
 * @brief `IdeamEditorInspectorPlugin` for `IdeamSurfaces` resources and `SurfaceMeshNode3D`.
 *
 * Injects `IdeamUndoRedo` into inspected `SurfacePatchResource` and `SurfaceNetworkResource`
 * assets, displays live LOD `0..3` quad/vertex/manifold telemetry, and provides "Open in Composer"
 * and `?` help buttons stamped with `ideam_ui_selector` metadata.
 *
 * @note Thread-safety: EditorInspectorPlugin callbacks run exclusively on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"
#include "godot/surfaces/cad_surface_resources.h"
#include "godot/surfaces/coons_patch_3d_resource.h"
#include "godot/surfaces/nurbs_patch_3d_resource.h"
#include "godot/surfaces/surface_mesh_node_3d.h"
#include "godot/surfaces/surface_network_resource.h"
#include "godot/surfaces/surface_patch_resource.h"

#include <godot_cpp/core/object_id.hpp>

namespace ideam::godot_ext {

/**
 * @brief Editor inspector plugin surfacing LOD budget telemetry and composer launch controls.
 */
class IDEAM_SPATIAL_API SurfacesInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(SurfacesInspector, IdeamEditorInspectorPlugin)

private:
    godot::ObjectID current_object_id_;
    godot::ObjectID summary_label_id_;

    void _refresh_summary_panel();

protected:
    static void _bind_methods();

public:
    SurfacesInspector() = default;
    ~SurfacesInspector() override = default;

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
    ) override;

    void _on_open_in_composer_pressed();
    void _on_help_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

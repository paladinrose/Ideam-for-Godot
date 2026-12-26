#ifdef TOOLS_ENABLED

#include "godot/mesh/editor/octahedral_impostor_atlas_inspector.h"

#include "godot/mesh/octahedral_impostor_atlas.h"
#include "godot/mesh/ui/octahedral_impostor_editor_control.h"

namespace ideam::godot_ext {

bool OctahedralImpostorAtlasInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<OctahedralImpostorAtlas>(p_object) != nullptr;
}

void OctahedralImpostorAtlasInspector::_parse_begin(godot::Object *p_object) {
    auto *atlas = godot::Object::cast_to<OctahedralImpostorAtlas>(p_object);
    if (!atlas) {
        return;
    }
    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    auto *ctrl = memnew(OctahedralImpostorEditorControl);
    ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 340.0f));
    ctrl->bind_domain_asset(godot::Ref<OctahedralImpostorAtlas>(atlas), get_tool_context());
    add_custom_control(ctrl);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

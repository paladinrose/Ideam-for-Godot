#ifdef TOOLS_ENABLED

#include "godot/geomorphology/editor/geomorphology_inspector.h"

#include "godot/geomorphology/geomorphology_terrain_resource.h"
#include "godot/geomorphology/ui/planetary_systems_modeler.h"
#include "godot/worldgen_undo_helper.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void GeomorphologyInspector::_bind_methods() {
    using namespace godot;
    ClassDB::bind_method(
        D_METHOD("_on_open_in_planetary_modeler", "resource"),
        &GeomorphologyInspector::_on_open_in_planetary_modeler
    );
}

void GeomorphologyInspector::_on_open_in_planetary_modeler(const godot::Ref<godot::Resource> &p_resource) {
    if (p_resource.is_valid()) {
        PlanetarySystemsModeler::open_planetary_resource(p_resource);
    }
}

godot::EditorUndoRedoManager *GeomorphologyInspector::get_undo_redo() const {
    return worldgen::detail::find_worldgen_editor_undo_redo();
}

bool GeomorphologyInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<GeomorphologyTerrainResource>(p_object) != nullptr ||
           godot::Object::cast_to<GeomorphologyTerrainNode3D>(p_object) != nullptr;
}

void GeomorphologyInspector::_parse_begin(godot::Object *p_object) {
    using namespace godot;

    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    Ref<GeomorphologyTerrainResource> terrain_res;
    if (auto *direct_res = Object::cast_to<GeomorphologyTerrainResource>(p_object)) {
        terrain_res = Ref<GeomorphologyTerrainResource>(direct_res);
    } else if (auto *terrain_node = Object::cast_to<GeomorphologyTerrainNode3D>(p_object)) {
        terrain_res = terrain_node->get_terrain_resource();
    }

    if (terrain_res.is_null()) {
        return;
    }

    auto *bar = memnew(HBoxContainer);
    bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);

    auto *lbl = memnew(Label);
    lbl->set_text("IdeamGeomorphology Terrain");
    lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    bar->add_child(lbl);

    auto *open_btn = memnew(Button);
    open_btn->set_text("Open in PlanetarySystemsModeler");
    open_btn->set_tooltip_text("Inspect geological map layers, boreholes, and erosion steps in PlanetarySystemsModeler.");
    open_btn->connect("pressed", Callable(this, "_on_open_in_planetary_modeler").bind(terrain_res));
    bar->add_child(open_btn);

    add_custom_control(bar);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

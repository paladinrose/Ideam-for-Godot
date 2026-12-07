#ifdef TOOLS_ENABLED

#include "godot/geometry/editor/geometry_editor_inspector_base.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/geometry/ideam_geometry_plugin.h"
#include "godot/geometry/ui/geometry_canvas_2d_base.h"
#include "godot/geometry/ui/geometry_composer.h"
#include "godot/geometry/ui/polygon_2d_control.h"
#include "godot/geometry/ui/sdf_grid_2d_canvas.h"
#include "godot/geometry/ui/tensor_field_2d_canvas.h"
#include "godot/geometry/ui/voronoi_2d_canvas.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void GeometryEditorInspectorBase::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_editor_root", "root"), &GeometryEditorInspectorBase::set_editor_root);
    ClassDB::bind_method(D_METHOD("get_editor_root"), &GeometryEditorInspectorBase::get_editor_root);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "editor_root", PROPERTY_HINT_NODE_TYPE, "Control"),
        "set_editor_root",
        "get_editor_root"
    );

    ClassDB::bind_method(
        D_METHOD("set_hide_managed_geometry_properties", "hide"),
        &GeometryEditorInspectorBase::set_hide_managed_geometry_properties
    );
    ClassDB::bind_method(
        D_METHOD("get_hide_managed_geometry_properties"),
        &GeometryEditorInspectorBase::get_hide_managed_geometry_properties
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "hide_managed_geometry_properties"),
        "set_hide_managed_geometry_properties",
        "get_hide_managed_geometry_properties"
    );

    ClassDB::bind_method(
        D_METHOD("set_embed_full_control_in_inspector", "embed"),
        &GeometryEditorInspectorBase::set_embed_full_control_in_inspector
    );
    ClassDB::bind_method(
        D_METHOD("get_embed_full_control_in_inspector"),
        &GeometryEditorInspectorBase::get_embed_full_control_in_inspector
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "embed_full_control_in_inspector"),
        "set_embed_full_control_in_inspector",
        "get_embed_full_control_in_inspector"
    );

    ClassDB::bind_method(
        D_METHOD("_on_open_in_geometry_composer", "resource"),
        &GeometryEditorInspectorBase::_on_open_in_geometry_composer
    );
}

void GeometryEditorInspectorBase::set_editor_root(godot::Control *p_root) {
    editor_root = p_root;
}

void GeometryEditorInspectorBase::set_hide_managed_geometry_properties(bool p_hide) {
    hide_managed_geometry_properties = p_hide;
}

void GeometryEditorInspectorBase::set_embed_full_control_in_inspector(bool p_embed) {
    embed_full_control_in_inspector = p_embed;
}

void GeometryEditorInspectorBase::_on_open_in_geometry_composer(const godot::Ref<godot::Resource> &p_resource) {
    if (p_resource.is_valid()) {
        GeometryComposer::open_geometry_resource(p_resource);
    }
}

godot::EditorUndoRedoManager *GeometryEditorInspectorBase::get_undo_redo() const {
    if (godot::EditorUndoRedoManager *base_ur = IdeamEditorInspectorPlugin::get_undo_redo()) {
        return base_ur;
    }
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)) {
        if (auto *svc_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr)) {
            return svc_ur;
        }
    }
    return IdeamGeometryPlugin::get_static_undo_redo();
}

bool GeometryEditorInspectorBase::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<GeometryResource>(p_object) != nullptr;
}

void GeometryEditorInspectorBase::_parse_begin(godot::Object *p_object) {
    if (!p_object) {
        return;
    }

    // 1. Inject IdeamUndoRedo into `p_object->get("undo_redo")` first.
    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    // 2. Thin Inspector Launcher Bar -> Opens the resource in Tier 2 `GeometryComposer`.
    godot::Resource *res = godot::Object::cast_to<godot::Resource>(p_object);
    if (res) {
        godot::Ref<godot::Resource> res_ref(res);
        godot::HBoxContainer *bar = memnew(godot::HBoxContainer);
        bar->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);

        godot::Label *lbl = memnew(godot::Label);
        lbl->set_text(res->get_class());
        lbl->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        bar->add_child(lbl);

        godot::Button *open_btn = memnew(godot::Button);
        open_btn->set_text("Open in GeometryComposer");
        open_btn->set_tooltip_text("Edit this resource in the full Tier 2 GeometryComposer workspace.");
        open_btn->connect("pressed", godot::Callable(this, "_on_open_in_geometry_composer").bind(res_ref));
        bar->add_child(open_btn);

        add_custom_control(bar);
    }

    // 3. Only mount the full Tier 1 control inline if explicitly enabled (or for non-Resource Nodes).
    if (embed_full_control_in_inspector || res == nullptr) {
        if (godot::Control *custom_ctrl = _create_inspector_control(p_object)) {
            add_custom_control(custom_ctrl);
        }
    }
}

bool GeometryEditorInspectorBase::_parse_property(
    godot::Object *p_object,
    godot::Variant::Type p_type,
    const godot::String &p_name,
    godot::PropertyHint p_hint_type,
    const godot::String &p_hint_string,
    godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
    bool p_wide
) {
    (void)p_type;
    (void)p_hint_type;
    (void)p_hint_string;
    (void)p_usage_flags;
    (void)p_wide;

    if (hide_managed_geometry_properties && _is_managed_property(p_object, p_name)) {
        return true;
    }
    return false;
}

// ============================================================================
// Polygon2DResourceInspector Implementation
// ============================================================================

bool Polygon2DResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<Polygon2DResource>(p_object) != nullptr;
}

godot::Control *Polygon2DResourceInspector::_create_inspector_control(godot::Object *p_object) {
    Polygon2DResource *poly = godot::Object::cast_to<Polygon2DResource>(p_object);
    if (!poly) return nullptr;

    Polygon2DControl *ctrl = memnew(Polygon2DControl);
    ctrl->set_polygon_resource(godot::Ref<Polygon2DResource>(poly));
    return ctrl;
}

bool Polygon2DResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    return p_name == "vertices" || p_name == "closed";
}

// ============================================================================
// VoronoiDiagram2DResourceInspector Implementation
// ============================================================================

bool VoronoiDiagram2DResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<VoronoiDiagram2DResource>(p_object) != nullptr;
}

godot::Control *VoronoiDiagram2DResourceInspector::_create_inspector_control(godot::Object *p_object) {
    VoronoiDiagram2DResource *vor = godot::Object::cast_to<VoronoiDiagram2DResource>(p_object);
    if (!vor) return nullptr;

    Voronoi2DControl *ctrl = memnew(Voronoi2DControl);
    ctrl->set_voronoi_resource(godot::Ref<VoronoiDiagram2DResource>(vor));
    return ctrl;
}

bool VoronoiDiagram2DResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    return p_name == "sites" || p_name == "clip_bounds";
}

// ============================================================================
// SDFGrid2DResourceInspector Implementation
// ============================================================================

bool SDFGrid2DResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<SDFGrid2DResource>(p_object) != nullptr;
}

godot::Control *SDFGrid2DResourceInspector::_create_inspector_control(godot::Object *p_object) {
    SDFGrid2DResource *sdf = godot::Object::cast_to<SDFGrid2DResource>(p_object);
    if (!sdf) return nullptr;

    SDFGrid2DControl *ctrl = memnew(SDFGrid2DControl);
    ctrl->set_sdf_grid_resource(godot::Ref<SDFGrid2DResource>(sdf));
    return ctrl;
}

bool SDFGrid2DResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    return p_name == "grid_values" || p_name == "resolution" || p_name == "iso_value";
}

// ============================================================================
// TensorField2DResourceInspector Implementation
// ============================================================================

bool TensorField2DResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<TensorField2DResource>(p_object) != nullptr;
}

godot::Control *TensorField2DResourceInspector::_create_inspector_control(godot::Object *p_object) {
    TensorField2DResource *tf = godot::Object::cast_to<TensorField2DResource>(p_object);
    if (!tf) return nullptr;

    TensorField2DControl *ctrl = memnew(TensorField2DControl);
    ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 220.0f));
    ctrl->set_geometry_resource(godot::Ref<TensorField2DResource>(tf));
    return ctrl;
}

bool TensorField2DResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    (void)p_name;
    return false;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

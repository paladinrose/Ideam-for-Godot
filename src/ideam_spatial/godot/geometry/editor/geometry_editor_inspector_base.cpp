#ifdef TOOLS_ENABLED

#include "godot/geometry/editor/geometry_editor_inspector_base.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/geometry/ideam_geometry_plugin.h"
#include "godot/geometry/ui/geometry_canvas_2d_base.h"
#include "godot/geometry/ui/geometry_composer.h"
#include "godot/geometry/ui/paged_vector_tile_atlas_editor_control.h"
#include "godot/geometry/ui/polygon_2d_control.h"
#include "godot/geometry/ui/sdf_field_editor_control.h"
#include "godot/geometry/ui/sdf_grid_2d_canvas.h"
#include "godot/geometry/ui/tensor_field_2d_canvas.h"
#include "godot/geometry/ui/vector_graphic_editor_control.h"
#include "godot/geometry/ui/voronoi_2d_canvas.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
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

// ============================================================================
// SDFFieldResourceInspector Implementation
// ============================================================================

SDFFieldResourceInspector::SDFFieldResourceInspector() {
    set_embed_full_control_in_inspector(true);
    set_hide_managed_geometry_properties(true);
}

bool SDFFieldResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<SDFFieldResource>(p_object) != nullptr;
}

godot::Control *SDFFieldResourceInspector::_create_inspector_control(godot::Object *p_object) {
    SDFFieldResource *field = godot::Object::cast_to<SDFFieldResource>(p_object);
    if (!field) return nullptr;

    SDFFieldEditorControl *ctrl = memnew(SDFFieldEditorControl);
    ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 320.0f));
    ctrl->set_sdf_field(godot::Ref<SDFFieldResource>(field));
    return ctrl;
}

bool SDFFieldResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    return p_name == "layers";
}

// ============================================================================
// SDFVolumeNode3DInspector Implementation
// ============================================================================

void SDFVolumeNode3DInspector::_bind_methods() {
    using namespace godot;
    ClassDB::bind_method(D_METHOD("_on_create_starter_field", "node_id"), &SDFVolumeNode3DInspector::_on_create_starter_field);
    ClassDB::bind_method(D_METHOD("_on_open_field_in_composer", "node_id"), &SDFVolumeNode3DInspector::_on_open_field_in_composer);
    ClassDB::bind_method(D_METHOD("_on_toggle_slice", "node_id"), &SDFVolumeNode3DInspector::_on_toggle_slice);
    ClassDB::bind_method(D_METHOD("_on_bake_mesh", "node_id"), &SDFVolumeNode3DInspector::_on_bake_mesh);
    ClassDB::bind_method(D_METHOD("_on_bake_collider", "node_id"), &SDFVolumeNode3DInspector::_on_bake_collider);
    ClassDB::bind_method(D_METHOD("_on_bake_impostor", "node_id"), &SDFVolumeNode3DInspector::_on_bake_impostor);
}

bool SDFVolumeNode3DInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<SDFVolumeNode3D>(p_object) != nullptr;
}

void SDFVolumeNode3DInspector::_parse_begin(godot::Object *p_object) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_object);
    if (!vol) return;
    const uint64_t nid = vol->get_instance_id();

    auto *box = memnew(godot::VBoxContainer);
    box->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);

    if (vol->get_sdf_field().is_null()) {
        auto *btn = memnew(godot::Button);
        btn->set_text("Create Starter SDF Field");
        btn->set_tooltip_text("Creates an SDFFieldResource with a starter Sphere layer and switches to Live SDF mode.");
        btn->connect("pressed", godot::Callable(this, "_on_create_starter_field").bind(nid));
        box->add_child(btn);
    } else {
        auto *row1 = memnew(godot::HBoxContainer);
        box->add_child(row1);
        auto *open_btn = memnew(godot::Button);
        open_btn->set_text("Edit in Composer");
        open_btn->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        open_btn->connect("pressed", godot::Callable(this, "_on_open_field_in_composer").bind(nid));
        row1->add_child(open_btn);

        auto *slice_btn = memnew(godot::Button);
        slice_btn->set_text(vol->is_slice_preview_enabled() ? "Hide Slice" : "Slice Plane");
        slice_btn->connect("pressed", godot::Callable(this, "_on_toggle_slice").bind(nid));
        row1->add_child(slice_btn);

        auto *row2 = memnew(godot::HBoxContainer);
        box->add_child(row2);
        auto *mesh_btn = memnew(godot::Button);
        mesh_btn->set_text("Bake Mesh");
        mesh_btn->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        mesh_btn->connect("pressed", godot::Callable(this, "_on_bake_mesh").bind(nid));
        row2->add_child(mesh_btn);

        auto *col_btn = memnew(godot::Button);
        col_btn->set_text("Bake Collider");
        col_btn->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        col_btn->connect("pressed", godot::Callable(this, "_on_bake_collider").bind(nid));
        row2->add_child(col_btn);

        auto *imp_btn = memnew(godot::Button);
        imp_btn->set_text("Bake Impostor");
        imp_btn->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        imp_btn->connect("pressed", godot::Callable(this, "_on_bake_impostor").bind(nid));
        row2->add_child(imp_btn);
    }

    add_custom_control(box);
}

void SDFVolumeNode3DInspector::_on_create_starter_field(uint64_t p_node_id) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(p_node_id));
    if (!vol) return;
    godot::Ref<SDFFieldResource> field;
    field.instantiate();
    field->add_primitive_layer(SDFFieldResource::LAYER_SPHERE);
    vol->set_sdf_field(field);
    vol->set_selected_layer_index(0);
    vol->transition_to_live_sdf();
    vol->notify_property_list_changed();
}

void SDFVolumeNode3DInspector::_on_open_field_in_composer(uint64_t p_node_id) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(p_node_id));
    if (vol && vol->get_sdf_field().is_valid()) {
        GeometryComposer::open_geometry_resource(vol->get_sdf_field());
    }
}

void SDFVolumeNode3DInspector::_on_toggle_slice(uint64_t p_node_id) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(p_node_id));
    if (vol) {
        vol->set_slice_preview_enabled(!vol->is_slice_preview_enabled());
    }
}

void SDFVolumeNode3DInspector::_on_bake_mesh(uint64_t p_node_id) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(p_node_id));
    if (vol) {
        (void)vol->bake_array_mesh(vol->get_bake_resolution());
        vol->transition_to_baked_mesh();
    }
}

void SDFVolumeNode3DInspector::_on_bake_collider(uint64_t p_node_id) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(p_node_id));
    if (vol) {
        vol->set_auto_sync_collider(true);
        (void)vol->bake_collision_shape(false, 16);
    }
}

void SDFVolumeNode3DInspector::_on_bake_impostor(uint64_t p_node_id) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(p_node_id));
    if (vol) {
        (void)vol->bake_impostor_atlas(8, 32, true);
        if (vol->get_impostor_atlas().is_valid()) {
            ToolRegistry::get_singleton().mark_external_resource_dirty(vol->get_impostor_atlas());
        }
    }
}

// ============================================================================
// VectorGraphicResourceInspector Implementation
// ============================================================================

VectorGraphicResourceInspector::VectorGraphicResourceInspector() {
    set_embed_full_control_in_inspector(true);
}

bool VectorGraphicResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<VectorGraphicResource>(p_object) != nullptr;
}

godot::Control *VectorGraphicResourceInspector::_create_inspector_control(godot::Object *p_object) {
    VectorGraphicResource *vg = godot::Object::cast_to<VectorGraphicResource>(p_object);
    if (!vg) return nullptr;

    VectorGraphicEditorControl *ctrl = memnew(VectorGraphicEditorControl);
    ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 340.0f));
    ctrl->set_graphic(godot::Ref<VectorGraphicResource>(vg));
    return ctrl;
}

bool VectorGraphicResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    (void)p_name;
    return false;
}

// ============================================================================
// PagedVectorTileCacheInspector Implementation
// ============================================================================

bool PagedVectorTileCacheInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<PagedVectorTileCache>(p_object) != nullptr;
}

void PagedVectorTileCacheInspector::_parse_begin(godot::Object *p_object) {
    auto *cache = godot::Object::cast_to<PagedVectorTileCache>(p_object);
    if (!cache) return;
    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    auto *ctrl = memnew(PagedVectorTileAtlasEditorControl);
    ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 290.0f));
    ctrl->bind_domain_asset(godot::Ref<PagedVectorTileCache>(cache), get_tool_context());
    add_custom_control(ctrl);
}

bool PagedVectorTileCacheInspector::_parse_property(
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
    if (p_object && godot::Object::cast_to<PagedVectorTileCache>(p_object) != nullptr && p_name == "tile_entries") {
        return true;
    }
    return false;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

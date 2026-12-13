#ifdef TOOLS_ENABLED

#include "godot/world_streaming/editor/world_streaming_inspector.h"

#include "godot/geomorphology/ui/planetary_systems_modeler.h"
#include "godot/world_streaming/data_oriented_world_streaming.h"
#include "godot/world_streaming/streaming_channel_schema.h"
#include "godot/world_streaming/world_streaming_node.h"
#include "godot/world_streaming/world_streaming_settings_resource.h"
#include "godot/worldgen_undo_helper.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void WorldStreamingInspector::_bind_methods() {
    using namespace godot;
    ClassDB::bind_method(
        D_METHOD("_on_open_in_planetary_modeler", "resource"),
        &WorldStreamingInspector::_on_open_in_planetary_modeler
    );
}

void WorldStreamingInspector::_on_open_in_planetary_modeler(const godot::Ref<godot::Resource> &p_resource) {
    if (p_resource.is_valid()) {
        PlanetarySystemsModeler::open_planetary_resource(p_resource);
    }
}

godot::EditorUndoRedoManager *WorldStreamingInspector::get_undo_redo() const {
    return worldgen::detail::find_worldgen_editor_undo_redo();
}

bool WorldStreamingInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<DataOrientedWorldStreaming>(p_object) != nullptr ||
           godot::Object::cast_to<WorldStreamingSettingsResource>(p_object) != nullptr ||
           godot::Object::cast_to<StreamingChannelSchema>(p_object) != nullptr ||
           godot::Object::cast_to<WorldStreamingNode>(p_object) != nullptr;
}

void WorldStreamingInspector::_parse_begin(godot::Object *p_object) {
    using namespace godot;

    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    Ref<Resource> target_res;
    if (auto *dod_res = Object::cast_to<DataOrientedWorldStreaming>(p_object)) {
        target_res = Ref<Resource>(dod_res);
    } else if (auto *node = Object::cast_to<WorldStreamingNode>(p_object)) {
        target_res = node->get_dod_streaming();
    } else if (auto *settings = Object::cast_to<WorldStreamingSettingsResource>(p_object)) {
        Ref<DataOrientedWorldStreaming> wrapper;
        wrapper.instantiate();
        wrapper->set_settings(Ref<WorldStreamingSettingsResource>(settings));
        target_res = wrapper;
    } else if (auto *schema = Object::cast_to<StreamingChannelSchema>(p_object)) {
        Ref<WorldStreamingSettingsResource> settings;
        settings.instantiate();
        TypedArray<StreamingChannelSchema> arr;
        arr.push_back(Ref<StreamingChannelSchema>(schema));
        settings->set_channels(arr);
        Ref<DataOrientedWorldStreaming> wrapper;
        wrapper.instantiate();
        wrapper->set_settings(settings);
        target_res = wrapper;
    }

    if (target_res.is_null()) {
        return;
    }

    auto *bar = memnew(HBoxContainer);
    bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);

    auto *lbl = memnew(Label);
    lbl->set_text("IdeamWorldStreaming Kernel");
    lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    bar->add_child(lbl);

    auto *open_btn = memnew(Button);
    open_btn->set_text("Open in PlanetarySystemsModeler");
    open_btn->set_tooltip_text("Inspect per-channel residency, tier bands, and virtual page pools in PlanetarySystemsModeler.");
    open_btn->connect("pressed", Callable(this, "_on_open_in_planetary_modeler").bind(target_res));
    bar->add_child(open_btn);

    add_custom_control(bar);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

#ifdef TOOLS_ENABLED

#include "godot/networking/editor/network_wire_schema_inspector.h"

#include "core/networking/networking_determinism.h"
#include "godot/networking/data_oriented_networking.h"
#include "godot/networking/network_wire_schema_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void NetworkWireSchemaInspector::_bind_methods() {
    godot::ClassDB::bind_method(
        godot::D_METHOD("_on_apply_preset_pressed", "preset_id"),
        &NetworkWireSchemaInspector::_on_apply_preset_pressed
    );
}

bool NetworkWireSchemaInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<NetworkWireSchemaResource>(p_object) != nullptr ||
           godot::Object::cast_to<DataOrientedNetworking>(p_object) != nullptr;
}

void NetworkWireSchemaInspector::_on_apply_preset_pressed(int p_preset_id) {
    if (current_object_id_.is_null()) {
        return;
    }
    godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_);
    NetworkWireSchemaResource *schema = godot::Object::cast_to<NetworkWireSchemaResource>(obj);
    if (!schema) {
        return;
    }

    godot::Ref<NetworkWireSchemaResource> preset;
    switch (p_preset_id) {
        case 0: preset = NetworkWireSchemaResource::create_transform_3d_schema(); break;
        case 1: preset = NetworkWireSchemaResource::create_transform_2d_schema(); break;
        case 2: preset = NetworkWireSchemaResource::create_rigidbody_state_schema(); break;
        case 3: preset = NetworkWireSchemaResource::create_character_state_schema(); break;
        case 4: preset = NetworkWireSchemaResource::create_deterministic_input_schema(); break;
        default: break;
    }
    if (preset.is_valid()) {
        schema->set_schema_name(preset->get_schema_name());
        schema->set_deterministic_channel(preset->get_deterministic_channel());
        schema->set_fields(preset->get_fields());
        schema->compile();
        schema->notify_property_list_changed();
    }
}

void NetworkWireSchemaInspector::_parse_begin(godot::Object *p_object) {
    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    if (!p_object) {
        return;
    }
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());

    godot::PanelContainer *panel = memnew(godot::PanelContainer);
    godot::Ref<godot::StyleBoxFlat> style;
    style.instantiate();
    style->set_bg_color(godot::Color(0.11f, 0.14f, 0.19f, 0.95f));
    style->set_border_width_all(1);
    style->set_border_color(godot::Color(0.24f, 0.45f, 0.68f, 0.9f));
    style->set_content_margin_all(8.0f);
    panel->add_theme_stylebox_override("panel", style);

    godot::VBoxContainer *vbox = memnew(godot::VBoxContainer);
    vbox->add_theme_constant_override("separation", 6);
    panel->add_child(vbox);

    if (NetworkWireSchemaResource *schema = godot::Object::cast_to<NetworkWireSchemaResource>(p_object)) {
        godot::Label *title = memnew(godot::Label);
        title->set_text("IdeamNetworking — Wire Schema & Bit Budget");
        vbox->add_child(title);

        godot::Label *layout = memnew(godot::Label);
        layout->set_text(schema->describe_wire_layout());
        layout->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
        vbox->add_child(layout);

        godot::HBoxContainer *btn_row = memnew(godot::HBoxContainer);
        btn_row->add_theme_constant_override("separation", 4);
        vbox->add_child(btn_row);

        const char *labels[5] = {"Transform3D", "Transform2D", "RigidBody", "Character", "Det. Input"};
        for (int i = 0; i < 5; ++i) {
            godot::Button *btn = memnew(godot::Button);
            btn->set_text(labels[i]);
            btn->connect("pressed", godot::Callable(this, "_on_apply_preset_pressed").bind(i));
            btn_row->add_child(btn);
        }
    } else if (DataOrientedNetworking *don = godot::Object::cast_to<DataOrientedNetworking>(p_object)) {
        godot::Label *title = memnew(godot::Label);
        title->set_text("IdeamNetworking — DOD Coordinator Overview");
        vbox->add_child(title);

        const core::DeterministicEnvironmentReportPOD det = core::networking::verify_deterministic_environment();
        godot::Label *summary = memnew(godot::Label);
        summary->set_text(
            don->describe_active_configuration() +
            godot::vformat("\nStrict IEEE Build: %s | Deterministic Ready: %s",
                           det.strict_ieee_macro ? "YES" : "NO",
                           det.deterministic_ready ? "YES" : "NO")
        );
        summary->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
        vbox->add_child(summary);
    }

    add_custom_control(panel);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

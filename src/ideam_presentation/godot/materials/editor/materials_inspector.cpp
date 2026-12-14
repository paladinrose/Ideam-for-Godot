#ifdef TOOLS_ENABLED

#include "godot/materials/editor/materials_inspector.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/materials/data_oriented_materials.h"
#include "godot/materials/material_effect_resource.h"
#include "godot/materials/material_fx.h"
#include "godot/materials/material_style_3d_resource.h"
#include "godot/materials/material_theme_resource.h"
#include "godot/materials/ui/materializer_workspace.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void MaterialsInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("_on_open_materializer_pressed"), &MaterialsInspector::_on_open_materializer_pressed);
    ClassDB::bind_method(D_METHOD("_on_evaluate_fx_pressed"), &MaterialsInspector::_on_evaluate_fx_pressed);
    ClassDB::bind_method(D_METHOD("_on_reset_fx_pressed"), &MaterialsInspector::_on_reset_fx_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &MaterialsInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *MaterialsInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool MaterialsInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<MaterialFX>(p_object) != nullptr ||
           godot::Object::cast_to<MaterialEffectResource>(p_object) != nullptr ||
           godot::Object::cast_to<MaterialStyle3DResource>(p_object) != nullptr ||
           godot::Object::cast_to<MaterialThemeResource>(p_object) != nullptr ||
           godot::Object::cast_to<DataOrientedMaterials>(p_object) != nullptr ||
           godot::Object::cast_to<godot::Material>(p_object) != nullptr;
}

void MaterialsInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) {
        return;
    }

    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());
    summary_label_id_  = godot::ObjectID();

    tool_ui::InspectorHeaderSpec spec;
    spec.title                = "IdeamMaterials";
    spec.header_selector      = "materials.inspector.header";
    spec.open_button_text     = "Open Materializer";
    spec.open_button_tooltip  = "Open the Materializer Workspace";
    spec.open_button_selector = "materials.inspector.open_workspace";
    spec.on_open_pressed      = godot::Callable(this, "_on_open_materializer_pressed");
    spec.help_tooltip         = "Open IdeamTutorials help for IdeamMaterials";
    spec.help_button_selector = "materials.inspector.help";
    spec.on_help_pressed      = godot::Callable(this, "_on_help_pressed");
    tool_ui::add_inspector_header_bar(this, spec);

    godot::VBoxContainer *sec = tool_ui::create_inspector_section(nullptr, "", "materials.inspector.summary");
    auto *lbl = memnew(godot::Label);
    lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);

    if (auto *fx = godot::Object::cast_to<MaterialFX>(p_object)) {
        lbl->set_text(godot::vformat(
            "MaterialFX — %d effect(s) | Instance Uniforms: %s",
            fx->get_effects().size(),
            fx->get_use_instance_shader_parameters() ? "Yes" : "No"
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Evaluate & Apply FX",
            "Sample all MaterialEffectResource tracks and flush dirty channels",
            godot::Callable(this, "_on_evaluate_fx_pressed"),
            "materials.inspector.evaluate_fx"
        );
        tool_ui::add_inspector_action_button(
            this,
            "Reset FX to Default",
            "Reset all effect tracks to their default progress and apply",
            godot::Callable(this, "_on_reset_fx_pressed"),
            "materials.inspector.reset_fx"
        );
        return;
    }

    if (auto *fx_res = godot::Object::cast_to<MaterialEffectResource>(p_object)) {
        lbl->set_text(godot::vformat(
            "Effect '%s' | Floats: %d | Colors: %d | Bools: %d | Textures: %d",
            godot::String(fx_res->get_effect_name()),
            fx_res->get_float_targets().size(),
            fx_res->get_color_targets().size(),
            fx_res->get_bool_targets().size(),
            fx_res->get_texture_targets().size()
        ));
    } else if (auto *style = godot::Object::cast_to<MaterialStyle3DResource>(p_object)) {
        lbl->set_text(godot::vformat(
            "MaterialStyle3D — Role: %d | Layer: %d | Priority: %d",
            style->get_semantic_role_id(),
            style->get_cascade_layer(),
            style->get_priority()
        ));
    } else if (auto *theme = godot::Object::cast_to<MaterialThemeResource>(p_object)) {
        lbl->set_text(godot::vformat(
            "MaterialTheme '%s' — Cascade Rules: %d | Palette Colors: %d",
            theme->get_theme_name(),
            theme->get_cascade_rules().size(),
            theme->get_palette_colors().size()
        ));
    } else if (auto *dom = godot::Object::cast_to<DataOrientedMaterials>(p_object)) {
        lbl->set_text(godot::vformat(
            "DataOrientedMaterials — Registered FX: %d",
            dom->get_registered_fx_count()
        ));
    } else {
        lbl->set_text("Godot Material — Managed by IdeamMaterials");
    }

    sec->add_child(lbl);
    summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
    add_custom_control(sec);
}

void MaterialsInspector::_on_open_materializer_pressed() {
    MaterializerWorkspace *ws = MaterializerWorkspace::get_or_create_shared_workspace();
    if (ws && current_object_id_.is_valid()) {
        if (auto *res = godot::Object::cast_to<godot::Resource>(godot::ObjectDB::get_instance(current_object_id_))) {
            ws->open_asset(godot::Ref<godot::Resource>(res), "Materials");
        }
    }
}

void MaterialsInspector::_on_evaluate_fx_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *fx = godot::Object::cast_to<MaterialFX>(godot::ObjectDB::get_instance(current_object_id_));
    if (!fx) return;
    const int32_t writes = fx->evaluate_and_apply();
    if (summary_label_id_.is_valid()) {
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("Evaluated MaterialFX — %d channel(s) updated.", writes));
        }
    }
}

void MaterialsInspector::_on_reset_fx_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *fx = godot::Object::cast_to<MaterialFX>(godot::ObjectDB::get_instance(current_object_id_));
    if (!fx) return;
    fx->reset_all_to_default();
    if (summary_label_id_.is_valid()) {
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Reset all MaterialFX tracks to default values.");
        }
    }
}

void MaterialsInspector::_on_help_pressed() {
    ToolRegistry::get_singleton().dispatch_help_request(
        godot::StringName("IdeamMaterials"),
        "materials.inspector",
        godot::Dictionary()
    );
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

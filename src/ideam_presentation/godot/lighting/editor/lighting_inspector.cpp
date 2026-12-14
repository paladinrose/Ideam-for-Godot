#ifdef TOOLS_ENABLED

#include "godot/lighting/editor/lighting_inspector.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/lighting/data_oriented_lighting.h"
#include "godot/lighting/light_flicker_profile_resource.h"
#include "godot/lighting/light_probe_grid_3d.h"
#include "godot/lighting/light_source_3d.h"
#include "godot/lighting/lightmap_swapper.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/lightmap_gi.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void LightingInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("_on_toggle_lit_pressed"), &LightingInspector::_on_toggle_lit_pressed);
    ClassDB::bind_method(D_METHOD("_on_gather_materials_pressed"), &LightingInspector::_on_gather_materials_pressed);
    ClassDB::bind_method(D_METHOD("_on_cycle_lightmap_state_pressed"), &LightingInspector::_on_cycle_lightmap_state_pressed);
    ClassDB::bind_method(D_METHOD("_on_rebake_probes_pressed"), &LightingInspector::_on_rebake_probes_pressed);
    ClassDB::bind_method(D_METHOD("_on_step_coordinator_pressed"), &LightingInspector::_on_step_coordinator_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &LightingInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *LightingInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool LightingInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<LightSource3D>(p_object) != nullptr ||
           godot::Object::cast_to<LightFlickerProfileResource>(p_object) != nullptr ||
           godot::Object::cast_to<LightmapSwapper>(p_object) != nullptr ||
           godot::Object::cast_to<LightProbeGrid3D>(p_object) != nullptr ||
           godot::Object::cast_to<DataOrientedLighting>(p_object) != nullptr ||
           godot::Object::cast_to<godot::Light3D>(p_object) != nullptr ||
           godot::Object::cast_to<godot::LightmapGI>(p_object) != nullptr;
}

void LightingInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) {
        return;
    }

    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());
    summary_label_id_  = godot::ObjectID();

    tool_ui::InspectorHeaderSpec spec;
    spec.title                = "IdeamLighting";
    spec.header_selector      = "lighting.inspector.header";
    spec.help_tooltip         = "Open IdeamTutorials help for IdeamLighting";
    spec.help_button_selector = "lighting.inspector.help";
    spec.on_help_pressed      = godot::Callable(this, "_on_help_pressed");
    tool_ui::add_inspector_header_bar(this, spec);

    godot::VBoxContainer *sec = tool_ui::create_inspector_section(nullptr, "", "lighting.inspector.summary");
    auto *lbl = memnew(godot::Label);
    lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);

    if (auto *src = godot::Object::cast_to<LightSource3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "LightSource3D — %s | Lights: %d | Materials: %d | Energy: %.2f",
            src->get_is_lit() ? "Lit" : "Unlit",
            src->get_bound_light_count(),
            src->get_bound_material_count(),
            src->get_energy()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Toggle Lit State",
            "Toggle LightSource3D lit/unlit state and synchronize emissive materials",
            godot::Callable(this, "_on_toggle_lit_pressed"),
            "lighting.inspector.toggle_lit"
        );
        tool_ui::add_inspector_action_button(
            this,
            "Gather Source Materials",
            "Resolve source_mesh_paths and deduplicate unique emissive materials",
            godot::Callable(this, "_on_gather_materials_pressed"),
            "lighting.inspector.gather_materials"
        );
        return;
    }

    if (auto *sw = godot::Object::cast_to<LightmapSwapper>(p_object)) {
        const int32_t cnt = sw->get_state_count();
        lbl->set_text(godot::vformat(
            "LightmapSwapper — Active State: %d / %d (%s)",
            sw->get_active_state_index(),
            cnt,
            sw->get_state_name(sw->get_active_state_index())
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Cycle Next Lightmap State",
            "Advance to the next LightmapGIData state immediately",
            godot::Callable(this, "_on_cycle_lightmap_state_pressed"),
            "lighting.inspector.cycle_state"
        );
        return;
    }

    if (auto *grid = godot::Object::cast_to<LightProbeGrid3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "LightProbeGrid3D — Probes: %d | Radius: %.1fm",
            grid->get_probe_count(),
            grid->get_probe_radius()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Rebuild & Rebake SH Probes",
            "Rebuild 3D probe lattice and project active DataOrientedLighting emitters",
            godot::Callable(this, "_on_rebake_probes_pressed"),
            "lighting.inspector.rebake_probes"
        );
        return;
    }

    if (auto *dol = godot::Object::cast_to<DataOrientedLighting>(p_object)) {
        const godot::Dictionary tel = dol->get_telemetry();
        lbl->set_text(godot::vformat(
            "DataOrientedLighting — Registered: %d | Visible: %d | Shadows: %d / %d",
            dol->get_registered_light_count(),
            static_cast<int32_t>(tel.get("visible_light_count", 0)),
            static_cast<int32_t>(tel.get("shadow_caster_count", 0)),
            dol->get_max_shadow_casters()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Step DOD Lighting Batch",
            "Evaluate light budgets, shadow allocations, and refresh telemetry",
            godot::Callable(this, "_on_step_coordinator_pressed"),
            "lighting.inspector.step_batch"
        );
        return;
    }

    if (auto *prof = godot::Object::cast_to<LightFlickerProfileResource>(p_object)) {
        lbl->set_text(godot::vformat(
            "LightFlickerProfile — Pattern: %d | Energy: [%.2f, %.2f]",
            prof->get_pattern(),
            prof->get_energy_min(),
            prof->get_energy_max()
        ));
    } else if (godot::Object::cast_to<godot::LightmapGI>(p_object)) {
        lbl->set_text("Godot LightmapGI — Pair with LightmapSwapper for multi-state switching.");
    } else {
        lbl->set_text("Godot Light3D — Register with DataOrientedLighting or LightSource3D for DOD budgeting.");
    }

    sec->add_child(lbl);
    summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
    add_custom_control(sec);
}

void LightingInspector::_on_toggle_lit_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *src = godot::Object::cast_to<LightSource3D>(godot::ObjectDB::get_instance(current_object_id_));
    if (!src) return;
    const bool next_lit = !src->get_is_lit();
    if (godot::EditorUndoRedoManager *ur = get_undo_redo()) {
        ur->create_action("Toggle LightSource3D Lit");
        ur->add_do_method(src, "set_is_lit", next_lit);
        ur->add_undo_method(src, "set_is_lit", !next_lit);
        ur->commit_action();
    } else {
        src->set_is_lit(next_lit);
    }
    if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
        lbl->set_text(godot::vformat("LightSource3D — %s", src->get_is_lit() ? "Lit" : "Unlit"));
    }
}

void LightingInspector::_on_gather_materials_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *src = godot::Object::cast_to<LightSource3D>(godot::ObjectDB::get_instance(current_object_id_));
    if (!src) return;
    src->gather_source_materials();
    src->apply_state();
    if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
        lbl->set_text(godot::vformat(
            "Gathered %d material(s) across %d light(s).",
            src->get_bound_material_count(),
            src->get_bound_light_count()
        ));
    }
}

void LightingInspector::_on_cycle_lightmap_state_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *sw = godot::Object::cast_to<LightmapSwapper>(godot::ObjectDB::get_instance(current_object_id_));
    if (!sw) return;
    const int32_t cnt = sw->get_state_count();
    if (cnt <= 0) return;
    const int32_t prev = sw->get_active_state_index();
    const int32_t next = (prev + 1) % cnt;
    if (godot::EditorUndoRedoManager *ur = get_undo_redo()) {
        ur->create_action("Cycle LightmapSwapper State");
        ur->add_do_method(sw, "set_active_state", next);
        ur->add_undo_method(sw, "set_active_state", prev);
        ur->commit_action();
    } else {
        sw->set_active_state(next);
    }
    if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
        lbl->set_text(godot::vformat(
            "LightmapSwapper — Active State: %d / %d (%s)",
            sw->get_active_state_index(),
            cnt,
            sw->get_state_name(sw->get_active_state_index())
        ));
    }
}

void LightingInspector::_on_rebake_probes_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *grid = godot::Object::cast_to<LightProbeGrid3D>(godot::ObjectDB::get_instance(current_object_id_));
    if (!grid) return;
    grid->rebuild_grid();
    if (DataOrientedLighting *coord = DataOrientedLighting::get_active_coordinator()) {
        grid->bake_from_lighting_coordinator(coord);
    }
    if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
        lbl->set_text(godot::vformat("Rebaked %d L2 SH probe(s).", grid->get_probe_count()));
    }
}

void LightingInspector::_on_step_coordinator_pressed() {
    if (!current_object_id_.is_valid()) return;
    auto *dol = godot::Object::cast_to<DataOrientedLighting>(godot::ObjectDB::get_instance(current_object_id_));
    if (!dol) return;
    const int32_t writes = dol->step_batch(0.016f);
    const godot::Dictionary tel = dol->get_telemetry();
    if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
        lbl->set_text(godot::vformat(
            "Stepped — Visible: %d | Shadows: %d | Dirty writes: %d",
            static_cast<int32_t>(tel.get("visible_light_count", 0)),
            static_cast<int32_t>(tel.get("shadow_caster_count", 0)),
            writes
        ));
    }
}

void LightingInspector::_on_help_pressed() {
    ToolRegistry::get_singleton().dispatch_help_request(
        godot::StringName("IdeamLighting"),
        "lighting.inspector",
        godot::Dictionary()
    );
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

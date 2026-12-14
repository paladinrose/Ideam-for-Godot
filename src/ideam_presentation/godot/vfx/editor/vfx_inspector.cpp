#ifdef TOOLS_ENABLED

#include "godot/vfx/editor/vfx_inspector.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"
#include "godot/vfx/data_oriented_vfx.h"
#include "godot/vfx/vfx_field_volume_3d.h"
#include "godot/vfx/vfx_particle_emitter_3d.h"
#include "godot/vfx/vfx_particle_profile_resource.h"
#include "godot/vfx/vfx_trail_ribbon_3d.h"

#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/gpu_particles3d.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void VfxInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("_on_trigger_burst_pressed"), &VfxInspector::_on_trigger_burst_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_particles_pressed"), &VfxInspector::_on_clear_particles_pressed);
    ClassDB::bind_method(D_METHOD("_on_fire_preset_pressed"), &VfxInspector::_on_fire_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_smoke_preset_pressed"), &VfxInspector::_on_smoke_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_vortex_preset_pressed"), &VfxInspector::_on_vortex_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_rebuild_field_pressed"), &VfxInspector::_on_rebuild_field_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_trail_pressed"), &VfxInspector::_on_clear_trail_pressed);
    ClassDB::bind_method(D_METHOD("_on_step_coordinator_pressed"), &VfxInspector::_on_step_coordinator_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &VfxInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *VfxInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool VfxInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<VfxParticleEmitter3D>(p_object) != nullptr ||
           godot::Object::cast_to<VfxParticleProfileResource>(p_object) != nullptr ||
           godot::Object::cast_to<VfxFieldVolume3D>(p_object) != nullptr ||
           godot::Object::cast_to<VfxTrailRibbon3D>(p_object) != nullptr ||
           godot::Object::cast_to<DataOrientedVFX>(p_object) != nullptr ||
           godot::Object::cast_to<godot::GPUParticles3D>(p_object) != nullptr ||
           godot::Object::cast_to<godot::CPUParticles3D>(p_object) != nullptr;
}

void VfxInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) {
        return;
    }

    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());
    summary_label_id_  = godot::ObjectID();

    tool_ui::InspectorHeaderSpec spec;
    spec.title                = "IdeamVFX";
    spec.header_selector      = "vfx.inspector.header";
    spec.help_tooltip         = "Open IdeamTutorials help for IdeamVFX";
    spec.help_button_selector = "vfx.inspector.help";
    spec.on_help_pressed      = godot::Callable(this, "_on_help_pressed");
    tool_ui::add_inspector_header_bar(this, spec);

    godot::VBoxContainer *sec = tool_ui::create_inspector_section(nullptr, "", "vfx.inspector.summary");
    auto *lbl = memnew(godot::Label);
    lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);

    if (auto *em = godot::Object::cast_to<VfxParticleEmitter3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "VfxParticleEmitter3D — Active: %d / %d | Ratio: %.2f",
            em->get_active_particle_count(),
            em->get_max_particles(),
            em->get_amount_ratio()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(this, "Trigger Burst", "Spawn a particle burst immediately", godot::Callable(this, "_on_trigger_burst_pressed"), "vfx.inspector.burst");
        tool_ui::add_inspector_action_button(this, "Clear Particles", "Clear all active particles", godot::Callable(this, "_on_clear_particles_pressed"), "vfx.inspector.clear");
        tool_ui::add_inspector_action_button(this, "Assign Fire Sparks Preset", "Apply Fire Sparks profile preset", godot::Callable(this, "_on_fire_preset_pressed"), "vfx.inspector.preset_fire");
        tool_ui::add_inspector_action_button(this, "Assign Smoke Plume Preset", "Apply Smoke Plume profile preset", godot::Callable(this, "_on_smoke_preset_pressed"), "vfx.inspector.preset_smoke");
        tool_ui::add_inspector_action_button(this, "Assign Magic Vortex Preset", "Apply Magic Vortex profile preset", godot::Callable(this, "_on_vortex_preset_pressed"), "vfx.inspector.preset_vortex");
        return;
    }

    if (auto *prof = godot::Object::cast_to<VfxParticleProfileResource>(p_object)) {
        lbl->set_text(godot::vformat(
            "VfxParticleProfileResource — Rate: %.1f/s | Burst: %d | Life: %.2fs",
            prof->get_spawn_rate(),
            prof->get_burst_count(),
            prof->get_base_lifetime()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);
        return;
    }

    if (auto *fv = godot::Object::cast_to<VfxFieldVolume3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "VfxFieldVolume3D — Kind: %d | Voxels: %d | Amp: %.2f",
            fv->get_field_kind(),
            fv->get_voxel_count(),
            fv->get_curl_amplitude()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(this, "Rebuild 3D Field Now", "Regenerate curl/vortex velocity grid immediately", godot::Callable(this, "_on_rebuild_field_pressed"), "vfx.inspector.rebuild_field");
        return;
    }

    if (auto *tr = godot::Object::cast_to<VfxTrailRibbon3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "VfxTrailRibbon3D — Steps: %d | Emitted Verts: %d",
            tr->get_history_steps(),
            tr->get_emitted_vertex_count()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(this, "Clear Trail History", "Clear ribbon trail history and mesh surface", godot::Callable(this, "_on_clear_trail_pressed"), "vfx.inspector.clear_trail");
        return;
    }

    if (auto *dv = godot::Object::cast_to<DataOrientedVFX>(p_object)) {
        const godot::Dictionary tel = dv->get_telemetry();
        lbl->set_text(godot::vformat(
            "DataOrientedVFX — Emitters: %d | Particles: %d | Fields: %d | Streamed Cells: %d",
            static_cast<int32_t>(tel.get("registered_emitters", 0)),
            static_cast<int32_t>(tel.get("active_particles", 0)),
            static_cast<int32_t>(tel.get("registered_fields", 0)),
            static_cast<int32_t>(tel.get("streamed_vfx_cells", 0))
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(this, "Step VFX Batch", "Advance fields, particle pools, and trail ribbons by 16ms", godot::Callable(this, "_on_step_coordinator_pressed"), "vfx.inspector.step_batch");
        return;
    }

    if (auto *gp = godot::Object::cast_to<godot::GPUParticles3D>(p_object)) {
        lbl->set_text(godot::vformat("GPUParticles3D — Amount: %d | Ratio: %.2f", gp->get_amount(), gp->get_amount_ratio()));
        sec->add_child(lbl);
        add_custom_control(sec);
        return;
    }

    if (auto *cp = godot::Object::cast_to<godot::CPUParticles3D>(p_object)) {
        lbl->set_text(godot::vformat("CPUParticles3D — Amount: %d | Emitting: %s", cp->get_amount(), cp->is_emitting() ? "Yes" : "No"));
        sec->add_child(lbl);
        add_custom_control(sec);
    }
}

void VfxInspector::_on_trigger_burst_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        const int32_t spawned = em->trigger_burst(-1);
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("Spawned %d particle(s) — Active: %d", spawned, em->get_active_particle_count()));
        }
    }
}

void VfxInspector::_on_clear_particles_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        em->clear_particles();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Cleared active particles.");
        }
    }
}

void VfxInspector::_on_fire_preset_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        em->set_profile(VfxParticleProfileResource::create_fire_sparks_preset());
        em->notify_property_list_changed();
    }
}

void VfxInspector::_on_smoke_preset_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        em->set_profile(VfxParticleProfileResource::create_smoke_plume_preset());
        em->notify_property_list_changed();
    }
}

void VfxInspector::_on_vortex_preset_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<VfxParticleEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        em->set_profile(VfxParticleProfileResource::create_magic_vortex_preset());
        em->notify_property_list_changed();
    }
}

void VfxInspector::_on_rebuild_field_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *fv = godot::Object::cast_to<VfxFieldVolume3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        fv->rebuild_field(0.016f);
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("Rebuilt %d 3D field voxel(s).", fv->get_voxel_count()));
        }
    }
}

void VfxInspector::_on_clear_trail_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *tr = godot::Object::cast_to<VfxTrailRibbon3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        tr->clear_trail();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Cleared trail ribbon history.");
        }
    }
}

void VfxInspector::_on_step_coordinator_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *dv = godot::Object::cast_to<DataOrientedVFX>(godot::ObjectDB::get_instance(current_object_id_))) {
        const int32_t total = dv->step_batch(0.016f);
        const godot::Dictionary tel = dv->get_telemetry();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat(
                "Stepped — Particles: %d | Ribbon Verts: %d | Total: %d",
                static_cast<int32_t>(tel.get("active_particles", 0)),
                static_cast<int32_t>(tel.get("emitted_ribbon_vertices", 0)),
                total
            ));
        }
    }
}

void VfxInspector::_on_help_pressed() {
    ToolRegistry::get_singleton().dispatch_help_request(
        godot::StringName("IdeamVFX"),
        "vfx.inspector",
        godot::Dictionary()
    );
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

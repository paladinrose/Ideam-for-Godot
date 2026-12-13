#ifdef TOOLS_ENABLED

#include "godot/quantum_darwinism/ideam_quantum_darwinism_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/procedural_generation/ui/procedural_composer.h"
#include "godot/quantum_darwinism/quantum_darwinism_task_registration.h"
#include "godot/quantum_darwinism/ui/pointer_state_horizon_visualizer.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/worldgen_undo_helper.h"

#include <godot_cpp/core/class_db.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamQuantumDarwinismPlugin *IdeamQuantumDarwinismPlugin::singleton = nullptr;

void IdeamQuantumDarwinismPlugin::_bind_methods() {
    godot::ClassDB::bind_method(
        godot::D_METHOD("get_plugin_domain_name"),
        &IdeamQuantumDarwinismPlugin::get_plugin_domain_name
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_procedural_generation_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_procedural_generation_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_wfc_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_wfc_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_linguistics_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_linguistics_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_tiles_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_tiles_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_minds_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_minds_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_narratives_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_narratives_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_games_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_games_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_tasks_handshake_available"),
        &IdeamQuantumDarwinismPlugin::is_tasks_handshake_available
    );

    godot::ClassDB::bind_static_method(
        "IdeamQuantumDarwinismPlugin",
        godot::D_METHOD("undo_redo"),
        &IdeamQuantumDarwinismPlugin::get_static_undo_redo
    );
    godot::ClassDB::bind_static_method(
        "IdeamQuantumDarwinismPlugin",
        godot::D_METHOD("create_undo_redo_wrapper"),
        &IdeamQuantumDarwinismPlugin::create_undo_redo_wrapper
    );
}

IdeamQuantumDarwinismPlugin::IdeamQuantumDarwinismPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamQuantumDarwinismPlugin::~IdeamQuantumDarwinismPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamQuantumDarwinismPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamQuantumDarwinism", true);
    set_plugin_active("IdeamQD", true);
    register_to_ecosystem("WizardSettings", "IdeamQuantumDarwinism", godot::String(QD_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamQuantumDarwinism", godot::String(QUANTUM_DARWINISM_TASK_MANIFEST_PATH));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(worldgen::detail::WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamQuantumDarwinism");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamQuantumDarwinism"), true);
    }

    qd_inspector_.instantiate();
    qd_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(qd_inspector_);

    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ProceduralComposer::WORKSPACE_ID);

    auto make_visualizer = [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
        if (p_asset.is_null()) return nullptr;
        auto *ctrl = memnew(PointerStateHorizonVisualizer);
        ctrl->bind_domain_asset(p_asset, p_ctx);
        return ctrl;
    };
    auto rebind_visualizer = [](godot::Control *p_ctrl, const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
        if (auto *vis = godot::Object::cast_to<PointerStateHorizonVisualizer>(p_ctrl)) {
            vis->bind_domain_asset(p_asset, p_ctx);
        }
    };

    godot::PackedStringArray qd_tags;
    qd_tags.append("quantum_darwinism");
    qd_tags.append("procgen");
    qd_tags.append("wavefront");
    qd_tags.append("pointer_state");

    reg.register_control({
        ws_id, "QuantumDarwinismGeneratorResource", "Quantum Darwinism", "QD Generator", UPDATE_EXPLICIT_TRIGGER,
        make_visualizer, rebind_visualizer, qd_tags, godot::StringName("PointerStateHorizonVisualizer"), {}
    });

    reg.register_control({
        ws_id, "QuantumDarwinismStabilizerResource", "Quantum Darwinism", "QD Stabilizer", UPDATE_EXPLICIT_TRIGGER,
        make_visualizer, rebind_visualizer, qd_tags, godot::StringName("PointerStateHorizonVisualizer"), {}
    });

    auto add_desc = [&](const char *p_id, ToolTier p_tier, const char *p_name, const char *p_desc,
                        std::initializer_list<const char *> p_classes, std::initializer_list<const char *> p_tags) {
        godot::Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(godot::StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id("IdeamQuantumDarwinism");
        d->set_display_name(p_name);
        d->set_description(p_desc);
        godot::PackedStringArray cls;
        for (const char *c : p_classes) cls.append(c);
        d->set_handled_classes(cls);
        godot::PackedStringArray tgs;
        for (const char *t : p_tags) tgs.append(t);
        d->set_semantic_tags(tgs);
        d->set_help_topic_id(godot::StringName(p_id));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "PointerStateHorizonVisualizer",
        TOOL_TIER_DOMAIN,
        "Pointer-State & Wavefront Visualizer",
        "Interactive DomainTool for configuring Godot-canvas Quantum Darwinism channels, cross-channel couplings, outward wavefront stepping, spontaneous nucleation, and conflict horizons.",
        {"QuantumDarwinismGeneratorResource", "QuantumDarwinismStabilizerResource"},
        {"quantum_darwinism", "procgen", "pointer_state", "wavefront", "horizon"}
    );

    add_desc(
        "QuantumDarwinismGenerator",
        TOOL_TIER_DOMAIN,
        "Quantum Darwinism Generator",
        "Standalone outward multi-channel procedural generator over Godot SceneTrees, ClassDB reflection, groups, semes, and arbitrary graphs.",
        {"QuantumDarwinismGeneratorResource", "QuantumDarwinismGeneratorNode", "QuantumDarwinismChannelSpec", "QuantumDarwinismCouplingRule"},
        {"quantum_darwinism", "procgen", "generator", "channels", "coupling"}
    );

    add_desc(
        "QuantumDarwinismInspector",
        TOOL_TIER_DOMAIN,
        "Quantum Darwinism Inspector",
        "Inspector telemetry, IdeamUndoRedo injection, and ProceduralComposer integration for Quantum Darwinism resources and nodes.",
        {"QuantumDarwinismGeneratorResource", "QuantumDarwinismStabilizerResource", "QuantumDarwinismChannelSpec", "QuantumDarwinismCouplingRule"},
        {"quantum_darwinism", "inspector", "undo_redo"}
    );
}

void IdeamQuantumDarwinismPlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ProceduralComposer::WORKSPACE_ID);
    reg.unregister_class(ws_id, "QuantumDarwinismGeneratorResource");
    reg.unregister_class(ws_id, "QuantumDarwinismStabilizerResource");
    reg.unregister_plugin_tools("IdeamQuantumDarwinism");
    reg.unregister_provider_services(godot::StringName("IdeamQuantumDarwinism"));

    if (qd_inspector_.is_valid()) {
        remove_inspector_plugin(qd_inspector_);
        qd_inspector_.unref();
    }
    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamQuantumDarwinism"), false);
    }
    set_plugin_active("IdeamQuantumDarwinism", false);
    set_plugin_active("IdeamQD", false);
    IdeamEditorPlugin::_exit_tree();
}

godot::EditorUndoRedoManager *IdeamQuantumDarwinismPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return worldgen::detail::find_worldgen_editor_undo_redo();
}

godot::Ref<IdeamUndoRedo> IdeamQuantumDarwinismPlugin::create_undo_redo_wrapper() {
    return worldgen::detail::resolve_worldgen_undo_redo();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

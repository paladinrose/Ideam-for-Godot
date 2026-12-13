#ifdef TOOLS_ENABLED

#include "godot/procedural_generation/ideam_procedural_generation_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/procedural_generation/ui/procedural_composer.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/worldgen_undo_helper.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

IdeamProceduralGenerationPlugin *IdeamProceduralGenerationPlugin::singleton = nullptr;

void IdeamProceduralGenerationPlugin::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("get_plugin_domain_name"), &IdeamProceduralGenerationPlugin::get_plugin_domain_name);
    godot::ClassDB::bind_method(godot::D_METHOD("is_geometry_handshake_available"), &IdeamProceduralGenerationPlugin::is_geometry_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_splines_handshake_available"), &IdeamProceduralGenerationPlugin::is_splines_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_tiles_handshake_available"), &IdeamProceduralGenerationPlugin::is_tiles_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_design_handshake_available"), &IdeamProceduralGenerationPlugin::is_design_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_wfc_handshake_available"), &IdeamProceduralGenerationPlugin::is_wfc_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_quantum_darwinism_handshake_available"), &IdeamProceduralGenerationPlugin::is_quantum_darwinism_handshake_available);
    godot::ClassDB::bind_method(godot::D_METHOD("is_tasks_handshake_available"), &IdeamProceduralGenerationPlugin::is_tasks_handshake_available);

    godot::ClassDB::bind_static_method(
        "IdeamProceduralGenerationPlugin",
        godot::D_METHOD("undo_redo"),
        &IdeamProceduralGenerationPlugin::get_static_undo_redo
    );
    godot::ClassDB::bind_static_method(
        "IdeamProceduralGenerationPlugin",
        godot::D_METHOD("create_undo_redo_wrapper"),
        &IdeamProceduralGenerationPlugin::create_undo_redo_wrapper
    );
}

IdeamProceduralGenerationPlugin::IdeamProceduralGenerationPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamProceduralGenerationPlugin::~IdeamProceduralGenerationPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamProceduralGenerationPlugin::_enter_tree() {
    validate_script_templates();
    set_plugin_active("IdeamProceduralGeneration", true);
    register_to_ecosystem("WizardSettings", "IdeamProceduralGeneration", godot::String(PROCGEN_SETTINGS_PATH.data()));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(worldgen::detail::WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamProceduralGeneration");
        ur_hook.priority    = 5;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (core::IdeamTaskRegistry *reg = core::IdeamTaskRegistry::get_singleton()) {
        reg->set_domain_active(godot::StringName("IdeamProceduralGeneration"), true);
    }

    inspector_plugin_.instantiate();
    inspector_plugin_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(inspector_plugin_);

    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ProceduralComposer::WORKSPACE_ID);

    reg.register_workspace_launcher({
        ws_id,
        "Procedural Composer",
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
            if (ProceduralComposer *composer = ProceduralComposer::get_or_create_shared_composer()) {
                if (p_ctx.is_valid()) composer->set_tool_context(p_ctx);
                if (p_asset.is_valid()) composer->open_asset(p_asset);
            }
        }
    });

    auto make_procgen_panel = [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
        using namespace godot;
        (void)p_ctx;
        if (p_asset.is_null()) {
            return nullptr;
        }
        auto *vbox = memnew(VBoxContainer);
        vbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        auto *hdr = memnew(Label);
        hdr->set_text("Procedural Asset (" + p_asset->get_class() + ") — Adjust seed, rules, and constraints in the Inspector on the right, then click Execute Generator.");
        hdr->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
        vbox->add_child(hdr);
        return vbox;
    };

    reg.register_control({ws_id, "ProceduralGeneratorResource", "Generators", "Procedural Generator", UPDATE_EXPLICIT_TRIGGER, make_procgen_panel, nullptr});
    reg.register_control({ws_id, "ProceduralPattern", "Generators", "Procedural Pattern", UPDATE_EXPLICIT_TRIGGER, make_procgen_panel, nullptr});
    reg.register_control({ws_id, "GenerationRule", "Generators", "Generation Rule", UPDATE_EXPLICIT_TRIGGER, make_procgen_panel, nullptr});

    godot::Ref<ToolDescriptor> ws_desc;
    ws_desc.instantiate();
    ws_desc->set_tool_id(ws_id);
    ws_desc->set_tier(TOOL_TIER_BRIDGE);
    ws_desc->set_plugin_id("IdeamProceduralGeneration");
    ws_desc->set_display_name("Procedural Composer");
    ws_desc->set_description("Context-aware ToolWorkspace unifying Procedural Generation, Wave Function Collapse, and Quantum Darwinism.");
    godot::PackedStringArray handled;
    handled.append("ProceduralGeneratorResource");
    handled.append("ProceduralPattern");
    handled.append("GenerationRule");
    ws_desc->set_handled_classes(handled);
    godot::PackedStringArray tags;
    tags.append("worldgen");
    tags.append("procgen");
    tags.append("cascade");
    tags.append("workspace");
    ws_desc->set_semantic_tags(tags);
    ws_desc->set_help_topic_id(ws_id);
    reg.register_tool_descriptor(ws_desc);
}

void IdeamProceduralGenerationPlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ProceduralComposer::WORKSPACE_ID);
    reg.unregister_class(ws_id, "ProceduralGeneratorResource");
    reg.unregister_class(ws_id, "ProceduralPattern");
    reg.unregister_class(ws_id, "GenerationRule");
    reg.unregister_workspace_launcher(ws_id);
    reg.unregister_plugin_tools("IdeamProceduralGeneration");
    reg.unregister_provider_services(godot::StringName("IdeamProceduralGeneration"));

    if (inspector_plugin_.is_valid()) {
        remove_inspector_plugin(inspector_plugin_);
        inspector_plugin_.unref();
    }
    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamProceduralGeneration"), false);
    }
    set_plugin_active("IdeamProceduralGeneration", false);
    IdeamEditorPlugin::_exit_tree();
}

godot::EditorUndoRedoManager *IdeamProceduralGenerationPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return worldgen::detail::find_worldgen_editor_undo_redo();
}

godot::Ref<IdeamUndoRedo> IdeamProceduralGenerationPlugin::create_undo_redo_wrapper() {
    return worldgen::detail::resolve_worldgen_undo_redo();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

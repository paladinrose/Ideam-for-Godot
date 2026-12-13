#ifdef TOOLS_ENABLED

#include "godot/wave_function_collapse/ideam_wave_function_collapse_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/procedural_generation/ui/procedural_composer.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/wave_function_collapse/wfc_rule_tensor_resource.h"
#include "godot/worldgen_undo_helper.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

IdeamWaveFunctionCollapsePlugin *IdeamWaveFunctionCollapsePlugin::singleton = nullptr;

void IdeamWaveFunctionCollapsePlugin::_bind_methods() {
    godot::ClassDB::bind_method(
        godot::D_METHOD("get_plugin_domain_name"),
        &IdeamWaveFunctionCollapsePlugin::get_plugin_domain_name
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_procedural_generation_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_procedural_generation_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_linguistics_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_linguistics_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_tiles_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_tiles_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_design_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_design_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_narratives_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_narratives_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_games_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_games_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_quantum_darwinism_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_quantum_darwinism_handshake_available
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("is_tasks_handshake_available"),
        &IdeamWaveFunctionCollapsePlugin::is_tasks_handshake_available
    );

    godot::ClassDB::bind_static_method(
        "IdeamWaveFunctionCollapsePlugin",
        godot::D_METHOD("undo_redo"),
        &IdeamWaveFunctionCollapsePlugin::get_static_undo_redo
    );
    godot::ClassDB::bind_static_method(
        "IdeamWaveFunctionCollapsePlugin",
        godot::D_METHOD("create_undo_redo_wrapper"),
        &IdeamWaveFunctionCollapsePlugin::create_undo_redo_wrapper
    );
}

IdeamWaveFunctionCollapsePlugin::IdeamWaveFunctionCollapsePlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamWaveFunctionCollapsePlugin::~IdeamWaveFunctionCollapsePlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamWaveFunctionCollapsePlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamWaveFunctionCollapse", true);
    set_plugin_active("IdeamWFC", true);
    register_to_ecosystem("WizardSettings", "IdeamWaveFunctionCollapse", godot::String(WFC_SETTINGS_PATH.data()));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(worldgen::detail::WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamWaveFunctionCollapse");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamWaveFunctionCollapse"), true);
    }

    wfc_rule_tensor_inspector_.instantiate();
    wfc_rule_tensor_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(wfc_rule_tensor_inspector_);

    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ProceduralComposer::WORKSPACE_ID);

    reg.register_control({
        ws_id, "WFCRuleTensorResource", "WFC", "WFC Rule Tensor", UPDATE_EXPLICIT_TRIGGER,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            using namespace godot;
            (void)p_ctx;
            Ref<WFCRuleTensorResource> wfc = p_asset;
            if (wfc.is_null()) {
                return nullptr;
            }

            auto *vbox = memnew(VBoxContainer);
            vbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);

            auto *hdr = memnew(Label);
            hdr->set_text(
                "Wave Function Collapse Rule Tensor — States: " + String::num_int64(wfc->get_state_count()) +
                " | Observed Rules: " + String::num_int64(wfc->get_observed_rule_count()) +
                " | Contradiction Horizon: " + String::num_int64(wfc->get_contradiction_horizon_radius())
            );
            hdr->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
            vbox->add_child(hdr);

            auto *hint = memnew(Label);
            hint->set_text("Edit token weights, entropy heuristics, and source patterns in the Inspector on the right.");
            hint->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
            vbox->add_child(hint);
            return vbox;
        },
        nullptr
    });

    godot::Ref<ToolDescriptor> wfc_desc;
    wfc_desc.instantiate();
    wfc_desc->set_tool_id(godot::StringName("WFCRuleTensorEditor"));
    wfc_desc->set_tier(TOOL_TIER_DOMAIN);
    wfc_desc->set_plugin_id("IdeamWaveFunctionCollapse");
    wfc_desc->set_display_name("WFC Rule Tensor Editor");
    wfc_desc->set_description("Inspects and edits WFCRuleTensorResource state weights, entropy heuristics, and hierarchy/port rules.");
    godot::PackedStringArray handled;
    handled.append("WFCRuleTensorResource");
    handled.append("WFCSolverNode");
    wfc_desc->set_handled_classes(handled);
    godot::PackedStringArray tags;
    tags.append("worldgen");
    tags.append("wfc");
    tags.append("constraint");
    wfc_desc->set_semantic_tags(tags);
    wfc_desc->set_help_topic_id(godot::StringName("WFCRuleTensorResource"));
    reg.register_tool_descriptor(wfc_desc);
}

void IdeamWaveFunctionCollapsePlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_class(godot::StringName(ProceduralComposer::WORKSPACE_ID), "WFCRuleTensorResource");
    reg.unregister_plugin_tools("IdeamWaveFunctionCollapse");
    reg.unregister_provider_services(godot::StringName("IdeamWaveFunctionCollapse"));

    if (wfc_rule_tensor_inspector_.is_valid()) {
        remove_inspector_plugin(wfc_rule_tensor_inspector_);
        wfc_rule_tensor_inspector_.unref();
    }
    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName("IdeamWaveFunctionCollapse"), false);
    }
    set_plugin_active("IdeamWaveFunctionCollapse", false);
    set_plugin_active("IdeamWFC", false);
    IdeamEditorPlugin::_exit_tree();
}

godot::EditorUndoRedoManager *IdeamWaveFunctionCollapsePlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return worldgen::detail::find_worldgen_editor_undo_redo();
}

godot::Ref<IdeamUndoRedo> IdeamWaveFunctionCollapsePlugin::create_undo_redo_wrapper() {
    return worldgen::detail::resolve_worldgen_undo_redo();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

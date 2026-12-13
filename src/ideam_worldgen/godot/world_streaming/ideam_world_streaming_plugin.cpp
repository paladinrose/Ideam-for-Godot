#ifdef TOOLS_ENABLED

#include "godot/world_streaming/ideam_world_streaming_plugin.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/geomorphology/ui/planetary_systems_modeler.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/world_streaming/data_oriented_world_streaming.h"
#include "godot/world_streaming/ui/streaming_residency_map_canvas.h"
#include "godot/world_streaming/world_streaming_task_registration.h"
#include "godot/worldgen_undo_helper.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <utility>

namespace ideam::godot_ext {

IdeamWorldStreamingPlugin *IdeamWorldStreamingPlugin::singleton = nullptr;

IdeamWorldStreamingPlugin::IdeamWorldStreamingPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamWorldStreamingPlugin::~IdeamWorldStreamingPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

godot::EditorUndoRedoManager *IdeamWorldStreamingPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return worldgen::detail::find_worldgen_editor_undo_redo();
}

void IdeamWorldStreamingPlugin::_bind_methods() {
    using namespace godot;
    ClassDB::bind_static_method(
        "IdeamWorldStreamingPlugin",
        D_METHOD("is_tasks_handshake_available"),
        &IdeamWorldStreamingPlugin::is_tasks_handshake_available
    );
}

void IdeamWorldStreamingPlugin::_enter_tree() {
    validate_script_templates();
    set_plugin_active("IdeamWorldStreaming", true);
    register_to_ecosystem("WizardSettings", "IdeamWorldStreaming", godot::String(WORLD_STREAMING_SETTINGS_PATH.data()));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(worldgen::detail::WORLDGEN_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamWorldStreaming");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName(WORLD_STREAMING_TASK_DOMAIN_NAME), true);
    }

    inspector_plugin_.instantiate();
    inspector_plugin_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(inspector_plugin_);

    streaming_gizmo_.instantiate();
    streaming_gizmo_->set_tool_context(get_or_create_plugin_tool_context());
    register_ideam_gizmo(streaming_gizmo_);

    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(PlanetarySystemsModeler::WORKSPACE_ID);

    reg.register_control({
        ws_id, "DataOrientedWorldStreaming", "WorldStreaming", "World Streaming Kernel", UPDATE_EXPLICIT_TRIGGER,
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
            using namespace godot;
            (void)p_ctx;
            Ref<DataOrientedWorldStreaming> ws_res = p_asset;
            if (ws_res.is_null()) {
                return nullptr;
            }

            auto *root_vbox = memnew(VBoxContainer);
            root_vbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);
            root_vbox->set_v_size_flags(Control::SIZE_EXPAND_FILL);

            auto *toolbar = memnew(HBoxContainer);
            auto *channel_spin = memnew(SpinBox);
            channel_spin->set_prefix("Channel: ");
            channel_spin->set_min(0);
            channel_spin->set_max(15);
            channel_spin->set_step(1);
            toolbar->add_child(channel_spin);

            auto *btn_rebuild = memnew(Button);
            btn_rebuild->set_text("Rebuild Cells");
            toolbar->add_child(btn_rebuild);

            auto *btn_step = memnew(Button);
            btn_step->set_text("Step Kernel + Pump");
            toolbar->add_child(btn_step);
            root_vbox->add_child(toolbar);

            auto *map_canvas = memnew(StreamingResidencyMapCanvas);
            map_canvas->set_h_size_flags(Control::SIZE_EXPAND_FILL);
            map_canvas->set_v_size_flags(Control::SIZE_EXPAND_FILL);
            map_canvas->set_streaming_resource(ws_res);
            root_vbox->add_child(map_canvas);

            channel_spin->connect("value_changed", Callable(map_canvas, "set_inspected_channel_id"));
            btn_rebuild->connect("pressed", callable_mp(ws_res.ptr(), &DataOrientedWorldStreaming::rebuild_from_settings));
            btn_rebuild->connect("pressed", Callable(map_canvas, "refresh_view"));
            btn_step->connect("pressed", callable_mp(ws_res.ptr(), &DataOrientedWorldStreaming::execute_pipeline_direct).bind(static_cast<int>(core::WS_STAGE_KERNEL_PIPELINE_MASK)));
            btn_step->connect("pressed", callable_mp(ws_res.ptr(), &DataOrientedWorldStreaming::pump_async_pager));
            btn_step->connect("pressed", Callable(map_canvas, "refresh_view"));

            return root_vbox;
        },
        nullptr
    });

    godot::Ref<ToolDescriptor> ws_desc;
    ws_desc.instantiate();
    ws_desc->set_tool_id(godot::StringName("WorldStreamingKernelEditor"));
    ws_desc->set_tier(TOOL_TIER_DOMAIN);
    ws_desc->set_plugin_id("IdeamWorldStreaming");
    ws_desc->set_display_name("World Streaming Kernel Editor");
    ws_desc->set_description("Inspects multi-channel streaming cell residency, hysteresis detail tiers, ring queues, and virtual page pools.");
    godot::PackedStringArray handled;
    handled.append("DataOrientedWorldStreaming");
    handled.append("WorldStreamingSettingsResource");
    handled.append("StreamingChannelSchema");
    handled.append("WorldStreamingNode");
    ws_desc->set_handled_classes(handled);
    godot::PackedStringArray tags;
    tags.append("worldgen");
    tags.append("streaming");
    tags.append("paging");
    ws_desc->set_semantic_tags(tags);
    ws_desc->set_help_topic_id(godot::StringName("DataOrientedWorldStreaming"));
    reg.register_tool_descriptor(ws_desc);
}

void IdeamWorldStreamingPlugin::_exit_tree() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(PlanetarySystemsModeler::WORKSPACE_ID);
    reg.unregister_class(ws_id, "DataOrientedWorldStreaming");
    reg.unregister_plugin_tools("IdeamWorldStreaming");
    reg.unregister_provider_services(godot::StringName("IdeamWorldStreaming"));

    cleanup_ideam_spatial_registrations();
    streaming_gizmo_.unref();

    if (inspector_plugin_.is_valid()) {
        remove_inspector_plugin(inspector_plugin_);
        inspector_plugin_.unref();
    }
    if (core::IdeamTaskRegistry *task_reg = core::IdeamTaskRegistry::get_singleton()) {
        task_reg->set_domain_active(godot::StringName(WORLD_STREAMING_TASK_DOMAIN_NAME), false);
    }
    set_plugin_active("IdeamWorldStreaming", false);
    IdeamEditorPlugin::_exit_tree();
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

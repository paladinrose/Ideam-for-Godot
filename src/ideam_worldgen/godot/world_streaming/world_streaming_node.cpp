#include "godot/world_streaming/world_streaming_node.h"

#include "core/streaming/i_streaming_channel_handler.h"
#include "core/streaming/streaming_contract_types.h"
#include "godot/tools/tool_registry.h"
#include "godot/world_streaming/streaming_target.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace ideam::godot_ext {

void WorldStreamingNode::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_dod_streaming", "streaming"), &WorldStreamingNode::set_dod_streaming);
    ClassDB::bind_method(D_METHOD("get_dod_streaming"), &WorldStreamingNode::get_dod_streaming);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "dod_streaming", PROPERTY_HINT_RESOURCE_TYPE, "DataOrientedWorldStreaming"), "set_dod_streaming", "get_dod_streaming");

    ClassDB::bind_method(D_METHOD("set_target_paths", "paths"), &WorldStreamingNode::set_target_paths);
    ClassDB::bind_method(D_METHOD("get_target_paths"), &WorldStreamingNode::get_target_paths);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "target_paths", PROPERTY_HINT_TYPE_STRING, "22/22:Node"), "set_target_paths", "get_target_paths");

    ClassDB::bind_method(D_METHOD("set_update_interval", "interval"), &WorldStreamingNode::set_update_interval);
    ClassDB::bind_method(D_METHOD("get_update_interval"), &WorldStreamingNode::get_update_interval);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "update_interval", PROPERTY_HINT_RANGE, "0.0,5.0,0.01"), "set_update_interval", "get_update_interval");

    ClassDB::bind_method(D_METHOD("set_auto_initialize_on_ready", "enabled"), &WorldStreamingNode::set_auto_initialize_on_ready);
    ClassDB::bind_method(D_METHOD("get_auto_initialize_on_ready"), &WorldStreamingNode::get_auto_initialize_on_ready);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_initialize_on_ready"), "set_auto_initialize_on_ready", "get_auto_initialize_on_ready");

    ClassDB::bind_method(D_METHOD("set_auto_tick_in_process", "enabled"), &WorldStreamingNode::set_auto_tick_in_process);
    ClassDB::bind_method(D_METHOD("get_auto_tick_in_process"), &WorldStreamingNode::get_auto_tick_in_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_tick_in_process"), "set_auto_tick_in_process", "get_auto_tick_in_process");

    ClassDB::bind_method(D_METHOD("set_instance_pools", "pools"), &WorldStreamingNode::set_instance_pools);
    ClassDB::bind_method(D_METHOD("get_instance_pools"), &WorldStreamingNode::get_instance_pools);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "instance_pools", PROPERTY_HINT_TYPE_STRING, "24/17:InstancePoolResource"), "set_instance_pools", "get_instance_pools");

    ClassDB::bind_method(D_METHOD("set_particle_pools", "pools"), &WorldStreamingNode::set_particle_pools);
    ClassDB::bind_method(D_METHOD("get_particle_pools"), &WorldStreamingNode::get_particle_pools);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "particle_pools", PROPERTY_HINT_TYPE_STRING, "24/17:ParticleStreamPoolResource"), "set_particle_pools", "get_particle_pools");

    ClassDB::bind_method(D_METHOD("set_editor_mirror_enabled", "enabled"), &WorldStreamingNode::set_editor_mirror_enabled);
    ClassDB::bind_method(D_METHOD("get_editor_mirror_enabled"), &WorldStreamingNode::get_editor_mirror_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "editor_mirror_enabled"), "set_editor_mirror_enabled", "get_editor_mirror_enabled");

    ClassDB::bind_method(D_METHOD("set_auto_attach_builtin_handlers", "enabled"), &WorldStreamingNode::set_auto_attach_builtin_handlers);
    ClassDB::bind_method(D_METHOD("get_auto_attach_builtin_handlers"), &WorldStreamingNode::get_auto_attach_builtin_handlers);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_attach_builtin_handlers"), "set_auto_attach_builtin_handlers", "get_auto_attach_builtin_handlers");

    ClassDB::bind_method(D_METHOD("rebuild_render_handlers"), &WorldStreamingNode::rebuild_render_handlers);
    ClassDB::bind_method(D_METHOD("sync_editor_mirrors_to_dod"), &WorldStreamingNode::sync_editor_mirrors_to_dod);
    ClassDB::bind_method(D_METHOD("step_streaming", "dt"), &WorldStreamingNode::step_streaming, DEFVAL(0.016f));

    ADD_SIGNAL(MethodInfo("cell_load_requested",
        PropertyInfo(Variant::INT, "channel_id"),
        PropertyInfo(Variant::INT, "cell_id"),
        PropertyInfo(Variant::INT, "tier")));
    ADD_SIGNAL(MethodInfo("cell_unload_requested",
        PropertyInfo(Variant::INT, "channel_id"),
        PropertyInfo(Variant::INT, "cell_id")));
    ADD_SIGNAL(MethodInfo("cell_tier_changed",
        PropertyInfo(Variant::INT, "channel_id"),
        PropertyInfo(Variant::INT, "cell_id"),
        PropertyInfo(Variant::INT, "from_tier"),
        PropertyInfo(Variant::INT, "to_tier")));
    ADD_SIGNAL(MethodInfo("page_io_completed",
        PropertyInfo(Variant::INT, "channel_id"),
        PropertyInfo(Variant::INT, "cell_id"),
        PropertyInfo(Variant::INT, "op_kind"),
        PropertyInfo(Variant::INT, "status_code")));
}

void WorldStreamingNode::_ensure_streaming() const {
    if (dod_streaming_.is_null()) {
        dod_streaming_.instantiate();
    }
}

void WorldStreamingNode::_bind_registered_handlers() {
    _ensure_streaming();
    core::WorldStreamingDOD *dod = dod_streaming_->get_dod_engine();
    if (!dod) return;

    auto &reg = ToolRegistry::get_singleton();
    auto register_from_hooks = [&](const godot::StringName &p_service_id) {
        const std::vector<ToolServiceHook> hooks = reg.get_services(p_service_id);
        for (const ToolServiceHook &hook : hooks) {
            if (hook.service_ptr) {
                dod->register_channel_handler(static_cast<core::IStreamingChannelHandler *>(hook.service_ptr));
            }
        }
    };

    register_from_hooks(godot::StringName("ideam.streaming.handler"));
    register_from_hooks(godot::StringName(godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + "instancing"));
    register_from_hooks(godot::StringName(godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + "particles"));
    register_from_hooks(godot::StringName(godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + "agents"));
    register_from_hooks(godot::StringName(godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + "custom"));

    if (godot::Ref<WorldStreamingSettingsResource> settings = dod_streaming_->get_settings(); settings.is_valid()) {
        const godot::TypedArray<StreamingChannelSchema> schemas = settings->get_channels();
        for (int i = 0; i < schemas.size(); ++i) {
            godot::Ref<StreamingChannelSchema> s = schemas[i];
            if (s.is_valid() && !s->get_custom_type_name().is_empty()) {
                register_from_hooks(godot::StringName(
                    godot::String(core::STREAMING_HANDLER_SERVICE_PREFIX) + s->get_custom_type_name()
                ));
            }
        }
    }

    if (auto_attach_builtin_handlers_) {
        if (!instancing_handler_) {
            instancing_handler_ = std::make_unique<InstancingChannelHandler>();
        }
        if (!particle_handler_) {
            particle_handler_ = std::make_unique<ParticleChannelHandler>();
        }
        _sync_handler_pools();
        dod->register_channel_handler(instancing_handler_.get());
        dod->register_channel_handler(particle_handler_.get());
    }
}

void WorldStreamingNode::_detach_builtin_handlers() {
    if (dod_streaming_.is_valid()) {
        if (core::WorldStreamingDOD *dod = dod_streaming_->get_dod_engine()) {
            if (instancing_handler_) {
                dod->unregister_channel_handler(core::STREAMING_CHANNEL_TYPE_INSTANCING);
            }
            if (particle_handler_) {
                dod->unregister_channel_handler(core::STREAMING_CHANNEL_TYPE_PARTICLES);
            }
        }
    }
    instancing_handler_.reset();
    particle_handler_.reset();
}

void WorldStreamingNode::_sync_handler_pools() {
    core::WorldStreamingDOD *dod = dod_streaming_.is_valid() ? dod_streaming_->get_dod_engine() : nullptr;

    std::vector<godot::Ref<InstancePoolResource>> ipools;
    ipools.reserve(static_cast<size_t>(instance_pools_.size()));
    for (int i = 0; i < instance_pools_.size(); ++i) {
        ipools.push_back(godot::Ref<InstancePoolResource>(instance_pools_[i]));
    }
    if (instancing_handler_) {
        instancing_handler_->set_world_streaming_dod(dod);
        instancing_handler_->set_owner_node(this);
        instancing_handler_->set_editor_mirror_enabled(editor_mirror_enabled_);
        instancing_handler_->set_pools(ipools);
    }

    std::vector<godot::Ref<ParticleStreamPoolResource>> ppools;
    ppools.reserve(static_cast<size_t>(particle_pools_.size()));
    for (int i = 0; i < particle_pools_.size(); ++i) {
        ppools.push_back(godot::Ref<ParticleStreamPoolResource>(particle_pools_[i]));
    }
    if (particle_handler_) {
        particle_handler_->set_world_streaming_dod(dod);
        particle_handler_->set_owner_node(this);
        particle_handler_->set_editor_mirror_enabled(editor_mirror_enabled_);
        particle_handler_->set_pools(ppools);
    }
}

void WorldStreamingNode::_update_targets(float p_dt) {
    _ensure_streaming();
    core::WorldStreamingDOD *dod = dod_streaming_->get_dod_engine();
    if (!dod) return;

    auto &kernel = dod->kernel();
    kernel.clear_targets();
    uint32_t next_idx = 0u;

    for (int i = 0; i < target_paths_.size() && next_idx < core::WS_MAX_TARGETS; ++i) {
        godot::Node *n = get_node_or_null(target_paths_[i]);
        if (!n) continue;
        if (auto *st = godot::Object::cast_to<StreamingTarget>(n)) {
            kernel.set_target(next_idx, st->build_target_pod(next_idx, p_dt));
            ++next_idx;
        } else if (auto *n3d = godot::Object::cast_to<godot::Node3D>(n)) {
            const godot::Vector3 p = n3d->get_global_position();
            dod_streaming_->set_target_spatial(static_cast<int>(next_idx), p, godot::Vector3(), 0.0f, 1.0f);
            ++next_idx;
        }
    }

    for (int i = 0; i < get_child_count() && next_idx < core::WS_MAX_TARGETS; ++i) {
        if (auto *st = godot::Object::cast_to<StreamingTarget>(get_child(i))) {
            kernel.set_target(next_idx, st->build_target_pod(next_idx, p_dt));
            ++next_idx;
        }
    }

    // Extract active Camera3D frustum (and target fallback when no explicit targets are attached)
    if (is_inside_tree()) {
        if (godot::Viewport *vp = get_viewport()) {
            if (godot::Camera3D *cam = vp->get_camera_3d()) {
                const godot::Vector3 cam_pos = cam->get_global_position();
                dod_streaming_->set_camera_frustum(cam->get_frustum(), cam_pos);
                if (next_idx == 0u) {
                    godot::Vector3 vel(0.0f, 0.0f, 0.0f);
                    if (has_prev_cam_pos_ && p_dt > 1.0e-5f) {
                        vel = (cam_pos - prev_cam_pos_) / p_dt;
                    }
                    prev_cam_pos_ = cam_pos;
                    has_prev_cam_pos_ = true;
                    dod_streaming_->set_target_spatial(0, cam_pos, vel, 0.0f, 1.0f);
                }
            }
        }
    }
}

void WorldStreamingNode::_enter_tree() {
    _ensure_streaming();
    ToolServiceHook kernel_hook;
    kernel_hook.service_id  = godot::StringName(core::STREAMING_KERNEL_SERVICE_ID);
    kernel_hook.provider_id = godot::StringName("IdeamWorldStreaming");
    kernel_hook.priority    = 10;
    kernel_hook.service_ptr = dod_streaming_->get_dod_engine();
    ToolRegistry::get_singleton().register_service(std::move(kernel_hook));
    kernel_published_ = true;
}

void WorldStreamingNode::_exit_tree() {
    _detach_builtin_handlers();
    if (kernel_published_) {
        ToolRegistry::get_singleton().unregister_service(
            godot::StringName(core::STREAMING_KERNEL_SERVICE_ID),
            godot::StringName("IdeamWorldStreaming")
        );
        kernel_published_ = false;
    }
    if (dod_streaming_.is_valid() && dod_streaming_->get_dod_engine()) {
        dod_streaming_->get_dod_engine()->async_pager().stop();
    }
}

void WorldStreamingNode::_ready() {
    _ensure_streaming();
    if (auto_initialize_on_ready_) {
        dod_streaming_->rebuild_from_settings();
    }
    _bind_registered_handlers();
}

void WorldStreamingNode::_process(double p_delta) {
    if (!auto_tick_in_process_) return;
    accum_time_ += p_delta;
    if (update_interval_ > 0.0f && accum_time_ < static_cast<double>(update_interval_)) {
        return;
    }
    const float dt = static_cast<float>(accum_time_);
    accum_time_ = 0.0;
    step_streaming(dt);
}

void WorldStreamingNode::set_dod_streaming(const godot::Ref<DataOrientedWorldStreaming> &p_streaming) {
    dod_streaming_ = p_streaming;
}

godot::Ref<DataOrientedWorldStreaming> WorldStreamingNode::get_dod_streaming() const {
    _ensure_streaming();
    return dod_streaming_;
}

void WorldStreamingNode::set_target_paths(const godot::TypedArray<godot::NodePath> &p_paths) {
    target_paths_ = p_paths;
}

void WorldStreamingNode::set_update_interval(float p_interval) {
    update_interval_ = std::max(0.0f, p_interval);
}

void WorldStreamingNode::set_auto_initialize_on_ready(bool p_enabled) {
    auto_initialize_on_ready_ = p_enabled;
}

void WorldStreamingNode::set_auto_tick_in_process(bool p_enabled) {
    auto_tick_in_process_ = p_enabled;
}

void WorldStreamingNode::set_instance_pools(const godot::TypedArray<InstancePoolResource> &p_pools) {
    instance_pools_ = p_pools;
    _sync_handler_pools();
}

void WorldStreamingNode::set_particle_pools(const godot::TypedArray<ParticleStreamPoolResource> &p_pools) {
    particle_pools_ = p_pools;
    _sync_handler_pools();
}

void WorldStreamingNode::set_editor_mirror_enabled(bool p_enabled) {
    editor_mirror_enabled_ = p_enabled;
    _sync_handler_pools();
}

void WorldStreamingNode::set_auto_attach_builtin_handlers(bool p_enabled) {
    auto_attach_builtin_handlers_ = p_enabled;
    if (!p_enabled) {
        _detach_builtin_handlers();
    } else if (is_inside_tree()) {
        _bind_registered_handlers();
    }
}

void WorldStreamingNode::rebuild_render_handlers() {
    _detach_builtin_handlers();
    _bind_registered_handlers();
}

int WorldStreamingNode::sync_editor_mirrors_to_dod() {
    uint32_t total = 0u;
    if (instancing_handler_) {
        total += instancing_handler_->sync_editor_mirror_writeback();
    }
    if (particle_handler_) {
        total += particle_handler_->sync_editor_mirror_writeback();
    }
    return static_cast<int>(total);
}

void WorldStreamingNode::step_streaming(float p_dt) {
    _ensure_streaming();
    _update_targets(p_dt);

    if (!dod_streaming_->execute_pipeline_direct()) {
        return;
    }

    core::WorldStreamingDOD *dod = dod_streaming_->get_dod_engine();
    if (!dod) return;

    std::vector<core::StreamingRequestPOD> unhandled;
    dod->dispatch_pending_requests(&unhandled);
    for (const core::StreamingRequestPOD &req : unhandled) {
        const auto op = static_cast<core::StreamingOpKind>(req.op_kind);
        if (op == core::StreamingOpKind::LOAD) {
            emit_signal("cell_load_requested",
                static_cast<int>(req.channel_id),
                static_cast<int64_t>(req.cell_id),
                static_cast<int>(req.to_tier));
        } else if (op == core::StreamingOpKind::UNLOAD) {
            emit_signal("cell_unload_requested",
                static_cast<int>(req.channel_id),
                static_cast<int64_t>(req.cell_id));
        } else if (op == core::StreamingOpKind::TIER_UP || op == core::StreamingOpKind::TIER_DOWN) {
            emit_signal("cell_tier_changed",
                static_cast<int>(req.channel_id),
                static_cast<int64_t>(req.cell_id),
                static_cast<int>(req.from_tier),
                static_cast<int>(req.to_tier));
        }
    }

    std::vector<core::StreamingCompletionPOD> completions;
    dod->pump_async_pager(&completions);
    for (const core::StreamingCompletionPOD &comp : completions) {
        emit_signal("page_io_completed",
            static_cast<int>(comp.channel_id),
            static_cast<int64_t>(comp.cell_id),
            static_cast<int>(comp.op_kind),
            static_cast<int>(comp.status_code));
    }

    dod->sync_channel_handlers();
}

} // namespace ideam::godot_ext

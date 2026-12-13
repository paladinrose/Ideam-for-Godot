#include "godot/world_streaming/world_streaming_task_host.h"

namespace ideam::godot_ext {

void WorldStreamingTaskHost::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_domain_resource", "resource"), &WorldStreamingTaskHost::set_domain_resource);
    ClassDB::bind_method(D_METHOD("get_domain_resource"), &WorldStreamingTaskHost::get_domain_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "domain_resource", PROPERTY_HINT_RESOURCE_TYPE, "DataOrientedWorldStreaming"), "set_domain_resource", "get_domain_resource");

    ClassDB::bind_method(D_METHOD("set_active_stage_mask", "mask"), &WorldStreamingTaskHost::set_active_stage_mask);
    ClassDB::bind_method(D_METHOD("get_active_stage_mask"), &WorldStreamingTaskHost::get_active_stage_mask);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_stage_mask"), "set_active_stage_mask", "get_active_stage_mask");

    ClassDB::bind_method(D_METHOD("set_auto_stage_on_ready", "auto_stage"), &WorldStreamingTaskHost::set_auto_stage_on_ready);
    ClassDB::bind_method(D_METHOD("get_auto_stage_on_ready"), &WorldStreamingTaskHost::get_auto_stage_on_ready);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_stage_on_ready"), "set_auto_stage_on_ready", "get_auto_stage_on_ready");

    ClassDB::bind_method(D_METHOD("step_world_streaming_pipeline"), &WorldStreamingTaskHost::step_world_streaming_pipeline);
}

void WorldStreamingTaskHost::_ready() {
    if (auto_stage_on_ready_ && domain_resource_.is_valid()) {
        domain_resource_->rebuild_from_settings();
    }
}

bool WorldStreamingTaskHost::step_world_streaming_pipeline() {
    if (domain_resource_.is_null()) return false;
    const bool ok = domain_resource_->execute_pipeline_direct(active_stage_mask_);
    if (ok) {
        domain_resource_->pump_async_pager();
    }
    return ok;
}

} // namespace ideam::godot_ext

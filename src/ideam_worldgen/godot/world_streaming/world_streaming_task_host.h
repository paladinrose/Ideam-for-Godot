#pragma once

/**
 * @file world_streaming_task_host.h
 * @brief SceneTree `TaskGraphHost` node driving `DataOrientedWorldStreaming` (`ideam_worldgen`).
 */

#include "export.h"
#include "godot/tasks/task_graph_host.h"
#include "godot/world_streaming/data_oriented_world_streaming.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree host node staging and stepping `DataOrientedWorldStreaming` pipelines.
 */
class IDEAM_WORLDGEN_API WorldStreamingTaskHost : public TaskGraphHost {
    GDCLASS(WorldStreamingTaskHost, TaskGraphHost)

private:
    godot::Ref<DataOrientedWorldStreaming> domain_resource_;
    int active_stage_mask_    = static_cast<int>(core::WS_STAGE_KERNEL_PIPELINE_MASK);
    bool auto_stage_on_ready_ = true;

protected:
    static void _bind_methods();

public:
    WorldStreamingTaskHost()           = default;
    ~WorldStreamingTaskHost() override = default;

    void _ready() override;

    void set_domain_resource(const godot::Ref<DataOrientedWorldStreaming> &p_res) { domain_resource_ = p_res; }
    [[nodiscard]] godot::Ref<DataOrientedWorldStreaming> get_domain_resource() const { return domain_resource_; }

    void set_active_stage_mask(int p_mask) { active_stage_mask_ = p_mask; }
    [[nodiscard]] int get_active_stage_mask() const noexcept { return active_stage_mask_; }

    void set_auto_stage_on_ready(bool p_auto) { auto_stage_on_ready_ = p_auto; }
    [[nodiscard]] bool get_auto_stage_on_ready() const noexcept { return auto_stage_on_ready_; }

    /** @brief Executes `active_stage_mask_` on `domain_resource_` and pumps async pager completions. */
    bool step_world_streaming_pipeline();
};

} // namespace ideam::godot_ext

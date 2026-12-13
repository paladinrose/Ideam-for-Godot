#pragma once

/**
 * @file procedural_generation_task_host.h
 * @brief SceneTree `TaskGraphHost` node for `DataOrientedProceduralGeneration`.
 */

#include "export.h"
#include "godot/procedural_generation/data_oriented_procedural_generation.h"
#include "godot/tasks/task_graph_host.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree host node executing `DataOrientedProceduralGeneration` pipelines and emitting slot telemetry.
 */
class IDEAM_WORLDGEN_API ProceduralGenerationTaskHost : public TaskGraphHost {
    GDCLASS(ProceduralGenerationTaskHost, TaskGraphHost)

private:
    godot::Ref<DataOrientedProceduralGeneration> domain_resource_;
    int active_stage_mask_    = static_cast<int>(core::PROCGEN_STAGE_DEFAULT_PIPELINE_MASK);
    bool auto_stage_on_ready_ = true;

protected:
    static void _bind_methods();

public:
    ProceduralGenerationTaskHost()           = default;
    ~ProceduralGenerationTaskHost() override = default;

    void _ready() override;

    void set_domain_resource(const godot::Ref<DataOrientedProceduralGeneration> &p_res) { domain_resource_ = p_res; }
    [[nodiscard]] godot::Ref<DataOrientedProceduralGeneration> get_domain_resource() const { return domain_resource_; }

    void set_active_stage_mask(int p_mask) { active_stage_mask_ = p_mask; }
    [[nodiscard]] int get_active_stage_mask() const noexcept { return active_stage_mask_; }

    void set_auto_stage_on_ready(bool p_auto) { auto_stage_on_ready_ = p_auto; }
    [[nodiscard]] bool get_auto_stage_on_ready() const noexcept { return auto_stage_on_ready_; }

    /** @brief Executes `active_stage_mask_` on `domain_resource_` and emits `procedural_generation_pipeline_executed`. */
    bool step_procedural_generation_pipeline();
};

} // namespace ideam::godot_ext

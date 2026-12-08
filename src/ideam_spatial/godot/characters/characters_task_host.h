#pragma once

/**
 * @file characters_task_host.h
 * @brief SceneTree `TaskGraphHost` node for `DataOrientedCharacters` (`src/ideam_spatial/godot/characters/`).
 */

#include "export.h"
#include "godot/characters/data_oriented_characters.h"
#include "godot/tasks/task_graph_host.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree TaskGraphHost node staging and stepping DOD character/apparel deformation pipelines.
 */
class IDEAM_SPATIAL_API CharactersTaskHost : public TaskGraphHost {
    GDCLASS(CharactersTaskHost, TaskGraphHost)

private:
    godot::Ref<DataOrientedCharacters> domain_resource_;
    int active_stage_mask_    = static_cast<int>(core::CHARACTERS_STAGE_DEFAULT_PIPELINE_MASK);
    bool auto_stage_on_ready_ = true;

protected:
    static void _bind_methods();

public:
    CharactersTaskHost() = default;
    ~CharactersTaskHost() override = default;

    void _ready() override;

    void set_domain_resource(const godot::Ref<DataOrientedCharacters> &p_res) { domain_resource_ = p_res; }
    [[nodiscard]] godot::Ref<DataOrientedCharacters> get_domain_resource() const { return domain_resource_; }

    void set_active_stage_mask(int p_mask) { active_stage_mask_ = p_mask; }
    [[nodiscard]] int get_active_stage_mask() const noexcept { return active_stage_mask_; }

    void set_auto_stage_on_ready(bool p_auto) { auto_stage_on_ready_ = p_auto; }
    [[nodiscard]] bool get_auto_stage_on_ready() const noexcept { return auto_stage_on_ready_; }

    bool step_characters_pipeline();
};

} // namespace ideam::godot_ext

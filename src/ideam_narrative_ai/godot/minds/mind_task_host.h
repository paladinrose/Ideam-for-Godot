#pragma once

/**
 * @file mind_task_host.h
 * @brief SceneTree Node host executing a `DataOrientedMind` resource on a shared or owned `TaskGraphHost`.
 */

#include "export.h"

#include "godot/minds/data_oriented_mind.h"
#include "godot/tasks/task_graph_host.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree TaskGraphHost wrapper for stepping a `DataOrientedMind` resource.
 */
class IDEAM_NARRATIVE_AI_API MindTaskHost : public TaskGraphHost {
    GDCLASS(MindTaskHost, TaskGraphHost)

protected:
    static void _bind_methods();

private:
    godot::Ref<DataOrientedMind> mind_resource_;
    godot::NodePath shared_host_node_path_;
    bool auto_setup_on_ready_     = true;
    bool auto_execute_in_process_ = true;
    bool share_host_memory_       = true;

    void _wire_shared_host_if_present();

public:
    MindTaskHost() = default;
    ~MindTaskHost() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    // --- Inspector Properties ---
    void set_mind_resource(const godot::Ref<DataOrientedMind> &p_mind);
    [[nodiscard]] godot::Ref<DataOrientedMind> get_mind_resource() const { return mind_resource_; }

    void set_shared_host_node_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_shared_host_node_path() const { return shared_host_node_path_; }

    void set_auto_setup_on_ready(bool p_auto_setup);
    [[nodiscard]] bool get_auto_setup_on_ready() const noexcept { return auto_setup_on_ready_; }

    void set_auto_execute_in_process(bool p_auto_execute);
    [[nodiscard]] bool get_auto_execute_in_process() const noexcept { return auto_execute_in_process_; }

    void set_share_host_memory(bool p_share);
    [[nodiscard]] bool get_share_host_memory() const noexcept { return share_host_memory_; }

    // --- Host Lifecycle & Cross-Domain Bridging ---
    void setup_mind_host();
    void execute_mind_step(double p_delta);
    bool bind_shared_task_host(TaskGraphHost *p_other_host);

    [[nodiscard]] core::MindDOD *get_mind_dod() const noexcept {
        return mind_resource_.is_valid() ? mind_resource_->get_mind_dod() : nullptr;
    }
};

} // namespace ideam::godot_ext

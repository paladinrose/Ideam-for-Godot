#pragma once

/**
 * @file data_oriented_navigation.h
 * @brief Scene-tree DOD navigation coordinator managing `NavigationDOD` arenas,
 *        `NavigationFlowFieldResource`, `NavigationInfluenceMapResource`, batched
 *        `NavigationServer` path refreshes, and `WorkerThreadPool` crowd steering.
 */

#include "export.h"
#include "core/navigation/navigation_common.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/navigation/navigation_dod.h"
#include "godot/navigation/navigation_flow_field_resource.h"
#include "godot/navigation/navigation_influence_map_resource.h"
#include "godot/tasks/task_graph_resource.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief SceneTree `Node` bridging `NavigationDOD` arenas with Godot's `NavigationServer` and `WorkerThreadPool`.
 */
class IDEAM_RUNTIME_SIM_API DataOrientedNavigation : public godot::Node {
    GDCLASS(DataOrientedNavigation, godot::Node)

private:
    std::unique_ptr<core::NavigationDOD> nav_dod_;

    godot::Ref<MemoryManagerResource> memory_manager_resource_;
    godot::Ref<TaskGraphResource> task_graph_resource_;
    godot::Ref<NavigationFlowFieldResource> flow_field_;
    godot::Ref<NavigationInfluenceMapResource> influence_map_;
    godot::RID navigation_map_rid_;

    int max_agents_              = 4096;
    int steering_mode_           = static_cast<int>(core::CrowdSteeringMode::STEERING_HYBRID_BOIDS_ORCA);
    int space_mode_              = static_cast<int>(core::NavigationSpaceMode::NAV_SPACE_3D_XZ);
    float neighbor_radius_       = 4.0f;
    float separation_radius_     = 1.25f;
    float separation_weight_     = 1.5f;
    float alignment_weight_      = 0.6f;
    float cohesion_weight_       = 0.4f;
    float flow_weight_           = 1.0f;
    float influence_weight_      = 0.0f;
    float orca_time_horizon_     = 2.0f;

    bool auto_step_physics_      = false;
    bool parallel_execution_     = true;
    int parallel_min_batch_size_ = 64;

    double last_tick_ms_         = 0.0;
    int64_t last_active_agents_  = 0;
    int32_t last_chunk_count_    = 0;
    bool last_used_worker_pool_  = false;

    enum class WorkerPhase : uint8_t {
        NONE = 0,
        STEER_CHUNK,
        INTEGRATE_CHUNK,
        PATH_REFRESH_CHUNK
    };

    struct WorkerState {
        WorkerPhase phase = WorkerPhase::NONE;
        int32_t chunk_size = 64;
        uint32_t high_water_mark = 0u;
        float dt = 1.0f / 60.0f;
        core::CrowdSteeringParamsPOD params{};
        const glm::vec2 *flow_vectors = nullptr;
        const core::FlowFieldGridDescPOD *flow_desc = nullptr;
        const float *influence_values = nullptr;
        const core::InfluenceMapDescPOD *influence_desc = nullptr;

        godot::RID map_rid;
        bool optimize_path = true;
        const std::vector<uint32_t> *dirty_slots = nullptr;
        std::vector<godot::PackedVector3Array> *dirty_paths_out = nullptr;
    };
    WorkerState worker_state_{};

    void _dispatch_worker_chunk(int32_t p_chunk_index);
    [[nodiscard]] core::CrowdSteeringParamsPOD _build_steering_params(float p_dt) const noexcept;

protected:
    static void _bind_methods();

public:
    DataOrientedNavigation() = default;
    ~DataOrientedNavigation() override = default;

    void _ready() override;
    void _physics_process(double p_delta) override;

    // --- Inspector Properties ---
    void set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem);
    [[nodiscard]] godot::Ref<MemoryManagerResource> get_memory_manager_resource() const { return memory_manager_resource_; }

    void set_task_graph_resource(const godot::Ref<TaskGraphResource> &p_graph);
    [[nodiscard]] godot::Ref<TaskGraphResource> get_task_graph_resource() const { return task_graph_resource_; }

    void set_flow_field(const godot::Ref<NavigationFlowFieldResource> &p_flow);
    [[nodiscard]] godot::Ref<NavigationFlowFieldResource> get_flow_field() const { return flow_field_; }

    void set_influence_map(const godot::Ref<NavigationInfluenceMapResource> &p_inf);
    [[nodiscard]] godot::Ref<NavigationInfluenceMapResource> get_influence_map() const { return influence_map_; }

    void set_navigation_map_rid(const godot::RID &p_rid) { navigation_map_rid_ = p_rid; }
    [[nodiscard]] godot::RID get_navigation_map_rid() const { return navigation_map_rid_; }

    void set_max_agents(int p_max);
    [[nodiscard]] int get_max_agents() const { return max_agents_; }

    void set_steering_mode(int p_mode);
    [[nodiscard]] int get_steering_mode() const { return steering_mode_; }

    void set_space_mode(int p_mode);
    [[nodiscard]] int get_space_mode() const { return space_mode_; }

    void set_neighbor_radius(float p_radius);
    [[nodiscard]] float get_neighbor_radius() const { return neighbor_radius_; }

    void set_separation_radius(float p_radius);
    [[nodiscard]] float get_separation_radius() const { return separation_radius_; }

    void set_separation_weight(float p_weight) { separation_weight_ = p_weight; }
    [[nodiscard]] float get_separation_weight() const { return separation_weight_; }

    void set_alignment_weight(float p_weight) { alignment_weight_ = p_weight; }
    [[nodiscard]] float get_alignment_weight() const { return alignment_weight_; }

    void set_cohesion_weight(float p_weight) { cohesion_weight_ = p_weight; }
    [[nodiscard]] float get_cohesion_weight() const { return cohesion_weight_; }

    void set_flow_weight(float p_weight) { flow_weight_ = p_weight; }
    [[nodiscard]] float get_flow_weight() const { return flow_weight_; }

    void set_influence_weight(float p_weight) { influence_weight_ = p_weight; }
    [[nodiscard]] float get_influence_weight() const { return influence_weight_; }

    void set_orca_time_horizon(float p_horizon);
    [[nodiscard]] float get_orca_time_horizon() const { return orca_time_horizon_; }

    void set_auto_step_physics(bool p_enabled);
    [[nodiscard]] bool get_auto_step_physics() const { return auto_step_physics_; }

    void set_parallel_execution(bool p_enabled) { parallel_execution_ = p_enabled; }
    [[nodiscard]] bool get_parallel_execution() const { return parallel_execution_; }

    void set_parallel_min_batch_size(int p_min_batch);
    [[nodiscard]] int get_parallel_min_batch_size() const { return parallel_min_batch_size_; }

    // --- Runtime Coordination API ---
    bool initialize_navigation();
    [[nodiscard]] godot::RID resolve_default_navigation_map();

    int register_agent(
        const godot::Vector3 &p_pos,
        const godot::Vector3 &p_vel = godot::Vector3(),
        float p_radius = 0.5f,
        float p_max_speed = 5.0f,
        int64_t p_navigation_layers = 1
    );
    bool unregister_agent(int p_slot);
    void clear_agents();

    void set_agent_goal(int p_slot, const godot::Vector3 &p_goal);
    void set_agent_preferred_velocity(int p_slot, const godot::Vector3 &p_pref_vel);
    void set_agent_position(int p_slot, const godot::Vector3 &p_pos);
    [[nodiscard]] godot::Vector3 get_agent_position(int p_slot) const;
    [[nodiscard]] godot::Vector3 get_agent_velocity(int p_slot) const;
    [[nodiscard]] int get_active_agent_count() const;

    [[nodiscard]] godot::PackedVector3Array get_all_agent_positions() const;
    [[nodiscard]] godot::PackedVector3Array get_all_agent_velocities() const;

    int refresh_dirty_paths(bool p_optimize = true);
    void step_navigation(float p_dt);

    [[nodiscard]] godot::Dictionary get_buffer_manifest() const;
    [[nodiscard]] godot::Dictionary get_last_tick_telemetry() const;

    // --- C++ Direct Accessors ---
    [[nodiscard]] core::NavigationDOD *get_navigation_dod() const noexcept { return nav_dod_.get(); }
};

} // namespace ideam::godot_ext

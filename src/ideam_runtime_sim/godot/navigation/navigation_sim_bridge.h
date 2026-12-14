#pragma once

/**
 * @file navigation_sim_bridge.h
 * @brief Coarse `IDEAM_RUNTIME_SIM_API` Godot bridge connecting `NavigationServer3D`/`NavigationServer2D`,
 *        DOD flow fields, influence maps, and Boids/ORCA crowd steering with `WorkerThreadPool` batching.
 */

#include "export.h"
#include "core/navigation/navigation_common.h"
#include "core/navigation/navigation_ops.h"
#include "godot/navigation/navigation_flow_field_resource.h"
#include "godot/navigation/navigation_influence_map_resource.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Thread-safe Godot bridge for batched NavigationServer queries and `WorkerThreadPool` crowd steering.
 */
class IDEAM_RUNTIME_SIM_API NavigationSimBridge : public godot::RefCounted {
    GDCLASS(NavigationSimBridge, godot::RefCounted)

public:
    enum NavigationSpaceModeConst : int64_t {
        NAV_SPACE_3D_XZ   = 0,
        NAV_SPACE_2D_XY   = 1,
        NAV_SPACE_3D_FULL = 2
    };

    enum CrowdSteeringModeConst : int64_t {
        STEERING_BOIDS             = 0,
        STEERING_ORCA              = 1,
        STEERING_HYBRID_BOIDS_ORCA = 2,
        STEERING_FLOW_ONLY         = 3
    };

    enum InfluenceDecayModeConst : int64_t {
        INFLUENCE_DECAY_EXPONENTIAL = 0,
        INFLUENCE_DECAY_LINEAR      = 1
    };

    enum NavServerSyncDirConst : int64_t {
        NAV_SYNC_PULL_FROM_SERVER = 0,
        NAV_SYNC_PUSH_TO_SERVER   = 1
    };

private:
    bool parallel_execution_     = true;
    int parallel_min_batch_size_ = 64;

    double last_batch_ms_        = 0.0;
    int64_t last_element_count_  = 0;
    int32_t last_chunk_count_    = 0;
    bool last_used_worker_pool_  = false;

    enum class WorkerOp : uint8_t {
        NONE = 0,
        PATHS_3D,
        PATHS_2D,
        SNAP_3D,
        CROWD_STEER
    };

    struct WorkerState {
        WorkerOp op = WorkerOp::NONE;
        int32_t chunk_size = 64;
        int64_t total_count = 0;

        // Path / Snap inputs & disjoint per-item outputs
        godot::RID map_rid;
        bool optimize_path = true;
        uint32_t navigation_layers = 1u;
        const godot::Vector3 *starts_3d = nullptr;
        const godot::Vector3 *targets_3d = nullptr;
        std::vector<godot::PackedVector3Array> *paths_3d_out = nullptr;
        godot::Vector3 *snap_3d_out = nullptr;

        const godot::Vector2 *starts_2d = nullptr;
        const godot::Vector2 *targets_2d = nullptr;
        std::vector<godot::PackedVector2Array> *paths_2d_out = nullptr;

        // Crowd steering inputs & disjoint outputs
        const glm::vec3 *pos = nullptr;
        const glm::vec3 *vel = nullptr;
        const glm::vec3 *pref_vel = nullptr;
        const float *radii = nullptr;
        const float *max_speeds = nullptr;
        const core::navigation::CrowdSpatialGrid *spatial_grid = nullptr;
        core::CrowdSteeringParamsPOD steering_params{};
        const glm::vec2 *flow_vectors = nullptr;
        const core::FlowFieldGridDescPOD *flow_desc = nullptr;
        const float *influence_values = nullptr;
        const core::InfluenceMapDescPOD *influence_desc = nullptr;
        glm::vec3 *out_pos = nullptr;
        glm::vec3 *out_vel = nullptr;
    };
    WorkerState worker_state_{};

    void _dispatch_worker_chunk(int32_t p_chunk_index);

protected:
    static void _bind_methods();

public:
    NavigationSimBridge() = default;
    ~NavigationSimBridge() override = default;

    void set_parallel_execution(bool p_enabled) { parallel_execution_ = p_enabled; }
    [[nodiscard]] bool get_parallel_execution() const { return parallel_execution_; }

    void set_parallel_min_batch_size(int p_min_batch);
    [[nodiscard]] int get_parallel_min_batch_size() const { return parallel_min_batch_size_; }

    /**
     * @brief Queries batched 3D paths from `NavigationServer3D` (parallelized across `WorkerThreadPool`).
     */
    [[nodiscard]] godot::Dictionary batch_query_paths_3d(
        const godot::RID &p_map_rid,
        const godot::PackedVector3Array &p_starts,
        const godot::PackedVector3Array &p_targets,
        bool p_optimize = true,
        int64_t p_navigation_layers = 1
    );

    /**
     * @brief Queries batched 2D paths from `NavigationServer2D` (parallelized across `WorkerThreadPool`).
     */
    [[nodiscard]] godot::Dictionary batch_query_paths_2d(
        const godot::RID &p_map_rid,
        const godot::PackedVector2Array &p_starts,
        const godot::PackedVector2Array &p_targets,
        bool p_optimize = true,
        int64_t p_navigation_layers = 1
    );

    /**
     * @brief Projects a batch of 3D positions onto the closest navmesh surface point via `NavigationServer3D`.
     */
    [[nodiscard]] godot::PackedVector3Array batch_snap_to_navmesh_3d(
        const godot::RID &p_map_rid,
        const godot::PackedVector3Array &p_positions
    );

    /**
     * @brief Pushes DOD positions/velocities to `NavigationServer3D` agent RIDs, or snaps positions
     *        from `p_map_rid` when `p_direction == NAV_SYNC_PULL_FROM_SERVER`.
     */
    [[nodiscard]] godot::Dictionary sync_agents_with_nav_server_3d(
        const godot::TypedArray<godot::RID> &p_agent_rids,
        const godot::PackedVector3Array &p_positions,
        const godot::PackedVector3Array &p_velocities,
        int64_t p_direction = NAV_SYNC_PUSH_TO_SERVER,
        const godot::RID &p_map_rid = godot::RID()
    );

    /**
     * @brief Runs Boids, 2D ORCA, Hybrid Boids+ORCA, or Flow-Only steering + integration over
     *        contiguous packed arrays using `WorkerThreadPool` range batching.
     */
    [[nodiscard]] godot::Dictionary step_crowd_steering_batch(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedVector3Array &p_velocities,
        const godot::PackedVector3Array &p_preferred_velocities,
        const godot::PackedFloat32Array &p_radii,
        const godot::PackedFloat32Array &p_max_speeds,
        float p_dt,
        int64_t p_steering_mode = STEERING_HYBRID_BOIDS_ORCA,
        int64_t p_space_mode = NAV_SPACE_3D_XZ,
        float p_neighbor_radius = 4.0f,
        float p_separation_radius = 1.25f,
        float p_separation_weight = 1.5f,
        float p_alignment_weight = 0.6f,
        float p_cohesion_weight = 0.4f,
        float p_orca_time_horizon = 2.0f,
        const godot::Ref<NavigationFlowFieldResource> &p_flow_field = godot::Ref<NavigationFlowFieldResource>(),
        float p_flow_weight = 1.0f,
        const godot::Ref<NavigationInfluenceMapResource> &p_influence_map = godot::Ref<NavigationInfluenceMapResource>(),
        float p_influence_weight = 0.0f
    );

    /**
     * @brief Returns telemetry from the most recent batch operation (`duration_ms`, `element_count`, `chunk_count`, `used_worker_pool`).
     */
    [[nodiscard]] godot::Dictionary get_last_batch_telemetry() const;
};

} // namespace ideam::godot_ext

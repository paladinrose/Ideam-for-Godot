#pragma once

/**
 * @file navigation_dod.h
 * @brief Master C++26 DOD coordinator for the `IdeamNavigation` domain (`ideam_runtime_sim`).
 *
 * Owns/shares a `MemoryManagerDOD` and `TaskGraphDOD`, allocates contiguous SoA agent,
 * flow-field, and ping-pong influence-map buffers, maintains an O(1) slot allocator and
 * reusable `CrowdSpatialGrid`, and provides thread-safe chunk kernels for `WorkerThreadPool`.
 */

#include "export.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/navigation/navigation_common.h"
#include "core/navigation/navigation_ops.h"

#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace ideam::core {

class TaskGraphDOD;

/**
 * @brief Configurable row capacities for `NavigationDOD` arenas.
 */
struct NavigationBufferCapacities {
    uint32_t max_agents          = 4096u;
    uint32_t max_flow_cells      = 65536u;
    uint32_t max_influence_cells = 65536u;
    uint32_t max_waypoints       = 32768u;
};

/**
 * @brief Directory of `MemoryManagerDOD` buffer IDs managed by `NavigationDOD`.
 */
struct NavigationBufferManifest {
    uint32_t agent_state_pod_buffer_id          = INVALID_ID;
    uint32_t agent_position_buffer_id           = INVALID_ID;
    uint32_t agent_velocity_buffer_id           = INVALID_ID;
    uint32_t agent_preferred_velocity_buffer_id = INVALID_ID;
    uint32_t agent_output_velocity_buffer_id    = INVALID_ID;
    uint32_t agent_goal_buffer_id               = INVALID_ID;
    uint32_t agent_radius_buffer_id             = INVALID_ID;
    uint32_t agent_max_speed_buffer_id          = INVALID_ID;
    uint32_t agent_flags_buffer_id              = INVALID_ID;
    uint32_t agent_layers_buffer_id             = INVALID_ID;

    uint32_t flow_cost_buffer_id                = INVALID_ID;
    uint32_t flow_integration_buffer_id         = INVALID_ID;
    uint32_t flow_vector_buffer_id              = INVALID_ID;

    uint32_t influence_a_buffer_id              = INVALID_ID;
    uint32_t influence_b_buffer_id              = INVALID_ID;

    [[nodiscard]] constexpr bool is_initialized() const noexcept {
        return agent_position_buffer_id != INVALID_ID &&
               agent_velocity_buffer_id != INVALID_ID &&
               agent_output_velocity_buffer_id != INVALID_ID &&
               agent_flags_buffer_id != INVALID_ID;
    }
};

/**
 * @brief Lightweight O(1) free-list slot allocator internal to `NavigationDOD` (zero `games` dep).
 */
class NavSlotAllocator {
private:
    std::vector<uint32_t> free_list_;
    std::vector<uint8_t> active_bitmap_;
    uint32_t capacity_        = 0u;
    uint32_t high_water_mark_ = 0u;
    uint32_t active_count_    = 0u;

public:
    void initialize(uint32_t p_capacity);
    void clear() noexcept;
    [[nodiscard]] uint32_t allocate();
    bool release(uint32_t p_slot) noexcept;

    [[nodiscard]] bool is_valid(uint32_t p_slot) const noexcept {
        return p_slot < high_water_mark_ && p_slot < active_bitmap_.size() && active_bitmap_[p_slot] != 0u;
    }
    [[nodiscard]] uint32_t get_capacity() const noexcept { return capacity_; }
    [[nodiscard]] uint32_t get_high_water_mark() const noexcept { return high_water_mark_; }
    [[nodiscard]] uint32_t get_active_count() const noexcept { return active_count_; }
};

/**
 * @brief Master C++26 DOD coordinator for `IdeamNavigation`.
 */
class IDEAM_RUNTIME_SIM_API NavigationDOD {
private:
    std::shared_ptr<MemoryManagerDOD> memory_manager_;
    std::shared_ptr<TaskGraphDOD> default_task_graph_;

    NavigationBufferCapacities capacities_{};
    NavigationBufferManifest manifest_{};
    NavSlotAllocator agent_allocator_;

    navigation::CrowdSpatialGrid spatial_grid_{};
    FlowFieldGridDescPOD flow_desc_{};
    InfluenceMapDescPOD influence_desc_{};
    CrowdSteeringParamsPOD steering_params_{};
    uint8_t influence_read_index_ = 0u;

    template <typename T>
    [[nodiscard]] T *_get_column_ptr(uint32_t p_buffer_id) const noexcept {
        if (!memory_manager_ || p_buffer_id == INVALID_ID) {
            return nullptr;
        }
        MemoryBufferPOD *buf = memory_manager_->get_buffer(p_buffer_id);
        if (!buf || !buf->master_block_ptr) {
            return nullptr;
        }
        return reinterpret_cast<T *>(buf->master_block_ptr + buf->memory_offset);
    }

    void _sync_buffer_count(uint32_t p_buffer_id, uint32_t p_count) noexcept;

public:
    explicit NavigationDOD(
        std::shared_ptr<MemoryManagerDOD> p_memory_manager = nullptr,
        const NavigationBufferCapacities &p_capacities = NavigationBufferCapacities{}
    );
    ~NavigationDOD() = default;

    NavigationDOD(const NavigationDOD &) = delete;
    NavigationDOD &operator=(const NavigationDOD &) = delete;
    NavigationDOD(NavigationDOD &&) noexcept = default;
    NavigationDOD &operator=(NavigationDOD &&) noexcept = default;

    // --- Buffer Initialization & Management ---
    bool initialize_buffers(const NavigationBufferCapacities &p_capacities = NavigationBufferCapacities{});
    void reset_agents() noexcept;
    void sync_selection_ranges() noexcept;

    [[nodiscard]] std::shared_ptr<MemoryManagerDOD> get_memory_manager() const noexcept { return memory_manager_; }
    [[nodiscard]] MemoryManagerDOD *get_memory_manager_raw() const noexcept { return memory_manager_.get(); }
    [[nodiscard]] std::shared_ptr<TaskGraphDOD> get_default_task_graph() const noexcept { return default_task_graph_; }
    void set_default_task_graph(std::shared_ptr<TaskGraphDOD> p_graph) noexcept { default_task_graph_ = std::move(p_graph); }

    [[nodiscard]] const NavigationBufferCapacities &get_capacities() const noexcept { return capacities_; }
    [[nodiscard]] const NavigationBufferManifest &get_buffer_manifest() const noexcept { return manifest_; }

    /**
     * @brief Populates a Godot `Dictionary` with `NavigationBufferManifest` buffer IDs so
     *        `TaskGraphResource` tasks bind directly to `NavigationDOD` buffers.
     */
    void populate_task_buffer_dictionary(godot::Dictionary &r_props, bool p_overwrite_existing = false) const;

    // --- O(1) Agent Lifecycle ---
    [[nodiscard]] uint32_t allocate_agent(const NavAgentStatePOD &p_initial = NavAgentStatePOD{});
    bool free_agent(uint32_t p_slot) noexcept;
    [[nodiscard]] bool is_agent_valid(uint32_t p_slot) const noexcept { return agent_allocator_.is_valid(p_slot); }
    [[nodiscard]] uint32_t get_active_agent_count() const noexcept { return agent_allocator_.get_active_count(); }
    [[nodiscard]] uint32_t get_agent_high_water_mark() const noexcept { return agent_allocator_.get_high_water_mark(); }

    // --- Direct SoA Column Pointers ---
    [[nodiscard]] NavAgentStatePOD *get_agent_states_ptr() const noexcept { return _get_column_ptr<NavAgentStatePOD>(manifest_.agent_state_pod_buffer_id); }
    [[nodiscard]] glm::vec3 *get_positions_ptr() const noexcept { return _get_column_ptr<glm::vec3>(manifest_.agent_position_buffer_id); }
    [[nodiscard]] glm::vec3 *get_velocities_ptr() const noexcept { return _get_column_ptr<glm::vec3>(manifest_.agent_velocity_buffer_id); }
    [[nodiscard]] glm::vec3 *get_preferred_velocities_ptr() const noexcept { return _get_column_ptr<glm::vec3>(manifest_.agent_preferred_velocity_buffer_id); }
    [[nodiscard]] glm::vec3 *get_output_velocities_ptr() const noexcept { return _get_column_ptr<glm::vec3>(manifest_.agent_output_velocity_buffer_id); }
    [[nodiscard]] glm::vec3 *get_goals_ptr() const noexcept { return _get_column_ptr<glm::vec3>(manifest_.agent_goal_buffer_id); }
    [[nodiscard]] float *get_radii_ptr() const noexcept { return _get_column_ptr<float>(manifest_.agent_radius_buffer_id); }
    [[nodiscard]] float *get_max_speeds_ptr() const noexcept { return _get_column_ptr<float>(manifest_.agent_max_speed_buffer_id); }
    [[nodiscard]] uint32_t *get_flags_ptr() const noexcept { return _get_column_ptr<uint32_t>(manifest_.agent_flags_buffer_id); }
    [[nodiscard]] uint32_t *get_layers_ptr() const noexcept { return _get_column_ptr<uint32_t>(manifest_.agent_layers_buffer_id); }

    // --- Flow Field & Influence Map Arenas ---
    bool configure_flow_field(const FlowFieldGridDescPOD &p_desc, uint8_t p_default_cost = FLOW_CELL_MIN_COST);
    bool bake_flow_field(std::span<const int32_t> p_goal_cells);
    [[nodiscard]] const FlowFieldGridDescPOD &get_flow_desc() const noexcept { return flow_desc_; }
    [[nodiscard]] uint8_t *get_flow_costs_ptr() const noexcept { return _get_column_ptr<uint8_t>(manifest_.flow_cost_buffer_id); }
    [[nodiscard]] float *get_flow_integration_ptr() const noexcept { return _get_column_ptr<float>(manifest_.flow_integration_buffer_id); }
    [[nodiscard]] glm::vec2 *get_flow_vectors_ptr() const noexcept { return _get_column_ptr<glm::vec2>(manifest_.flow_vector_buffer_id); }

    bool configure_influence_map(const InfluenceMapDescPOD &p_desc, float p_initial_value = 0.0f);
    void stamp_influence(std::span<const InfluenceStampPOD> p_stamps) noexcept;
    void swap_influence_buffers() noexcept { influence_read_index_ ^= 1u; }
    [[nodiscard]] const InfluenceMapDescPOD &get_influence_desc() const noexcept { return influence_desc_; }
    [[nodiscard]] float *get_influence_read_ptr() const noexcept {
        return _get_column_ptr<float>(influence_read_index_ == 0u ? manifest_.influence_a_buffer_id : manifest_.influence_b_buffer_id);
    }
    [[nodiscard]] float *get_influence_write_ptr() const noexcept {
        return _get_column_ptr<float>(influence_read_index_ == 0u ? manifest_.influence_b_buffer_id : manifest_.influence_a_buffer_id);
    }

    // --- Crowd Spatial Grid & Thread-Safe Chunk Dispatch ---
    void set_steering_params(const CrowdSteeringParamsPOD &p_params) noexcept { steering_params_ = p_params; }
    [[nodiscard]] const CrowdSteeringParamsPOD &get_steering_params() const noexcept { return steering_params_; }

    void rebuild_crowd_spatial_grid();
    void step_crowd_steering_chunk(
        size_t p_start,
        size_t p_count,
        const CrowdSteeringParamsPOD &p_params,
        const glm::vec2 *p_ext_flow = nullptr,
        const FlowFieldGridDescPOD *p_ext_flow_desc = nullptr,
        const float *p_ext_influence = nullptr,
        const InfluenceMapDescPOD *p_ext_influence_desc = nullptr
    ) const noexcept;
    void commit_velocity_outputs_and_integrate(float p_dt) noexcept;
    void integrate_agents_chunk(size_t p_start, size_t p_count, float p_dt) noexcept;
    void step_influence_rows_chunk(int32_t p_row_start, int32_t p_row_end, float p_dt) noexcept;
};

} // namespace ideam::core

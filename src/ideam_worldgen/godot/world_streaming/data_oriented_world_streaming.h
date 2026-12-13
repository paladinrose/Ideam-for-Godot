#pragma once

/**
 * @file data_oriented_world_streaming.h
 * @brief Godot `Resource` bridge for `WorldStreamingDOD` (`src/ideam_worldgen/godot/world_streaming/`).
 */

#include "export.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/tasks/task_graph_resource.h"
#include "godot/world_streaming/world_streaming_dod.h"
#include "godot/world_streaming/world_streaming_settings_resource.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/plane.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <memory>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Godot `Resource` bridging `MemoryManagerResource`, `TaskGraphResource`, and
 *        `WorldStreamingSettingsResource` to `WorldStreamingDOD`.
 */
class IDEAM_WORLDGEN_API DataOrientedWorldStreaming : public godot::Resource {
    GDCLASS(DataOrientedWorldStreaming, godot::Resource)

private:
    std::unique_ptr<core::WorldStreamingDOD> dod_engine_;

    godot::Ref<MemoryManagerResource> memory_manager_resource_;
    godot::Ref<TaskGraphResource> task_graph_resource_;
    godot::Ref<WorldStreamingSettingsResource> settings_;

    std::vector<core::InstanceTransformPOD> staged_instances_;
    std::vector<core::HLODClusterPOD> staged_hlod_clusters_;
    std::vector<core::ParticleEmitterPOD> staged_emitters_;
    bool render_staging_dirty_ = false;

protected:
    static void _bind_methods();

public:
    DataOrientedWorldStreaming();
    ~DataOrientedWorldStreaming() override = default;

    [[nodiscard]] core::WorldStreamingDOD *get_dod_engine() const noexcept { return dod_engine_.get(); }

    void set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem);
    [[nodiscard]] godot::Ref<MemoryManagerResource> get_memory_manager_resource() const { return memory_manager_resource_; }

    void set_task_graph_resource(const godot::Ref<TaskGraphResource> &p_graph);
    [[nodiscard]] godot::Ref<TaskGraphResource> get_task_graph_resource() const { return task_graph_resource_; }

    void set_settings(const godot::Ref<WorldStreamingSettingsResource> &p_settings);
    [[nodiscard]] godot::Ref<WorldStreamingSettingsResource> get_settings() const { return settings_; }

    /** @brief Allocates the 12 kernel buffers and per-channel payload buffers in `MemoryManagerResource`. */
    bool initialize_streaming();

    /** @brief Rebuilds kernel config, channels, pager backends, and default cells from `settings`. */
    bool rebuild_from_settings();

    void build_spatial_grid(const godot::Vector3i &p_radius);
    void build_scalar_cells(float p_min_val, float p_max_val, float p_step);
    int register_cell(int64_t p_cell_id, const godot::Vector3i &p_coord, float p_scalar_coord = 0.0f);
    void set_graph_edges(const godot::PackedInt32Array &p_from_slots, const godot::PackedInt32Array &p_to_slots);

    void set_target_spatial(int p_index, const godot::Vector3 &p_pos, const godot::Vector3 &p_vel, float p_radius, float p_weight);
    void set_target_scalar(int p_index, float p_value, float p_rate, float p_radius, float p_weight);
    void set_target_graph_node(int p_index, int64_t p_node_id, float p_weight);
    void set_custom_relevance(int p_cell_slot, float p_score);

    int add_instance(
        int p_cell_slot,
        int p_pool_id,
        const godot::Transform3D &p_xform,
        float p_bounding_radius = 1.0f,
        int p_lod_mask = 15,
        bool p_is_hlod_proxy = false
    );
    void clear_instances();

    int add_hlod_cluster(
        int p_pool_id,
        const godot::Vector3i &p_coord,
        const godot::AABB &p_aabb,
        float p_activation_dist,
        int p_child_begin,
        int p_child_count,
        int p_level = 0
    );
    void clear_hlod_clusters();

    int add_particle_emitter(int p_cell_slot, int p_pool_id, const godot::Transform3D &p_xform);
    void clear_particle_emitters();

    void set_camera_frustum(const godot::TypedArray<godot::Plane> &p_planes, const godot::Vector3 &p_camera_pos);
    [[nodiscard]] godot::Dictionary get_render_stats() const;

    bool execute_pipeline_direct(int p_stage_mask = static_cast<int>(core::WS_STAGE_KERNEL_PIPELINE_MASK));
    void pump_async_pager();

    [[nodiscard]] godot::Array pop_streaming_requests();
    bool push_streaming_completion(
        int p_channel_id,
        int p_cell_slot,
        int64_t p_cell_id,
        int p_op_kind,
        int p_achieved_tier,
        int p_status_code
    );

    [[nodiscard]] godot::PackedByteArray read_channel_page_bytes(int p_channel_id, int p_page_index);
    bool write_channel_page_bytes(int p_channel_id, int p_page_index, const godot::PackedByteArray &p_data, bool p_mark_dirty = true);
    [[nodiscard]] godot::Dictionary get_channel_paged_stats(int p_channel_id) const;

    [[nodiscard]] godot::Array read_cells_as_dicts() const;
    [[nodiscard]] godot::Array read_channel_states_as_dicts(int p_channel_id) const;
};

} // namespace ideam::godot_ext

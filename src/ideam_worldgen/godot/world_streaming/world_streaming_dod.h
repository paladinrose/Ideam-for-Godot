#pragma once

/**
 * @file world_streaming_dod.h
 * @brief DOD Orchestrator for `IdeamWorldStreaming` (`src/ideam_worldgen/godot/world_streaming/`).
 *
 * Bridges `WorldStreamingKernelCore`, `MemoryManagerDOD` (`RING`, `PAGED`, `TILED_SOA`),
 * `StreamingAsyncPager`, and `IStreamingChannelHandler` implementations.
 */

#include "export.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/streaming/i_streaming_channel_handler.h"
#include "core/streaming/i_streaming_pager_backend.h"
#include "core/world_streaming/streaming_async_pager.h"
#include "core/world_streaming/world_streaming_dod_common.h"
#include "core/world_streaming/world_streaming_kernel_core.h"

#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

namespace ideam::core {

class TaskGraphDOD;

/**
 * @brief DOD arena staging, request/completion ring dispatch, and async pager pump for world streaming.
 */
class IDEAM_WORLDGEN_API WorldStreamingDOD {
private:
    MemoryManagerDOD *memory_manager_ = nullptr;
    TaskGraphDOD *task_graph_         = nullptr;

    WorldStreamingBufferCapacities capacities_{};
    WorldStreamingBufferManifest manifest_{};
    WorldStreamingRenderCapacities render_capacities_{};
    WorldStreamingRenderBufferManifest render_manifest_{};
    WorldStreamingPipelineTopology topology_{};
    WorldStreamingNodeExecutionConfig exec_config_{};

    WorldStreamingKernelCore kernel_{};
    StreamingAsyncPager async_pager_{256u};

    std::unordered_map<uint32_t, IStreamingChannelHandler *> handlers_by_type_;
    std::vector<uint32_t> channel_buffer_ids_;
    std::vector<std::shared_ptr<IStreamingPagerBackend>> channel_backends_;

    bool _ensure_channel_state_row_count(uint32_t p_cell_count, uint32_t p_channel_count);

public:
    WorldStreamingDOD() = default;
    ~WorldStreamingDOD();

    void bind_execution_context(MemoryManagerDOD *p_mem, TaskGraphDOD *p_graph) noexcept {
        memory_manager_ = p_mem;
        task_graph_     = p_graph;
    }

    [[nodiscard]] MemoryManagerDOD *memory_manager() const noexcept { return memory_manager_; }
    [[nodiscard]] TaskGraphDOD *task_graph() const noexcept { return task_graph_; }

    [[nodiscard]] WorldStreamingKernelCore &kernel() noexcept { return kernel_; }
    [[nodiscard]] const WorldStreamingKernelCore &kernel() const noexcept { return kernel_; }

    [[nodiscard]] StreamingAsyncPager &async_pager() noexcept { return async_pager_; }

    void set_capacities(const WorldStreamingBufferCapacities &p_caps) noexcept { capacities_ = p_caps; }
    [[nodiscard]] const WorldStreamingBufferCapacities &get_capacities() const noexcept { return capacities_; }

    [[nodiscard]] const WorldStreamingBufferManifest &get_manifest() const noexcept { return manifest_; }
    [[nodiscard]] uint32_t get_buffer_id(WorldStreamingBufferSlot p_slot) const noexcept {
        return manifest_.get(p_slot);
    }

    [[nodiscard]] const WorldStreamingRenderBufferManifest &get_render_manifest() const noexcept { return render_manifest_; }
    [[nodiscard]] uint32_t get_render_buffer_id(WorldStreamingRenderBufferSlot p_slot) const noexcept {
        return render_manifest_.get(p_slot);
    }
    [[nodiscard]] bool has_render_buffers() const noexcept {
        return render_manifest_.has(WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD) &&
               render_manifest_.has(WorldStreamingRenderBufferSlot::INSTANCE_BATCH_FLOATS);
    }

    // --- Initialization & Channel Binding ---
    bool initialize_dod_buffers(MemoryManagerDOD *p_mem, const WorldStreamingBufferCapacities &p_caps);
    bool initialize_render_buffers(const WorldStreamingRenderCapacities &p_caps = {});
    bool allocate_channel_buffers();
    void attach_channel_backend(uint32_t p_channel_id, std::shared_ptr<IStreamingPagerBackend> p_backend);
    void register_channel_handler(IStreamingChannelHandler *p_handler);
    void unregister_channel_handler(uint32_t p_channel_type_hash);
    [[nodiscard]] uint32_t get_channel_buffer_id(uint32_t p_channel_id) const noexcept;
    [[nodiscard]] uint32_t find_first_channel_id_by_type(uint32_t p_type_hash) const noexcept;

    // --- CPU -> DOD Staging ---
    bool stage_all_to_dod();
    bool stage_targets_to_dod();
    bool stage_custom_relevance_to_dod();
    bool stage_frustum(const StreamingFrustumPOD &p_frustum);
    bool stage_instance_pools(std::span<const InstancePoolPOD> p_pools);
    bool stage_instances(std::span<const InstanceTransformPOD> p_instances);
    bool stage_hlod_clusters(std::span<const HLODClusterPOD> p_clusters);
    bool stage_particle_pools(std::span<const ParticlePoolPOD> p_pools);
    bool stage_particle_emitters(std::span<const ParticleEmitterPOD> p_emitters);

    // --- Direct Kernel & Render Execution (`WS1`..`WS8`) ---
    bool execute_pipeline_direct(uint32_t p_stage_mask = WS_STAGE_KERNEL_PIPELINE_MASK);

    // --- Ring Queues, Async Pager Pump & Handler Sync ---
    void dispatch_pending_requests(std::vector<StreamingRequestPOD> *r_unhandled = nullptr);
    void pump_async_pager(std::vector<StreamingCompletionPOD> *r_completions_out = nullptr);
    bool push_completion(const StreamingCompletionPOD &p_completion);
    void sync_channel_handlers();

    // --- Typed Paged Channel Accessors (`PagedView` / `paged_grant_accessor.h`) ---
    [[nodiscard]] bool read_channel_page(
        uint32_t p_channel_id,
        uint32_t p_page_index,
        std::vector<uint8_t> &r_out_bytes
    );
    bool write_channel_page(
        uint32_t p_channel_id,
        uint32_t p_page_index,
        std::span<const uint8_t> p_bytes,
        bool p_mark_dirty = true
    );
    [[nodiscard]] PagedBufferStats get_channel_paged_stats(uint32_t p_channel_id) const;

    // --- Readback Helpers ---
    void read_cell_records(std::vector<StreamingCellRecordPOD> &r_out) const;
    void read_channel_states(uint32_t p_channel_id, std::vector<StreamingCellChannelStatePOD> &r_out) const;
    void read_instance_pools(std::vector<InstancePoolPOD> &r_out) const;
    void read_instances(std::vector<InstanceTransformPOD> &r_out) const;
    void read_hlod_clusters(std::vector<HLODClusterPOD> &r_out) const;
    void read_particle_pools(std::vector<ParticlePoolPOD> &r_out) const;
    void read_particle_emitters(std::vector<ParticleEmitterPOD> &r_out) const;
    void pop_all_requests(std::vector<StreamingRequestPOD> &r_out);
};

} // namespace ideam::core

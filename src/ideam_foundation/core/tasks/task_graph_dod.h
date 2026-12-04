#pragma once

#include "export.h"
#include "core/memory/memory_graph_dod.h"
#include "core/memory/memory_common.h"
#include "i_native_task.h"

#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/image.hpp>

#include <vector>
#include <memory>
#include <span>

namespace ideam::core {

enum class TaskTypeDOD : uint8_t {
    GODOT_REFLECTION, 
    NATIVE_CPU,       
    COMPUTE_GPU,
    QUERY_CULLER
};

struct TaskPortMetadata {
    DataType type = DataType::FLOAT32;
    uint32_t buffer_id = INVALID_ID;
    uint32_t column_id = 0;
    uint32_t byte_size = 0;
};

struct TaskPortConnectionDOD {
    void* src_ptr = nullptr;
    void* dst_ptr = nullptr;
    uint32_t byte_size = 0;
};

struct TaskCPUMetadata {
    godot::Object* reflection_target = nullptr;
    godot::StringName execution_method; 
    INativeTask* native_interface = nullptr;
};

struct TaskGPUMetadata {
    godot::RID pipeline_rid;
    uint32_t dispatch_x = 1;
    uint32_t dispatch_y = 1;
    uint32_t dispatch_z = 1;
};

struct TaskPortOffsets {
    uint32_t offset = 0;
    uint32_t count = 0;
};

/**
 * WaveDispatchState
 * Zero-allocation state bridge read by WorkerThreadPool worker threads during a wave.
 * Guaranteed immutable while add_group_task() is in flight and synchronized by
 * wait_for_group_task_completion() before returning from _batch_execute_wave().
 */
/**
 * WaveTelemetryPOD
 * Per-wave execution telemetry captured with zero heap allocations per tick.
 */
struct WaveTelemetryPOD {
    uint32_t wave_index = 0;
    uint32_t cpu_node_count = 0;
    uint32_t gpu_node_count = 0;
    uint32_t reflection_node_count = 0;
    double cpu_worker_ms = 0.0;
    double gpu_dispatch_ms = 0.0;
    double reflection_ms = 0.0;
    uint32_t tier2_command_count = 0;
    bool used_worker_pool = false;
};

struct GraphTickTelemetryPOD {
    double total_tick_ms = 0.0;
    uint32_t wave_count = 0;
    uint32_t tier1_command_count = 0;
    uint32_t tier2_command_count = 0;
};

struct WaveDispatchState {
    enum class Mode : uint8_t {
        WAVE_NODES,        // Each group element index executes wave_cpu_indices[index]
        SINGLE_NODE_RANGE  // Each group element index executes a cache-line-aligned chunk of range_node_id
    };

    Mode mode = Mode::WAVE_NODES;
    const NodeID* wave_nodes = nullptr;
    void** workspaces = nullptr;
    double delta = 0.0;

    // Intra-task range slicing parameters (Mode::SINGLE_NODE_RANGE)
    NodeID range_node_id = INVALID_ID;
    uint32_t range_wave_slot = 0;
    int64_t range_total_elements = 0;
    int64_t range_chunk_size = 64;
};

class IDEAM_FOUNDATION_API TaskGraphDOD : public MemoryGraphDOD {
public:
    // Minimum element count before slicing a single heavy NATIVE_CPU node across WorkerThreadPool.
    static constexpr int64_t PARALLEL_MIN_ELEMENTS = 2048;
    // Chunk granularity aligned to 64 elements to eliminate false sharing across worker threads.
    static constexpr int64_t PARALLEL_CHUNK_ALIGN  = 64;

protected:
    std::vector<TaskTypeDOD> task_types;
    std::vector<TaskCPUMetadata> cpu_metadata;
    std::vector<TaskGPUMetadata> gpu_metadata;

    // --- Lifecycle Management ---
    std::vector<std::unique_ptr<INativeTask>> owned_native_tasks;

    // --- CSR Flattened Port Mappings ---
    std::vector<TaskPortOffsets> input_port_meta;
    std::vector<TaskPortMetadata> input_port_data;

    std::vector<TaskPortOffsets> output_port_meta;
    std::vector<TaskPortMetadata> output_port_data;

    std::vector<TaskPortOffsets> constant_port_meta;
    std::vector<godot::Variant> constant_port_data;

    std::vector<std::vector<TaskPortConnectionDOD>> baked_connections;

    // --- Transient Memory ---
    std::vector<uint32_t> transient_bytes_meta;
    
    virtual size_t _get_node_transient_requirement(NodeID p_id) const override {
        if (p_id < transient_bytes_meta.size()) return transient_bytes_meta[p_id];
        return 0;
    }

    godot::RenderingDevice* rd = nullptr;

    // --- Command Buffer Resources ---
    uint32_t tier1_buffer_id = INVALID_ID;
    uint32_t tier2_buffer_id = INVALID_ID;
    
    std::vector<TaskGraphCommandPOD> tier1_meta;
    std::vector<TaskSelectionCommandPOD> tier2_meta;

    std::vector<std::shared_ptr<TaskGraphDOD>> child_graphs;

    // --- Reusable Wave Scratch & WorkerThreadPool Dispatch State (Zero Per-Frame Allocations) ---
    std::vector<NodeID> current_wave_nodes;
    std::vector<void*> wave_workspaces;
    std::vector<TransientSlice> wave_transient_slices;
    std::vector<uint32_t> wave_cpu_indices;
    std::vector<uint32_t> wave_gpu_indices;
    std::vector<uint32_t> wave_reflection_indices;

    WaveDispatchState wave_dispatch_state;
    godot::Callable worker_dispatch_callable;
    bool parallel_execution_enabled = true;

    // --- Wave Telemetry (Phase 4) ---
    std::vector<WaveTelemetryPOD> last_wave_telemetry;
    GraphTickTelemetryPOD last_tick_telemetry;
    uint32_t active_wave_telemetry_index = 0;

    // --- Internal Execution Pipeline ---
    void _bake_port_connections();
    void _clean_selections(NodeID p_id, void* p_workspace, const TransientSlice& p_slice);
    
    void _batch_prepare_wave(const NodeID* p_nodes, uint32_t p_count, double p_delta, void** p_workspaces);
    void _batch_setup_wave(const NodeID* p_nodes, uint32_t p_count);
    void _batch_execute_wave(const NodeID* p_nodes, uint32_t p_count, double p_delta, void** p_workspaces);
    void _batch_resolve_wave(const NodeID* p_nodes, uint32_t p_count);

    void _execute_cpu_bucket_inline(const NodeID* p_nodes, double p_delta, void** p_workspaces);
    void _record_gpu_compute_bucket(const NodeID* p_nodes);
    void _execute_reflection_bucket(const NodeID* p_nodes, double p_delta);
    
    void _process_tier2_commands(const NodeID* p_nodes, uint32_t p_count);
    void _process_tier1_commands();

    // --- Data Converters ---
    void _variant_to_raw(const godot::Variant& p_var, void* p_dest, DataType p_type);
    godot::Variant _raw_to_variant(const void* p_src, DataType p_type);

    // --- Overrides ---
    virtual void _remap_ids(const std::vector<NodeID>& p_node_lut, const std::vector<EdgeID>& p_edge_lut) override;

public:
    explicit TaskGraphDOD(MemoryManagerDOD* p_manager);
    virtual ~TaskGraphDOD() override = default;
    TaskGraphDOD(const TaskGraphDOD &) = delete;
    TaskGraphDOD &operator=(const TaskGraphDOD &) = delete;
    
    inline void retain_child_graph(std::shared_ptr<TaskGraphDOD> p_child) {
        child_graphs.push_back(p_child);
    }

    // --- WorkerThreadPool Dispatch Bridge ---
    inline void set_worker_dispatch_callable(const godot::Callable& p_callable) {
        worker_dispatch_callable = p_callable;
    }

    inline void set_parallel_execution_enabled(bool p_enabled) noexcept {
        parallel_execution_enabled = p_enabled;
    }

    [[nodiscard]] inline bool is_parallel_execution_enabled() const noexcept {
        return parallel_execution_enabled;
    }

    /**
     * dispatch_wave_element
     * Invoked by Godot's WorkerThreadPool via worker_dispatch_callable for each element index
     * in the active wave or intra-task parallel slice.
     */
    void dispatch_wave_element(int32_t p_element_index);

    /**
     * get_max_wave_transient_requirement
     * Computes an upper bound on transient scratch bytes required by a single wave of this graph,
     * used by SubGraphTask to reserve an isolated TransientSlice from its parent wave.
     */
    [[nodiscard]] size_t get_max_wave_transient_requirement() const noexcept;
    
    // --- Configuration ---
    NodeID add_task_node(TaskTypeDOD p_type);
    
    void configure_command_arenas(size_t p_tier1_bytes, size_t p_tier2_bytes);
    
    void configure_cpu_task(NodeID p_id, godot::Object* p_target, const godot::StringName& p_method);
    void configure_gpu_task(NodeID p_id, godot::RID p_pipeline, uint32_t x, uint32_t y, uint32_t z);
    
    // Updated: Now takes a unique_ptr to assume ownership.
    void configure_native_interface(NodeID p_id, std::unique_ptr<INativeTask> p_interface);
    
    void set_node_transient_requirement(NodeID p_id, uint32_t p_bytes);
    
    void set_port_mappings(NodeID p_id, bool p_input, std::span<const TaskPortMetadata> p_mappings);
    void set_port_constants(NodeID p_id, std::span<const godot::Variant> p_constants);

    MemoryGrantPOD* get_grant_mutable(NodeID p_id);

    [[nodiscard]] inline std::span<const WaveTelemetryPOD> get_last_wave_telemetry() const noexcept {
        return last_wave_telemetry;
    }

    [[nodiscard]] inline const GraphTickTelemetryPOD& get_last_tick_telemetry() const noexcept {
        return last_tick_telemetry;
    }

    [[nodiscard]] inline std::span<const TaskGraphCommandPOD> get_tier1_commands() const noexcept {
        return tier1_meta;
    }
    
    [[nodiscard]] inline godot::Ref<godot::Image> get_task_image_snapshot(NodeID p_id) const {
        if (p_id < cpu_metadata.size() && cpu_metadata[p_id].native_interface) {
            return cpu_metadata[p_id].native_interface->get_image_snapshot();
        }
        return {};
    }
    
    inline void request_task_image_snapshot(NodeID p_id) {
        if (p_id < cpu_metadata.size() && cpu_metadata[p_id].native_interface) {
            cpu_metadata[p_id].native_interface->request_snapshot();
        }
    }

    inline void set_task_max_preview_size(NodeID p_id, int32_t p_size) {
        if (p_id < cpu_metadata.size() && cpu_metadata[p_id].native_interface) {
            cpu_metadata[p_id].native_interface->set_max_preview_size(p_size);
        }
    }

    void sync_with_manager() {
        if (manager) {
            rd = manager->get_rendering_device();
            if (is_manager_version_dirty()) {
                defragment(); 
                last_synced_version = *global_version_ptr;
            }
        }
    }
    
    void execute_graph_dod(double p_delta, TransientSlice* p_parent_slice = nullptr);
    
    virtual void defragment() override;
    void clear();
    void clear_graph() { clear(); }
};

} // namespace ideam::core

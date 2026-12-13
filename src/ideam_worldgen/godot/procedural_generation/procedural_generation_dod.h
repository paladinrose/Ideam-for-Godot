#pragma once

/**
 * @file procedural_generation_dod.h
 * @brief DOD Orchestrator for `IdeamProceduralGeneration` (`src/ideam_worldgen/godot/procedural_generation/`).
 */

#include "export.h"
#include "core/procedural_generation/procedural_generation_dod_common.h"

#include <cstdint>
#include <vector>

namespace ideam::core {

/**
 * @brief DOD arena staging and pipeline runner executing `PCG1 -> PCG2 -> PCG3 -> PCG4`.
 */
class IDEAM_WORLDGEN_API ProceduralGenerationDOD {
private:
    MemoryManagerDOD *memory_manager_ = nullptr;
    TaskGraphDOD *task_graph_         = nullptr;

    ProceduralGenerationBufferCapacities capacities_{};
    ProceduralGenerationBufferManifest   manifest_{};
    ProceduralGenerationPipelineTopology topology_{};
    ProceduralGenerationNodeExecutionConfig exec_config_{};

    ProceduralEnvironment environment_{};
    float pointer_redundancy_threshold_ = 0.75f;
    uint32_t max_propagation_sweeps_    = 16u;

public:
    ProceduralGenerationDOD()  = default;
    ~ProceduralGenerationDOD() = default;

    void bind_execution_context(MemoryManagerDOD *p_mem, TaskGraphDOD *p_graph) noexcept {
        memory_manager_ = p_mem;
        task_graph_     = p_graph;
    }

    [[nodiscard]] MemoryManagerDOD *memory_manager() const noexcept { return memory_manager_; }
    [[nodiscard]] TaskGraphDOD *task_graph() const noexcept { return task_graph_; }

    [[nodiscard]] ProceduralEnvironment &environment() noexcept { return environment_; }
    [[nodiscard]] const ProceduralEnvironment &environment() const noexcept { return environment_; }

    void set_capacities(const ProceduralGenerationBufferCapacities &p_caps) noexcept { capacities_ = p_caps; }
    [[nodiscard]] const ProceduralGenerationBufferCapacities &get_capacities() const noexcept { return capacities_; }

    [[nodiscard]] const ProceduralGenerationBufferManifest &get_manifest() const noexcept { return manifest_; }
    [[nodiscard]] ProceduralGenerationBufferManifest &get_manifest_mut() noexcept { return manifest_; }

    void set_pointer_redundancy_threshold(float p_thresh) noexcept { pointer_redundancy_threshold_ = p_thresh; }
    [[nodiscard]] float get_pointer_redundancy_threshold() const noexcept { return pointer_redundancy_threshold_; }

    void set_max_propagation_sweeps(uint32_t p_sweeps) noexcept { max_propagation_sweeps_ = p_sweeps; }
    [[nodiscard]] uint32_t get_max_propagation_sweeps() const noexcept { return max_propagation_sweeps_; }

    /** @brief Allocates the 10 `PROCGEN_BUFFER_SPECS` buffers on `p_mem` and records their IDs in `manifest_`. */
    bool initialize_procedural_generation_memory(MemoryManagerDOD *p_mem);
    [[nodiscard]] uint32_t get_buffer_id(ProceduralGenerationBufferSlot p_slot) const noexcept {
        return manifest_.get(p_slot);
    }

    /** @brief Stages tokens, slots, rules, and CSR topologies from `p_env` into DOD buffers. */
    bool stage_environment_to_dod(const ProceduralEnvironment &p_env);
    bool stage_environment_to_dod() { return stage_environment_to_dod(environment_); }

    /** @brief Executes selected `PCG1..PCG4` stages synchronously and reads slots back to `environment_`. */
    bool execute_full_pipeline_direct(uint32_t p_stage_mask = PROCGEN_STAGE_DEFAULT_PIPELINE_MASK);

    void read_environment_slots(std::vector<EnvironmentSlotPOD> &r_out) const;
    void read_pointer_or_conflict_masks(std::vector<uint32_t> &r_out) const;
    void read_slot_entropies(std::vector<float> &r_out) const;
    void sync_dod_slots_back_to_environment();
};

} // namespace ideam::core

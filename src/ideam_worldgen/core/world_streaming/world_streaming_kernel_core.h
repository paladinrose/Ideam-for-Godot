#pragma once

/**
 * @file world_streaming_kernel_core.h
 * @brief Pure C++26 CPU staging and authoring model for the generic `IdeamWorldStreaming` kernel.
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` includes.
 */

#include "export.h"
#include "core/world_streaming/world_streaming_kernel_common.h"

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace ideam::core {

/**
 * @brief Pure C++26 authoring and CPU staging state for cells, graph topology, targets, and channels.
 */
class IDEAM_WORLDGEN_API WorldStreamingKernelCore {
private:
    WorldStreamingKernelConfigPOD config_{};

    std::vector<StreamingCellRecordPOD> cells_;
    std::vector<uint32_t> free_cell_slots_;
    std::vector<StreamingTargetPOD> targets_;
    std::vector<StreamingChannelDescPOD> channels_;
    std::vector<StreamingTierBandPOD> tier_bands_; ///< `WS_MAX_CHANNELS * STREAMING_MAX_TIERS`

    std::vector<uint32_t> graph_adj_offsets_;
    std::vector<uint32_t> graph_adj_neighbors_;
    std::vector<float> custom_relevance_;

public:
    WorldStreamingKernelCore();
    ~WorldStreamingKernelCore() = default;

    /** @brief Applies kernel configuration (cell size, origin, key space, global budgets). */
    void configure(const WorldStreamingKernelConfigPOD& p_config);

    /** @brief Returns the mutable kernel configuration POD. */
    [[nodiscard]] WorldStreamingKernelConfigPOD& config_mut() noexcept { return config_; }

    /** @brief Returns the read-only kernel configuration POD. */
    [[nodiscard]] const WorldStreamingKernelConfigPOD& config() const noexcept { return config_; }

    /** @brief Removes all registered cells, graph edges, and custom relevance values. */
    void clear_cells();

    /**
     * @brief Registers or updates a streaming cell from a generalized `StreamingKeyPOD`.
     * @return Allocated cell slot index, or `INVALID_ID` if invalid.
     */
    uint32_t register_cell(const StreamingKeyPOD& p_key);

    /** @brief Unregisters a cell slot and returns it to the free list. */
    bool unregister_cell(uint32_t p_cell_slot);

    /**
     * @brief Populates a regular spatial grid centered at `(0, 0, 0)` with half-extents `(rx, ry, rz)`.
     * @note When `config_.partition_dims == 2`, `p_radius_y` is clamped to `0` (XZ ground plane).
     */
    void build_spatial_grid(int32_t p_radius_x, int32_t p_radius_y, int32_t p_radius_z);

    /** @brief Populates 1D scalar cells across `[p_min, p_max]` with stride `p_step`. */
    void build_scalar_cells(float p_min, float p_max, float p_step);

    /** @brief Rebuilds undirected CSR adjacency for `StreamingKeySpace::GRAPH` BFS relevance scoring. */
    void set_graph_edges(std::span<const std::pair<uint32_t, uint32_t>> p_edges);

    /** @brief Updates target slot `p_index` (resizing active target count as needed). */
    void set_target(uint32_t p_index, const StreamingTargetPOD& p_target);

    /** @brief Clears all active streaming targets. */
    void clear_targets();

    /**
     * @brief Registers a streaming payload channel and its per-tier hysteresis bands.
     * @return Assigned channel index (`0..WS_MAX_CHANNELS-1`), or `INVALID_ID` when full.
     */
    uint32_t register_channel(
        const StreamingChannelDescPOD& p_desc,
        std::span<const StreamingTierBandPOD> p_bands
    );

    /** @brief Clears all registered streaming channels and tier bands. */
    void clear_channels();

    /** @brief Writes a user-supplied relevance score for `StreamingKeySpace::CUSTOM`. */
    void set_custom_relevance(uint32_t p_cell_slot, float p_score);

    /** @brief Updates `buffer_id` on an already-registered channel descriptor. */
    void set_channel_buffer_id(uint32_t p_channel_id, uint32_t p_buffer_id);

    [[nodiscard]] std::span<const StreamingCellRecordPOD> cells() const noexcept { return cells_; }
    [[nodiscard]] std::span<const StreamingTargetPOD> targets() const noexcept { return targets_; }
    [[nodiscard]] std::span<const StreamingChannelDescPOD> channels() const noexcept { return channels_; }
    [[nodiscard]] std::span<const StreamingTierBandPOD> tier_bands() const noexcept { return tier_bands_; }
    [[nodiscard]] std::span<const uint32_t> graph_adj_offsets() const noexcept { return graph_adj_offsets_; }
    [[nodiscard]] std::span<const uint32_t> graph_adj_neighbors() const noexcept { return graph_adj_neighbors_; }
    [[nodiscard]] std::span<const float> custom_relevance() const noexcept { return custom_relevance_; }
    [[nodiscard]] uint32_t active_cell_count() const noexcept { return config_.active_cell_count; }
};

} // namespace ideam::core

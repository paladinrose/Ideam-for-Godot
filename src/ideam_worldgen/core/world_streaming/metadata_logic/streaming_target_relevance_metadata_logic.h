#pragma once

/**
 * @file streaming_target_relevance_metadata_logic.h
 * @brief 64-byte cache-aligned MetadataLogic (`WS2`) for `IdeamWorldStreaming`.
 *
 * Computes generalized relevance scores (smaller = closer/higher priority) for every active
 * cell across all configured `StreamingTargetPOD` entries according to `StreamingKeySpace`
 * (`SPATIAL_2D`, `SPATIAL_3D`, `GRAPH`, `SCALAR_1D`, or `CUSTOM`).
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) StreamingTargetRelevanceMetadataLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types =
        DataType::BYTE | DataType::INT32 | DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "WS2 Target Relevance Metric Score";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id           = INVALID_ID; ///< `CELL_RECORD_POD` (`StreamingCellRecordPOD`)
    uint32_t metadata_buffer_id         = INVALID_ID; ///< `TARGET_POD` (`StreamingTargetPOD`)
    uint32_t config_buffer_id           = INVALID_ID; ///< `CONFIG_POD` (`WorldStreamingKernelConfigPOD`)
    uint32_t graph_offsets_buffer_id    = INVALID_ID; ///< `GRAPH_ADJ_OFFSETS` (`uint32_t`)
    uint32_t graph_neighbors_buffer_id  = INVALID_ID; ///< `GRAPH_ADJ_NEIGHBORS` (`uint32_t`)
    uint32_t custom_relevance_buffer_id = INVALID_ID; ///< `CUSTOM_RELEVANCE_FLOATS` (`float`)
    uint32_t max_graph_hops             = 16u;
    uint8_t  reserved_padding[36]       = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "metadata_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "graph_offsets_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "graph_neighbors_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "custom_relevance_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "max_graph_hops", godot::Variant::INT, static_cast<int64_t>(16));
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))           target_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("metadata_buffer_id"))         metadata_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["metadata_buffer_id"]));
        if (p_props.has("config_buffer_id"))           config_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        if (p_props.has("graph_offsets_buffer_id"))    graph_offsets_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["graph_offsets_buffer_id"]));
        if (p_props.has("graph_neighbors_buffer_id"))  graph_neighbors_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["graph_neighbors_buffer_id"]));
        if (p_props.has("custom_relevance_buffer_id")) custom_relevance_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["custom_relevance_buffer_id"]));
        if (p_props.has("max_graph_hops"))             max_graph_hops             = static_cast<uint32_t>(static_cast<int64_t>(p_props["max_graph_hops"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(MemoryBufferSelectionPOD &r_selection, const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)r_selection;
        (void)p_view;
        size_t cell_cap = 0, target_cap = 0, cfg_cap = 0, off_cap = 0, nbr_cap = 0, cust_cap = 0;
        auto *cells              = worldgen::detail::resolve_worldgen_buffer_ptr<StreamingCellRecordPOD>(p_ctx, target_buffer_id, cell_cap);
        const auto *targets      = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingTargetPOD>(p_ctx, metadata_buffer_id, target_cap);
        const auto *configs      = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);
        const auto *adj_offsets  = worldgen::detail::resolve_worldgen_buffer_ptr<const uint32_t>(p_ctx, graph_offsets_buffer_id, off_cap);
        const auto *adj_neighbors = worldgen::detail::resolve_worldgen_buffer_ptr<const uint32_t>(p_ctx, graph_neighbors_buffer_id, nbr_cap);
        const auto *custom_scores = worldgen::detail::resolve_worldgen_buffer_ptr<const float>(p_ctx, custom_relevance_buffer_id, cust_cap);

        if (!cells || cell_cap == 0u) {
            return;
        }

        WorldStreamingKernelConfigPOD cfg{};
        if (configs && cfg_cap > 0u) {
            cfg = configs[0];
        }

        const uint32_t n_cells = static_cast<uint32_t>(cell_cap);
        const uint32_t n_targets = (targets && target_cap > 0u)
            ? static_cast<uint32_t>(std::min<size_t>(target_cap, cfg.active_target_count > 0u ? cfg.active_target_count : target_cap))
            : 0u;
        const auto key_space = static_cast<StreamingKeySpace>(cfg.key_space);

        if (key_space == StreamingKeySpace::CUSTOM) {
            for (uint32_t i = 0u; i < n_cells; ++i) {
                if ((cells[i].cell_flags & WS_CELL_FLAG_ACTIVE) == 0u) continue;
                cells[i].best_relevance_score = (custom_scores && i < cust_cap) ? custom_scores[i] : 1.0e9f;
            }
            return;
        }

        if (key_space == StreamingKeySpace::GRAPH) {
            constexpr uint32_t BFS_CAP = 4096u;
            uint16_t hops[BFS_CAP];
            uint32_t queue[BFS_CAP];
            const uint32_t bfs_n = std::min(n_cells, BFS_CAP);
            for (uint32_t i = 0u; i < bfs_n; ++i) {
                hops[i] = 0xFFFFu;
                cells[i].best_relevance_score = 1.0e9f;
            }
            for (uint32_t i = bfs_n; i < n_cells; ++i) {
                cells[i].best_relevance_score = 1.0e9f;
            }

            uint32_t q_head = 0u;
            uint32_t q_tail = 0u;
            for (uint32_t t = 0u; t < n_targets; ++t) {
                const StreamingTargetPOD &tgt = targets[t];
                if (tgt.target_id == INVALID_ID || tgt.weight <= 0.0f) continue;

                uint32_t seed_slot = INVALID_ID;
                for (uint32_t i = 0u; i < bfs_n; ++i) {
                    if ((cells[i].cell_flags & WS_CELL_FLAG_ACTIVE) != 0u &&
                        cells[i].key.cell_id == tgt.graph_node_id) {
                        seed_slot = i;
                        break;
                    }
                }
                if (seed_slot == INVALID_ID && tgt.graph_node_id < bfs_n &&
                    (cells[tgt.graph_node_id].cell_flags & WS_CELL_FLAG_ACTIVE) != 0u) {
                    seed_slot = static_cast<uint32_t>(tgt.graph_node_id);
                }

                if (seed_slot != INVALID_ID && hops[seed_slot] != 0u) {
                    hops[seed_slot] = 0u;
                    cells[seed_slot].best_relevance_score = 0.0f;
                    if (q_tail < BFS_CAP) {
                        queue[q_tail++] = seed_slot;
                    }
                }
            }

            const uint16_t max_hops = static_cast<uint16_t>(std::min<uint32_t>(max_graph_hops, 0xFFFEu));
            if (adj_offsets && adj_neighbors && off_cap > 1u && nbr_cap > 0u) {
                while (q_head < q_tail) {
                    const uint32_t u = queue[q_head++];
                    const uint16_t next_hop = hops[u] + 1u;
                    if (next_hop > max_hops || u + 1u >= off_cap) continue;

                    const uint32_t e_begin = adj_offsets[u];
                    const uint32_t e_end   = std::min<uint32_t>(adj_offsets[u + 1u], static_cast<uint32_t>(nbr_cap));
                    for (uint32_t e = e_begin; e < e_end; ++e) {
                        const uint32_t v = adj_neighbors[e];
                        if (v < bfs_n && (cells[v].cell_flags & WS_CELL_FLAG_ACTIVE) != 0u && hops[v] > next_hop) {
                            hops[v] = next_hop;
                            cells[v].best_relevance_score = static_cast<float>(next_hop);
                            if (q_tail < BFS_CAP) {
                                queue[q_tail++] = v;
                            }
                        }
                    }
                }
            }
            return;
        }

        // SPATIAL_2D, SPATIAL_3D, SCALAR_1D
        const float prefetch = std::max(0.0f, cfg.prefetch_seconds);
        const uint8_t dims = (key_space == StreamingKeySpace::SPATIAL_2D) ? 2u : cfg.partition_dims;

        for (uint32_t i = 0u; i < n_cells; ++i) {
            StreamingCellRecordPOD &rec = cells[i];
            if ((rec.cell_flags & WS_CELL_FLAG_ACTIVE) == 0u) {
                continue;
            }

            float best = 1.0e9f;
            for (uint32_t t = 0u; t < n_targets; ++t) {
                const StreamingTargetPOD &tgt = targets[t];
                if (tgt.target_id == INVALID_ID || tgt.weight <= 0.0f) continue;

                float dist = 1.0e9f;
                if (key_space == StreamingKeySpace::SCALAR_1D) {
                    const float predicted = tgt.value[0] + tgt.velocity[0] * prefetch;
                    dist = std::fabs(rec.key.scalar_coord - predicted);
                } else {
                    const float pred_pos[3] = {
                        tgt.value[0] + tgt.velocity[0] * prefetch,
                        tgt.value[1] + tgt.velocity[1] * prefetch,
                        tgt.value[2] + tgt.velocity[2] * prefetch
                    };
                    dist = ws_aabb_distance(pred_pos, rec.aabb_min, rec.aabb_max, dims);
                }

                // Target load_radius acts as an effective zero-cost core bias around the target
                const float radius = std::max(0.0f, tgt.value[3]);
                const float adjusted = std::max(0.0f, dist - radius) / std::max(0.001f, tgt.weight);
                if (adjusted < best) {
                    best = adjusted;
                }
            }
            rec.best_relevance_score = best;
        }
    }
};

static_assert(sizeof(StreamingTargetRelevanceMetadataLogic<>) == 64, "StreamingTargetRelevanceMetadataLogic must be 64 bytes!");
static_assert(IsMetadataLogic<StreamingTargetRelevanceMetadataLogic<>>, "StreamingTargetRelevanceMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core

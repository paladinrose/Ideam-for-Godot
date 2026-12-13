#pragma once

/**
 * @file hlod_cluster_aggregate_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic (`WS5`) for `IdeamWorldStreaming`.
 *
 * Aggregates child streaming cell residency states into `HLODClusterPOD::state`
 * (`WS_HLOD_STATE_INACTIVE`, `WS_HLOD_STATE_ACTIVE_PROXY`, or `WS_HLOD_STATE_SUBDIVIDED`).
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/world_streaming/world_streaming_render_common.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string_view>

namespace ideam::core {

template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) HLODClusterAggregateTransformLogic {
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

    static constexpr std::string_view display_name = "WS5 HLOD Cluster Aggregate";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id             = INVALID_ID; ///< `HLOD_CLUSTER_POD` (`HLODClusterPOD`)
    uint32_t cell_record_buffer_id        = INVALID_ID; ///< `CELL_RECORD_POD` (`StreamingCellRecordPOD`)
    uint32_t cell_channel_state_buffer_id = INVALID_ID; ///< `CELL_CHANNEL_STATE_POD` (`StreamingCellChannelStatePOD`)
    uint32_t config_buffer_id             = INVALID_ID; ///< `CONFIG_POD` (`WorldStreamingKernelConfigPOD`)
    uint32_t instancing_channel_id        = 0u;
    float    hlod_distance_scale          = 1.0f;
    uint8_t  reserved_padding[40]         = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_record_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_channel_state_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "instancing_channel_id", godot::Variant::INT, static_cast<int64_t>(0));
        worldgen::detail::append_worldgen_ui_prop(props, "hlod_distance_scale", godot::Variant::FLOAT, 1.0);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))             target_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("cell_record_buffer_id"))        cell_record_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_record_buffer_id"]));
        if (p_props.has("cell_channel_state_buffer_id")) cell_channel_state_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_channel_state_buffer_id"]));
        if (p_props.has("config_buffer_id"))             config_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        if (p_props.has("instancing_channel_id"))        instancing_channel_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["instancing_channel_id"]));
        if (p_props.has("hlod_distance_scale"))          hlod_distance_scale          = std::max(0.01f, static_cast<float>(p_props["hlod_distance_scale"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t cluster_cap = 0, cell_cap = 0, state_cap = 0, cfg_cap = 0;
        auto *clusters       = worldgen::detail::resolve_worldgen_buffer_ptr<HLODClusterPOD>(p_ctx, target_buffer_id, cluster_cap);
        const auto *cells    = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellRecordPOD>(p_ctx, cell_record_buffer_id, cell_cap);
        const auto *states   = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellChannelStatePOD>(p_ctx, cell_channel_state_buffer_id, state_cap);
        const auto *configs  = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        if (!clusters || cluster_cap == 0u) {
            return;
        }
        if (p_ctx.manager) {
            if (const MemoryBufferPOD *cbuf = p_ctx.manager->get_buffer(target_buffer_id)) {
                cluster_cap = static_cast<size_t>(std::max<int64_t>(0, cbuf->current_count));
            }
        }
        if (cluster_cap == 0u) {
            return;
        }

        const uint32_t n_channels = (configs && cfg_cap > 0u && configs[0].active_channel_count > 0u)
            ? configs[0].active_channel_count
            : 1u;
        const uint32_t ch = (instancing_channel_id < n_channels) ? instancing_channel_id : 0u;
        const float scale = std::max(0.01f, hlod_distance_scale);

        for (size_t i = 0u; i < cluster_cap; ++i) {
            HLODClusterPOD &cluster = clusters[i];
            if (cluster.child_cell_count == 0u || !cells || !states) {
                cluster.state = WS_HLOD_STATE_INACTIVE;
                continue;
            }

            bool any_resident = false;
            float min_relevance = std::numeric_limits<float>::max();
            const uint32_t end_cell = std::min<uint32_t>(
                static_cast<uint32_t>(cell_cap),
                cluster.child_cell_begin + static_cast<uint32_t>(cluster.child_cell_count)
            );

            for (uint32_t cell_slot = cluster.child_cell_begin; cell_slot < end_cell; ++cell_slot) {
                const StreamingCellRecordPOD &cell = cells[cell_slot];
                if ((cell.cell_flags & WS_CELL_FLAG_ACTIVE) == 0u) {
                    continue;
                }
                min_relevance = std::min(min_relevance, cell.best_relevance_score);
                const size_t st_idx = static_cast<size_t>(cell_slot) * n_channels + ch;
                if (st_idx < state_cap &&
                    states[st_idx].state == static_cast<uint8_t>(StreamingCellState::RESIDENT)) {
                    any_resident = true;
                    break;
                }
            }

            if (any_resident) {
                cluster.state = WS_HLOD_STATE_SUBDIVIDED;
            } else if (min_relevance <= cluster.activation_distance * scale) {
                cluster.state = WS_HLOD_STATE_ACTIVE_PROXY;
            } else {
                cluster.state = WS_HLOD_STATE_INACTIVE;
            }
        }
    }
};

static_assert(sizeof(HLODClusterAggregateTransformLogic<>) == 64, "HLODClusterAggregateTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<HLODClusterAggregateTransformLogic<>>, "HLODClusterAggregateTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

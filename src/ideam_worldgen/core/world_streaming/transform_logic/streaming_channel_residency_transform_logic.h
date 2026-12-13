#pragma once

/**
 * @file streaming_channel_residency_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic (`WS3`) for `IdeamWorldStreaming`.
 *
 * Evaluates per-(cell, channel) desired detail tiers using hysteresis bands and drives
 * residency state transitions (`UNLOADED`, `QUEUED_LOAD`, `RESIDENT`, `QUEUED_UNLOAD`).
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) StreamingChannelResidencyTransformLogic {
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

    static constexpr std::string_view display_name = "WS3 Channel Residency & Hysteresis Tier Eval";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id       = INVALID_ID; ///< `CELL_CHANNEL_STATE_POD` (`StreamingCellChannelStatePOD`)
    uint32_t cell_record_buffer_id  = INVALID_ID; ///< `CELL_RECORD_POD` (`StreamingCellRecordPOD`)
    uint32_t channel_desc_buffer_id = INVALID_ID; ///< `CHANNEL_DESC_POD` (`StreamingChannelDescPOD`)
    uint32_t tier_band_buffer_id    = INVALID_ID; ///< `TIER_BAND_POD` (`StreamingTierBandPOD`)
    uint32_t config_buffer_id       = INVALID_ID; ///< `CONFIG_POD` (`WorldStreamingKernelConfigPOD`)
    uint8_t  reserved_padding[44]   = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_record_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "channel_desc_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "tier_band_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))       target_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("cell_record_buffer_id"))  cell_record_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_record_buffer_id"]));
        if (p_props.has("channel_desc_buffer_id")) channel_desc_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["channel_desc_buffer_id"]));
        if (p_props.has("tier_band_buffer_id"))    tier_band_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["tier_band_buffer_id"]));
        if (p_props.has("config_buffer_id"))       config_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t state_cap = 0, cell_cap = 0, ch_cap = 0, band_cap = 0, cfg_cap = 0;
        auto *states            = worldgen::detail::resolve_worldgen_buffer_ptr<StreamingCellChannelStatePOD>(p_ctx, target_buffer_id, state_cap);
        const auto *cells       = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellRecordPOD>(p_ctx, cell_record_buffer_id, cell_cap);
        const auto *channels    = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingChannelDescPOD>(p_ctx, channel_desc_buffer_id, ch_cap);
        const auto *tier_bands  = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingTierBandPOD>(p_ctx, tier_band_buffer_id, band_cap);
        const auto *configs     = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        if (!states || state_cap == 0u || !cells || cell_cap == 0u || !channels || ch_cap == 0u || !tier_bands || band_cap == 0u) {
            return;
        }

        const uint32_t frame_index = (configs && cfg_cap > 0u) ? configs[0].frame_index : 0u;
        const uint32_t n_channels  = (configs && cfg_cap > 0u && configs[0].active_channel_count > 0u)
            ? std::min<uint32_t>(configs[0].active_channel_count, static_cast<uint32_t>(ch_cap))
            : static_cast<uint32_t>(ch_cap);
        const uint32_t n_cells     = static_cast<uint32_t>(cell_cap);

        for (uint32_t cell_slot = 0u; cell_slot < n_cells; ++cell_slot) {
            const StreamingCellRecordPOD &cell = cells[cell_slot];
            if ((cell.cell_flags & WS_CELL_FLAG_ACTIVE) == 0u) {
                continue;
            }

            for (uint32_t ch = 0u; ch < n_channels; ++ch) {
                const size_t idx = static_cast<size_t>(cell_slot) * n_channels + ch;
                if (idx >= state_cap) {
                    break;
                }

                const StreamingChannelDescPOD &ch_desc = channels[ch];
                StreamingCellChannelStatePOD &st = states[idx];
                st.cell_id = cell.key.cell_id;

                if ((st.flags & WS_STATE_FLAG_CUSTOM_SCORE) == 0u) {
                    st.relevance_score = cell.best_relevance_score;
                }

                const size_t band_base = static_cast<size_t>(ch) * STREAMING_MAX_TIERS;
                const uint32_t band_cnt = (band_base < band_cap)
                    ? std::min<uint32_t>(ch_desc.tier_count, static_cast<uint32_t>(band_cap - band_base))
                    : 0u;

                const uint8_t desired_tier = (band_cnt > 0u)
                    ? ws_evaluate_tier_with_hysteresis(st.relevance_score, st.current_tier, &tier_bands[band_base], band_cnt)
                    : STREAMING_INVALID_TIER;

                st.target_tier = desired_tier;

                const auto cur_state = static_cast<StreamingCellState>(st.state);
                const bool locked_in_ram =
                    ((st.flags & WS_STATE_FLAG_PINNED) != 0u) ||
                    ((ch_desc.flags & STREAMING_CHANNEL_FLAG_CRITICAL_NO_EVICT) != 0u);

                if (cur_state == StreamingCellState::UNLOADED) {
                    if (desired_tier != STREAMING_INVALID_TIER) {
                        st.state = static_cast<uint8_t>(StreamingCellState::QUEUED_LOAD);
                    }
                } else if (cur_state == StreamingCellState::QUEUED_LOAD) {
                    if (desired_tier == STREAMING_INVALID_TIER) {
                        st.state = static_cast<uint8_t>(StreamingCellState::UNLOADED);
                    }
                } else if (cur_state == StreamingCellState::RESIDENT || cur_state == StreamingCellState::PROXY) {
                    st.last_touched_frame = frame_index;
                    if (desired_tier == STREAMING_INVALID_TIER && !locked_in_ram) {
                        st.state = static_cast<uint8_t>(StreamingCellState::QUEUED_UNLOAD);
                    }
                } else if (cur_state == StreamingCellState::QUEUED_UNLOAD) {
                    if (desired_tier != STREAMING_INVALID_TIER || locked_in_ram) {
                        st.state = static_cast<uint8_t>(StreamingCellState::RESIDENT);
                    }
                }
            }
        }
    }
};

static_assert(sizeof(StreamingChannelResidencyTransformLogic<>) == 64, "StreamingChannelResidencyTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<StreamingChannelResidencyTransformLogic<>>, "StreamingChannelResidencyTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

#pragma once

/**
 * @file streaming_request_budget_query_logic.h
 * @brief 64-byte cache-aligned QueryLogic (`WS4`) for `IdeamWorldStreaming`.
 *
 * Scans per-(cell, channel) residency states using zero-heap partial insertion sorting,
 * enforces per-channel and global tick budgets, and pushes `StreamingRequestPOD` entries
 * straight into `WorldStreamingBufferSlot::REQUEST_RING` via `MemoryManagerDOD::ring_push`.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"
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
struct alignas(64) StreamingRequestBudgetQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types =
        DataType::BYTE | DataType::INT32 | DataType::FLOAT32;

    static constexpr bool supports_cull               = false;
    static constexpr bool supports_addition           = false;
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "WS4 Budgeted Streaming Request Queue";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id       = INVALID_ID; ///< `CELL_CHANNEL_STATE_POD` (`StreamingCellChannelStatePOD`)
    uint32_t channel_desc_buffer_id = INVALID_ID; ///< `CHANNEL_DESC_POD` (`StreamingChannelDescPOD`)
    uint32_t config_buffer_id       = INVALID_ID; ///< `CONFIG_POD` (`WorldStreamingKernelConfigPOD`)
    uint32_t request_ring_buffer_id = INVALID_ID; ///< `REQUEST_RING` (`BufferLayoutType::RING`)
    uint32_t max_requests_per_tick  = 32u;
    uint8_t  reserved_padding[44]   = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "channel_desc_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "request_ring_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "max_requests_per_tick", godot::Variant::INT, static_cast<int64_t>(32));
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))       target_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("channel_desc_buffer_id")) channel_desc_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["channel_desc_buffer_id"]));
        if (p_props.has("config_buffer_id"))       config_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        if (p_props.has("request_ring_buffer_id")) request_ring_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["request_ring_buffer_id"]));
        if (p_props.has("max_requests_per_tick"))  max_requests_per_tick  = static_cast<uint32_t>(static_cast<int64_t>(p_props["max_requests_per_tick"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(MemoryBufferSelectionPOD &r_selection, const TaskContextPOD &p_ctx, const T_ActiveView &p_view) const noexcept {
        (void)r_selection;
        (void)p_view;
        size_t state_cap = 0, ch_cap = 0, cfg_cap = 0;
        auto *states         = worldgen::detail::resolve_worldgen_buffer_ptr<StreamingCellChannelStatePOD>(p_ctx, target_buffer_id, state_cap);
        const auto *channels = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingChannelDescPOD>(p_ctx, channel_desc_buffer_id, ch_cap);
        const auto *configs  = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        if (!states || state_cap == 0u || !channels || ch_cap == 0u || !p_ctx.manager || request_ring_buffer_id == INVALID_ID) {
            return;
        }

        WorldStreamingKernelConfigPOD cfg{};
        if (configs && cfg_cap > 0u) {
            cfg = configs[0];
        }

        const uint32_t n_channels = (cfg.active_channel_count > 0u)
            ? std::min<uint32_t>(cfg.active_channel_count, static_cast<uint32_t>(ch_cap))
            : static_cast<uint32_t>(ch_cap);
        if (n_channels == 0u) {
            return;
        }
        const uint32_t n_cells = static_cast<uint32_t>(state_cap / n_channels);
        if (n_cells == 0u) {
            return;
        }

        constexpr uint32_t MAX_BATCH = 64u;
        struct Candidate {
            uint32_t state_idx   = 0u;
            uint32_t cell_slot   = 0u;
            uint32_t channel_id  = 0u;
            float sort_key       = 0.0f;
            StreamingOpKind op   = StreamingOpKind::LOAD;
            uint8_t from_tier    = STREAMING_INVALID_TIER;
            uint8_t to_tier      = 0u;
        };

        auto insert_candidate = [](Candidate *p_arr, uint32_t &r_count, uint32_t p_cap, const Candidate &p_cand) {
            if (p_cap == 0u) return;
            if (r_count < p_cap) {
                uint32_t pos = r_count++;
                while (pos > 0u && p_arr[pos - 1u].sort_key > p_cand.sort_key) {
                    p_arr[pos] = p_arr[pos - 1u];
                    --pos;
                }
                p_arr[pos] = p_cand;
            } else if (p_cand.sort_key < p_arr[p_cap - 1u].sort_key) {
                uint32_t pos = p_cap - 1u;
                while (pos > 0u && p_arr[pos - 1u].sort_key > p_cand.sort_key) {
                    p_arr[pos] = p_arr[pos - 1u];
                    --pos;
                }
                p_arr[pos] = p_cand;
            }
        };

        const uint32_t global_cap = std::min<uint32_t>(MAX_BATCH, std::max<uint32_t>(1u, max_requests_per_tick));
        uint32_t global_loads_left   = std::min<uint32_t>(global_cap, std::max<uint32_t>(1u, cfg.max_total_loads_per_tick));
        uint32_t global_unloads_left = std::min<uint32_t>(global_cap, std::max<uint32_t>(1u, cfg.max_total_unloads_per_tick));
        uint32_t global_tiers_left   = std::min<uint32_t>(global_cap, std::max<uint32_t>(1u, cfg.max_total_tier_changes_per_tick));
        uint32_t emitted_total       = 0u;

        for (uint32_t ch = 0u; ch < n_channels && emitted_total < global_cap; ++ch) {
            const StreamingChannelDescPOD &desc = channels[ch];

            const uint32_t load_budget   = std::min<uint32_t>(MAX_BATCH, std::min<uint32_t>(desc.max_loads_per_tick, global_loads_left));
            const uint32_t unload_budget = std::min<uint32_t>(MAX_BATCH, std::min<uint32_t>(desc.max_unloads_per_tick, global_unloads_left));
            const uint32_t tier_budget   = std::min<uint32_t>(MAX_BATCH, std::min<uint32_t>(desc.max_tier_changes_per_tick, global_tiers_left));

            Candidate load_cands[MAX_BATCH];
            Candidate unload_cands[MAX_BATCH];
            Candidate tier_cands[MAX_BATCH];
            uint32_t load_cnt = 0u, unload_cnt = 0u, tier_cnt = 0u;

            for (uint32_t cell_slot = 0u; cell_slot < n_cells; ++cell_slot) {
                const uint32_t idx = cell_slot * n_channels + ch;
                const StreamingCellChannelStatePOD &st = states[idx];
                if (st.cell_id == 0ULL) continue;

                const auto state_enum = static_cast<StreamingCellState>(st.state);
                if (state_enum == StreamingCellState::QUEUED_LOAD && load_budget > 0u) {
                    insert_candidate(load_cands, load_cnt, load_budget, Candidate{
                        idx, cell_slot, ch, st.relevance_score, StreamingOpKind::LOAD, STREAMING_INVALID_TIER, st.target_tier
                    });
                } else if (state_enum == StreamingCellState::QUEUED_UNLOAD && unload_budget > 0u) {
                    // Negate relevance_score so farthest cells sort first
                    insert_candidate(unload_cands, unload_cnt, unload_budget, Candidate{
                        idx, cell_slot, ch, -st.relevance_score, StreamingOpKind::UNLOAD, st.current_tier, STREAMING_INVALID_TIER
                    });
                } else if ((state_enum == StreamingCellState::RESIDENT || state_enum == StreamingCellState::PROXY) &&
                           st.target_tier != STREAMING_INVALID_TIER &&
                           st.current_tier != st.target_tier &&
                           tier_budget > 0u) {
                    const StreamingOpKind op = (st.target_tier < st.current_tier)
                        ? StreamingOpKind::TIER_UP
                        : StreamingOpKind::TIER_DOWN;
                    insert_candidate(tier_cands, tier_cnt, tier_budget, Candidate{
                        idx, cell_slot, ch, st.relevance_score, op, st.current_tier, st.target_tier
                    });
                }
            }

            auto emit_list = [&](const Candidate *p_list, uint32_t p_cnt, StreamingCellState p_next_state, uint32_t &r_global_left) {
                for (uint32_t i = 0u; i < p_cnt && emitted_total < global_cap && r_global_left > 0u; ++i) {
                    const Candidate &c = p_list[i];
                    StreamingCellChannelStatePOD &st = states[c.state_idx];

                    const uint32_t seq = ((cfg.frame_index + 1u) << 16u) | (emitted_total + 1u);
                    StreamingRequestPOD req{};
                    req.cell_id            = st.cell_id;
                    req.cell_slot          = c.cell_slot;
                    req.channel_id         = c.channel_id;
                    req.priority_score     = st.relevance_score;
                    req.sequence           = seq;
                    req.page_or_tile_index = (st.page_or_tile_slot != INVALID_ID) ? st.page_or_tile_slot : c.cell_slot;
                    req.op_kind            = static_cast<uint8_t>(c.op);
                    req.from_tier          = c.from_tier;
                    req.to_tier            = c.to_tier;
                    req.flags              = st.flags;

                    if (!p_ctx.manager->ring_push(request_ring_buffer_id, &req, sizeof(StreamingRequestPOD))) {
                        return;
                    }

                    st.pending_sequence = seq;
                    if (p_next_state != StreamingCellState::RESIDENT) {
                        st.state = static_cast<uint8_t>(p_next_state);
                    } else {
                        st.current_tier = c.to_tier;
                    }
                    ++emitted_total;
                    --r_global_left;
                }
            };

            // Unload first to free resident page-pool frames before loading new ones
            emit_list(unload_cands, unload_cnt, StreamingCellState::EVICTING, global_unloads_left);
            emit_list(load_cands, load_cnt, StreamingCellState::LOADING, global_loads_left);
            emit_list(tier_cands, tier_cnt, StreamingCellState::RESIDENT, global_tiers_left);
        }
    }
};

static_assert(sizeof(StreamingRequestBudgetQueryLogic<>) == 64, "StreamingRequestBudgetQueryLogic must be 64 bytes!");
static_assert(IsQueryLogic<StreamingRequestBudgetQueryLogic<>>, "StreamingRequestBudgetQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

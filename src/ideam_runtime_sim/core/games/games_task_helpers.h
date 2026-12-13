#pragma once

/**
 * @file games_task_helpers.h
 * @brief Shared DRY selection-iteration, typed column extraction, and query-cull/add helpers
 *        for `ideam_runtime_sim/core/games/` DOD task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <algorithm>
#include <cstdint>

namespace ideam::core::games::detail {

/**
 * @brief Iterates active row indices in `p_sel` clamped to `[0, p_cap)`.
 */
template <typename T_Fn>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline void iterate_selection_bounded(
    const MemoryBufferSelectionPOD &p_sel,
    int64_t p_cap,
    T_Fn &&p_fn
) noexcept {
    if (p_cap <= 0) {
        return;
    }
    if (p_sel.mode == SelectionMode::DENSE && p_sel.data.bitset) {
        const uint64_t *bitset = p_sel.data.bitset;
        const int64_t cap      = std::min<int64_t>(p_sel.capacity, p_cap);
        for (int64_t i = 0; i < cap; ++i) {
            if (bitset[i >> 6] & (1ULL << (i & 63))) {
                p_fn(i);
            }
        }
    } else if (p_sel.mode == SelectionMode::SPARSE && p_sel.data.indices) {
        const int64_t *indices = p_sel.data.indices;
        const int64_t count    = p_sel.element_count;
        for (int64_t i = 0; i < count; ++i) {
            const int64_t idx = indices[i];
            if (idx >= 0 && idx < p_cap) {
                p_fn(idx);
            }
        }
    } else {
        const int64_t start = std::max<int64_t>(0, p_sel.start_index);
        const int64_t count = (p_sel.element_count > 0) ? p_sel.element_count : p_cap;
        const int64_t end   = std::min<int64_t>(start + count, p_cap);
        for (int64_t i = start; i < end; ++i) {
            p_fn(i);
        }
    }
}

/**
 * @brief Shared dense bitset cull / add mutation helper for games QueryLogics.
 */
template <QueryOp Op>
inline void apply_query_selection_match(
    MemoryBufferSelectionPOD &r_sel,
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id,
    int64_t p_idx,
    bool p_matched
) noexcept {
    if (p_idx < 0 || p_idx >= r_sel.capacity) {
        return;
    }
    if constexpr (Op == QueryOp::CULL) {
        if (!p_matched && r_sel.mode == SelectionMode::DENSE && r_sel.data.bitset) {
            const uint64_t word = static_cast<uint64_t>(p_idx) >> 6;
            const uint64_t bit  = 1ULL << (p_idx & 63);
            if (r_sel.data.bitset[word] & bit) {
                r_sel.data.bitset[word] &= ~bit;
                r_sel.element_count = std::max<int64_t>(0, r_sel.element_count - 1);
            }
        }
    } else if constexpr (Op == QueryOp::ADD) {
        if (p_matched) {
            p_ctx.queue_selection_command(p_buf_id, p_idx);
            if (r_sel.mode == SelectionMode::DENSE && r_sel.data.bitset) {
                const uint64_t word = static_cast<uint64_t>(p_idx) >> 6;
                const uint64_t bit  = 1ULL << (p_idx & 63);
                if (!(r_sel.data.bitset[word] & bit)) {
                    r_sel.data.bitset[word] |= bit;
                    ++r_sel.element_count;
                }
            }
        }
    }
}

} // namespace ideam::core::games::detail

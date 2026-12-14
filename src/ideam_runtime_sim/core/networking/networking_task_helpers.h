#pragma once

/**
 * @file networking_task_helpers.h
 * @brief Shared DRY grant-resolution, selection mutation, and typed column helpers for
 *        `ideam_runtime_sim/core/networking/` DOD task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace ideam::core::networking::detail {

[[nodiscard]] inline const GrantPartPOD *resolve_primary_grant_part(
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id
) noexcept {
    if (p_buf_id != INVALID_ID) {
        return p_ctx.get_grant_part(p_buf_id);
    }
    if (p_ctx.grant && p_ctx.grant->part_count > 0) {
        return &p_ctx.grant->parts[0];
    }
    return nullptr;
}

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
                    r_sel.element_count++;
                }
            }
        }
    }
}

[[nodiscard]] inline bool is_index_selected(const MemoryBufferSelectionPOD &p_sel, int64_t p_idx) noexcept {
    if (p_idx < 0 || p_idx >= p_sel.capacity) {
        return false;
    }
    if (p_sel.mode == SelectionMode::RANGE) {
        return p_idx >= p_sel.start_index && p_idx < (p_sel.start_index + p_sel.element_count);
    }
    if (p_sel.mode == SelectionMode::DENSE && p_sel.data.bitset) {
        const uint64_t word = static_cast<uint64_t>(p_idx) >> 6;
        const uint64_t bit  = 1ULL << (p_idx & 63);
        return (p_sel.data.bitset[word] & bit) != 0ULL;
    }
    return true;
}

[[nodiscard]] inline uint32_t hash_spatial_interest_cell(
    const godot::Vector3 &p_pos,
    float p_cell_size
) noexcept {
    const float inv = 1.0f / std::max(1e-3f, p_cell_size);
    const int32_t cx = static_cast<int32_t>(std::floor(static_cast<float>(p_pos.x) * inv));
    const int32_t cy = static_cast<int32_t>(std::floor(static_cast<float>(p_pos.y) * inv));
    const int32_t cz = static_cast<int32_t>(std::floor(static_cast<float>(p_pos.z) * inv));
    uint32_t h = 2166136261u;
    h = (h ^ static_cast<uint32_t>(cx)) * 16777619u;
    h = (h ^ static_cast<uint32_t>(cy)) * 16777619u;
    h = (h ^ static_cast<uint32_t>(cz)) * 16777619u;
    return h;
}

} // namespace ideam::core::networking::detail

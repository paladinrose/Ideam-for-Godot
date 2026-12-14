#pragma once

/**
 * @file navigation_task_helpers.h
 * @brief Shared DRY conversion, RID decoding, grant-buffer resolution, selection mutation,
 *        and view access helpers for `ideam_runtime_sim/core/navigation/` DOD task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace ideam::core::navigation::detail {

[[nodiscard]] inline glm::vec3 to_glm_vec3(const godot::Vector3 &p_v) noexcept {
    return glm::vec3(static_cast<float>(p_v.x), static_cast<float>(p_v.y), static_cast<float>(p_v.z));
}

[[nodiscard]] inline godot::Vector3 to_gd_vec3(const glm::vec3 &p_v) noexcept {
    return godot::Vector3(p_v.x, p_v.y, p_v.z);
}

[[nodiscard]] inline glm::vec2 to_glm_vec2(const godot::Vector2 &p_v) noexcept {
    return glm::vec2(static_cast<float>(p_v.x), static_cast<float>(p_v.y));
}

[[nodiscard]] inline godot::Vector2 to_gd_vec2(const glm::vec2 &p_v) noexcept {
    return godot::Vector2(p_v.x, p_v.y);
}

/**
 * @brief Decodes a `godot::RID` from either a `Variant::RID` or packed `uint64_t` integer variant.
 */
[[nodiscard]] inline godot::RID parse_rid_variant(const godot::Variant &p_v) noexcept {
    if (p_v.get_type() == godot::Variant::RID) {
        return p_v;
    }
    if (p_v.get_type() == godot::Variant::INT) {
        godot::RID rid;
        const uint64_t raw = static_cast<uint64_t>(static_cast<int64_t>(p_v));
        std::memcpy(&rid, &raw, sizeof(uint64_t));
        return rid;
    }
    return godot::RID();
}

/**
 * @brief Packs a `godot::RID` into a `uint64_t` handle.
 */
[[nodiscard]] inline uint64_t encode_raw_rid(const godot::RID &p_rid) noexcept {
    uint64_t raw = 0ULL;
    std::memcpy(&raw, &p_rid, sizeof(uint64_t));
    return raw;
}

/**
 * @brief Decodes a packed `uint64_t` handle into a `godot::RID` (returns invalid RID for `0ULL`).
 */
[[nodiscard]] inline godot::RID decode_raw_rid(uint64_t p_raw_id) noexcept {
    if (p_raw_id == 0ULL) {
        return godot::RID();
    }
    godot::RID rid;
    std::memcpy(&rid, &p_raw_id, sizeof(uint64_t));
    return rid;
}

/**
 * @brief Resolves a grant part by buffer ID, falling back to `grant->parts[0]` when `p_buf_id == INVALID_ID`.
 */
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

template <typename T_Elem, typename T_View>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
[[nodiscard]] inline T_Elem read_view_1d(const T_View &p_view, int64_t p_idx) noexcept {
    if constexpr (requires { p_view[p_idx].read(); }) {
        return static_cast<T_Elem>(p_view[p_idx].read());
    } else if constexpr (requires { p_view[p_idx].load(); }) {
        return static_cast<T_Elem>(p_view[p_idx].load());
    } else if constexpr (std::is_pointer_v<decltype(p_view[p_idx])>) {
        return *reinterpret_cast<const T_Elem *>(p_view[p_idx]);
    } else {
        return static_cast<T_Elem>(p_view[p_idx]);
    }
}

template <typename T_Elem, typename T_View>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline void write_view_1d(const T_View &p_view, int64_t p_idx, const T_Elem &p_value) noexcept {
    if constexpr (std::is_pointer_v<decltype(p_view[p_idx])>) {
        *reinterpret_cast<T_Elem *>(p_view[p_idx]) = p_value;
    } else if constexpr (requires { p_view[p_idx].write(); }) {
        p_view[p_idx] = p_value;
    } else if constexpr (requires { p_view[p_idx].store(p_value); }) {
        p_view[p_idx].store(p_value);
    } else {
        (void)(p_view[p_idx] = p_value);
    }
}

/**
 * @brief Shared dense bitset cull / add mutation helper for navigation QueryLogics.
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
                    r_sel.element_count++;
                }
            }
        }
    }
}

} // namespace ideam::core::navigation::detail

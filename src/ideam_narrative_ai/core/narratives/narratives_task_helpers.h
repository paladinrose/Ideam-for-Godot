#pragma once

/**
 * @file narratives_task_helpers.h
 * @brief Shared DRY UI property, selection iteration, and query helpers for `ideam_narrative_ai/core/narratives/` task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>
#include <bit>
#include <cstdint>

namespace ideam::core::narratives::detail {

/** @brief Appends an integer `buffer_option` property entry for task inspector UI matrices. */
inline void add_buffer_ui_prop(godot::Array &r_props, const char *p_name) {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = godot::Variant::INT;
    d["hint_string"] = "buffer_option";
    r_props.push_back(d);
}

/** @brief Appends a typed scalar/range property entry for task inspector UI matrices. */
inline void add_basic_ui_prop(
    godot::Array &r_props,
    const char *p_name,
    godot::Variant::Type p_type,
    const godot::Variant &p_default = godot::Variant(),
    int p_hint = 0,
    const char *p_hint_string = ""
) {
    godot::Dictionary d;
    d["name"] = p_name;
    d["type"] = static_cast<int>(p_type);
    if (p_default.get_type() != godot::Variant::NIL) {
        d["default"] = p_default;
    }
    d["hint"]        = p_hint;
    d["hint_string"] = p_hint_string;
    r_props.push_back(d);
}

/** @brief Iterates active elements across DENSE, SPARSE, or RANGE `MemoryBufferSelectionPOD` modes. */
template <typename Fn>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline void iterate_selection(const MemoryBufferSelectionPOD &p_sel, int64_t p_cap, Fn &&p_fn) noexcept {
    if (p_sel.mode == SelectionMode::DENSE && p_sel.data.bitset) {
        const uint64_t *bitset = p_sel.data.bitset;
        const int64_t cap      = std::min<int64_t>(p_sel.capacity, p_cap);
        for (int64_t i = 0; i < cap; ++i) {
            if (bitset[i >> 6] & (1ULL << (i & 63))) {
                p_fn(i);
            }
        }
    } else if (p_sel.mode == SelectionMode::SPARSE && p_sel.data.indices) {
        for (int64_t i = 0; i < p_sel.element_count; ++i) {
            const int64_t idx = p_sel.data.indices[i];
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

/** @brief Applies `QueryOp::CULL` or `QueryOp::ADD` predicate filtering to `r_selection`. */
template <QueryOp Op, typename PredFn>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline void apply_query_op(
    MemoryBufferSelectionPOD &r_selection,
    const TaskContextPOD &p_context,
    uint32_t p_target_id,
    PredFn &&p_eval
) noexcept {
    if constexpr (Op == QueryOp::CULL) {
        if (r_selection.mode == SelectionMode::DENSE && r_selection.data.bitset) {
            uint64_t *bitset = r_selection.data.bitset;
            for (int64_t i = 0; i < r_selection.capacity; ++i) {
                if (bitset[i >> 6] & (1ULL << (i & 63))) {
                    if (!p_eval(i)) {
                        bitset[i >> 6] &= ~(1ULL << (i & 63));
                        --r_selection.element_count;
                    }
                }
            }
        } else if (r_selection.mode == SelectionMode::SPARSE && r_selection.data.indices) {
            int64_t write_ptr = 0;
            int64_t *indices  = r_selection.data.indices;
            for (int64_t i = 0; i < r_selection.element_count; ++i) {
                const int64_t idx = indices[i];
                if (p_eval(idx)) {
                    indices[write_ptr++] = idx;
                }
            }
            r_selection.element_count = write_ptr;
        } else if (r_selection.mode == SelectionMode::RANGE && r_selection.data.indices) {
            const int64_t start = std::max<int64_t>(0, r_selection.start_index);
            const int64_t end   = std::min<int64_t>(start + r_selection.element_count, r_selection.capacity);
            int64_t write_ptr   = 0;
            for (int64_t i = start; i < end; ++i) {
                if (p_eval(i)) {
                    r_selection.data.indices[write_ptr++] = i;
                }
            }
            r_selection.mode          = SelectionMode::SPARSE;
            r_selection.start_index   = 0;
            r_selection.element_count = write_ptr;
        }
    } else if constexpr (Op == QueryOp::ADD) {
        if (r_selection.unclaimed_mask) {
            const uint64_t *unclaimed = r_selection.unclaimed_mask;
            const int64_t words       = (r_selection.capacity + 63) >> 6;
            for (int64_t w = 0; w < words; ++w) {
                uint64_t mask = unclaimed[w];
                while (mask != 0ULL) {
                    const int bit_index      = std::countr_zero(mask);
                    const int64_t global_idx = (w << 6) + bit_index;
                    if (global_idx >= r_selection.capacity) break;
                    if (p_eval(global_idx)) {
                        p_context.queue_selection_command(p_target_id, global_idx);
                    }
                    mask &= (mask - 1ULL);
                }
            }
        } else {
            for (int64_t i = 0; i < r_selection.capacity; ++i) {
                if (p_eval(i)) {
                    p_context.queue_selection_command(p_target_id, i);
                }
            }
        }
    }
}

} // namespace ideam::core::narratives::detail

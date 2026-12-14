#pragma once

/**
 * @file communications_task_helpers.h
 * @brief Shared DRY UI property and buffer pointer resolution helpers for `core/communications/` task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/tasks/i_native_task.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace ideam::core::communications::detail {

/** @brief Appends an integer `buffer_option` property entry for task inspector UI matrices. */
inline void add_buffer_ui_prop(godot::Array &r_props, const char *p_name) {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = godot::Variant::INT;
    d["default"]     = static_cast<int64_t>(INVALID_ID);
    d["hint_string"] = "buffer_option";
    r_props.push_back(d);
}

/** @brief Appends a typed scalar property entry for task inspector UI matrices. */
inline void add_basic_ui_prop(
    godot::Array &r_props,
    const char *p_name,
    godot::Variant::Type p_type,
    const godot::Variant &p_default
) {
    godot::Dictionary d;
    d["name"]    = p_name;
    d["type"]    = static_cast<int>(p_type);
    d["default"] = p_default;
    r_props.push_back(d);
}

/**
 * @brief Resolves a typed buffer base pointer and active element capacity from a `TaskContextPOD`
 *        grant part or direct `MemoryManagerDOD` lookup.
 */
template <typename T_Elem>
[[nodiscard]] inline T_Elem *resolve_task_buffer_ptr(
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id,
    size_t &r_cap
) noexcept {
    r_cap = 0u;
    if (p_buf_id == INVALID_ID) return nullptr;
    if (const GrantPartPOD *part = p_ctx.get_grant_part(p_buf_id)) {
        if (part->raw_base_ptr) {
            const size_t cap = part->capacity_bytes / sizeof(T_Elem);
            r_cap = (part->selection.element_count > 0)
                ? std::min<size_t>(static_cast<size_t>(part->selection.element_count), cap)
                : cap;
            return reinterpret_cast<T_Elem *>(part->raw_base_ptr);
        }
    }
    if (p_ctx.manager) {
        if (MemoryBufferPOD *buf = p_ctx.manager->get_buffer(p_buf_id)) {
            if (buf->master_block_ptr) {
                const size_t cap = static_cast<size_t>(std::max<int64_t>(0, buf->max_elements));
                r_cap = (buf->current_count > 0)
                    ? std::min<size_t>(static_cast<size_t>(buf->current_count), cap)
                    : cap;
                return reinterpret_cast<T_Elem *>(buf->master_block_ptr + buf->memory_offset);
            }
        }
    }
    return nullptr;
}

} // namespace ideam::core::communications::detail

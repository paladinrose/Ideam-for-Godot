#pragma once

/**
 * @file animation_task_helpers.h
 * @brief Shared DRY conversion, view access, and grant-buffer resolution helpers for
 *        `ideam_spatial/core/animation/` DOD task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/animation/animation_common.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/tasks/i_native_task.h"

#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cstdint>
#include <type_traits>

namespace ideam::core::animation::detail {

[[nodiscard]] inline glm::vec3 to_glm_vec3(const godot::Vector3 &p_v) noexcept {
    return glm::vec3(static_cast<float>(p_v.x), static_cast<float>(p_v.y), static_cast<float>(p_v.z));
}

[[nodiscard]] inline godot::Vector3 to_gd_vec3(const glm::vec3 &p_v) noexcept {
    return godot::Vector3(p_v.x, p_v.y, p_v.z);
}

[[nodiscard]] inline glm::quat to_glm_quat(const godot::Vector4 &p_xyzw) noexcept {
    return glm::quat(
        static_cast<float>(p_xyzw.w),
        static_cast<float>(p_xyzw.x),
        static_cast<float>(p_xyzw.y),
        static_cast<float>(p_xyzw.z)
    );
}

[[nodiscard]] inline glm::quat to_glm_quat(const godot::Quaternion &p_q) noexcept {
    return glm::quat(
        static_cast<float>(p_q.w),
        static_cast<float>(p_q.x),
        static_cast<float>(p_q.y),
        static_cast<float>(p_q.z)
    );
}

[[nodiscard]] inline godot::Quaternion to_gd_quat(const glm::quat &p_q) noexcept {
    return godot::Quaternion(p_q.x, p_q.y, p_q.z, p_q.w);
}

[[nodiscard]] inline godot::Vector4 to_gd_vec4(const glm::vec4 &p_v) noexcept {
    return godot::Vector4(p_v.x, p_v.y, p_v.z, p_v.w);
}

[[nodiscard]] inline godot::Quaternion shortest_arc_gd_quat(
    const godot::Vector3 &p_from,
    const godot::Vector3 &p_to
) noexcept {
    return to_gd_quat(ideam::core::shortest_arc_quat(to_glm_vec3(p_from), to_glm_vec3(p_to)));
}

/**
 * @brief Resolves a typed base pointer & readable element count from active TaskGrant parts,
 *        with optional fallback to `MemoryManagerDOD` for auxiliary config/state buffers.
 */
template <typename T_Elem>
[[nodiscard]] inline T_Elem *resolve_buffer_ptr(
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id,
    size_t &r_cap
) noexcept {
    r_cap = 0u;
    if (p_buf_id == INVALID_ID) {
        return nullptr;
    }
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
                uint8_t *raw = buf->master_block_ptr + buf->memory_offset;
                const int64_t count = (buf->current_count > 0) ? buf->current_count : buf->max_elements;
                r_cap = static_cast<size_t>(std::max<int64_t>(0, count));
                return reinterpret_cast<T_Elem *>(raw);
            }
        }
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

} // namespace ideam::core::animation::detail

#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/memory/views/swap_view.h"
#include "core/physics/physics_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string_view>

namespace ideam::core {

/**
 * @brief `EulerIntegrationTransformLogic<T>`
 *
 * Symplectic Euler integrator (`pos += vel * dt * time_scale`) supporting `SwapView`
 * double-buffered disjoint writes, SIMD flat fast paths, and intra-task `WorkerThreadPool`
 * `execute_range` slicing.
 */
template <typename T = godot::Vector3>
struct alignas(64) EulerIntegrationTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SwapView<ValueType, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::SWAP_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::FLOAT32 | DataType::FLOAT64 | DataType::VECTOR2 | DataType::VECTOR3 | DataType::VECTOR4;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Euler Integration";
    static constexpr std::string_view ui_category  = "Physics/Integration";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t position_buffer_id  = INVALID_ID; ///< 4B: Primary position buffer
    uint32_t velocity_buffer_id  = INVALID_ID; ///< 4B: Velocity buffer
    float time_scale             = 1.0f;       ///< 4B: Multiplier applied to context.delta
    uint8_t reserved_padding[52] = {0};        ///< 52B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary time_prop;
        time_prop["name"]        = "time_scale";
        time_prop["type"]        = godot::Variant::FLOAT;
        time_prop["default"]     = 1.0f;
        time_prop["hint"]        = godot::PROPERTY_HINT_NONE;
        time_prop["hint_string"] = "suffix:x";
        props.push_back(time_prop);

        godot::Dictionary pos_prop;
        pos_prop["name"]        = "position_buffer_id";
        pos_prop["type"]        = godot::Variant::INT;
        pos_prop["hint_string"] = "buffer_option";
        props.push_back(pos_prop);

        godot::Dictionary vel_prop;
        vel_prop["name"]        = "velocity_buffer_id";
        vel_prop["type"]        = godot::Variant::INT;
        vel_prop["hint_string"] = "buffer_option";
        props.push_back(vel_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("time_scale")) {
            time_scale = static_cast<float>(p_props["time_scale"]);
        }
        if (p_props.has("position_buffer_id")) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && position_buffer_id == INVALID_ID) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("velocity_buffer_id")) {
            velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["velocity_buffer_id"]));
        }
    }

    /**
     * @brief Intra-task parallel slice entry point invoked by `TaskGraphDOD` via `WorkerThreadPool`.
     */
    template <typename T_View, typename T_Strategy>
    inline void execute_range(const TaskContextPOD &p_context, T_View &p_pos_view, int64_t p_start, int64_t p_count) const {
        if (p_count <= 0) {
            return;
        }

        const float dt = static_cast<float>(p_context.delta) * time_scale;

        const GrantPartPOD *pos_part = p_context.get_grant_part(position_buffer_id);
        const GrantPartPOD *vel_part = p_context.get_grant_part(velocity_buffer_id);
        if (!pos_part || !vel_part || !vel_part->raw_base_ptr) {
            return;
        }

        const MemoryBufferSelectionPOD &sel = pos_part->selection;
        const int64_t pos_cap = static_cast<int64_t>(pos_part->capacity_bytes / sizeof(ValueType));
        const int64_t vel_cap = static_cast<int64_t>(vel_part->capacity_bytes / sizeof(ValueType));
        const int64_t max_cap = std::min(pos_cap, vel_cap);

        if (sel.mode == SelectionMode::RANGE) {
            MemoryBufferSelectionPOD slice_sel = sel;
            slice_sel.start_index = sel.start_index + p_start;
            slice_sel.element_count = std::min<int64_t>(p_count, std::max<int64_t>(0, sel.element_count - p_start));
            if (slice_sel.element_count <= 0) {
                return;
            }
            if (_try_execute_flat_simd<T_View, T_Strategy>(p_pos_view, pos_part, vel_part, slice_sel, dt)) {
                return;
            }
        } else if (sel.mode == SelectionMode::DENSE && sel.data.bitset) {
            const int64_t limit = std::min({sel.capacity, max_cap, p_start + p_count});
            const uint64_t *IDEAM_RESTRICT bitset = sel.data.bitset;
            using VelView = SingleElementView<ValueType, T_Strategy>;
            VelView vel_view;
            vel_view.bind(vel_part);

            for (int64_t i = p_start; i < limit; ++i) {
                if (bitset[i >> 6] & (1ULL << (i & 63))) {
                    const ValueType current_pos = physics::detail::read_view_1d<ValueType>(p_pos_view, i);
                    const ValueType current_vel = physics::detail::read_view_1d<ValueType>(vel_view, i);
                    physics::detail::write_view_1d<ValueType>(p_pos_view, i, static_cast<ValueType>(current_pos + (current_vel * dt)));
                }
            }
            return;
        }

        const int64_t end = std::min<int64_t>({p_start + p_count, sel.element_count, max_cap});
        using VelView = SingleElementView<ValueType, T_Strategy>;
        VelView vel_view;
        vel_view.bind(vel_part);

        for (int64_t i = p_start; i < end; ++i) {
            const ValueType current_pos = physics::detail::read_view_1d<ValueType>(p_pos_view, i);
            const ValueType current_vel = physics::detail::read_view_1d<ValueType>(vel_view, i);
            physics::detail::write_view_1d<ValueType>(p_pos_view, i, static_cast<ValueType>(current_pos + (current_vel * dt)));
        }
    }

    template <typename T_View, typename T_Strategy>
    inline void execute(const TaskContextPOD &p_context, T_View &p_pos_view) const {
        const float dt = static_cast<float>(p_context.delta) * time_scale;

        const GrantPartPOD *pos_part = p_context.get_grant_part(position_buffer_id);
        if (!pos_part) {
            return;
        }
        const GrantPartPOD *vel_part = p_context.get_grant_part(velocity_buffer_id);
        if (!vel_part || !vel_part->raw_base_ptr) {
            return;
        }

        if (_try_execute_flat_simd<T_View, T_Strategy>(p_pos_view, pos_part, vel_part, pos_part->selection, dt)) {
            return;
        }

        const int64_t pos_cap = static_cast<int64_t>(pos_part->capacity_bytes / sizeof(ValueType));
        const int64_t vel_cap = static_cast<int64_t>(vel_part->capacity_bytes / sizeof(ValueType));
        const int64_t count = std::min<int64_t>({pos_part->selection.element_count, pos_cap, vel_cap});

        using VelView = SingleElementView<ValueType, T_Strategy>;
        VelView vel_view;
        vel_view.bind(vel_part);

        for (int64_t i = 0; i < count; ++i) {
            const ValueType current_pos = physics::detail::read_view_1d<ValueType>(p_pos_view, i);
            const ValueType current_vel = physics::detail::read_view_1d<ValueType>(vel_view, i);
            physics::detail::write_view_1d<ValueType>(p_pos_view, i, static_cast<ValueType>(current_pos + (current_vel * dt)));
        }
    }

private:
    template <typename T_View, typename T_Strategy>
    static inline bool _try_execute_flat_simd(
        T_View &p_pos_view,
        const GrantPartPOD *p_pos_part,
        const GrantPartPOD *p_vel_part,
        const MemoryBufferSelectionPOD &p_selection,
        float p_dt
    ) noexcept {
        if constexpr (std::is_same_v<T_Strategy, FlatStrategy> &&
                      requires { p_pos_view.read_head; p_pos_view.write_head; }) {
            const int64_t pos_cap = static_cast<int64_t>(p_pos_part->capacity_bytes / sizeof(ValueType));
            const int64_t vel_cap = static_cast<int64_t>(p_vel_part->capacity_bytes / sizeof(ValueType));
            const int64_t max_elements = std::min(pos_cap, vel_cap);
            if (max_elements <= 0 || !p_pos_view.read_head || !p_pos_view.write_head) {
                return true;
            }

            const ValueType *src_pos = p_pos_view.read_head;
            ValueType *dst_pos       = p_pos_view.write_head;
            const ValueType *vel_raw = reinterpret_cast<const ValueType *>(p_vel_part->raw_base_ptr);

            if (src_pos != dst_pos && dst_pos != vel_raw) {
                const bool all_aligned =
                    is_aligned_to<SIMD_ALIGNMENT>(src_pos) &&
                    is_aligned_to<SIMD_ALIGNMENT>(dst_pos) &&
                    is_aligned_to<SIMD_ALIGNMENT>(vel_raw);

                if (all_aligned) {
                    _execute_disjoint_simd(
                        p_selection, max_elements,
                        std::assume_aligned<SIMD_ALIGNMENT>(src_pos),
                        std::assume_aligned<SIMD_ALIGNMENT>(dst_pos),
                        std::assume_aligned<SIMD_ALIGNMENT>(vel_raw),
                        p_dt
                    );
                } else {
                    _execute_disjoint_simd(p_selection, max_elements, src_pos, dst_pos, vel_raw, p_dt);
                }
                return true;
            }
            if (src_pos == dst_pos && dst_pos != vel_raw) {
                const bool all_aligned =
                    is_aligned_to<SIMD_ALIGNMENT>(dst_pos) &&
                    is_aligned_to<SIMD_ALIGNMENT>(vel_raw);

                if (all_aligned) {
                    _execute_inplace_simd(
                        p_selection, max_elements,
                        std::assume_aligned<SIMD_ALIGNMENT>(dst_pos),
                        std::assume_aligned<SIMD_ALIGNMENT>(vel_raw),
                        p_dt
                    );
                } else {
                    _execute_inplace_simd(p_selection, max_elements, dst_pos, vel_raw, p_dt);
                }
                return true;
            }
        } else if constexpr (std::is_same_v<T_Strategy, FlatStrategy> &&
                             requires { p_pos_view.head_ptr; } &&
                             !(requires { p_pos_view[0].load(); })) {
            const int64_t pos_cap = static_cast<int64_t>(p_pos_part->capacity_bytes / sizeof(ValueType));
            const int64_t vel_cap = static_cast<int64_t>(p_vel_part->capacity_bytes / sizeof(ValueType));
            const int64_t max_elements = std::min(pos_cap, vel_cap);
            if (max_elements <= 0 || !p_pos_view.head_ptr) {
                return true;
            }

            ValueType *dst_pos       = p_pos_view.head_ptr;
            const ValueType *vel_raw = reinterpret_cast<const ValueType *>(p_vel_part->raw_base_ptr);
            if (dst_pos != vel_raw) {
                const bool all_aligned =
                    is_aligned_to<SIMD_ALIGNMENT>(dst_pos) &&
                    is_aligned_to<SIMD_ALIGNMENT>(vel_raw);

                if (all_aligned) {
                    _execute_inplace_simd(
                        p_selection, max_elements,
                        std::assume_aligned<SIMD_ALIGNMENT>(dst_pos),
                        std::assume_aligned<SIMD_ALIGNMENT>(vel_raw),
                        p_dt
                    );
                } else {
                    _execute_inplace_simd(p_selection, max_elements, dst_pos, vel_raw, p_dt);
                }
                return true;
            }
        }
        return false;
    }

    static inline void _execute_disjoint_simd(
        const MemoryBufferSelectionPOD &p_selection,
        int64_t p_max_elements,
        const ValueType *IDEAM_RESTRICT p_src_pos,
        ValueType *IDEAM_RESTRICT p_dst_pos,
        const ValueType *IDEAM_RESTRICT p_vel,
        float p_dt
    ) noexcept {
        p_selection.for_each_selected(
            p_max_elements,
            [&](int64_t p_start, int64_t p_len) noexcept {
                const ValueType *IDEAM_RESTRICT s = p_src_pos + p_start;
                ValueType *IDEAM_RESTRICT       d = p_dst_pos + p_start;
                const ValueType *IDEAM_RESTRICT v = p_vel + p_start;
                for (int64_t i = 0; i < p_len; ++i) {
                    d[i] = static_cast<ValueType>(s[i] + (v[i] * p_dt));
                }
            },
            [&](int64_t p_idx) noexcept {
                p_dst_pos[p_idx] = static_cast<ValueType>(p_src_pos[p_idx] + (p_vel[p_idx] * p_dt));
            }
        );
    }

    static inline void _execute_inplace_simd(
        const MemoryBufferSelectionPOD &p_selection,
        int64_t p_max_elements,
        ValueType *IDEAM_RESTRICT p_pos,
        const ValueType *IDEAM_RESTRICT p_vel,
        float p_dt
    ) noexcept {
        p_selection.for_each_selected(
            p_max_elements,
            [&](int64_t p_start, int64_t p_len) noexcept {
                ValueType *IDEAM_RESTRICT       p = p_pos + p_start;
                const ValueType *IDEAM_RESTRICT v = p_vel + p_start;
                for (int64_t i = 0; i < p_len; ++i) {
                    p[i] = static_cast<ValueType>(p[i] + (v[i] * p_dt));
                }
            },
            [&](int64_t p_idx) noexcept {
                p_pos[p_idx] = static_cast<ValueType>(p_pos[p_idx] + (p_vel[p_idx] * p_dt));
            }
        );
    }
};

static_assert(sizeof(EulerIntegrationTransformLogic<>) == 64, "EulerIntegrationTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<EulerIntegrationTransformLogic<>>, "EulerIntegrationTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

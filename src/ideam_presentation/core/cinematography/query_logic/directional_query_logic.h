#pragma once

#include "core/cinematography/cinematography_common.h"
#include "core/cinematography/cinematography_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `DirectionalQueryLogic<T, T_Strategy, T_View>`
 *
 * Evaluates directional cone dot-product tests (`WITHIN_ANGLE`, `OUTSIDE_ANGLE`,
 * `FACING_EACH_OTHER`, `PERPENDICULAR`) and closed-form 3D/ND line collinearity
 * (`COLLINEAR_ALIGNMENT`) across `Vector2`, `Vector3`, and `Vector4` buffers.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) DirectionalQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities =
        ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA |
        BufferLayoutType::SPARSE_SET | BufferLayoutType::TILED_SOA;
    static constexpr DataType required_types =
        DataType::VECTOR2 | DataType::VECTOR3 | DataType::VECTOR4;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Directional & Collinear Alignment Query";
    static constexpr std::string_view ui_category  = "Cinematography/Query";

    using Comparison = DirectionalComparison;

    // --- Configuration State (Strictly 64-Byte Cache-Aligned across all vector dimensions) ---
    uint32_t target_buffer_id   = INVALID_ID; // 4B
    float angle_threshold       = 0.0f;       // 4B: cos(angle)
    float alignment_tolerance   = 0.1f;       // 4B: perpendicular distance epsilon (meters)
    uint16_t column_id          = 0u;         // 2B
    uint8_t op                  = static_cast<uint8_t>(DirectionalComparison::WITHIN_ANGLE); // 1B
    uint8_t reserved_pad        = 0u;         // 1B -> 16B
    float target_direction[4]   = {0.0f, 0.0f, -1.0f, 0.0f}; // 16B -> 32B
    float line_start[4]         = {0.0f, 0.0f, 0.0f, 0.0f};  // 16B -> 48B
    float line_end[4]           = {0.0f, 0.0f, -1.0f, 0.0f}; // 16B -> 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        cinematography::detail::add_buffer_ui_prop(props, "target_buffer_id");
        cinematography::detail::add_basic_ui_prop(props, "column_id", godot::Variant::INT, 0);

        godot::Dictionary op_prop;
        op_prop["name"]        = "op";
        op_prop["type"]        = godot::Variant::INT;
        op_prop["hint"]        = godot::PROPERTY_HINT_ENUM;
        op_prop["hint_string"] = "Within Angle:0,Outside Angle:1,Facing Each Other:2,Perpendicular:3,Collinear Alignment:4";
        props.push_back(op_prop);

        cinematography::detail::add_basic_ui_prop(props, "target_direction", godot::Variant::VECTOR3, godot::Vector3(0.0f, 0.0f, -1.0f));
        cinematography::detail::add_basic_ui_prop(props, "line_start", godot::Variant::VECTOR3, godot::Vector3(0.0f, 0.0f, 0.0f));
        cinematography::detail::add_basic_ui_prop(props, "line_end", godot::Variant::VECTOR3, godot::Vector3(0.0f, 0.0f, -1.0f));
        cinematography::detail::add_basic_ui_prop(props, "angle_threshold", godot::Variant::FLOAT, 0.0f);
        cinematography::detail::add_basic_ui_prop(props, "alignment_tolerance", godot::Variant::FLOAT, 0.1f);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("buffer_id") && target_buffer_id == INVALID_ID) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }
        if (p_props.has("column_id")) {
            column_id = static_cast<uint16_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["column_id"]), 0, 65535));
        }
        if (p_props.has("op")) {
            op = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["op"]), 0, 4));
        }
        auto read_vec4 = [](const godot::Variant &p_v, float r_out[4]) noexcept {
            if (p_v.get_type() == godot::Variant::VECTOR2) {
                const godot::Vector2 v = p_v;
                r_out[0] = v.x; r_out[1] = v.y; r_out[2] = 0.0f; r_out[3] = 0.0f;
            } else if (p_v.get_type() == godot::Variant::VECTOR4) {
                const godot::Vector4 v = p_v;
                r_out[0] = v.x; r_out[1] = v.y; r_out[2] = v.z; r_out[3] = v.w;
            } else {
                const godot::Vector3 v = p_v;
                r_out[0] = v.x; r_out[1] = v.y; r_out[2] = v.z; r_out[3] = 0.0f;
            }
        };
        if (p_props.has("target_direction")) {
            read_vec4(p_props["target_direction"], target_direction);
        }
        if (p_props.has("line_start")) {
            read_vec4(p_props["line_start"], line_start);
        }
        if (p_props.has("line_end")) {
            read_vec4(p_props["line_end"], line_end);
        }
        if (p_props.has("angle_threshold")) {
            angle_threshold = std::cos(static_cast<float>(p_props["angle_threshold"]));
        }
        if (p_props.has("angle_cos_threshold")) {
            angle_threshold = static_cast<float>(p_props["angle_cos_threshold"]);
        }
        if (p_props.has("alignment_tolerance")) {
            alignment_tolerance = std::max(0.0f, static_cast<float>(p_props["alignment_tolerance"]));
        }
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, godot::Vector2> || std::is_same_v<T, godot::Vector3> || std::is_same_v<T, godot::Vector4>) {
            const GrantPartPOD *part = cinematography::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!part || !part->raw_base_ptr) {
                return;
            }
            const uint32_t stride = std::max<uint32_t>(sizeof(T), part->element_stride);
            const int64_t n_elems = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(part->capacity_bytes / stride)
            );

            auto unpack = [](const T &p_val, float r_xyzw[4]) noexcept {
                r_xyzw[0] = p_val.x;
                r_xyzw[1] = p_val.y;
                if constexpr (std::is_same_v<T, godot::Vector2>) {
                    r_xyzw[2] = 0.0f;
                    r_xyzw[3] = 0.0f;
                } else if constexpr (std::is_same_v<T, godot::Vector3>) {
                    r_xyzw[2] = p_val.z;
                    r_xyzw[3] = 0.0f;
                } else {
                    r_xyzw[2] = p_val.z;
                    r_xyzw[3] = p_val.w;
                }
            };

            auto evaluate_elem = [&](int64_t p_idx) noexcept -> bool {
                T elem{};
                std::memcpy(&elem, part->raw_base_ptr + static_cast<size_t>(p_idx) * stride, sizeof(T));
                float v[4];
                unpack(elem, v);

                const auto cmp = static_cast<DirectionalComparison>(op);
                if (cmp == DirectionalComparison::COLLINEAR_ALIGNMENT) {
                    float ab[4] = {
                        line_end[0] - line_start[0],
                        line_end[1] - line_start[1],
                        line_end[2] - line_start[2],
                        line_end[3] - line_start[3]
                    };
                    float ab_len_sq = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2] + ab[3] * ab[3];
                    if (ab_len_sq <= 1e-12f) {
                        for (int k = 0; k < 4; ++k) ab[k] = target_direction[k];
                        ab_len_sq = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2] + ab[3] * ab[3];
                        if (ab_len_sq <= 1e-12f) {
                            return false;
                        }
                    }
                    const float ap[4] = {
                        v[0] - line_start[0],
                        v[1] - line_start[1],
                        v[2] - line_start[2],
                        v[3] - line_start[3]
                    };
                    const float max_cross_sq = (alignment_tolerance * alignment_tolerance) * ab_len_sq;
                    if constexpr (std::is_same_v<T, godot::Vector3>) {
                        const float cx = ap[1] * ab[2] - ap[2] * ab[1];
                        const float cy = ap[2] * ab[0] - ap[0] * ab[2];
                        const float cz = ap[0] * ab[1] - ap[1] * ab[0];
                        return (cx * cx + cy * cy + cz * cz) <= max_cross_sq;
                    } else {
                        const float ap_len_sq = ap[0] * ap[0] + ap[1] * ap[1] + ap[2] * ap[2] + ap[3] * ap[3];
                        const float dot_ap_ab = ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2] + ap[3] * ab[3];
                        const float ortho_num = std::max(0.0f, ap_len_sq * ab_len_sq - dot_ap_ab * dot_ap_ab);
                        return ortho_num <= max_cross_sq;
                    }
                }

                const float dot_val =
                    v[0] * target_direction[0] +
                    v[1] * target_direction[1] +
                    v[2] * target_direction[2] +
                    v[3] * target_direction[3];

                switch (cmp) {
                    case DirectionalComparison::WITHIN_ANGLE:      return dot_val >= angle_threshold;
                    case DirectionalComparison::OUTSIDE_ANGLE:     return dot_val < angle_threshold;
                    case DirectionalComparison::FACING_EACH_OTHER: return dot_val <= -angle_threshold;
                    case DirectionalComparison::PERPENDICULAR:     return std::abs(dot_val) <= angle_threshold;
                    case DirectionalComparison::COLLINEAR_ALIGNMENT:
                    default:
                        return false;
                }
            };

            if constexpr (Op == QueryOp::CULL) {
                if (r_selection.mode == SelectionMode::DENSE && r_selection.data.bitset) {
                    uint64_t *bitset = r_selection.data.bitset;
                    for (int64_t i = 0; i < n_elems; ++i) {
                        const uint64_t word = static_cast<uint64_t>(i) >> 6;
                        const uint64_t bit  = 1ULL << (i & 63);
                        if ((bitset[word] & bit) != 0ULL && !evaluate_elem(i)) {
                            bitset[word] &= ~bit;
                            r_selection.element_count = std::max<int64_t>(0, r_selection.element_count - 1);
                        }
                    }
                } else if (r_selection.mode == SelectionMode::SPARSE && r_selection.data.indices) {
                    int64_t write_ptr = 0;
                    int64_t *indices = r_selection.data.indices;
                    for (int64_t i = 0; i < r_selection.element_count; ++i) {
                        const int64_t idx = indices[i];
                        if (idx >= 0 && idx < n_elems && evaluate_elem(idx)) {
                            indices[write_ptr++] = idx;
                        }
                    }
                    r_selection.element_count = write_ptr;
                }
            } else if constexpr (Op == QueryOp::ADD) {
                const uint64_t *unclaimed = r_selection.unclaimed_mask;
                if (!unclaimed) {
                    return;
                }
                const int64_t words = (n_elems + 63) >> 6;
                for (int64_t w = 0; w < words; ++w) {
                    uint64_t mask = unclaimed[w];
                    while (mask != 0ULL) {
                        const int bit_index = std::countr_zero(mask);
                        const int64_t global_index = (w << 6) + bit_index;
                        if (global_index >= n_elems) {
                            break;
                        }
                        if (evaluate_elem(global_index)) {
                            p_ctx.queue_selection_command(target_buffer_id, global_index);
                        }
                        mask &= (mask - 1ULL);
                    }
                }
            }
        }
    }
};

static_assert(sizeof(DirectionalQueryLogic<godot::Vector2>) == 64, "DirectionalQueryLogic<Vector2> must be 64 bytes!");
static_assert(sizeof(DirectionalQueryLogic<godot::Vector3>) == 64, "DirectionalQueryLogic<Vector3> must be 64 bytes!");
static_assert(sizeof(DirectionalQueryLogic<godot::Vector4>) == 64, "DirectionalQueryLogic<Vector4> must be 64 bytes!");
static_assert(alignof(DirectionalQueryLogic<>) == 64, "DirectionalQueryLogic must be 64-byte aligned!");
static_assert(IsQueryLogic<DirectionalQueryLogic<>>, "DirectionalQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

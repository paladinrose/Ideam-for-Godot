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
#include <godot_cpp/variant/plane.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `FrustumQueryLogic<T, T_Strategy, T_View>`
 *
 * Evaluates SoA 6-plane frustum intersection (with optional per-element bounding sphere radii)
 * against contiguous `Vector3` or `Vector4` (`xyz` + optional `w` radius) point buffers.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) FrustumQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities =
        ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA |
        BufferLayoutType::SPARSE_SET | BufferLayoutType::TILED_SOA;
    static constexpr DataType required_types = DataType::VECTOR3 | DataType::VECTOR4;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Camera Frustum Cull Query";
    static constexpr std::string_view ui_category  = "Cinematography/Query";

    static constexpr uint32_t MAX_PLANES = 6u;

    // --- Configuration State (Strictly 128-Byte Cache-Aligned SoA) ---
    uint32_t target_buffer_id      = INVALID_ID; // 4B: World positions (Vector3 or Vector4)
    uint32_t radius_buffer_id      = INVALID_ID; // 4B: Optional float bounding-sphere radii
    uint32_t num_planes            = 6u;         // 4B: Active plane count [0..6]
    float default_radius           = 0.0f;       // 4B -> 16B
    float plane_nx[6]              = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}; // 24B -> 40B
    float plane_ny[6]              = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}; // 24B -> 64B
    float plane_nz[6]              = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}; // 24B -> 88B
    float plane_d[6]               = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}; // 24B -> 112B
    uint8_t invert_result          = 0u;         // 1B
    uint8_t use_w_as_radius        = 1u;         // 1B
    uint8_t reserved_padding[14]   = {0u};       // 14B -> Total = 128B

    static godot::Array get_ui_properties() {
        godot::Array props;
        cinematography::detail::add_buffer_ui_prop(props, "target_buffer_id");
        cinematography::detail::add_buffer_ui_prop(props, "radius_buffer_id");
        cinematography::detail::add_basic_ui_prop(props, "num_planes", godot::Variant::INT, 6);
        cinematography::detail::add_basic_ui_prop(props, "default_radius", godot::Variant::FLOAT, 0.0f);
        cinematography::detail::add_basic_ui_prop(props, "invert_result", godot::Variant::BOOL, false);
        cinematography::detail::add_basic_ui_prop(props, "use_w_as_radius", godot::Variant::BOOL, true);

        godot::Dictionary norm_prop;
        norm_prop["name"]        = "plane_normals";
        norm_prop["type"]        = godot::Variant::ARRAY;
        norm_prop["hint_string"] = "Array of Vector3";
        props.push_back(norm_prop);

        godot::Dictionary dist_prop;
        dist_prop["name"]        = "plane_distances";
        dist_prop["type"]        = godot::Variant::ARRAY;
        dist_prop["hint_string"] = "Array of Float";
        props.push_back(dist_prop);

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
        if (p_props.has("radius_buffer_id")) {
            radius_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["radius_buffer_id"]));
        }
        if (p_props.has("num_planes")) {
            num_planes = static_cast<uint32_t>(
                std::clamp<int64_t>(static_cast<int64_t>(p_props["num_planes"]), 0, static_cast<int64_t>(MAX_PLANES))
            );
        }
        if (p_props.has("default_radius")) {
            default_radius = std::max(0.0f, static_cast<float>(p_props["default_radius"]));
        }
        if (p_props.has("invert_result")) {
            invert_result = static_cast<bool>(p_props["invert_result"]) ? 1u : 0u;
        }
        if (p_props.has("use_w_as_radius")) {
            use_w_as_radius = static_cast<bool>(p_props["use_w_as_radius"]) ? 1u : 0u;
        }
        if (p_props.has("planes")) {
            const godot::Array arr = p_props["planes"];
            const uint32_t count = std::min<uint32_t>(MAX_PLANES, static_cast<uint32_t>(arr.size()));
            num_planes = count;
            for (uint32_t i = 0u; i < count; ++i) {
                const godot::Plane pl = arr[i];
                plane_nx[i] = pl.normal.x;
                plane_ny[i] = pl.normal.y;
                plane_nz[i] = pl.normal.z;
                plane_d[i]  = pl.d;
            }
        }
        if (p_props.has("plane_normals")) {
            const godot::Array arr = p_props["plane_normals"];
            const uint32_t count = std::min<uint32_t>(num_planes, static_cast<uint32_t>(arr.size()));
            for (uint32_t i = 0u; i < count; ++i) {
                const godot::Vector3 n = arr[i];
                plane_nx[i] = n.x;
                plane_ny[i] = n.y;
                plane_nz[i] = n.z;
            }
        }
        if (p_props.has("plane_distances")) {
            const godot::Array arr = p_props["plane_distances"];
            const uint32_t count = std::min<uint32_t>(num_planes, static_cast<uint32_t>(arr.size()));
            for (uint32_t i = 0u; i < count; ++i) {
                plane_d[i] = static_cast<float>(arr[i]);
            }
        }
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, godot::Vector3> || std::is_same_v<T, godot::Vector4>) {
            const GrantPartPOD *pos_part = cinematography::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *rad_part = (radius_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(radius_buffer_id) : nullptr;
            const uint32_t stride = std::max<uint32_t>(sizeof(T), pos_part->element_stride);
            const int64_t n_elems = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(pos_part->capacity_bytes / stride)
            );

            auto evaluate_elem = [&](int64_t p_idx) noexcept -> bool {
                T elem{};
                std::memcpy(&elem, pos_part->raw_base_ptr + static_cast<size_t>(p_idx) * stride, sizeof(T));

                float radius = default_radius;
                if (rad_part) {
                    (void)cinematography::detail::read_float_elem(*rad_part, p_idx, radius);
                    radius = std::max(0.0f, radius);
                } else if constexpr (std::is_same_v<T, godot::Vector4>) {
                    if (use_w_as_radius != 0u && elem.w > 0.0f) {
                        radius = elem.w;
                    }
                }

                bool inside = true;
                for (uint32_t p = 0u; p < num_planes; ++p) {
                    const float dist =
                        plane_nx[p] * elem.x +
                        plane_ny[p] * elem.y +
                        plane_nz[p] * elem.z -
                        plane_d[p];
                    if (dist > radius) {
                        inside = false;
                        break;
                    }
                }
                return (invert_result != 0u) ? !inside : inside;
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

static_assert(sizeof(FrustumQueryLogic<>) == 128, "FrustumQueryLogic must be exactly 128 bytes!");
static_assert(alignof(FrustumQueryLogic<>) == 64, "FrustumQueryLogic must be 64-byte aligned!");
static_assert(IsQueryLogic<FrustumQueryLogic<>>, "FrustumQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

#pragma once

#include "core/materials/materials_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/strategies.h"
#include "core/memory/views/swap_view.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `ShaderParameterEpsilonDirtyQueryLogic<T, T_Strategy, T_View>`
 *
 * Compares current per-instance shader parameter values against last-committed shadow
 * values, culling or adding instances whose squared L2 change exceeds `epsilon^2`
 * (and optionally updating the shadow buffer on dirty) so downstream GPU RID sync tasks
 * only touch modified instances.
 */
template <
    typename T = float,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SwapView
>
struct alignas(64) ShaderParameterEpsilonDirtyQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities =
        ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS | ViewCapability::SWAP_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA |
        BufferLayoutType::SPARSE_SET | BufferLayoutType::TILED_SOA;
    static constexpr DataType required_types =
        DataType::FLOAT32 | DataType::VECTOR2 | DataType::VECTOR3 | DataType::VECTOR4 | DataType::COLOR;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Shader Parameter Epsilon Dirty Query";
    static constexpr std::string_view ui_category  = "Materials/Query";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id    = INVALID_ID; // 4B: Current parameter value buffer
    uint32_t shadow_buffer_id    = INVALID_ID; // 4B: Last-committed shadow value buffer
    float epsilon                = 1e-4f;      // 4B
    bool commit_shadow_on_dirty  = true;       // 1B
    uint8_t reserved_padding[51] = {0};        // 51B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        materials::detail::add_buffer_ui_prop(props, "target_buffer_id");
        materials::detail::add_buffer_ui_prop(props, "shadow_buffer_id");
        materials::detail::add_basic_ui_prop(props, "epsilon", godot::Variant::FLOAT, 1e-4f);
        materials::detail::add_basic_ui_prop(props, "commit_shadow_on_dirty", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("shadow_buffer_id")) {
            shadow_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["shadow_buffer_id"]));
        }
        if (p_props.has("epsilon")) {
            epsilon = std::max(0.0f, static_cast<float>(p_props["epsilon"]));
        }
        if (p_props.has("commit_shadow_on_dirty")) {
            commit_shadow_on_dirty = static_cast<bool>(p_props["commit_shadow_on_dirty"]);
        }
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            const GrantPartPOD *cur_part = materials::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            GrantPartPOD *prev_part      = (shadow_buffer_id != INVALID_ID)
                ? const_cast<GrantPartPOD *>(p_ctx.get_grant_part(shadow_buffer_id))
                : ((p_ctx.grant && p_ctx.grant->part_count > 1) ? &p_ctx.grant->parts[1] : nullptr);
            if (!cur_part || !cur_part->raw_base_ptr || !prev_part || !prev_part->raw_base_ptr) {
                return;
            }

            const uint32_t cur_stride      = std::max<uint32_t>(sizeof(float), cur_part->element_stride);
            const uint32_t prev_stride     = std::max<uint32_t>(sizeof(float), prev_part->element_stride);
            const uint32_t floats_per_elem = std::max<uint32_t>(1u, std::min(cur_stride, prev_stride) / sizeof(float));
            const int64_t n_elems = std::min<int64_t>(
                r_selection.capacity,
                std::min<int64_t>(
                    static_cast<int64_t>(cur_part->capacity_bytes / cur_stride),
                    static_cast<int64_t>(prev_part->capacity_bytes / prev_stride)
                )
            );
            const float eps2 = epsilon * epsilon;

            for (int64_t i = 0; i < n_elems; ++i) {
                const float *cur_f = reinterpret_cast<const float *>(cur_part->raw_base_ptr + static_cast<size_t>(i) * cur_stride);
                float *prev_f      = reinterpret_cast<float *>(prev_part->raw_base_ptr + static_cast<size_t>(i) * prev_stride);

                float diff2 = 0.0f;
                for (uint32_t c = 0; c < floats_per_elem; ++c) {
                    const float d = cur_f[c] - prev_f[c];
                    diff2 += d * d;
                }

                const bool is_dirty = (diff2 > eps2);
                if (is_dirty && commit_shadow_on_dirty) {
                    std::memcpy(prev_f, cur_f, floats_per_elem * sizeof(float));
                }

                materials::detail::apply_query_selection_match<Op>(r_selection, p_ctx, target_buffer_id, i, is_dirty);
            }
        }
    }
};

static_assert(sizeof(ShaderParameterEpsilonDirtyQueryLogic<>) == 64, "ShaderParameterEpsilonDirtyQueryLogic must be exactly 64 bytes!");
static_assert(IsQueryLogic<ShaderParameterEpsilonDirtyQueryLogic<>>, "ShaderParameterEpsilonDirtyQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

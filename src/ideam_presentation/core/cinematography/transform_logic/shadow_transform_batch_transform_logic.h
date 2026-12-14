#pragma once

#include "core/cinematography/cinematography_common.h"
#include "core/cinematography/cinematography_ops.h"
#include "core/cinematography/cinematography_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `ShadowTransformBatchTransformLogic<T>`
 *
 * Applies multiplicative `position_scalar` + additive `position_offset` (in `SCALE_THEN_OFFSET`
 * or `OFFSET_THEN_SCALE` order) across contiguous `Vector3`/`Vector4` position buffers, or
 * executes full `ShadowTransformInputPOD` -> `ShadowTransformOutputPOD` batch evaluation on
 * `BYTE` POD buffers via `cinematography::evaluate_shadow_transform_single`.
 */
template <typename T = godot::Vector3>
struct alignas(64) ShadowTransformBatchTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types =
        DataType::VECTOR3 | DataType::VECTOR4 | DataType::BYTE;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Shadow Transform Batch";
    static constexpr std::string_view ui_category  = "Cinematography/Transform";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id    = INVALID_ID; // 4B: Input Vector3/Vector4 or ShadowTransformInputPOD buffer
    uint32_t output_buffer_id    = INVALID_ID; // 4B: Optional output buffer (defaults to in-place)
    uint32_t config_buffer_id    = INVALID_ID; // 4B: Optional ShadowTransformConfigPOD buffer (BYTE mode)
    float delta_time             = 0.0166667f; // 4B -> 16B
    float position_scalar[3]     = {1.0f, 1.0f, 1.0f}; // 12B -> 28B
    float position_offset[3]     = {0.0f, 0.0f, 0.0f}; // 12B -> 40B
    uint8_t apply_order          = static_cast<uint8_t>(ShadowApplyOrder::SCALE_THEN_OFFSET); // 1B
    uint8_t reserved_padding[23] = {0u};       // 23B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        cinematography::detail::add_buffer_ui_prop(props, "target_buffer_id");
        cinematography::detail::add_buffer_ui_prop(props, "output_buffer_id");
        cinematography::detail::add_buffer_ui_prop(props, "config_buffer_id");
        cinematography::detail::add_basic_ui_prop(props, "delta_time", godot::Variant::FLOAT, 0.0166667f);
        cinematography::detail::add_basic_ui_prop(props, "position_scalar", godot::Variant::VECTOR3, godot::Vector3(1.0f, 1.0f, 1.0f));
        cinematography::detail::add_basic_ui_prop(props, "position_offset", godot::Variant::VECTOR3, godot::Vector3(0.0f, 0.0f, 0.0f));

        godot::Dictionary ord_prop;
        ord_prop["name"]        = "apply_order";
        ord_prop["type"]        = godot::Variant::INT;
        ord_prop["hint"]        = godot::PROPERTY_HINT_ENUM;
        ord_prop["hint_string"] = "Scale Then Offset:0,Offset Then Scale:1";
        props.push_back(ord_prop);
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
        if (p_props.has("output_buffer_id")) {
            output_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["output_buffer_id"]));
        }
        if (p_props.has("config_buffer_id")) {
            config_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        }
        if (p_props.has("delta_time")) {
            delta_time = std::max(0.0f, static_cast<float>(p_props["delta_time"]));
        }
        if (p_props.has("position_scalar")) {
            const godot::Vector3 s = p_props["position_scalar"];
            position_scalar[0] = s.x; position_scalar[1] = s.y; position_scalar[2] = s.z;
        }
        if (p_props.has("position_offset")) {
            const godot::Vector3 o = p_props["position_offset"];
            position_offset[0] = o.x; position_offset[1] = o.y; position_offset[2] = o.z;
        }
        if (p_props.has("apply_order")) {
            apply_order = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["apply_order"]), 0, 1));
        }
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_ctx, T_View &p_view) const {
        (void)p_view;
        const GrantPartPOD *in_part = cinematography::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
        if (!in_part || !in_part->raw_base_ptr) {
            return;
        }
        const GrantPartPOD *out_part = (output_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(output_buffer_id) : in_part;
        if (!out_part || !out_part->raw_base_ptr) {
            return;
        }

        if constexpr (std::is_same_v<T, uint8_t>) {
            const size_t n_in  = in_part->capacity_bytes / sizeof(ShadowTransformInputPOD);
            const size_t n_out = out_part->capacity_bytes / sizeof(ShadowTransformOutputPOD);
            const size_t n     = std::min(n_in, n_out);
            const auto *inputs = reinterpret_cast<const ShadowTransformInputPOD *>(in_part->raw_base_ptr);
            auto *outputs      = reinterpret_cast<ShadowTransformOutputPOD *>(out_part->raw_base_ptr);

            const GrantPartPOD *cfg_part = (config_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(config_buffer_id) : nullptr;
            const auto *configs = (cfg_part && cfg_part->raw_base_ptr)
                ? reinterpret_cast<const ShadowTransformConfigPOD *>(cfg_part->raw_base_ptr)
                : nullptr;
            const size_t n_cfg = cfg_part ? (cfg_part->capacity_bytes / sizeof(ShadowTransformConfigPOD)) : 0u;

            ShadowTransformConfigPOD fallback_cfg{};
            for (int k = 0; k < 3; ++k) {
                fallback_cfg.position_scalar[k] = position_scalar[k];
                fallback_cfg.position_offset[k] = position_offset[k];
            }
            fallback_cfg.apply_order = apply_order;

            for (size_t i = 0u; i < n; ++i) {
                const ShadowTransformConfigPOD &cfg = (configs && i < n_cfg) ? configs[i] : fallback_cfg;
                cinematography::evaluate_shadow_transform_single(inputs[i], cfg, delta_time, &outputs[i], outputs[i]);
            }
        } else if constexpr (std::is_same_v<T, godot::Vector3> || std::is_same_v<T, godot::Vector4>) {
            const uint32_t in_stride  = std::max<uint32_t>(sizeof(T), in_part->element_stride);
            const uint32_t out_stride = std::max<uint32_t>(sizeof(T), out_part->element_stride);
            const int64_t n_elems = std::min<int64_t>(
                static_cast<int64_t>(in_part->capacity_bytes / in_stride),
                static_cast<int64_t>(out_part->capacity_bytes / out_stride)
            );
            const bool off_then_scale = (apply_order == static_cast<uint8_t>(ShadowApplyOrder::OFFSET_THEN_SCALE));
            for (int64_t i = 0; i < n_elems; ++i) {
                T elem{};
                std::memcpy(&elem, in_part->raw_base_ptr + static_cast<size_t>(i) * in_stride, sizeof(T));
                if (off_then_scale) {
                    elem.x = (elem.x + position_offset[0]) * position_scalar[0];
                    elem.y = (elem.y + position_offset[1]) * position_scalar[1];
                    elem.z = (elem.z + position_offset[2]) * position_scalar[2];
                } else {
                    elem.x = elem.x * position_scalar[0] + position_offset[0];
                    elem.y = elem.y * position_scalar[1] + position_offset[1];
                    elem.z = elem.z * position_scalar[2] + position_offset[2];
                }
                std::memcpy(out_part->raw_base_ptr + static_cast<size_t>(i) * out_stride, &elem, sizeof(T));
            }
        }
    }
};

static_assert(sizeof(ShadowTransformBatchTransformLogic<>) == 64, "ShadowTransformBatchTransformLogic must be 64 bytes!");
static_assert(alignof(ShadowTransformBatchTransformLogic<>) == 64, "ShadowTransformBatchTransformLogic must be 64-byte aligned!");
static_assert(IsTransformLogic<ShadowTransformBatchTransformLogic<>>, "ShadowTransformBatchTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

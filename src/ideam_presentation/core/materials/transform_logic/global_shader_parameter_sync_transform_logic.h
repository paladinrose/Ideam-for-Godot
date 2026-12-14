#pragma once

#include "core/materials/materials_common.h"
#include "core/materials/materials_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `GlobalShaderParameterSyncTransformLogic<T>`
 *
 * Reads or reduces a DOD buffer value (`float`, `int32`, `Vector2`, `Vector3`, `Vector4`, or `Color`)
 * and commits it to `RenderingServer::global_shader_parameter_set(parameter_name, value)`.
 */
template <typename T = float>
struct alignas(64) GlobalShaderParameterSyncTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::FLOAT32 | DataType::INT32 | DataType::VECTOR2 |
        DataType::VECTOR3 | DataType::VECTOR4 | DataType::COLOR;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Global Shader Parameter Sync";
    static constexpr std::string_view ui_category  = "Materials/Uniforms";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t source_buffer_id          = INVALID_ID;                          // 4B: Source DOD buffer
    int32_t source_index               = 0;                                   // 4B: Element index for SINGLE_ELEMENT
    ShaderUniformValueType value_type  = ShaderUniformValueType::FLOAT32;     // 1B
    ShaderReductionMode reduction_mode = ShaderReductionMode::SINGLE_ELEMENT; // 1B
    uint8_t reserved_flags[6]          = {0};                                 // 6B -> 16B
    godot::StringName parameter_name;                                         // 8B -> 24B
    uint8_t reserved_padding[48 - sizeof(godot::StringName)] = {0};           // Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        materials::detail::add_buffer_ui_prop(props, "source_buffer_id");

        godot::Dictionary pname_prop;
        pname_prop["name"] = "parameter_name";
        pname_prop["type"] = godot::Variant::STRING_NAME;
        props.push_back(pname_prop);

        materials::detail::add_shader_value_type_ui_prop(props, "value_type");

        godot::Dictionary rmode_prop;
        rmode_prop["name"]        = "reduction_mode";
        rmode_prop["type"]        = godot::Variant::INT;
        rmode_prop["hint"]        = godot::PROPERTY_HINT_ENUM;
        rmode_prop["hint_string"] = "Single Element:0,Average:1,Sum:2,Max:3";
        props.push_back(rmode_prop);

        godot::Dictionary idx_prop;
        idx_prop["name"]        = "source_index";
        idx_prop["type"]        = godot::Variant::INT;
        idx_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        idx_prop["hint_string"] = "0,65536,1";
        props.push_back(idx_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return source_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("source_buffer_id")) {
            source_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["source_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && source_buffer_id == INVALID_ID) {
            source_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("buffer_id") && source_buffer_id == INVALID_ID) {
            source_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }

        if (p_props.has("parameter_name")) {
            parameter_name = p_props["parameter_name"];
        }
        if (p_props.has("value_type")) {
            value_type = static_cast<ShaderUniformValueType>(
                std::clamp<int64_t>(static_cast<int64_t>(p_props["value_type"]), 0, 5)
            );
        }
        if (p_props.has("reduction_mode")) {
            reduction_mode = static_cast<ShaderReductionMode>(
                std::clamp<int64_t>(static_cast<int64_t>(p_props["reduction_mode"]), 0, 3)
            );
        }
        if (p_props.has("source_index")) {
            source_index = std::max<int32_t>(0, static_cast<int32_t>(p_props["source_index"]));
        }
    }

    template <typename T_View, typename T_Strategy>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            if (parameter_name.is_empty()) {
                return;
            }

            const GrantPartPOD *part = materials::detail::resolve_primary_grant_part(p_context, source_buffer_id);
            if (!part || !part->raw_base_ptr) {
                return;
            }

            godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
            if (!rs) {
                return;
            }

            const uint32_t elem_size = materials::detail::shader_value_byte_size(value_type);
            if (elem_size == 0u) {
                return;
            }
            const uint32_t stride = std::max<uint32_t>(elem_size, part->element_stride);
            const int64_t max_count = static_cast<int64_t>(part->capacity_bytes / stride);
            const int64_t count = (part->selection.element_count > 0)
                ? std::min<int64_t>(part->selection.element_count, max_count)
                : max_count;
            if (count <= 0) {
                return;
            }

            godot::Variant out_val;
            if (value_type == ShaderUniformValueType::FLOAT32 &&
                reduction_mode != ShaderReductionMode::SINGLE_ELEMENT) {
                float acc = (reduction_mode == ShaderReductionMode::MAX_VALUE) ? -1e30f : 0.0f;
                for (int64_t i = 0; i < count; ++i) {
                    float v = 0.0f;
                    std::memcpy(&v, part->raw_base_ptr + static_cast<size_t>(i) * stride, sizeof(v));
                    acc = (reduction_mode == ShaderReductionMode::MAX_VALUE) ? std::max(acc, v) : (acc + v);
                }
                if (reduction_mode == ShaderReductionMode::AVERAGE) {
                    acc /= static_cast<float>(count);
                }
                out_val = acc;
            } else {
                const int64_t idx = std::min<int64_t>(source_index, count - 1);
                out_val = materials::detail::read_shader_uniform_variant(*part, idx, value_type);
            }

            if (out_val.get_type() != godot::Variant::NIL) {
                rs->global_shader_parameter_set(parameter_name, out_val);
            }
        }
    }
};

static_assert(sizeof(GlobalShaderParameterSyncTransformLogic<>) == 64, "GlobalShaderParameterSyncTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<GlobalShaderParameterSyncTransformLogic<>>, "GlobalShaderParameterSyncTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

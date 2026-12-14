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
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `InstanceShaderParamBatchTransformLogic<T>`
 *
 * Calls `RenderingServer::instance_geometry_set_shader_parameter` across active/selected visual
 * instance RIDs (`instance_rid_buffer_id`, `uint64_t` RID handles) and per-instance parameter
 * values (`value_buffer_id`).
 */
template <typename T = float>
struct alignas(64) InstanceShaderParamBatchTransformLogic {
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

    static constexpr std::string_view display_name = "Instance Shader Parameter Batch Sync";
    static constexpr std::string_view ui_category  = "Materials/Uniforms";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t value_buffer_id        = INVALID_ID; // 4B: Primary target per-instance uniform value buffer
    uint32_t instance_rid_buffer_id = INVALID_ID; // 4B: Visual instance RIDs buffer (uint64_t handles)
    uint8_t value_type              = 0;          // 1B: ShaderUniformValueType
    bool respect_selection_mask     = true;       // 1B: Only update instances active in selection mask
    uint8_t reserved_flags[6]       = {0};        // 6B -> 16B
    godot::StringName parameter_name;             // 8B -> 24B
    uint8_t reserved_padding[48 - sizeof(godot::StringName)] = {0}; // Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        materials::detail::add_buffer_ui_prop(props, "value_buffer_id");
        materials::detail::add_buffer_ui_prop(props, "instance_rid_buffer_id");

        godot::Dictionary pname_prop;
        pname_prop["name"] = "parameter_name";
        pname_prop["type"] = godot::Variant::STRING_NAME;
        props.push_back(pname_prop);

        materials::detail::add_shader_value_type_ui_prop(props, "value_type");
        materials::detail::add_basic_ui_prop(props, "respect_selection_mask", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (value_buffer_id != INVALID_ID) ? value_buffer_id : instance_rid_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("value_buffer_id")) {
            value_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["value_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && value_buffer_id == INVALID_ID) {
            value_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("buffer_id") && value_buffer_id == INVALID_ID) {
            value_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }

        if (p_props.has("instance_rid_buffer_id")) {
            instance_rid_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["instance_rid_buffer_id"]));
        }
        if (p_props.has("parameter_name")) {
            parameter_name = p_props["parameter_name"];
        }
        if (p_props.has("value_type")) {
            value_type = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["value_type"]), 0, 5));
        }
        if (p_props.has("respect_selection_mask")) {
            respect_selection_mask = static_cast<bool>(p_props["respect_selection_mask"]);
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

            const GrantPartPOD *rid_part = p_context.get_grant_part(instance_rid_buffer_id);
            const GrantPartPOD *val_part = p_context.get_grant_part(value_buffer_id);
            if (!rid_part || !val_part || !rid_part->raw_base_ptr || !val_part->raw_base_ptr) {
                return;
            }

            godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
            if (!rs) {
                return;
            }

            const uint32_t r_stride = std::max<uint32_t>(sizeof(uint64_t), rid_part->element_stride);
            const int64_t max_rids  = static_cast<int64_t>(rid_part->capacity_bytes / r_stride);
            const auto vtype        = static_cast<ShaderUniformValueType>(value_type);
            const MemoryBufferSelectionPOD &sel = val_part->selection;

            auto dispatch_one = [&](int64_t idx) {
                if (idx < 0 || idx >= max_rids) {
                    return;
                }
                uint64_t raw_id = 0ULL;
                std::memcpy(&raw_id, rid_part->raw_base_ptr + static_cast<size_t>(idx) * r_stride, sizeof(uint64_t));
                if (raw_id == 0ULL) {
                    return;
                }
                godot::RID inst_rid;
                std::memcpy(&inst_rid, &raw_id, sizeof(uint64_t));
                if (inst_rid.is_valid()) {
                    const godot::Variant val = materials::detail::read_shader_uniform_variant(*val_part, idx, vtype);
                    if (val.get_type() != godot::Variant::NIL) {
                        rs->instance_geometry_set_shader_parameter(inst_rid, parameter_name, val);
                    }
                }
            };

            if (respect_selection_mask && sel.mode == SelectionMode::SPARSE && sel.data.indices) {
                for (int64_t k = 0; k < sel.element_count; ++k) {
                    dispatch_one(sel.data.indices[k]);
                }
            } else if (respect_selection_mask && sel.mode == SelectionMode::DENSE && sel.data.bitset) {
                const int64_t cap = std::min<int64_t>(max_rids, sel.capacity);
                for (int64_t i = 0; i < cap; ++i) {
                    if (sel.data.bitset[i >> 6] & (1ULL << (i & 63))) {
                        dispatch_one(i);
                    }
                }
            } else {
                const int64_t count = (sel.element_count > 0) ? std::min<int64_t>(sel.element_count, max_rids) : max_rids;
                for (int64_t i = 0; i < count; ++i) {
                    dispatch_one(i);
                }
            }
        }
    }
};

static_assert(sizeof(InstanceShaderParamBatchTransformLogic<>) == 64, "InstanceShaderParamBatchTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<InstanceShaderParamBatchTransformLogic<>>, "InstanceShaderParamBatchTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

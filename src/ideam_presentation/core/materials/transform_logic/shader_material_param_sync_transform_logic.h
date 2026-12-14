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
 * @brief `ShaderMaterialParamSyncTransformLogic<T>`
 *
 * Updates shared `ShaderMaterial` RIDs via `RenderingServer::material_set_param` from DOD
 * parameter value buffers.
 */
template <typename T = float>
struct alignas(64) ShaderMaterialParamSyncTransformLogic {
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

    static constexpr std::string_view display_name = "ShaderMaterial Parameter Sync";
    static constexpr std::string_view ui_category  = "Materials/Uniforms";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t value_buffer_id        = INVALID_ID; // 4B: Primary target parameter value buffer
    uint32_t material_rid_buffer_id = INVALID_ID; // 4B: Optional buffer of uint64_t Material RIDs
    int32_t source_index            = 0;          // 4B: Element index when updating a single material_rid
    uint8_t value_type              = 0;          // 1B: ShaderUniformValueType
    uint8_t reserved_flags[3]       = {0};        // 3B -> 16B
    godot::RID material_rid;                      // 8B -> 24B
    godot::StringName parameter_name;             // 8B -> 32B
    uint8_t reserved_padding[40 - sizeof(godot::StringName)] = {0}; // Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        materials::detail::add_buffer_ui_prop(props, "value_buffer_id");
        materials::detail::add_buffer_ui_prop(props, "material_rid_buffer_id");

        godot::Dictionary mrid_prop;
        mrid_prop["name"] = "material_rid";
        mrid_prop["type"] = godot::Variant::RID;
        props.push_back(mrid_prop);

        godot::Dictionary pname_prop;
        pname_prop["name"] = "parameter_name";
        pname_prop["type"] = godot::Variant::STRING_NAME;
        props.push_back(pname_prop);

        materials::detail::add_shader_value_type_ui_prop(props, "value_type");

        godot::Dictionary idx_prop;
        idx_prop["name"]        = "source_index";
        idx_prop["type"]        = godot::Variant::INT;
        idx_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        idx_prop["hint_string"] = "0,65536,1";
        props.push_back(idx_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (value_buffer_id != INVALID_ID) ? value_buffer_id : material_rid_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("value_buffer_id")) {
            value_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["value_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && value_buffer_id == INVALID_ID) {
            value_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("buffer_id") && value_buffer_id == INVALID_ID) {
            value_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }

        if (p_props.has("material_rid_buffer_id")) {
            material_rid_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["material_rid_buffer_id"]));
        }
        if (p_props.has("material_rid")) {
            material_rid = materials::detail::decode_rid_variant(p_props["material_rid"]);
        }
        if (p_props.has("parameter_name")) {
            parameter_name = p_props["parameter_name"];
        }
        if (p_props.has("value_type")) {
            value_type = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["value_type"]), 0, 5));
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

            const GrantPartPOD *val_part = materials::detail::resolve_primary_grant_part(p_context, value_buffer_id);
            if (!val_part || !val_part->raw_base_ptr) {
                return;
            }

            godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
            if (!rs) {
                return;
            }

            const auto vtype = static_cast<ShaderUniformValueType>(value_type);
            const GrantPartPOD *rid_part = (material_rid_buffer_id != INVALID_ID)
                ? p_context.get_grant_part(material_rid_buffer_id)
                : nullptr;

            if (rid_part && rid_part->raw_base_ptr) {
                const uint32_t r_stride = std::max<uint32_t>(sizeof(uint64_t), rid_part->element_stride);
                const int64_t max_rids  = static_cast<int64_t>(rid_part->capacity_bytes / r_stride);
                const int64_t n_mats    = (rid_part->selection.element_count > 0)
                    ? std::min<int64_t>(rid_part->selection.element_count, max_rids)
                    : max_rids;
                for (int64_t i = 0; i < n_mats; ++i) {
                    uint64_t raw_id = 0ULL;
                    std::memcpy(&raw_id, rid_part->raw_base_ptr + static_cast<size_t>(i) * r_stride, sizeof(uint64_t));
                    if (raw_id == 0ULL) {
                        continue;
                    }
                    godot::RID mat_rid;
                    std::memcpy(&mat_rid, &raw_id, sizeof(uint64_t));
                    if (mat_rid.is_valid()) {
                        const godot::Variant val = materials::detail::read_shader_uniform_variant(*val_part, i, vtype);
                        if (val.get_type() != godot::Variant::NIL) {
                            rs->material_set_param(mat_rid, parameter_name, val);
                        }
                    }
                }
            } else if (material_rid.is_valid()) {
                const uint32_t elem_size = materials::detail::shader_value_byte_size(vtype);
                if (elem_size == 0u) {
                    return;
                }
                const uint32_t stride = std::max<uint32_t>(elem_size, val_part->element_stride);
                const int64_t count   = static_cast<int64_t>(val_part->capacity_bytes / stride);
                if (count > 0) {
                    const int64_t idx = std::min<int64_t>(source_index, count - 1);
                    const godot::Variant val = materials::detail::read_shader_uniform_variant(*val_part, idx, vtype);
                    if (val.get_type() != godot::Variant::NIL) {
                        rs->material_set_param(material_rid, parameter_name, val);
                    }
                }
            }
        }
    }
};

static_assert(sizeof(ShaderMaterialParamSyncTransformLogic<>) == 64, "ShaderMaterialParamSyncTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<ShaderMaterialParamSyncTransformLogic<>>, "ShaderMaterialParamSyncTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

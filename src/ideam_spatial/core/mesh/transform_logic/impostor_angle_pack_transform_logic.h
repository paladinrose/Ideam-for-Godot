#pragma once

/**
 * @file impostor_angle_pack_transform_logic.h
 * @brief Range-parallel `TransformLogic` (`<= 4` buffers) encoding per-instance octahedral
 *        impostor cell UVs into `ImpostorCustomDataPOD` (`Color`/`Vector4`) for direct
 *        `MultiMeshBufferSyncTransformLogic` + `WS5..WS7` HLOD batch consumption.
 */

#include "core/memory/memory_common.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/mesh/octahedral_impostor_core.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ideam::core {

/**
 * @brief Packs per-instance camera-relative octahedral UV cell descriptors into `INSTANCE_CUSTOM` RGBA32F slots.
 */
template <typename T = godot::Color>
struct alignas(64) ImpostorAnglePackTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::COLOR | DataType::VECTOR4;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Octahedral Impostor Angle Pack";
    static constexpr std::string_view ui_category  = "Model/Impostor";

    // --- Strictly 64-Byte Cache-Aligned State ---
    uint32_t target_custom_data_buffer_id = INVALID_ID; // 4B: Output ImpostorCustomDataPOD (Color/Vector4)
    uint32_t position_buffer_id           = INVALID_ID; // 4B: Vector3 positions or 48B+ InstanceTransformPOD
    uint32_t lod_filter_buffer_id         = INVALID_ID; // 4B: Optional uint8_t lod_levels filter
    uint32_t grid_dim                     = 8u;         // 4B
    float    camera_x                     = 0.0f;       // 4B
    float    camera_y                     = 0.0f;       // 4B
    float    camera_z                     = 0.0f;       // 4B
    uint8_t  hemisphere_only              = 1u;         // 1B
    uint8_t  target_lod_tier              = 0u;         // 1B (0 = IMPOSTOR_HLOD)
    uint8_t  reserved_pad[34]             = {0u};       // 34B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *name, godot::Variant::Type type, const char *hint = "") {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = type;
            if (hint[0] != '\0') d["hint_string"] = hint;
            props.push_back(d);
        };
        add_prop("target_custom_data_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("position_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("lod_filter_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("grid_dim", godot::Variant::INT);
        add_prop("camera_x", godot::Variant::FLOAT);
        add_prop("camera_y", godot::Variant::FLOAT);
        add_prop("camera_z", godot::Variant::FLOAT);
        add_prop("hemisphere_only", godot::Variant::BOOL);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return target_custom_data_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_custom_data_buffer_id")) target_custom_data_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_custom_data_buffer_id"]));
        else if (p_props.has("target_buffer_id"))        target_custom_data_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("position_buffer_id"))           position_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        if (p_props.has("lod_filter_buffer_id"))         lod_filter_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["lod_filter_buffer_id"]));
        if (p_props.has("grid_dim"))                     grid_dim                     = std::max<uint32_t>(1u, static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_dim"])));
        if (p_props.has("camera_x"))                     camera_x                     = static_cast<float>(static_cast<double>(p_props["camera_x"]));
        if (p_props.has("camera_y"))                     camera_y                     = static_cast<float>(static_cast<double>(p_props["camera_y"]));
        if (p_props.has("camera_z"))                     camera_z                     = static_cast<float>(static_cast<double>(p_props["camera_z"]));
        if (p_props.has("hemisphere_only"))              hemisphere_only              = static_cast<bool>(p_props["hemisphere_only"]) ? 1u : 0u;
        if (p_props.has("target_lod_tier"))              target_lod_tier              = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["target_lod_tier"]), 0, 3));
    }

    template <typename T_View, typename T_Strategy>
    void execute_range(
        const TaskContextPOD &p_context,
        T_View &p_view,
        int64_t p_start,
        int64_t p_count
    ) const noexcept {
        if (p_count <= 0) {
            return;
        }
        const GrantPartPOD *pos_part = p_context.get_grant_part(position_buffer_id);
        if (!pos_part || !pos_part->raw_base_ptr) {
            return;
        }
        const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
        const int64_t pos_count = static_cast<int64_t>(pos_part->capacity_bytes / stride);

        const uint8_t *lod_ptr = nullptr;
        int64_t lod_count = 0;
        if (const GrantPartPOD *lod_part = p_context.get_grant_part(lod_filter_buffer_id)) {
            if (lod_part->raw_base_ptr) {
                lod_ptr = lod_part->raw_base_ptr;
                lod_count = static_cast<int64_t>(lod_part->capacity_bytes);
            }
        }

        const glm::vec3 cam(camera_x, camera_y, camera_z);
        const bool hemi = (hemisphere_only != 0u);
        const int64_t end = std::min<int64_t>(p_start + p_count, pos_count);

        for (int64_t i = p_start; i < end; ++i) {
            if (lod_ptr && i < lod_count && lod_ptr[i] != target_lod_tier) {
                continue;
            }
            const uint8_t *src = pos_part->raw_base_ptr + static_cast<size_t>(i) * stride;
            glm::vec3 pos(0.0f);
            if (stride >= 48u) {
                // `InstanceTransformPOD` 3x4 row-major layout: translation at float indices [3, 7, 11]
                const float *xf = reinterpret_cast<const float *>(src);
                pos = glm::vec3(xf[3], xf[7], xf[11]);
            } else {
                godot::Vector3 v;
                std::memcpy(&v, src, sizeof(godot::Vector3));
                pos = glm::vec3(v.x, v.y, v.z);
            }

            const ImpostorCustomDataPOD packed = pack_impostor_custom_data_for_dir(cam - pos, grid_dim, hemi);
            if constexpr (std::is_same_v<T, godot::Color>) {
                p_view[i] = godot::Color(packed.cell_u, packed.cell_v, packed.cell_scale, packed.yaw_and_blend);
            } else {
                p_view[i] = godot::Vector4(packed.cell_u, packed.cell_v, packed.cell_scale, packed.yaw_and_blend);
            }
        }
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        const GrantPartPOD *out_part = p_context.get_grant_part(target_custom_data_buffer_id);
        if (!out_part || !out_part->raw_base_ptr) {
            return;
        }
        const int64_t total = std::max<int64_t>(0, out_part->selection.capacity);
        execute_range<T_View, T_Strategy>(p_context, p_view, 0, total);
    }
};

static_assert(sizeof(ImpostorAnglePackTransformLogic<>) == 64, "ImpostorAnglePackTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<ImpostorAnglePackTransformLogic<>>, "ImpostorAnglePackTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core

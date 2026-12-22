#pragma once

#include "core/compute/compute_common.h"
#include "core/lighting/lighting_common.h"
#include "core/lighting/lighting_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/render_tier_contract.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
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
 * @brief `LightStd430PackTransformLogic<T>`
 *
 * Packs CPU DOD light position/range, color/energy, and direction/spot buffers into
 * 64-byte `LightGpuStd430POD` records and optionally emits a 16-byte `DispatchIndirectCommandPOD`
 * for downstream foundation `RDStorageBufferSyncTransformLogic` + `RDComputePipelineDispatchTransformLogic`.
 */
template <typename T = godot::Vector4>
struct alignas(64) LightStd430PackTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::VECTOR4 | DataType::VECTOR3 | DataType::BYTE;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Light GPU std430 SSBO Pack";
    static constexpr std::string_view ui_category  = "Lighting/GPU";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t ssbo_output_buffer_id    = INVALID_ID; // 4B: Output LightGpuStd430POD buffer
    uint32_t position_range_buffer_id = INVALID_ID; // 4B: Input Vector3/Vector4 position (+ optional w=range)
    uint32_t color_energy_buffer_id   = INVALID_ID; // 4B: Optional Color/Vector4 color (+ optional w=energy)
    uint32_t direction_spot_buffer_id = INVALID_ID; // 4B: Optional Vector3/Vector4 dir (+ optional w=spot_cos) -> 16B
    uint32_t indirect_cmd_buffer_id   = INVALID_ID; // 4B: Optional 16B DispatchIndirectCommandPOD output
    uint32_t workgroup_size_x         = 64u;        // 4B: Workgroup local size X for indirect command
    float default_range               = 10.0f;      // 4B
    float default_energy              = 1.0f;       // 4B -> 32B
    uint8_t default_light_kind        = 0u;         // 1B: LightKind
    uint8_t respect_selection         = 1u;         // 1B
    uint8_t reserved_padding[30]      = {0u};       // 30B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        lighting::detail::add_buffer_ui_prop(props, "ssbo_output_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "position_range_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "color_energy_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "direction_spot_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "indirect_cmd_buffer_id");
        lighting::detail::add_basic_ui_prop(props, "workgroup_size_x", godot::Variant::INT, 64);
        lighting::detail::add_basic_ui_prop(props, "default_range", godot::Variant::FLOAT, 10.0f);
        lighting::detail::add_basic_ui_prop(props, "default_energy", godot::Variant::FLOAT, 1.0f);
        lighting::detail::add_basic_ui_prop(props, "default_light_kind", godot::Variant::INT, 0);
        lighting::detail::add_basic_ui_prop(props, "respect_selection", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (ssbo_output_buffer_id != INVALID_ID) ? ssbo_output_buffer_id : position_range_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("ssbo_output_buffer_id")) {
            ssbo_output_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["ssbo_output_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && ssbo_output_buffer_id == INVALID_ID) {
            ssbo_output_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("position_range_buffer_id")) {
            position_range_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_range_buffer_id"]));
        }
        if (p_props.has("color_energy_buffer_id")) {
            color_energy_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["color_energy_buffer_id"]));
        }
        if (p_props.has("direction_spot_buffer_id")) {
            direction_spot_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["direction_spot_buffer_id"]));
        }
        if (p_props.has("indirect_cmd_buffer_id")) {
            indirect_cmd_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["indirect_cmd_buffer_id"]));
        }
        if (p_props.has("workgroup_size_x")) {
            workgroup_size_x = static_cast<uint32_t>(std::max<int64_t>(1, static_cast<int64_t>(p_props["workgroup_size_x"])));
        }
        if (p_props.has("default_range")) {
            default_range = std::max(0.1f, static_cast<float>(p_props["default_range"]));
        }
        if (p_props.has("default_energy")) {
            default_energy = std::max(0.0f, static_cast<float>(p_props["default_energy"]));
        }
        if (p_props.has("default_light_kind")) {
            default_light_kind = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["default_light_kind"]), 0, 2));
        }
        if (p_props.has("respect_selection")) {
            respect_selection = static_cast<bool>(p_props["respect_selection"]) ? 1u : 0u;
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
            GrantPartPOD *out_part = const_cast<GrantPartPOD *>(
                lighting::detail::resolve_primary_grant_part(p_context, ssbo_output_buffer_id)
            );
            const GrantPartPOD *pos_part = (position_range_buffer_id != INVALID_ID)
                ? p_context.get_grant_part(position_range_buffer_id)
                : nullptr;
            if (!out_part || !out_part->raw_base_ptr || !pos_part || !pos_part->raw_base_ptr) {
                return;
            }

            const GrantPartPOD *col_part = (color_energy_buffer_id != INVALID_ID) ? p_context.get_grant_part(color_energy_buffer_id) : nullptr;
            const GrantPartPOD *dir_part = (direction_spot_buffer_id != INVALID_ID) ? p_context.get_grant_part(direction_spot_buffer_id) : nullptr;

            const uint32_t pos_stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
            const int64_t n_src = static_cast<int64_t>(pos_part->capacity_bytes / pos_stride);
            const int64_t max_dst = static_cast<int64_t>(out_part->capacity_bytes / sizeof(LightGpuStd430POD));
            auto *dst = reinterpret_cast<LightGpuStd430POD *>(out_part->raw_base_ptr);

            uint32_t packed = 0u;
            for (int64_t i = 0; i < n_src && static_cast<int64_t>(packed) < max_dst; ++i) {
                if (respect_selection != 0u && !lighting::detail::is_selection_active_at(pos_part->selection, i)) {
                    continue;
                }

                LightGpuStd430POD rec{};
                if (pos_stride >= sizeof(godot::Vector4)) {
                    godot::Vector4 v4;
                    if (!lighting::detail::read_vec4_elem(*pos_part, i, v4)) continue;
                    rec.pos_range[0] = v4.x;
                    rec.pos_range[1] = v4.y;
                    rec.pos_range[2] = v4.z;
                    rec.pos_range[3] = (v4.w > 0.0f) ? v4.w : default_range;
                } else {
                    godot::Vector3 v3;
                    if (!lighting::detail::read_vec3_elem(*pos_part, i, v3)) continue;
                    rec.pos_range[0] = v3.x;
                    rec.pos_range[1] = v3.y;
                    rec.pos_range[2] = v3.z;
                    rec.pos_range[3] = default_range;
                }

                rec.color_energy[0] = 1.0f;
                rec.color_energy[1] = 1.0f;
                rec.color_energy[2] = 1.0f;
                rec.color_energy[3] = default_energy;
                if (col_part && col_part->raw_base_ptr) {
                    if (col_part->element_stride >= sizeof(godot::Vector4)) {
                        godot::Vector4 c4;
                        if (lighting::detail::read_vec4_elem(*col_part, i, c4)) {
                            rec.color_energy[0] = c4.x;
                            rec.color_energy[1] = c4.y;
                            rec.color_energy[2] = c4.z;
                            rec.color_energy[3] = c4.w;
                        }
                    } else {
                        godot::Vector3 c3;
                        if (lighting::detail::read_vec3_elem(*col_part, i, c3)) {
                            rec.color_energy[0] = c3.x;
                            rec.color_energy[1] = c3.y;
                            rec.color_energy[2] = c3.z;
                        }
                    }
                }

                rec.dir_spot[0] = 0.0f;
                rec.dir_spot[1] = -1.0f;
                rec.dir_spot[2] = 0.0f;
                rec.dir_spot[3] = 0.70710677f;
                if (dir_part && dir_part->raw_base_ptr) {
                    if (dir_part->element_stride >= sizeof(godot::Vector4)) {
                        godot::Vector4 d4;
                        if (lighting::detail::read_vec4_elem(*dir_part, i, d4)) {
                            rec.dir_spot[0] = d4.x;
                            rec.dir_spot[1] = d4.y;
                            rec.dir_spot[2] = d4.z;
                            rec.dir_spot[3] = d4.w;
                        }
                    } else {
                        godot::Vector3 d3;
                        if (lighting::detail::read_vec3_elem(*dir_part, i, d3)) {
                            rec.dir_spot[0] = d3.x;
                            rec.dir_spot[1] = d3.y;
                            rec.dir_spot[2] = d3.z;
                        }
                    }
                }

                const uint32_t cl_key = (pos_part->selection.partition_ids && i < pos_part->selection.capacity)
                    ? static_cast<uint32_t>(pos_part->selection.partition_ids[i] & 0xFFFFFFFFULL)
                    : 0u;
                const bool is_hero = pos_part->selection.group_masks &&
                    i < pos_part->selection.capacity &&
                    ((pos_part->selection.group_masks[i] & render_tier_flags::HERO_LIGHT_PRIORITY) != 0u);
                rec.meta_flags[0] = (static_cast<uint32_t>(default_light_kind) & 0xFFu) |
                    (light_instance_flags::ENABLED << 8) |
                    (is_hero ? (light_instance_flags::HERO_PRIORITY << 8) : 0u);
                rec.meta_flags[1] = 0u;
                rec.meta_flags[2] = cl_key;
                rec.meta_flags[3] = std::bit_cast<uint32_t>(is_hero ? 4.0f : 1.0f);

                dst[packed++] = rec;
            }

            if (indirect_cmd_buffer_id != INVALID_ID) {
                if (GrantPartPOD *ind_part = const_cast<GrantPartPOD *>(p_context.get_grant_part(indirect_cmd_buffer_id))) {
                    if (ind_part->raw_base_ptr && ind_part->capacity_bytes >= sizeof(compute::DispatchIndirectCommandPOD)) {
                        compute::DispatchIndirectCommandPOD cmd{};
                        cmd.x = compute::dispatch_groups_1d(packed, std::max(1u, workgroup_size_x));
                        cmd.y = 1u;
                        cmd.z = 1u;
                        std::memcpy(ind_part->raw_base_ptr, &cmd, sizeof(cmd));
                    }
                }
            }
        }
    }
};

static_assert(sizeof(LightStd430PackTransformLogic<>) == 64, "LightStd430PackTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<LightStd430PackTransformLogic<>>, "LightStd430PackTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

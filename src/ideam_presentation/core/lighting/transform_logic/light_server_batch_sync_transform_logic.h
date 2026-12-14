#pragma once

#include "core/lighting/lighting_common.h"
#include "core/lighting/lighting_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rid.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `LightServerBatchSyncTransformLogic<T>`
 *
 * Directly flushes DOD energy, color, range, and shadow enable buffers to Godot's
 * `RenderingServer` light RIDs (`light_set_param`, `light_set_color`, `light_set_shadow`).
 */
template <typename T = float>
struct alignas(64) LightServerBatchSyncTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::FLOAT32 | DataType::INT32 | DataType::VECTOR3 | DataType::COLOR;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "RenderingServer Light Batch Sync";
    static constexpr std::string_view ui_category  = "Lighting/RenderingServer";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t light_rid_buffer_id = INVALID_ID; // 4B: Buffer of uint64_t Light3D base RIDs
    uint32_t energy_buffer_id    = INVALID_ID; // 4B: Optional float energy buffer
    uint32_t color_buffer_id     = INVALID_ID; // 4B: Optional Color / Vector3 RGB buffer
    uint32_t shadow_buffer_id    = INVALID_ID; // 4B: Optional uint32_t / uint8_t shadow enable buffer -> 16B
    uint32_t range_buffer_id     = INVALID_ID; // 4B: Optional float range buffer
    uint32_t sync_mask           = light_sync_mask::ENERGY | light_sync_mask::COLOR | light_sync_mask::SHADOW; // 4B
    uint8_t respect_selection    = 1u;         // 1B
    uint8_t reserved_padding[39] = {0u};       // 39B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        lighting::detail::add_buffer_ui_prop(props, "light_rid_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "energy_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "color_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "shadow_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "range_buffer_id");
        lighting::detail::add_basic_ui_prop(props, "sync_mask", godot::Variant::INT, 7);
        lighting::detail::add_basic_ui_prop(props, "respect_selection", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (light_rid_buffer_id != INVALID_ID) {
            return light_rid_buffer_id;
        }
        return energy_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("light_rid_buffer_id")) {
            light_rid_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["light_rid_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && light_rid_buffer_id == INVALID_ID) {
            light_rid_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("energy_buffer_id")) energy_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["energy_buffer_id"]));
        if (p_props.has("color_buffer_id"))  color_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["color_buffer_id"]));
        if (p_props.has("shadow_buffer_id")) shadow_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["shadow_buffer_id"]));
        if (p_props.has("range_buffer_id"))  range_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["range_buffer_id"]));
        if (p_props.has("sync_mask"))        sync_mask        = static_cast<uint32_t>(static_cast<int64_t>(p_props["sync_mask"]));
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
            const GrantPartPOD *rid_part = lighting::detail::resolve_primary_grant_part(p_context, light_rid_buffer_id);
            if (!rid_part || !rid_part->raw_base_ptr) {
                return;
            }

            godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
            if (!rs) {
                return;
            }

            const GrantPartPOD *energy_part = (energy_buffer_id != INVALID_ID) ? p_context.get_grant_part(energy_buffer_id) : nullptr;
            const GrantPartPOD *color_part  = (color_buffer_id != INVALID_ID) ? p_context.get_grant_part(color_buffer_id) : nullptr;
            const GrantPartPOD *shadow_part = (shadow_buffer_id != INVALID_ID) ? p_context.get_grant_part(shadow_buffer_id) : nullptr;
            const GrantPartPOD *range_part  = (range_buffer_id != INVALID_ID) ? p_context.get_grant_part(range_buffer_id) : nullptr;

            const uint32_t r_stride = std::max<uint32_t>(sizeof(uint64_t), rid_part->element_stride);
            const int64_t n_lights  = static_cast<int64_t>(rid_part->capacity_bytes / r_stride);

            for (int64_t i = 0; i < n_lights; ++i) {
                if (respect_selection != 0u && !lighting::detail::is_selection_active_at(rid_part->selection, i)) {
                    continue;
                }

                uint64_t raw_id = 0ULL;
                std::memcpy(&raw_id, rid_part->raw_base_ptr + static_cast<size_t>(i) * r_stride, sizeof(uint64_t));
                const godot::RID light_rid = lighting::detail::decode_rid_u64(raw_id);
                if (!light_rid.is_valid()) {
                    continue;
                }

                if ((sync_mask & light_sync_mask::ENERGY) != 0u && energy_part) {
                    float e = 0.0f;
                    if (lighting::detail::read_float_elem(*energy_part, i, e)) {
                        rs->light_set_param(light_rid, godot::RenderingServer::LIGHT_PARAM_ENERGY, e);
                    }
                }
                if ((sync_mask & light_sync_mask::COLOR) != 0u && color_part) {
                    godot::Color c;
                    if (lighting::detail::read_color_elem(*color_part, i, c)) {
                        rs->light_set_color(light_rid, c);
                    }
                }
                if ((sync_mask & light_sync_mask::SHADOW) != 0u && shadow_part) {
                    uint32_t sh = 0u;
                    if (lighting::detail::read_u32_or_bool_elem(*shadow_part, i, sh)) {
                        rs->light_set_shadow(light_rid, sh != 0u);
                    }
                }
                if ((sync_mask & light_sync_mask::RANGE) != 0u && range_part) {
                    float r = 10.0f;
                    if (lighting::detail::read_float_elem(*range_part, i, r)) {
                        rs->light_set_param(light_rid, godot::RenderingServer::LIGHT_PARAM_RANGE, std::max(0.05f, r));
                    }
                }
            }
        }
    }
};

static_assert(sizeof(LightServerBatchSyncTransformLogic<>) == 64, "LightServerBatchSyncTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<LightServerBatchSyncTransformLogic<>>, "LightServerBatchSyncTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

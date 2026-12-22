#pragma once

#include "core/lighting/lighting_common.h"
#include "core/lighting/lighting_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/render_tier_contract.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `LightImportanceCullQueryLogic<T, T_Strategy, T_View>`
 *
 * Evaluates perceptual distance-vs-range/energy importance against a viewer position,
 * culling or adding lights whose importance meets `min_importance` within `max_distance`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) LightImportanceCullQueryLogic {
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

    static constexpr std::string_view display_name = "Light Perceptual Importance Cull Query";
    static constexpr std::string_view ui_category  = "Lighting/Query";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t position_buffer_id  = INVALID_ID; // 4B: World positions (Vector3 or Vector4.xyz)
    uint32_t energy_buffer_id    = INVALID_ID; // 4B: Optional float energy buffer
    uint32_t range_buffer_id     = INVALID_ID; // 4B: Optional float range buffer
    float max_distance           = 100.0f;     // 4B -> 16B
    float min_importance         = 0.005f;     // 4B
    float default_energy         = 1.0f;       // 4B
    float default_range          = 10.0f;      // 4B
    float viewer_x               = 0.0f;       // 4B -> 32B
    float viewer_y               = 0.0f;       // 4B
    float viewer_z               = 0.0f;       // 4B
    float hero_importance_boost  = 4.0f;       // 4B
    uint8_t respect_hero_group_mask = 1u;      // 1B
    uint8_t reserved_padding[19] = {0u};       // 19B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        lighting::detail::add_buffer_ui_prop(props, "position_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "energy_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "range_buffer_id");
        lighting::detail::add_basic_ui_prop(props, "max_distance", godot::Variant::FLOAT, 100.0f);
        lighting::detail::add_basic_ui_prop(props, "min_importance", godot::Variant::FLOAT, 0.005f);
        lighting::detail::add_basic_ui_prop(props, "default_energy", godot::Variant::FLOAT, 1.0f);
        lighting::detail::add_basic_ui_prop(props, "default_range", godot::Variant::FLOAT, 10.0f);
        lighting::detail::add_basic_ui_prop(props, "viewer_x", godot::Variant::FLOAT, 0.0f);
        lighting::detail::add_basic_ui_prop(props, "viewer_y", godot::Variant::FLOAT, 0.0f);
        lighting::detail::add_basic_ui_prop(props, "viewer_z", godot::Variant::FLOAT, 0.0f);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("position_buffer_id")) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && position_buffer_id == INVALID_ID) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("energy_buffer_id")) {
            energy_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["energy_buffer_id"]));
        }
        if (p_props.has("range_buffer_id")) {
            range_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["range_buffer_id"]));
        }
        if (p_props.has("max_distance")) {
            max_distance = std::max(0.1f, static_cast<float>(p_props["max_distance"]));
        }
        if (p_props.has("min_importance")) {
            min_importance = std::max(0.0f, static_cast<float>(p_props["min_importance"]));
        }
        if (p_props.has("default_energy")) {
            default_energy = std::max(0.0f, static_cast<float>(p_props["default_energy"]));
        }
        if (p_props.has("default_range")) {
            default_range = std::max(0.1f, static_cast<float>(p_props["default_range"]));
        }
        if (p_props.has("viewer_position")) {
            const godot::Vector3 v = p_props["viewer_position"];
            viewer_x = v.x;
            viewer_y = v.y;
            viewer_z = v.z;
        }
        if (p_props.has("viewer_x")) viewer_x = static_cast<float>(p_props["viewer_x"]);
        if (p_props.has("viewer_y")) viewer_y = static_cast<float>(p_props["viewer_y"]);
        if (p_props.has("viewer_z")) viewer_z = static_cast<float>(p_props["viewer_z"]);
        if (p_props.has("hero_importance_boost")) hero_importance_boost = std::max(1.0f, static_cast<float>(p_props["hero_importance_boost"]));
        if (p_props.has("respect_hero_group_mask")) respect_hero_group_mask = static_cast<bool>(p_props["respect_hero_group_mask"]) ? 1u : 0u;
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, godot::Vector3> || std::is_same_v<T, godot::Vector4>) {
            const GrantPartPOD *pos_part = lighting::detail::resolve_primary_grant_part(p_ctx, position_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *energy_part = (energy_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(energy_buffer_id) : nullptr;
            const GrantPartPOD *range_part  = (range_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(range_buffer_id) : nullptr;

            const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
            const int64_t n_elems = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(pos_part->capacity_bytes / stride)
            );
            const float max_dist_sq = max_distance * max_distance;

            for (int64_t i = 0; i < n_elems; ++i) {
                godot::Vector3 pos;
                std::memcpy(&pos, pos_part->raw_base_ptr + static_cast<size_t>(i) * stride, sizeof(godot::Vector3));

                float energy = default_energy;
                if (energy_part) {
                    (void)lighting::detail::read_float_elem(*energy_part, i, energy);
                }

                float range = default_range;
                if (range_part) {
                    (void)lighting::detail::read_float_elem(*range_part, i, range);
                } else if (std::is_same_v<T, godot::Vector4> && stride >= sizeof(godot::Vector4)) {
                    godot::Vector4 v4;
                    if (lighting::detail::read_vec4_elem(*pos_part, i, v4) && v4.w > 0.0f) {
                        range = v4.w;
                    }
                }

                const float dx = pos.x - viewer_x;
                const float dy = pos.y - viewer_y;
                const float dz = pos.z - viewer_z;
                const float dist_sq = dx * dx + dy * dy + dz * dz;

                const bool is_hero = (respect_hero_group_mask != 0u) &&
                    r_selection.group_masks &&
                    i < r_selection.capacity &&
                    ((r_selection.group_masks[i] & render_tier_flags::HERO_LIGHT_PRIORITY) != 0u);
                const float eff_max_dist_sq = is_hero ? (max_dist_sq * 2.25f) : max_dist_sq;
                float importance = (energy * range * range) / std::max(1.0f, dist_sq);
                if (is_hero) {
                    importance *= hero_importance_boost;
                }
                const bool pass = (energy > 0.0f) && (dist_sq <= eff_max_dist_sq) && (importance >= min_importance);

                lighting::detail::apply_query_selection_match<Op>(r_selection, p_ctx, position_buffer_id, i, pass);
            }
        }
    }
};

static_assert(sizeof(LightImportanceCullQueryLogic<>) == 64, "LightImportanceCullQueryLogic must be exactly 64 bytes!");
static_assert(IsQueryLogic<LightImportanceCullQueryLogic<>>, "LightImportanceCullQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

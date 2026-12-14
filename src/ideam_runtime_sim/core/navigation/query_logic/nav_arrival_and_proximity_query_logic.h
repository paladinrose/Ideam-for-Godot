#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/navigation/navigation_common.h"
#include "core/navigation/navigation_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `NavArrivalAndProximityQueryLogic<T, T_Strategy, T_View>`
 *
 * Tests agent positions against per-agent goals (or a single `fallback_goal`) within
 * `arrival_radius`, culling or adding matching indices in `r_selection`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NavArrivalAndProximityQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Navigation Arrival & Proximity Query";
    static constexpr std::string_view ui_category  = "Navigation/Queries";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id = INVALID_ID;              ///< 4B: Agent position buffer
    uint32_t goal_buffer_id   = INVALID_ID;              ///< 4B: Per-agent goal position buffer
    godot::Vector3 fallback_goal{0.0f, 0.0f, 0.0f};      ///< 12B: Shared goal when goal_buffer_id invalid
    float arrival_radius      = 0.5f;                    ///< 4B: Distance threshold (m)
    uint8_t space_mode        = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ); ///< 1B
    bool use_fallback_goal    = false;                   ///< 1B: Ignore goal_buffer_id and use fallback_goal
    bool invert_match         = false;                   ///< 1B: Match elements OUTSIDE arrival_radius
    uint8_t reserved_padding[37] = {0};                  ///< 37B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;

        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_buffer_id");
        add_buf("goal_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def,
                            int p_hint = 0, const char *p_hint_str = "") {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = p_hint;
            d["hint_string"] = p_hint_str;
            props.push_back(d);
        };
        add_prop("fallback_goal", godot::Variant::VECTOR3, godot::Vector3());
        add_prop("arrival_radius", godot::Variant::FLOAT, 0.5f);
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
        add_prop("use_fallback_goal", godot::Variant::BOOL, false);
        add_prop("invert_match", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("goal_buffer_id")) {
            goal_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["goal_buffer_id"]));
        }
        if (p_props.has("fallback_goal")) {
            fallback_goal = static_cast<godot::Vector3>(p_props["fallback_goal"]);
        }
        if (p_props.has("arrival_radius")) {
            arrival_radius = std::max(0.0f, static_cast<float>(p_props["arrival_radius"]));
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
        }
        if (p_props.has("use_fallback_goal")) {
            use_fallback_goal = static_cast<bool>(p_props["use_fallback_goal"]);
        }
        if (p_props.has("invert_match")) {
            invert_match = static_cast<bool>(p_props["invert_match"]);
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
            const GrantPartPOD *pos_part = navigation::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr) {
                return;
            }

            const GrantPartPOD *goal_part = (!use_fallback_goal && goal_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(goal_buffer_id)
                : nullptr;
            const bool has_goal_buf = (goal_part && goal_part->raw_base_ptr);
            if (!has_goal_buf && !use_fallback_goal && goal_buffer_id != INVALID_ID) {
                return;
            }

            const uint32_t pos_stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
            int64_t n = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(pos_part->capacity_bytes / pos_stride)
            );
            uint32_t goal_stride = sizeof(godot::Vector3);
            if (has_goal_buf) {
                goal_stride = std::max<uint32_t>(sizeof(godot::Vector3), goal_part->element_stride);
                n = std::min<int64_t>(n, static_cast<int64_t>(goal_part->capacity_bytes / goal_stride));
            }

            const float r_sq = arrival_radius * arrival_radius;
            const auto mode = static_cast<NavigationSpaceMode>(space_mode);
            const glm::vec3 fb = navigation::detail::to_glm_vec3(fallback_goal);

            for (int64_t i = 0; i < n; ++i) {
                const glm::vec3 pos = navigation::detail::to_glm_vec3(
                    *reinterpret_cast<const godot::Vector3 *>(pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride)
                );
                const glm::vec3 goal = has_goal_buf
                    ? navigation::detail::to_glm_vec3(
                        *reinterpret_cast<const godot::Vector3 *>(goal_part->raw_base_ptr + static_cast<size_t>(i) * goal_stride)
                    )
                    : fb;

                float d_sq = 0.0f;
                if (mode == NavigationSpaceMode::NAV_SPACE_3D_FULL) {
                    const glm::vec3 diff = goal - pos;
                    d_sq = glm::dot(diff, diff);
                } else {
                    const glm::vec2 diff = project_to_nav_plane(goal - pos, mode);
                    d_sq = glm::dot(diff, diff);
                }

                bool matched = (d_sq <= r_sq);
                if (invert_match) {
                    matched = !matched;
                }
                navigation::detail::apply_query_selection_match<Op>(r_selection, p_ctx, target_buffer_id, i, matched);
            }
        }
    }
};

static_assert(sizeof(NavArrivalAndProximityQueryLogic<>) == 64, "NavArrivalAndProximityQueryLogic must be exactly 64 bytes!");
static_assert(IsQueryLogic<NavArrivalAndProximityQueryLogic<>>, "NavArrivalAndProximityQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

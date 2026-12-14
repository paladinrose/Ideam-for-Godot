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
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/classes/navigation_server2d.hpp>
#include <godot_cpp/classes/navigation_server3d.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `NavServerPathBatchTransformLogic<T, T_Strategy, T_View>`
 *
 * Bridges contiguous agent positions and goals to Godot's `NavigationServer3D` (or
 * `NavigationServer2D` in `NAV_SPACE_2D_XY` mode), solving batched paths and emitting
 * normalized preferred steering velocities toward the next path waypoint.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NavServerPathBatchTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR2;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "NavigationServer Batch Path & Steering";
    static constexpr std::string_view ui_category  = "Navigation/ServerBridge";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    godot::RID map_rid;                                    ///< 8B: Target NavigationServer map RID
    uint32_t position_buffer_id         = INVALID_ID;      ///< 4B: Agent start positions
    uint32_t goal_buffer_id             = INVALID_ID;      ///< 4B: Agent goal positions
    uint32_t output_direction_buffer_id = INVALID_ID;      ///< 4B: Output preferred velocities
    uint32_t navigation_layers          = 1u;              ///< 4B: Navigation layer mask
    float desired_speed                 = 5.0f;            ///< 4B: Target speed along next waypoint
    float arrival_radius                = 0.35f;           ///< 4B: Stop threshold (m)
    uint8_t space_mode                  = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ); ///< 1B
    bool optimize_path                  = true;            ///< 1B: Funnel path post-processing
    bool snap_to_navmesh                = false;           ///< 1B: Clamp start/target to closest point
    uint8_t reserved_padding[29]        = {0};             ///< 29B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;

        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("position_buffer_id");
        add_buf("goal_buffer_id");
        add_buf("output_direction_buffer_id");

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
        add_prop("map_rid", godot::Variant::RID, godot::RID());
        add_prop("navigation_layers", godot::Variant::INT, 1);
        add_prop("desired_speed", godot::Variant::FLOAT, 5.0f);
        add_prop("arrival_radius", godot::Variant::FLOAT, 0.35f);
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
        add_prop("optimize_path", godot::Variant::BOOL, true);
        add_prop("snap_to_navmesh", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (output_direction_buffer_id != INVALID_ID) ? output_direction_buffer_id : position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("map_rid")) {
            map_rid = navigation::detail::parse_rid_variant(p_props["map_rid"]);
        }
        if (p_props.has("position_buffer_id")) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        }
        if (p_props.has("goal_buffer_id")) {
            goal_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["goal_buffer_id"]));
        }
        if (p_props.has("output_direction_buffer_id")) {
            output_direction_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["output_direction_buffer_id"]));
        }
        if (p_props.has("navigation_layers")) {
            navigation_layers = static_cast<uint32_t>(static_cast<int64_t>(p_props["navigation_layers"]));
        }
        if (p_props.has("desired_speed")) {
            desired_speed = std::max(0.0f, static_cast<float>(p_props["desired_speed"]));
        }
        if (p_props.has("arrival_radius")) {
            arrival_radius = std::max(0.0f, static_cast<float>(p_props["arrival_radius"]));
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
        }
        if (p_props.has("optimize_path")) {
            optimize_path = static_cast<bool>(p_props["optimize_path"]);
        }
        if (p_props.has("snap_to_navmesh")) {
            snap_to_navmesh = static_cast<bool>(p_props["snap_to_navmesh"]);
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            if (!map_rid.is_valid()) {
                return;
            }
            const GrantPartPOD *pos_part = navigation::detail::resolve_primary_grant_part(p_ctx, position_buffer_id);
            const GrantPartPOD *goal_part = p_ctx.get_grant_part(goal_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr || !goal_part || !goal_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *out_part = (output_direction_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(output_direction_buffer_id)
                : nullptr;

            const uint32_t pos_stride = std::max<uint32_t>(sizeof(ValueType), pos_part->element_stride);
            const uint32_t goal_stride = std::max<uint32_t>(sizeof(ValueType), goal_part->element_stride);
            int64_t n = std::min<int64_t>({
                pos_part->selection.element_count,
                static_cast<int64_t>(pos_part->capacity_bytes / pos_stride),
                static_cast<int64_t>(goal_part->capacity_bytes / goal_stride)
            });
            if (out_part && out_part->raw_base_ptr) {
                const uint32_t out_stride = std::max<uint32_t>(sizeof(ValueType), out_part->element_stride);
                n = std::min<int64_t>(n, static_cast<int64_t>(out_part->capacity_bytes / out_stride));
            }
            if (n <= 0) {
                return;
            }

            if (space_mode == static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_2D_XY)) {
                auto *ns2 = godot::NavigationServer2D::get_singleton();
                if (!ns2) {
                    return;
                }
                for (int64_t i = 0; i < n; ++i) {
                    godot::Vector2 origin;
                    godot::Vector2 target;
                    if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                        origin = *reinterpret_cast<const godot::Vector2 *>(pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride);
                        target = *reinterpret_cast<const godot::Vector2 *>(goal_part->raw_base_ptr + static_cast<size_t>(i) * goal_stride);
                    } else {
                        const auto &p3 = *reinterpret_cast<const godot::Vector3 *>(pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride);
                        const auto &g3 = *reinterpret_cast<const godot::Vector3 *>(goal_part->raw_base_ptr + static_cast<size_t>(i) * goal_stride);
                        origin = godot::Vector2(p3.x, p3.y);
                        target = godot::Vector2(g3.x, g3.y);
                    }
                    if (snap_to_navmesh) {
                        origin = ns2->map_get_closest_point(map_rid, origin);
                        target = ns2->map_get_closest_point(map_rid, target);
                    }

                    godot::Vector2 desired_v2;
                    if (origin.distance_to(target) > arrival_radius) {
                        const godot::PackedVector2Array path = ns2->map_get_path(
                            map_rid, origin, target, optimize_path, navigation_layers
                        );
                        godot::Vector2 next_pt = target;
                        for (int64_t wp = 0; wp < path.size(); ++wp) {
                            if (origin.distance_to(path[wp]) > arrival_radius) {
                                next_pt = path[wp];
                                break;
                            }
                        }
                        const godot::Vector2 dir = next_pt - origin;
                        if (dir.length_squared() > 1e-6f) {
                            desired_v2 = dir.normalized() * desired_speed;
                        }
                    }

                    if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                        if (out_part && out_part->raw_base_ptr) {
                            *reinterpret_cast<godot::Vector2 *>(
                                out_part->raw_base_ptr + static_cast<size_t>(i) * std::max<uint32_t>(sizeof(godot::Vector2), out_part->element_stride)
                            ) = desired_v2;
                        } else {
                            navigation::detail::write_view_1d<ValueType>(p_view, i, desired_v2);
                        }
                    } else {
                        const godot::Vector3 out_v3(desired_v2.x, desired_v2.y, 0.0f);
                        if (out_part && out_part->raw_base_ptr) {
                            *reinterpret_cast<godot::Vector3 *>(
                                out_part->raw_base_ptr + static_cast<size_t>(i) * std::max<uint32_t>(sizeof(godot::Vector3), out_part->element_stride)
                            ) = out_v3;
                        } else {
                            navigation::detail::write_view_1d<ValueType>(p_view, i, out_v3);
                        }
                    }
                }
                return;
            }

            auto *ns3 = godot::NavigationServer3D::get_singleton();
            if (!ns3) {
                return;
            }
            for (int64_t i = 0; i < n; ++i) {
                godot::Vector3 origin;
                godot::Vector3 target;
                if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    const auto &p2 = *reinterpret_cast<const godot::Vector2 *>(pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride);
                    const auto &g2 = *reinterpret_cast<const godot::Vector2 *>(goal_part->raw_base_ptr + static_cast<size_t>(i) * goal_stride);
                    origin = godot::Vector3(p2.x, 0.0f, p2.y);
                    target = godot::Vector3(g2.x, 0.0f, g2.y);
                } else {
                    origin = *reinterpret_cast<const godot::Vector3 *>(pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride);
                    target = *reinterpret_cast<const godot::Vector3 *>(goal_part->raw_base_ptr + static_cast<size_t>(i) * goal_stride);
                }

                if (snap_to_navmesh) {
                    origin = ns3->map_get_closest_point(map_rid, origin);
                    target = ns3->map_get_closest_point(map_rid, target);
                }

                godot::Vector3 desired_v3;
                if (origin.distance_to(target) > arrival_radius) {
                    const godot::PackedVector3Array path = ns3->map_get_path(
                        map_rid, origin, target, optimize_path, navigation_layers
                    );
                    godot::Vector3 next_pt = target;
                    for (int64_t wp = 0; wp < path.size(); ++wp) {
                        if (origin.distance_to(path[wp]) > arrival_radius) {
                            next_pt = path[wp];
                            break;
                        }
                    }
                    const godot::Vector3 dir = next_pt - origin;
                    if (dir.length_squared() > 1e-6f) {
                        desired_v3 = dir.normalized() * desired_speed;
                    }
                }

                if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    const godot::Vector2 out_v2(desired_v3.x, desired_v3.z);
                    if (out_part && out_part->raw_base_ptr) {
                        *reinterpret_cast<godot::Vector2 *>(
                            out_part->raw_base_ptr + static_cast<size_t>(i) * std::max<uint32_t>(sizeof(godot::Vector2), out_part->element_stride)
                        ) = out_v2;
                    } else {
                        navigation::detail::write_view_1d<ValueType>(p_view, i, out_v2);
                    }
                } else {
                    if (out_part && out_part->raw_base_ptr) {
                        *reinterpret_cast<godot::Vector3 *>(
                            out_part->raw_base_ptr + static_cast<size_t>(i) * std::max<uint32_t>(sizeof(godot::Vector3), out_part->element_stride)
                        ) = desired_v3;
                    } else {
                        navigation::detail::write_view_1d<ValueType>(p_view, i, desired_v3);
                    }
                }
            }
        }
    }
};

static_assert(sizeof(NavServerPathBatchTransformLogic<>) == 64, "NavServerPathBatchTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<NavServerPathBatchTransformLogic<>>, "NavServerPathBatchTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

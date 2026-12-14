#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/strategies.h"
#include "core/memory/views/swap_view.h"
#include "core/navigation/navigation_common.h"
#include "core/navigation/navigation_ops.h"
#include "core/navigation/navigation_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `CrowdSteeringTransformLogic<T>`
 *
 * Executes contiguous Boids, 2D ORCA, Hybrid Boids+ORCA, or Flow-Only crowd steering
 * using a double-buffered `SwapView` for velocity read/write isolation and `execute_range`
 * for `WorkerThreadPool` range slicing.
 */
template <typename T = godot::Vector3>
struct alignas(64) CrowdSteeringTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SwapView<ValueType, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::SWAP_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Crowd Steering (Boids / ORCA)";
    static constexpr std::string_view ui_category  = "Navigation/Crowd";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t position_buffer_id           = INVALID_ID; ///< 4B: Agent position buffer
    uint32_t velocity_buffer_id           = INVALID_ID; ///< 4B: Swap-buffered velocity buffer
    uint32_t preferred_velocity_buffer_id = INVALID_ID; ///< 4B: Optional preferred velocity buffer
    float neighbor_radius                 = 4.0f;       ///< 4B: Spatial search radius (m)
    float separation_radius               = 1.25f;      ///< 4B: Personal space radius (m)
    float separation_weight               = 1.5f;       ///< 4B: Boids separation weight
    float alignment_weight                = 0.6f;       ///< 4B: Boids alignment weight
    float cohesion_weight                 = 0.4f;       ///< 4B: Boids cohesion weight
    float orca_time_horizon               = 2.0f;       ///< 4B: ORCA lookahead horizon (s)
    float default_radius                  = 0.5f;       ///< 4B: Default agent radius (m)
    float default_max_speed               = 5.0f;       ///< 4B: Default max speed (m/s)
    int32_t max_neighbors                 = 16;         ///< 4B: Max neighbors per agent
    uint8_t steering_mode                 = static_cast<uint8_t>(CrowdSteeringMode::STEERING_HYBRID_BOIDS_ORCA); ///< 1B
    uint8_t space_mode                    = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ);         ///< 1B
    uint8_t reserved_padding[14]          = {0};        ///< 14B -> Total = 64B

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
        add_buf("velocity_buffer_id");
        add_buf("preferred_velocity_buffer_id");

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
        add_prop("steering_mode", godot::Variant::INT, 2, 2, "Boids,ORCA,Hybrid Boids+ORCA,Flow Only");
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
        add_prop("neighbor_radius", godot::Variant::FLOAT, 4.0f);
        add_prop("separation_radius", godot::Variant::FLOAT, 1.25f);
        add_prop("separation_weight", godot::Variant::FLOAT, 1.5f);
        add_prop("alignment_weight", godot::Variant::FLOAT, 0.6f);
        add_prop("cohesion_weight", godot::Variant::FLOAT, 0.4f);
        add_prop("orca_time_horizon", godot::Variant::FLOAT, 2.0f);
        add_prop("default_radius", godot::Variant::FLOAT, 0.5f);
        add_prop("default_max_speed", godot::Variant::FLOAT, 5.0f);
        add_prop("max_neighbors", godot::Variant::INT, 16);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (velocity_buffer_id != INVALID_ID) ? velocity_buffer_id : position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("position_buffer_id")) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        }
        if (p_props.has("velocity_buffer_id")) {
            velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["velocity_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && velocity_buffer_id == INVALID_ID) {
            velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("preferred_velocity_buffer_id")) {
            preferred_velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["preferred_velocity_buffer_id"]));
        }
        if (p_props.has("steering_mode")) {
            steering_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["steering_mode"]), 0, 3));
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
        }
        if (p_props.has("neighbor_radius")) {
            neighbor_radius = std::max(0.1f, static_cast<float>(p_props["neighbor_radius"]));
        }
        if (p_props.has("separation_radius")) {
            separation_radius = std::max(0.05f, static_cast<float>(p_props["separation_radius"]));
        }
        if (p_props.has("separation_weight")) {
            separation_weight = static_cast<float>(p_props["separation_weight"]);
        }
        if (p_props.has("alignment_weight")) {
            alignment_weight = static_cast<float>(p_props["alignment_weight"]);
        }
        if (p_props.has("cohesion_weight")) {
            cohesion_weight = static_cast<float>(p_props["cohesion_weight"]);
        }
        if (p_props.has("orca_time_horizon")) {
            orca_time_horizon = std::max(0.05f, static_cast<float>(p_props["orca_time_horizon"]));
        }
        if (p_props.has("default_radius")) {
            default_radius = std::max(0.05f, static_cast<float>(p_props["default_radius"]));
        }
        if (p_props.has("default_max_speed")) {
            default_max_speed = std::max(0.05f, static_cast<float>(p_props["default_max_speed"]));
        }
        if (p_props.has("max_neighbors")) {
            max_neighbors = std::clamp<int32_t>(static_cast<int32_t>(p_props["max_neighbors"]), 1, 32);
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_range(
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_vel_view,
        int64_t p_start,
        int64_t p_count
    ) const {
        if constexpr (std::is_same_v<T_ActiveStrategy, FlatStrategy> &&
                      requires { p_vel_view.read_head; p_vel_view.write_head; }) {
            if (p_count <= 0 || !p_vel_view.read_head || !p_vel_view.write_head) {
                return;
            }
            const GrantPartPOD *pos_part = p_ctx.get_grant_part(position_buffer_id);
            const GrantPartPOD *vel_part = navigation::detail::resolve_primary_grant_part(p_ctx, velocity_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr || !vel_part) {
                return;
            }

            const GrantPartPOD *pref_part = (preferred_velocity_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(preferred_velocity_buffer_id)
                : nullptr;

            const int64_t pos_cap = static_cast<int64_t>(pos_part->capacity_bytes / sizeof(glm::vec3));
            const int64_t vel_cap = static_cast<int64_t>(vel_part->capacity_bytes / sizeof(glm::vec3));
            int64_t total = std::min<int64_t>({vel_part->selection.element_count, pos_cap, vel_cap});
            const glm::vec3 *pref_ptr = nullptr;
            if (pref_part && pref_part->raw_base_ptr) {
                total = std::min<int64_t>(total, static_cast<int64_t>(pref_part->capacity_bytes / sizeof(glm::vec3)));
                pref_ptr = reinterpret_cast<const glm::vec3 *>(pref_part->raw_base_ptr);
            }
            if (total <= 0 || p_start >= total) {
                return;
            }

            const auto *positions = reinterpret_cast<const glm::vec3 *>(pos_part->raw_base_ptr);
            const auto *vel_in = reinterpret_cast<const glm::vec3 *>(p_vel_view.read_head);
            auto *vel_out = reinterpret_cast<glm::vec3 *>(p_vel_view.write_head);

            const auto mode = static_cast<NavigationSpaceMode>(space_mode);
            navigation::CrowdSpatialGrid local_grid;
            navigation::build_crowd_spatial_grid(
                positions, static_cast<uint32_t>(total), neighbor_radius, mode, local_grid
            );

            CrowdSteeringParamsPOD params{};
            params.neighbor_radius   = neighbor_radius;
            params.separation_radius = separation_radius;
            params.separation_weight = separation_weight;
            params.alignment_weight  = alignment_weight;
            params.cohesion_weight   = cohesion_weight;
            params.orca_time_horizon = orca_time_horizon;
            params.dt                = std::max(1e-4f, static_cast<float>(p_ctx.delta));
            params.max_neighbors     = max_neighbors;
            params.mode              = static_cast<CrowdSteeringMode>(steering_mode);
            params.space_mode        = mode;

            // Only slice write range into disjoint vel_out indices; read-only positions/vel_in.
            const size_t slice_count = static_cast<size_t>(std::min<int64_t>(p_count, total - p_start));
            navigation::step_crowd_steering_range(
                positions,
                vel_in,
                pref_ptr,
                nullptr,
                nullptr,
                nullptr,
                static_cast<uint32_t>(total),
                local_grid,
                params,
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                vel_out,
                static_cast<size_t>(p_start),
                slice_count
            );
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_vel_view) const {
        const GrantPartPOD *vel_part = navigation::detail::resolve_primary_grant_part(p_ctx, velocity_buffer_id);
        if (!vel_part) {
            return;
        }
        execute_range<T_ActiveView, T_ActiveStrategy>(
            p_ctx, p_vel_view, 0, vel_part->selection.element_count
        );
    }
};

static_assert(sizeof(CrowdSteeringTransformLogic<>) == 64, "CrowdSteeringTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<CrowdSteeringTransformLogic<>>, "CrowdSteeringTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

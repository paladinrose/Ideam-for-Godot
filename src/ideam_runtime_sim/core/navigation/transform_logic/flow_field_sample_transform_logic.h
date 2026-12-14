#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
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
 * @brief `FlowFieldSampleTransformLogic<T, T_Strategy, T_View>`
 *
 * Bilinearly samples a baked 2D flow vector field at agent positions and blends the
 * resulting velocity into `velocity_buffer_id`. Implements `execute_range` for
 * intra-task `WorkerThreadPool` slicing inside `TaskGraphDOD`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) FlowFieldSampleTransformLogic {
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
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Contiguous Flow Field Sample";
    static constexpr std::string_view ui_category  = "Navigation/FlowField";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t position_buffer_id    = INVALID_ID;     ///< 4B: Agent position buffer
    uint32_t flow_vector_buffer_id = INVALID_ID;     ///< 4B: Baked glm::vec2 flow vector grid
    uint32_t velocity_buffer_id    = INVALID_ID;     ///< 4B: Target velocity buffer
    godot::Vector3 grid_origin{0.0f, 0.0f, 0.0f};    ///< 12B: Flow grid world origin
    float cell_size                = 1.0f;           ///< 4B: Flow cell width (m)
    int32_t grid_width             = 64;             ///< 4B: Columns
    int32_t grid_height            = 64;             ///< 4B: Rows
    float desired_speed            = 5.0f;           ///< 4B: Flow speed multiplier (m/s)
    float blend_weight             = 1.0f;           ///< 4B: Velocity blend factor [0, 1]
    uint8_t space_mode             = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ); ///< 1B
    uint8_t reserved_padding[19]   = {0};            ///< 19B -> Total = 64B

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
        add_buf("flow_vector_buffer_id");
        add_buf("velocity_buffer_id");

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
        add_prop("grid_origin", godot::Variant::VECTOR3, godot::Vector3());
        add_prop("cell_size", godot::Variant::FLOAT, 1.0f);
        add_prop("grid_width", godot::Variant::INT, 64);
        add_prop("grid_height", godot::Variant::INT, 64);
        add_prop("desired_speed", godot::Variant::FLOAT, 5.0f);
        add_prop("blend_weight", godot::Variant::FLOAT, 1.0f);
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (velocity_buffer_id != INVALID_ID) ? velocity_buffer_id : position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("position_buffer_id")) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        }
        if (p_props.has("flow_vector_buffer_id")) {
            flow_vector_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["flow_vector_buffer_id"]));
        }
        if (p_props.has("velocity_buffer_id")) {
            velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["velocity_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && velocity_buffer_id == INVALID_ID) {
            velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("grid_origin")) {
            grid_origin = static_cast<godot::Vector3>(p_props["grid_origin"]);
        }
        if (p_props.has("cell_size")) {
            cell_size = std::max(1e-4f, static_cast<float>(p_props["cell_size"]));
        }
        if (p_props.has("grid_width")) {
            grid_width = std::max<int32_t>(1, static_cast<int32_t>(p_props["grid_width"]));
        }
        if (p_props.has("grid_height")) {
            grid_height = std::max<int32_t>(1, static_cast<int32_t>(p_props["grid_height"]));
        }
        if (p_props.has("desired_speed")) {
            desired_speed = std::max(0.0f, static_cast<float>(p_props["desired_speed"]));
        }
        if (p_props.has("blend_weight")) {
            blend_weight = std::clamp(static_cast<float>(p_props["blend_weight"]), 0.0f, 1.0f);
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_range(
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view,
        int64_t p_start,
        int64_t p_count
    ) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            if (p_count <= 0 || grid_width <= 0 || grid_height <= 0) {
                return;
            }
            const GrantPartPOD *pos_part  = p_ctx.get_grant_part(position_buffer_id);
            const GrantPartPOD *flow_part = p_ctx.get_grant_part(flow_vector_buffer_id);
            const GrantPartPOD *vel_part  = navigation::detail::resolve_primary_grant_part(p_ctx, velocity_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr ||
                !flow_part || !flow_part->raw_base_ptr ||
                !vel_part || !vel_part->raw_base_ptr) {
                return;
            }

            const size_t grid_cells = static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
            if (flow_part->capacity_bytes < grid_cells * sizeof(glm::vec2)) {
                return;
            }

            const int64_t pos_cap = static_cast<int64_t>(pos_part->capacity_bytes / sizeof(glm::vec3));
            const int64_t vel_cap = static_cast<int64_t>(vel_part->capacity_bytes / sizeof(glm::vec3));
            const int64_t total = std::min<int64_t>({vel_part->selection.element_count, pos_cap, vel_cap});
            if (p_start >= total) {
                return;
            }
            const size_t slice_count = static_cast<size_t>(std::min<int64_t>(p_count, total - p_start));

            FlowFieldGridDescPOD desc{};
            desc.origin     = navigation::detail::to_glm_vec3(grid_origin);
            desc.cell_size  = cell_size;
            desc.width      = grid_width;
            desc.height     = grid_height;
            desc.space_mode = static_cast<NavigationSpaceMode>(space_mode);

            navigation::sample_flow_field_range(
                reinterpret_cast<const glm::vec3 *>(pos_part->raw_base_ptr),
                reinterpret_cast<const glm::vec2 *>(flow_part->raw_base_ptr),
                desc,
                desired_speed,
                blend_weight,
                reinterpret_cast<glm::vec3 *>(vel_part->raw_base_ptr),
                static_cast<size_t>(p_start),
                slice_count
            );
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        const GrantPartPOD *vel_part = navigation::detail::resolve_primary_grant_part(p_ctx, velocity_buffer_id);
        if (!vel_part) {
            return;
        }
        execute_range<T_ActiveView, T_ActiveStrategy>(
            p_ctx, p_view, 0, vel_part->selection.element_count
        );
    }
};

static_assert(sizeof(FlowFieldSampleTransformLogic<>) == 64, "FlowFieldSampleTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<FlowFieldSampleTransformLogic<>>, "FlowFieldSampleTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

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
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ideam::core {

/**
 * @brief `FlowFieldSolveTransformLogic<T, T_Strategy, T_View>`
 *
 * Solves a contiguous 2D Dijkstra/Eikonal integration field and unit flow vector field
 * from an 8-bit traversal cost grid (`cost_grid_buffer_id`) toward `(goal_cell_x, goal_cell_y)`.
 */
template <
    typename T = godot::Vector2,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) FlowFieldSolveTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR2;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Contiguous Flow Field Solve";
    static constexpr std::string_view ui_category  = "Navigation/FlowField";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t cost_grid_buffer_id   = INVALID_ID;     ///< 4B: uint8_t cost grid buffer
    uint32_t integration_buffer_id = INVALID_ID;     ///< 4B: Optional float integration grid
    uint32_t flow_vector_buffer_id = INVALID_ID;     ///< 4B: Output glm::vec2 flow vectors
    godot::Vector3 grid_origin{0.0f, 0.0f, 0.0f};    ///< 12B: Grid world origin
    float cell_size                = 1.0f;           ///< 4B: Cell width (m)
    int32_t grid_width             = 64;             ///< 4B: Columns
    int32_t grid_height            = 64;             ///< 4B: Rows
    int32_t goal_cell_x            = 0;              ///< 4B: Goal cell column
    int32_t goal_cell_y            = 0;              ///< 4B: Goal cell row
    float diagonal_cost            = 1.41421356f;    ///< 4B: Diagonal step multiplier
    uint8_t space_mode             = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ); ///< 1B
    uint8_t reserved_padding[15]   = {0};            ///< 15B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;

        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("cost_grid_buffer_id");
        add_buf("integration_buffer_id");
        add_buf("flow_vector_buffer_id");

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
        add_prop("goal_cell_x", godot::Variant::INT, 0);
        add_prop("goal_cell_y", godot::Variant::INT, 0);
        add_prop("diagonal_cost", godot::Variant::FLOAT, 1.41421356f);
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return flow_vector_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("cost_grid_buffer_id")) {
            cost_grid_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["cost_grid_buffer_id"]));
        }
        if (p_props.has("integration_buffer_id")) {
            integration_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["integration_buffer_id"]));
        }
        if (p_props.has("flow_vector_buffer_id")) {
            flow_vector_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["flow_vector_buffer_id"]));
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
        if (p_props.has("goal_cell_x")) {
            goal_cell_x = static_cast<int32_t>(p_props["goal_cell_x"]);
        }
        if (p_props.has("goal_cell_y")) {
            goal_cell_y = static_cast<int32_t>(p_props["goal_cell_y"]);
        }
        if (p_props.has("diagonal_cost")) {
            diagonal_cost = std::max(1.0f, static_cast<float>(p_props["diagonal_cost"]));
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            if (grid_width <= 0 || grid_height <= 0) {
                return;
            }
            const GrantPartPOD *cost_part = p_ctx.get_grant_part(cost_grid_buffer_id);
            const GrantPartPOD *flow_part = navigation::detail::resolve_primary_grant_part(p_ctx, flow_vector_buffer_id);
            if (!cost_part || !cost_part->raw_base_ptr || !flow_part || !flow_part->raw_base_ptr) {
                return;
            }

            const size_t total_cells = static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
            if (cost_part->capacity_bytes < total_cells * sizeof(uint8_t) ||
                flow_part->capacity_bytes < total_cells * sizeof(glm::vec2)) {
                return;
            }

            const GrantPartPOD *integ_part = (integration_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(integration_buffer_id)
                : nullptr;

            std::vector<float> fallback_integ;
            float *integ_ptr = nullptr;
            if (integ_part && integ_part->raw_base_ptr && integ_part->capacity_bytes >= total_cells * sizeof(float)) {
                integ_ptr = reinterpret_cast<float *>(integ_part->raw_base_ptr);
            } else {
                fallback_integ.resize(total_cells);
                integ_ptr = fallback_integ.data();
            }

            FlowFieldGridDescPOD desc{};
            desc.origin        = navigation::detail::to_glm_vec3(grid_origin);
            desc.cell_size     = cell_size;
            desc.width         = grid_width;
            desc.height        = grid_height;
            desc.diagonal_cost = diagonal_cost;
            desc.space_mode    = static_cast<NavigationSpaceMode>(space_mode);

            const int32_t gx = std::clamp(goal_cell_x, 0, grid_width - 1);
            const int32_t gy = std::clamp(goal_cell_y, 0, grid_height - 1);
            const int32_t goal_cell = gy * grid_width + gx;

            navigation::build_flow_field_integration_and_vectors(
                reinterpret_cast<const uint8_t *>(cost_part->raw_base_ptr),
                std::span<const int32_t>(&goal_cell, 1u),
                desc,
                integ_ptr,
                reinterpret_cast<glm::vec2 *>(flow_part->raw_base_ptr)
            );
        }
    }
};

static_assert(sizeof(FlowFieldSolveTransformLogic<>) == 64, "FlowFieldSolveTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<FlowFieldSolveTransformLogic<>>, "FlowFieldSolveTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

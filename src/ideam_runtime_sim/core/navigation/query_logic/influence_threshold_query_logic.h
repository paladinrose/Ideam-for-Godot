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
 * @brief `InfluenceThresholdQueryLogic<T, T_Strategy, T_View>`
 *
 * Samples a contiguous `float[]` influence grid at world positions (when `sample_as_world_positions`
 * is `true`) or evaluates scalar float cells directly against `[min_threshold, max_threshold]`,
 * mutating `r_selection`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) InfluenceThresholdQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::FLOAT32;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Influence Map Threshold Query";
    static constexpr std::string_view ui_category  = "Navigation/Queries";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id         = INVALID_ID;  ///< 4B: Position buffer (or scalar buffer)
    uint32_t influence_grid_buffer_id = INVALID_ID;  ///< 4B: Contiguous float influence grid
    godot::Vector3 grid_origin{0.0f, 0.0f, 0.0f};    ///< 12B: Grid world-space origin
    float cell_size                   = 1.0f;        ///< 4B: Grid cell width (m)
    int32_t grid_width                = 0;           ///< 4B: Grid columns
    int32_t grid_height               = 0;           ///< 4B: Grid rows
    float min_threshold               = 0.25f;       ///< 4B: Inclusive minimum value
    float max_threshold               = 1000.0f;     ///< 4B: Inclusive maximum value
    uint8_t space_mode                = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ); ///< 1B
    bool sample_as_world_positions    = true;        ///< 1B: Sample grid at Vector3 positions
    bool invert_match                 = false;       ///< 1B: Invert threshold match
    uint8_t reserved_padding[21]      = {0};         ///< 21B -> Total = 64B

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
        add_buf("influence_grid_buffer_id");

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
        add_prop("grid_width", godot::Variant::INT, 0);
        add_prop("grid_height", godot::Variant::INT, 0);
        add_prop("min_threshold", godot::Variant::FLOAT, 0.25f);
        add_prop("max_threshold", godot::Variant::FLOAT, 1000.0f);
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
        add_prop("sample_as_world_positions", godot::Variant::BOOL, true);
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
        if (p_props.has("influence_grid_buffer_id")) {
            influence_grid_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["influence_grid_buffer_id"]));
        }
        if (p_props.has("grid_origin")) {
            grid_origin = static_cast<godot::Vector3>(p_props["grid_origin"]);
        }
        if (p_props.has("cell_size")) {
            cell_size = std::max(1e-4f, static_cast<float>(p_props["cell_size"]));
        }
        if (p_props.has("grid_width")) {
            grid_width = std::max<int32_t>(0, static_cast<int32_t>(p_props["grid_width"]));
        }
        if (p_props.has("grid_height")) {
            grid_height = std::max<int32_t>(0, static_cast<int32_t>(p_props["grid_height"]));
        }
        if (p_props.has("min_threshold")) {
            min_threshold = static_cast<float>(p_props["min_threshold"]);
        }
        if (p_props.has("max_threshold")) {
            max_threshold = static_cast<float>(p_props["max_threshold"]);
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
        }
        if (p_props.has("sample_as_world_positions")) {
            sample_as_world_positions = static_cast<bool>(p_props["sample_as_world_positions"]);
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
            const GrantPartPOD *target_part = navigation::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!target_part || !target_part->raw_base_ptr) {
                return;
            }

            if (sample_as_world_positions && std::is_same_v<ValueType, godot::Vector3>) {
                const GrantPartPOD *grid_part = p_ctx.get_grant_part(influence_grid_buffer_id);
                if (!grid_part || !grid_part->raw_base_ptr || grid_width <= 0 || grid_height <= 0) {
                    return;
                }
                const size_t required_cells = static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
                if (grid_part->capacity_bytes < required_cells * sizeof(float)) {
                    return;
                }

                InfluenceMapDescPOD desc{};
                desc.origin     = navigation::detail::to_glm_vec3(grid_origin);
                desc.cell_size  = cell_size;
                desc.width      = grid_width;
                desc.height     = grid_height;
                desc.space_mode = static_cast<NavigationSpaceMode>(space_mode);

                const float *grid_values = reinterpret_cast<const float *>(grid_part->raw_base_ptr);
                const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), target_part->element_stride);
                const int64_t n = std::min<int64_t>(
                    r_selection.capacity,
                    static_cast<int64_t>(target_part->capacity_bytes / stride)
                );

                for (int64_t i = 0; i < n; ++i) {
                    const glm::vec3 pos = navigation::detail::to_glm_vec3(
                        *reinterpret_cast<const godot::Vector3 *>(target_part->raw_base_ptr + static_cast<size_t>(i) * stride)
                    );
                    const float val = sample_influence_bilinear(grid_values, desc, pos);
                    bool matched = (val >= min_threshold && val <= max_threshold);
                    if (invert_match) {
                        matched = !matched;
                    }
                    navigation::detail::apply_query_selection_match<Op>(r_selection, p_ctx, target_buffer_id, i, matched);
                }
            } else {
                const uint32_t stride = std::max<uint32_t>(sizeof(float), target_part->element_stride);
                const int64_t n = std::min<int64_t>(
                    r_selection.capacity,
                    static_cast<int64_t>(target_part->capacity_bytes / stride)
                );
                for (int64_t i = 0; i < n; ++i) {
                    const float val = *reinterpret_cast<const float *>(
                        target_part->raw_base_ptr + static_cast<size_t>(i) * stride
                    );
                    bool matched = (val >= min_threshold && val <= max_threshold);
                    if (invert_match) {
                        matched = !matched;
                    }
                    navigation::detail::apply_query_selection_match<Op>(r_selection, p_ctx, target_buffer_id, i, matched);
                }
            }
        }
    }
};

static_assert(sizeof(InfluenceThresholdQueryLogic<>) == 64, "InfluenceThresholdQueryLogic must be exactly 64 bytes!");
static_assert(IsQueryLogic<InfluenceThresholdQueryLogic<>>, "InfluenceThresholdQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

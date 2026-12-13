#pragma once

/**
 * @file acoustic_directional_sector_reduce_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic task struct (`CYM5`) for `IdeamCymatics`.
 *        Integrates acoustic wave energy around a listener into K polar sectors (`CymaticSectorPOD`).
 */

#include "core/cymatics/cymatics_solver_core.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = float,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) AcousticDirectionalSectorReduceTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types = DataType::FLOAT32 | DataType::CUSTOM;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "CYM5 Acoustic Directional Sector Reduce";
    static constexpr std::string_view ui_category  = "Cymatics";

    uint32_t target_buffer_id    = INVALID_ID; ///< Primary acoustic field grid buffer.
    uint32_t sectors_buffer_id   = INVALID_ID;
    uint32_t grid_width          = 32;
    uint32_t grid_height         = 32;
    uint32_t sector_count        = 16;
    float listener_grid_x        = 16.0f;
    float listener_grid_y        = 16.0f;
    float reference_yaw_rad      = 0.0f;
    uint8_t reserved_padding[32] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "sectors_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "grid_width",        godot::Variant::INT,   static_cast<int64_t>(32));
        worldgen::detail::append_worldgen_ui_prop(props, "grid_height",       godot::Variant::INT,   static_cast<int64_t>(32));
        worldgen::detail::append_worldgen_ui_prop(props, "sector_count",      godot::Variant::INT,   static_cast<int64_t>(16));
        worldgen::detail::append_worldgen_ui_prop(props, "listener_grid_x",   godot::Variant::FLOAT, 16.0);
        worldgen::detail::append_worldgen_ui_prop(props, "listener_grid_y",   godot::Variant::FLOAT, 16.0);
        worldgen::detail::append_worldgen_ui_prop(props, "reference_yaw_rad", godot::Variant::FLOAT, 0.0);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : sectors_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("field_buffer_id") && target_buffer_id == INVALID_ID) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["field_buffer_id"]));
        }
        if (p_props.has("sectors_buffer_id")) sectors_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["sectors_buffer_id"]));
        if (p_props.has("grid_width"))        grid_width        = static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_width"]));
        if (p_props.has("grid_height"))       grid_height       = static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_height"]));
        if (p_props.has("sector_count"))      sector_count      = static_cast<uint32_t>(static_cast<int64_t>(p_props["sector_count"]));
        if (p_props.has("listener_grid_x"))   listener_grid_x   = static_cast<float>(static_cast<double>(p_props["listener_grid_x"]));
        if (p_props.has("listener_grid_y"))   listener_grid_y   = static_cast<float>(static_cast<double>(p_props["listener_grid_y"]));
        if (p_props.has("reference_yaw_rad")) reference_yaw_rad = static_cast<float>(static_cast<double>(p_props["reference_yaw_rad"]));
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t fp_cap = 0, sp_cap = 0;
        const float *field        = worldgen::detail::resolve_worldgen_buffer_ptr<const float>(p_ctx, target_buffer_id, fp_cap);
        CymaticSectorPOD *sectors = worldgen::detail::resolve_worldgen_buffer_ptr<CymaticSectorPOD>(p_ctx, sectors_buffer_id, sp_cap);
        if (!field || !sectors || fp_cap < static_cast<size_t>(grid_width) * grid_height) {
            return;
        }
        const uint32_t k = std::min<uint32_t>(sector_count, static_cast<uint32_t>(sp_cap));
        if (k == 0u) {
            return;
        }

        CymaticGridConfigPOD cfg;
        cfg.width  = grid_width;
        cfg.height = grid_height;

        CymaticsSolverCore::reduce_directional_sectors(
            field,
            cfg,
            listener_grid_x,
            listener_grid_y,
            reference_yaw_rad,
            sectors,
            k
        );
    }
};

static_assert(sizeof(AcousticDirectionalSectorReduceTransformLogic<>) == 64, "CYM5 must be 64 bytes!");
static_assert(IsTransformLogic<AcousticDirectionalSectorReduceTransformLogic<>>, "CYM5 must satisfy IsTransformLogic!");

} // namespace ideam::core

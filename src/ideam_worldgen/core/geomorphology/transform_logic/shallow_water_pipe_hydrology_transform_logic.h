#pragma once

/**
 * @file shallow_water_pipe_hydrology_transform_logic.h
 * @brief `GEO_T2`: 64-byte cache-aligned `TransformLogic` kernel for `IdeamGeomorphology`.
 *
 * Mass-conserving 2D Virtual Pipe Shallow-Water solver updating surface water depth,
 * local slope magnitude, volumetric discharge, and stream-power index.
 */

#include "core/geomorphology/geomorphology_core.h"
#include "core/geomorphology/geomorphology_dod_common.h"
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
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief 64-byte `TransformLogic` stepping 2D virtual-pipe hydrology and stream-power metrics.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsTransformLogic`.
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) ShallowWaterPipeHydrologyTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types =
        DataType::BYTE | DataType::INT32 | DataType::FLOAT32 | DataType::VECTOR3;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Shallow-Water Virtual Pipe Hydrology";
    static constexpr std::string_view ui_category  = "Geomorphology";

    uint32_t target_buffer_id               = INVALID_ID;
    uint32_t seed_profile_buffer_id         = INVALID_ID;
    uint32_t strata_column_buffer_id        = INVALID_ID;
    uint32_t hydrology_state_buffer_id      = INVALID_ID;
    uint32_t precipitation_flux_buffer_id   = INVALID_ID;
    float    uniform_precipitation_rate_mps = 0.015f;
    float    dt_seconds                     = 0.25f;
    uint32_t substeps                       = 2u;
    uint8_t  reserved_padding[32]           = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",               godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",         godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "strata_column_buffer_id",        godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "hydrology_state_buffer_id",      godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "precipitation_flux_buffer_id",   godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "uniform_precipitation_rate_mps", godot::Variant::FLOAT, 0.015);
        worldgen::detail::append_worldgen_ui_prop(props, "dt_seconds",                     godot::Variant::FLOAT, 0.25);
        worldgen::detail::append_worldgen_ui_prop(props, "substeps",                       godot::Variant::INT,   static_cast<int64_t>(2));
        return props;
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : hydrology_state_buffer_id;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))               target_buffer_id               = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))         seed_profile_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("strata_column_buffer_id"))        strata_column_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["strata_column_buffer_id"]));
        if (p_props.has("hydrology_state_buffer_id"))      hydrology_state_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["hydrology_state_buffer_id"]));
        if (p_props.has("precipitation_flux_buffer_id"))   precipitation_flux_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["precipitation_flux_buffer_id"]));
        if (p_props.has("uniform_precipitation_rate_mps")) uniform_precipitation_rate_mps = static_cast<float>(static_cast<double>(p_props["uniform_precipitation_rate_mps"]));
        if (p_props.has("dt_seconds"))                     dt_seconds                     = static_cast<float>(static_cast<double>(p_props["dt_seconds"]));
        if (p_props.has("substeps"))                       substeps                       = static_cast<uint32_t>(std::max<int64_t>(1, static_cast<int64_t>(p_props["substeps"])));
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    /** @brief Executes `substeps` shallow-water hydrology steps over bounded buffers. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t seed_cap = 0, strata_cap = 0, hydro_cap = 0, precip_cap = 0;
        const auto *seed   = worldgen::detail::resolve_worldgen_buffer_ptr<const GeomorphologySeedProfilePOD>(p_ctx, seed_profile_buffer_id, seed_cap);
        const auto *strata = worldgen::detail::resolve_worldgen_buffer_ptr<const StratigraphicColumnPOD>(p_ctx, strata_column_buffer_id, strata_cap);
        auto *hydro        = worldgen::detail::resolve_worldgen_buffer_ptr<HydrologyCellStatePOD>(p_ctx, hydrology_state_buffer_id, hydro_cap);
        const auto *precip = worldgen::detail::resolve_worldgen_buffer_ptr<const float>(p_ctx, precipitation_flux_buffer_id, precip_cap);

        if (!seed || seed_cap == 0 || !strata || !hydro) {
            return;
        }

        const size_t n = static_cast<size_t>(seed->grid_width) * static_cast<size_t>(seed->grid_height);
        if (n == 0 || strata_cap < n || hydro_cap < n) {
            return;
        }

        const size_t precip_n = precip ? std::min(n, precip_cap) : 0u;
        const uint32_t n_sub  = std::max(1u, substeps);
        const float sub_dt    = dt_seconds / static_cast<float>(n_sub);

        for (uint32_t s = 0; s < n_sub; ++s) {
            GeomorphologyKernelMath::step_shallow_water_pipe_hydrology(
                *seed,
                std::span<const StratigraphicColumnPOD>(strata, n),
                (precip && precip_n > 0u) ? std::span<const float>(precip, precip_n) : std::span<const float>{},
                uniform_precipitation_rate_mps,
                sub_dt,
                std::span<HydrologyCellStatePOD>(hydro, n)
            );
        }
    }

    /** @brief Alias entry point forwarding to `execute`. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_transform(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }
};

static_assert(sizeof(ShallowWaterPipeHydrologyTransformLogic<>) == 64, "ShallowWaterPipeHydrologyTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<ShallowWaterPipeHydrologyTransformLogic<>>, "ShallowWaterPipeHydrologyTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

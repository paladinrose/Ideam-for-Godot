#pragma once

/**
 * @file supercell_mesocyclone_and_tornado_vortex_transform_logic.h
 * @brief `CLM_T4`: 64-byte cache-aligned `TransformLogic` kernel for `IdeamClimatology`.
 *
 * Evaluates Convective Available Potential Energy (CAPE), 0-3 km Storm-Relative
 * Helicity (SRH), and Energy-Helicity Index (EHI) to spawn and advect Burgers-Rott /
 * Modified Rankine supercell tornado vortices with radial inflow, cyclostrophic
 * pressure deficit, axial suction updraft, and EF0-EF5 tangential wind fields.
 */

#include "core/climatology/climatology_core.h"
#include "core/climatology/climatology_dod_common.h"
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
 * @brief 64-byte `TransformLogic` evaluating convective CAPE/SRH and advancing supercell tornado vortices.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsTransformLogic`.
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) SupercellMesocycloneAndTornadoVortexTransformLogic {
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

    static constexpr std::string_view display_name = "Supercell Mesocyclone & Tornado Vortex";
    static constexpr std::string_view ui_category  = "Climatology";

    uint32_t target_buffer_id         = INVALID_ID;
    uint32_t seed_profile_buffer_id   = INVALID_ID;
    uint32_t atmo_column_buffer_id    = INVALID_ID;
    uint32_t moisture_cloud_buffer_id = INVALID_ID;
    uint32_t tornado_vortex_buffer_id = INVALID_ID;
    float    dt_seconds               = 15.0f;
    uint8_t  reserved_padding[40]     = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",         godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",   godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "atmo_column_buffer_id",    godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "moisture_cloud_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "tornado_vortex_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "dt_seconds",               godot::Variant::FLOAT, 15.0);
        return props;
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : tornado_vortex_buffer_id;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))         target_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))   seed_profile_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("atmo_column_buffer_id"))    atmo_column_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["atmo_column_buffer_id"]));
        if (p_props.has("moisture_cloud_buffer_id")) moisture_cloud_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["moisture_cloud_buffer_id"]));
        if (p_props.has("tornado_vortex_buffer_id")) tornado_vortex_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["tornado_vortex_buffer_id"]));
        if (p_props.has("dt_seconds"))               dt_seconds               = static_cast<float>(static_cast<double>(p_props["dt_seconds"]));
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    /** @brief Executes convective instability and supercell tornado vortex dynamics over bounded spans. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t seed_cap = 0, atmo_cap = 0, moist_cap = 0, vort_cap = 0;
        const auto *seed = worldgen::detail::resolve_worldgen_buffer_ptr<const ClimatologySeedProfilePOD>(p_ctx, seed_profile_buffer_id, seed_cap);
        auto *atmo       = worldgen::detail::resolve_worldgen_buffer_ptr<AtmosphericColumnCellPOD>(p_ctx, atmo_column_buffer_id, atmo_cap);
        auto *moist      = worldgen::detail::resolve_worldgen_buffer_ptr<MoistureAndCloudCellPOD>(p_ctx, moisture_cloud_buffer_id, moist_cap);
        auto *vortices   = worldgen::detail::resolve_worldgen_buffer_ptr<TornadoSupercellVortexPOD>(p_ctx, tornado_vortex_buffer_id, vort_cap);

        if (!seed || seed_cap == 0 || !atmo || !moist) {
            return;
        }

        const size_t n     = std::min({static_cast<size_t>(seed->grid_width) * static_cast<size_t>(seed->grid_height), atmo_cap, moist_cap});
        const size_t v_cnt = vortices ? std::min<size_t>(static_cast<size_t>(seed->max_vortices), vort_cap) : 0u;
        if (n == 0) {
            return;
        }

        ClimatologyKernelMath::step_convective_cape_and_tornado_vortices(
            *seed,
            dt_seconds,
            std::span<AtmosphericColumnCellPOD>(atmo, n),
            std::span<MoistureAndCloudCellPOD>(moist, n),
            std::span<TornadoSupercellVortexPOD>(vortices, v_cnt));
    }

    /** @brief Alias entry point forwarding to `execute`. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_transform(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }
};

static_assert(sizeof(SupercellMesocycloneAndTornadoVortexTransformLogic<>) == 64, "SupercellMesocycloneAndTornadoVortexTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<SupercellMesocycloneAndTornadoVortexTransformLogic<>>, "SupercellMesocycloneAndTornadoVortexTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

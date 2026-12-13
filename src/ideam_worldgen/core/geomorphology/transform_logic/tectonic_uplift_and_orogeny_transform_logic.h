#pragma once

/**
 * @file tectonic_uplift_and_orogeny_transform_logic.h
 * @brief `GEO_T1`: 64-byte cache-aligned `TransformLogic` kernel for `IdeamGeomorphology`.
 *
 * Evaluates plate-boundary convergent/divergent/transform stresses, updates crust thickness,
 * applies Airy isostatic compensation, and uplifts/subsides stratigraphic column bedrock elevation.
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
 * @brief 64-byte `TransformLogic` advancing tectonic uplift and isostasy on crustal/strata columns.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsTransformLogic`.
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) TectonicUpliftAndOrogenyTransformLogic {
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

    static constexpr std::string_view display_name = "Tectonic Uplift & Orogeny";
    static constexpr std::string_view ui_category  = "Geomorphology";

    uint32_t target_buffer_id            = INVALID_ID;
    uint32_t seed_profile_buffer_id      = INVALID_ID;
    uint32_t plate_catalog_buffer_id     = INVALID_ID;
    uint32_t lithology_catalog_buffer_id = INVALID_ID;
    uint32_t crust_cell_buffer_id        = INVALID_ID;
    uint32_t strata_column_buffer_id     = INVALID_ID;
    float    dt_millions_of_years        = 0.025f;
    float    orogenic_uplift_multiplier  = 1.0f;
    uint8_t  reserved_padding[32]        = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",            godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",      godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "plate_catalog_buffer_id",     godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "lithology_catalog_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "crust_cell_buffer_id",        godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "strata_column_buffer_id",     godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "dt_millions_of_years",        godot::Variant::FLOAT, 0.025);
        worldgen::detail::append_worldgen_ui_prop(props, "orogenic_uplift_multiplier",  godot::Variant::FLOAT, 1.0);
        return props;
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : strata_column_buffer_id;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))            target_buffer_id            = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))      seed_profile_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("plate_catalog_buffer_id"))     plate_catalog_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["plate_catalog_buffer_id"]));
        if (p_props.has("lithology_catalog_buffer_id")) lithology_catalog_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["lithology_catalog_buffer_id"]));
        if (p_props.has("crust_cell_buffer_id"))        crust_cell_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["crust_cell_buffer_id"]));
        if (p_props.has("strata_column_buffer_id"))     strata_column_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["strata_column_buffer_id"]));
        if (p_props.has("dt_millions_of_years"))        dt_millions_of_years        = static_cast<float>(static_cast<double>(p_props["dt_millions_of_years"]));
        if (p_props.has("orogenic_uplift_multiplier"))  orogenic_uplift_multiplier  = static_cast<float>(static_cast<double>(p_props["orogenic_uplift_multiplier"]));
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    /** @brief Executes tectonic uplift across bounded crust and stratigraphic column spans. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t seed_cap = 0, plate_cap = 0, cat_cap = 0, crust_cap = 0, strata_cap = 0;
        const auto *seed   = worldgen::detail::resolve_worldgen_buffer_ptr<const GeomorphologySeedProfilePOD>(p_ctx, seed_profile_buffer_id, seed_cap);
        const auto *plates = worldgen::detail::resolve_worldgen_buffer_ptr<const TectonicPlatePOD>(p_ctx, plate_catalog_buffer_id, plate_cap);
        const auto *cat    = worldgen::detail::resolve_worldgen_buffer_ptr<const LithologyArchetypePOD>(p_ctx, lithology_catalog_buffer_id, cat_cap);
        auto *crust        = worldgen::detail::resolve_worldgen_buffer_ptr<CrustalTectonicCellPOD>(p_ctx, crust_cell_buffer_id, crust_cap);
        auto *strata       = worldgen::detail::resolve_worldgen_buffer_ptr<StratigraphicColumnPOD>(p_ctx, strata_column_buffer_id, strata_cap);

        if (!seed || seed_cap == 0 || !crust || !strata) {
            return;
        }

        const size_t n     = std::min({static_cast<size_t>(seed->grid_width) * static_cast<size_t>(seed->grid_height), crust_cap, strata_cap});
        const size_t p_cnt = plates ? std::min<size_t>(static_cast<size_t>(seed->plate_count), plate_cap) : 0u;
        const size_t c_cnt = cat ? cat_cap : 0u;
        if (n == 0) {
            return;
        }

        GeomorphologyKernelMath::step_tectonic_uplift_and_isostasy(
            *seed,
            std::span<const TectonicPlatePOD>(plates, p_cnt),
            std::span<const LithologyArchetypePOD>(cat, c_cnt),
            dt_millions_of_years * orogenic_uplift_multiplier,
            std::span<CrustalTectonicCellPOD>(crust, n),
            std::span<StratigraphicColumnPOD>(strata, n)
        );
    }

    /** @brief Alias entry point forwarding to `execute`. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_transform(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }
};

static_assert(sizeof(TectonicUpliftAndOrogenyTransformLogic<>) == 64, "TectonicUpliftAndOrogenyTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<TectonicUpliftAndOrogenyTransformLogic<>>, "TectonicUpliftAndOrogenyTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

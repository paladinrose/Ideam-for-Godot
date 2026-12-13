#pragma once

/**
 * @file whittaker_niche_and_canopy_productivity_transform_logic.h
 * @brief `ECO_T1`: 64-byte cache-aligned `TransformLogic` kernel for `IdeamEcology`.
 *
 * Evaluates Whittaker temperature/moisture Gaussian niche fitness across all active
 * plant guilds, computes Beer-Lambert canopy light interception, updates logistic
 * canopy/understory/root biomass, and computes Penman-Monteith evapotranspiration
 * plus biogenic surface albedo and aerodynamic roughness z0.
 */

#include "core/ecology/ecology_core.h"
#include "core/ecology/ecology_dod_common.h"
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
 * @brief 64-byte `TransformLogic` evaluating Whittaker niche fitness, Beer-Lambert interception, and NPP.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsTransformLogic`.
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) WhittakerNicheAndCanopyProductivityTransformLogic {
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

    static constexpr std::string_view display_name = "Whittaker Niche & Canopy Productivity";
    static constexpr std::string_view ui_category  = "Ecology";

    uint32_t target_buffer_id          = INVALID_ID;
    uint32_t seed_profile_buffer_id    = INVALID_ID;
    uint32_t guild_catalog_buffer_id   = INVALID_ID;
    uint32_t ecological_cell_buffer_id = INVALID_ID;
    uint32_t biogeo_trophic_buffer_id  = INVALID_ID;
    float    dt_years                  = 0.25f;
    uint8_t  reserved_padding[40]      = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",          godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",    godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "guild_catalog_buffer_id",   godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "ecological_cell_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "biogeo_trophic_buffer_id",  godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "dt_years",                  godot::Variant::FLOAT, 0.25);
        return props;
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : ecological_cell_buffer_id;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))          target_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))    seed_profile_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("guild_catalog_buffer_id"))   guild_catalog_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["guild_catalog_buffer_id"]));
        if (p_props.has("ecological_cell_buffer_id")) ecological_cell_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["ecological_cell_buffer_id"]));
        if (p_props.has("biogeo_trophic_buffer_id"))  biogeo_trophic_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["biogeo_trophic_buffer_id"]));
        if (p_props.has("dt_years"))                  dt_years                  = static_cast<float>(static_cast<double>(p_props["dt_years"]));
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    /** @brief Executes Whittaker niche productivity across bounded ecological/biogeo spans. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t seed_cap = 0, cat_cap = 0, eco_cap = 0, bio_cap = 0;
        const auto *seed = worldgen::detail::resolve_worldgen_buffer_ptr<const EcologySeedProfilePOD>(p_ctx, seed_profile_buffer_id, seed_cap);
        const auto *cat  = worldgen::detail::resolve_worldgen_buffer_ptr<const FloraGuildArchetypePOD>(p_ctx, guild_catalog_buffer_id, cat_cap);
        auto *eco        = worldgen::detail::resolve_worldgen_buffer_ptr<EcologicalCellStatePOD>(p_ctx, ecological_cell_buffer_id, eco_cap);
        auto *bio        = worldgen::detail::resolve_worldgen_buffer_ptr<BiogeochemicalAndTrophicCellPOD>(p_ctx, biogeo_trophic_buffer_id, bio_cap);

        if (!seed || seed_cap == 0 || !eco || !bio) {
            return;
        }

        const size_t n     = std::min({static_cast<size_t>(seed->grid_width) * static_cast<size_t>(seed->grid_height), eco_cap, bio_cap});
        const size_t c_cnt = cat ? cat_cap : 0u;
        if (n == 0) {
            return;
        }

        EcologyKernelMath::step_whittaker_niche_and_canopy_npp(
            *seed,
            std::span<const FloraGuildArchetypePOD>(cat, c_cnt),
            dt_years,
            std::span<EcologicalCellStatePOD>(eco, n),
            std::span<BiogeochemicalAndTrophicCellPOD>(bio, n));
    }

    /** @brief Alias entry point forwarding to `execute`. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_transform(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }
};

static_assert(sizeof(WhittakerNicheAndCanopyProductivityTransformLogic<>) == 64, "WhittakerNicheAndCanopyProductivityTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<WhittakerNicheAndCanopyProductivityTransformLogic<>>, "WhittakerNicheAndCanopyProductivityTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

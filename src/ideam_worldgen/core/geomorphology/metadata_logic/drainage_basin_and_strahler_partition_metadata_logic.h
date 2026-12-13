#pragma once

/**
 * @file drainage_basin_and_strahler_partition_metadata_logic.h
 * @brief `GEO_M1`: 64-byte cache-aligned `MetadataLogic` kernel for `IdeamGeomorphology`.
 *
 * Computes D8 steepest-descent flow routing, flood-fills contiguous watershed drainage basins
 * (endorheic vs. exorheic), and assigns Strahler stream order (`1..8`) as LOD tiers alongside
 * `partition_ids` for watershed grouping.
 */

#include "core/geomorphology/geomorphology_core.h"
#include "core/geomorphology/geomorphology_dod_common.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief 64-byte `MetadataLogic` partitioning terrain cells by D8 drainage basin and Strahler stream order.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsMetadataLogic`.
 */
template <
    typename T = int32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) DrainageBasinAndStrahlerPartitionMetadataLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types = DataType::INT32 | DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Drainage Basin & Strahler Partition";
    static constexpr std::string_view ui_category  = "Geomorphology";

    uint32_t target_buffer_id          = INVALID_ID; ///< Optional primary target buffer ID (defaults to `hydrology_state_buffer_id`)
    uint32_t seed_profile_buffer_id    = INVALID_ID; ///< `SEED_PROFILE_POD` (`GeomorphologySeedProfilePOD`)
    uint32_t strata_column_buffer_id   = INVALID_ID; ///< `STRATIGRAPHIC_COLUMN_POD` (`StratigraphicColumnPOD`)
    uint32_t hydrology_state_buffer_id = INVALID_ID; ///< `HYDROLOGY_CELL_POD` (`HydrologyCellStatePOD`)
    float    thalweg_discharge_min_m3s = 0.85f;
    float    ridge_divide_slope_min    = 0.25f;
    uint8_t  write_to_partition_ids    = 1;
    uint8_t  write_to_lod_levels       = 1;
    uint8_t  reserved_padding[38]      = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",          godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",    godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "strata_column_buffer_id",   godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "hydrology_state_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "thalweg_discharge_min_m3s", godot::Variant::FLOAT, 0.85);
        worldgen::detail::append_worldgen_ui_prop(props, "ridge_divide_slope_min",    godot::Variant::FLOAT, 0.25);
        return props;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))          target_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))    seed_profile_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("strata_column_buffer_id"))   strata_column_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["strata_column_buffer_id"]));
        if (p_props.has("hydrology_state_buffer_id")) hydrology_state_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["hydrology_state_buffer_id"]));
        if (p_props.has("thalweg_discharge_min_m3s")) thalweg_discharge_min_m3s = static_cast<float>(static_cast<double>(p_props["thalweg_discharge_min_m3s"]));
        if (p_props.has("ridge_divide_slope_min"))    ridge_divide_slope_min    = static_cast<float>(static_cast<double>(p_props["ridge_divide_slope_min"]));
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : hydrology_state_buffer_id;
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_context) const noexcept {
        (void)p_view;
        (void)p_context;
    }

    /** @brief `MetadataTask` entry point updating D8 drainage basins and selection partition/LOD metadata. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context,
        T_ActiveView &p_view
    ) const noexcept {
        execute_metadata<T_ActiveView, T_ActiveStrategy>(p_view, r_selection, p_context);
    }

    /** @brief Executes D8 drainage routing and Strahler ordering over bounded stratigraphic/hydrology spans. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_metadata(
        T_ActiveView &p_view,
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context
    ) const noexcept {
        (void)p_view;
        size_t seed_cap = 0, strata_cap = 0, hydro_cap = 0;
        const auto *seed   = worldgen::detail::resolve_worldgen_buffer_ptr<const GeomorphologySeedProfilePOD>(p_context, seed_profile_buffer_id, seed_cap);
        const auto *strata = worldgen::detail::resolve_worldgen_buffer_ptr<const StratigraphicColumnPOD>(p_context, strata_column_buffer_id, strata_cap);
        auto *hydro        = worldgen::detail::resolve_worldgen_buffer_ptr<HydrologyCellStatePOD>(p_context, hydrology_state_buffer_id, hydro_cap);

        if (!seed || seed_cap == 0 || !strata || !hydro) {
            return;
        }

        const size_t n = static_cast<size_t>(seed->grid_width) * static_cast<size_t>(seed->grid_height);
        if (n == 0 || strata_cap < n || hydro_cap < n) {
            return;
        }

        GeomorphologyKernelMath::compute_d8_drainage_and_strahler(
            *seed,
            std::span<const StratigraphicColumnPOD>(strata, n),
            std::span<HydrologyCellStatePOD>(hydro, n)
        );

        const size_t sel_lim = static_cast<size_t>(std::max<int64_t>(0, r_selection.element_count));
        const size_t out_n   = std::min(n, sel_lim);
        for (size_t i = 0; i < out_n; ++i) {
            if (write_to_partition_ids && r_selection.partition_ids) {
                r_selection.partition_ids[i] = static_cast<int32_t>(hydro[i].drainage_basin_id);
            }
            if (write_to_lod_levels && r_selection.lod_levels) {
                r_selection.lod_levels[i] = hydro[i].strahler_order;
            }
        }
    }
};

static_assert(sizeof(DrainageBasinAndStrahlerPartitionMetadataLogic<>) == 64, "DrainageBasinAndStrahlerPartitionMetadataLogic must be 64 bytes!");
static_assert(IsMetadataLogic<DrainageBasinAndStrahlerPartitionMetadataLogic<>>, "DrainageBasinAndStrahlerPartitionMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core

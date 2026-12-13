#pragma once

/**
 * @file holdridge_life_zone_and_seral_partition_metadata_logic.h
 * @brief `ECO_M1`: 64-byte cache-aligned `MetadataLogic` kernel for `IdeamEcology`.
 *
 * Classifies every cell into canonical Holdridge Life-Zones (`partition_ids`)
 * and assigns seral succession stages (`0..6`) into `lod_levels`.
 */

#include "core/ecology/ecology_core.h"
#include "core/ecology/ecology_dod_common.h"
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
 * @brief 64-byte `MetadataLogic` partitioning biosphere cells by Holdridge life-zone and seral stage.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsMetadataLogic`.
 */
template <
    typename T = int32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) HoldridgeLifeZoneAndSeralPartitionMetadataLogic {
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

    static constexpr std::string_view display_name = "Holdridge Life-Zone & Seral Partition";
    static constexpr std::string_view ui_category  = "Ecology";

    uint32_t target_buffer_id          = INVALID_ID;
    uint32_t seed_profile_buffer_id    = INVALID_ID;
    uint32_t ecological_cell_buffer_id = INVALID_ID;
    uint32_t biogeo_trophic_buffer_id  = INVALID_ID;
    uint8_t  write_to_partition_ids    = 1;
    uint8_t  write_to_lod_levels       = 1;
    uint8_t  reserved_padding[46]      = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",          godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",    godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "ecological_cell_buffer_id", godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "biogeo_trophic_buffer_id",  godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        return props;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))          target_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))    seed_profile_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("ecological_cell_buffer_id")) ecological_cell_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["ecological_cell_buffer_id"]));
        if (p_props.has("biogeo_trophic_buffer_id"))  biogeo_trophic_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["biogeo_trophic_buffer_id"]));
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : ecological_cell_buffer_id;
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_context) const noexcept {
        (void)p_view;
        (void)p_context;
    }

    /** @brief `MetadataTask` entry point updating Holdridge zones and selection partition/LOD metadata. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context,
        T_ActiveView &p_view
    ) const noexcept {
        execute_metadata<T_ActiveView, T_ActiveStrategy>(p_view, r_selection, p_context);
    }

    /** @brief Executes Holdridge life-zone and seral stage partitioning over bounded spans. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_metadata(
        T_ActiveView &p_view,
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context
    ) const noexcept {
        (void)p_view;
        size_t seed_cap = 0, eco_cap = 0, bio_cap = 0;
        const auto *seed = worldgen::detail::resolve_worldgen_buffer_ptr<const EcologySeedProfilePOD>(p_context, seed_profile_buffer_id, seed_cap);
        auto *eco        = worldgen::detail::resolve_worldgen_buffer_ptr<EcologicalCellStatePOD>(p_context, ecological_cell_buffer_id, eco_cap);
        auto *bio        = worldgen::detail::resolve_worldgen_buffer_ptr<BiogeochemicalAndTrophicCellPOD>(p_context, biogeo_trophic_buffer_id, bio_cap);

        if (!seed || seed_cap == 0 || !eco || !bio) {
            return;
        }

        const size_t n = static_cast<size_t>(seed->grid_width) * static_cast<size_t>(seed->grid_height);
        if (n == 0 || eco_cap < n || bio_cap < n) {
            return;
        }

        EcologyKernelMath::compute_holdridge_and_seral_partition(
            *seed,
            std::span<EcologicalCellStatePOD>(eco, n),
            std::span<BiogeochemicalAndTrophicCellPOD>(bio, n));

        const size_t sel_lim = static_cast<size_t>(std::max<int64_t>(0, r_selection.element_count));
        const size_t out_n   = std::min(n, sel_lim);
        for (size_t i = 0; i < out_n; ++i) {
            if (write_to_partition_ids && r_selection.partition_ids) {
                r_selection.partition_ids[i] = static_cast<int32_t>(eco[i].life_zone);
            }
            if (write_to_lod_levels && r_selection.lod_levels) {
                r_selection.lod_levels[i] = static_cast<uint8_t>(eco[i].seral_stage);
            }
        }
    }
};

static_assert(sizeof(HoldridgeLifeZoneAndSeralPartitionMetadataLogic<>) == 64, "HoldridgeLifeZoneAndSeralPartitionMetadataLogic must be 64 bytes!");
static_assert(IsMetadataLogic<HoldridgeLifeZoneAndSeralPartitionMetadataLogic<>>, "HoldridgeLifeZoneAndSeralPartitionMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core

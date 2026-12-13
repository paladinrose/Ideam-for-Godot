#pragma once

/**
 * @file geomorphic_hazard_and_resource_vein_query_logic.h
 * @brief `GEO_Q1`: 64-byte cache-aligned `QueryLogic` kernel for `IdeamGeomorphology`.
 *
 * Evaluates slope instability / landslide hazard, karst sinkhole collapse risk,
 * flash-flood stream-power hazard, hydrothermal ore veins along tectonic boundaries,
 * placer heavy-mineral deposits at river confluences, and endorheic evaporite brines.
 */

#include "core/geomorphology/geomorphology_core.h"
#include "core/geomorphology/geomorphology_dod_common.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief 64-byte `QueryLogic` filtering cells exceeding natural hazard or mineral/brine grade thresholds.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned; satisfies `IsQueryLogic`.
 */
template <
    typename T = int32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) GeomorphicHazardAndResourceVeinQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types = DataType::INT32 | DataType::FLOAT32 | DataType::BYTE;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Geomorphic Hazard & Resource Vein Query";
    static constexpr std::string_view ui_category  = "Geomorphology";

    uint32_t target_buffer_id          = INVALID_ID;
    uint32_t seed_profile_buffer_id    = INVALID_ID;
    uint32_t crust_cell_buffer_id      = INVALID_ID;
    uint32_t strata_column_buffer_id   = INVALID_ID;
    uint32_t hydrology_state_buffer_id = INVALID_ID;
    uint32_t hazard_sample_buffer_id   = INVALID_ID;
    float    hazard_threshold          = 0.35f;
    float    ore_grade_threshold       = 0.40f;
    bool     negate_result             = false;
    uint8_t  reserved_padding[31]      = {0};

    /** @brief Returns serialized Godot UI property descriptors for TaskGraph authoring. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_ui_prop(props, "target_buffer_id",          godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "seed_profile_buffer_id",    godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "crust_cell_buffer_id",      godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "strata_column_buffer_id",   godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "hydrology_state_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "hazard_sample_buffer_id",   godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        worldgen::detail::append_worldgen_ui_prop(props, "hazard_threshold",          godot::Variant::FLOAT, 0.35);
        worldgen::detail::append_worldgen_ui_prop(props, "ore_grade_threshold",       godot::Variant::FLOAT, 0.40);
        worldgen::detail::append_worldgen_ui_prop(props, "negate_result",             godot::Variant::BOOL,  false);
        return props;
    }

    /** @brief Applies serialized TaskGraph node properties onto this logic POD. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))          target_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("seed_profile_buffer_id"))    seed_profile_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["seed_profile_buffer_id"]));
        if (p_props.has("crust_cell_buffer_id"))      crust_cell_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["crust_cell_buffer_id"]));
        if (p_props.has("strata_column_buffer_id"))   strata_column_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["strata_column_buffer_id"]));
        if (p_props.has("hydrology_state_buffer_id")) hydrology_state_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["hydrology_state_buffer_id"]));
        if (p_props.has("hazard_sample_buffer_id"))   hazard_sample_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["hazard_sample_buffer_id"]));
        if (p_props.has("hazard_threshold"))          hazard_threshold          = static_cast<float>(static_cast<double>(p_props["hazard_threshold"]));
        if (p_props.has("ore_grade_threshold"))       ore_grade_threshold       = static_cast<float>(static_cast<double>(p_props["ore_grade_threshold"]));
        if (p_props.has("negate_result"))             negate_result             = static_cast<bool>(p_props["negate_result"]);
    }

    /** @brief Returns the target buffer ID for `TaskGraphDOD` grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : hazard_sample_buffer_id;
    }

    /** @brief Configures optional secondary view state (no-op for direct buffer resolution). */
    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_context) const noexcept {
        (void)p_view;
        (void)p_context;
    }

    /** @brief Executes hazard/vein threshold evaluation over `r_selection`. */
    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context,
        const T_ActiveView &p_view
    ) const noexcept {
        const uint32_t tgt_id = get_target_buffer_id();
        const int64_t cap = std::max<int64_t>(0, r_selection.capacity);
        int64_t out_sparse = 0;

        for (int64_t i = 0; i < cap; ++i) {
            const bool match = evaluate_element<T_ActiveView, T_ActiveStrategy>(i, p_view, p_context);
            if constexpr (Op == QueryOp::ADD) {
                if (match) {
                    if (r_selection.mode == SelectionMode::DENSE && r_selection.data.bitset) {
                        r_selection.data.bitset[i >> 6] |= (1ULL << (i & 63));
                    } else if (r_selection.mode == SelectionMode::SPARSE && r_selection.data.indices && out_sparse < cap) {
                        r_selection.data.indices[out_sparse++] = i;
                    }
                    p_context.queue_selection_command(tgt_id, i);
                }
            } else {
                if (!match && r_selection.mode == SelectionMode::DENSE && r_selection.data.bitset) {
                    r_selection.data.bitset[i >> 6] &= ~(1ULL << (i & 63));
                } else if (match && r_selection.mode == SelectionMode::SPARSE && r_selection.data.indices && out_sparse < cap) {
                    r_selection.data.indices[out_sparse++] = i;
                }
            }
        }
        if (r_selection.mode == SelectionMode::SPARSE && r_selection.data.indices) {
            r_selection.element_count = out_sparse;
        }
    }

    /** @brief Tests whether cell `p_index` meets the hazard or mineral grade threshold. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    [[nodiscard]] inline bool evaluate_element(
        int64_t p_index,
        const T_ActiveView &p_view,
        const TaskContextPOD &p_context
    ) const noexcept {
        (void)p_view;
        size_t haz_cap = 0;
        const uint32_t buf_id = (hazard_sample_buffer_id != INVALID_ID) ? hazard_sample_buffer_id : target_buffer_id;
        const auto *samples = worldgen::detail::resolve_worldgen_buffer_ptr<const GeomorphicHazardSamplePOD>(p_context, buf_id, haz_cap);
        if (!samples || p_index < 0 || static_cast<size_t>(p_index) >= haz_cap) {
            return !negate_result;
        }
        const auto &s = samples[p_index];
        const float max_haz = std::max({s.landslide_hazard_probability, s.karst_sinkhole_hazard, s.flash_flood_hazard});
        const float max_ore = std::max({s.hydrothermal_ore_grade, s.placer_alluvial_grade, s.evaporite_brine_grade});
        const bool match = (max_haz >= hazard_threshold) || (max_ore >= ore_grade_threshold);
        return negate_result ? !match : match;
    }
};

static_assert(sizeof(GeomorphicHazardAndResourceVeinQueryLogic<>) == 64, "GeomorphicHazardAndResourceVeinQueryLogic must be 64 bytes!");
static_assert(IsQueryLogic<GeomorphicHazardAndResourceVeinQueryLogic<>>, "GeomorphicHazardAndResourceVeinQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

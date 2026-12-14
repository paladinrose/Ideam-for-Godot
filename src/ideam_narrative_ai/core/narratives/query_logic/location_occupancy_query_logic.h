#pragma once

/**
 * @file location_occupancy_query_logic.h
 * @brief IdeamNarratives Query Task (`N13`): Spatial & ownership occupancy selection filtering.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/bridge_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/narreme_symbolic_similarity_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_LOCATION_OCCUPANCY_QUERY_ENUMS_DEFINED
#define IDEAM_NARRATIVES_LOCATION_OCCUPANCY_QUERY_ENUMS_DEFINED

/** @brief Spatial occupancy query modes for `LocationOccupancyQueryLogic` (N13). */
enum LocationOccupancyQueryMode : uint8_t {
    LOC_OCCUPANCY_AT_TARGET_LOCATION      = 0,
    LOC_OCCUPANCY_IN_SELECTED_LOCATIONS   = 1,
    LOC_OCCUPANCY_OWNED_BY_TARGET_CHAR    = 2,
    LOC_OCCUPANCY_CO_LOCATED_WITH_NARREME = 3,
    LOC_OCCUPANCY_UNPLACED_NARREMES       = 4
};

#endif // IDEAM_NARRATIVES_LOCATION_OCCUPANCY_QUERY_ENUMS_DEFINED

/**
 * @brief Selects or culls Characters and Props present at target/selected Locations or within K hops.
 */
template <typename T = int32_t>
struct alignas(64) LocationOccupancyQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = BridgeView<T, T, 1, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::NONE;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::INT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Location Occupancy";
    static constexpr std::string_view ui_category  = "Spatial";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id                 = INVALID_ID;
    uint32_t current_location_id_buffer_id    = INVALID_ID;
    uint32_t owner_character_id_buffer_id     = INVALID_ID;
    uint32_t narreme_type_buffer_id           = INVALID_ID;
    uint32_t location_selection_buffer_id     = INVALID_ID;
    uint32_t location_csr_offsets_buffer_id   = INVALID_ID;
    uint32_t location_csr_neighbors_buffer_id = INVALID_ID;
    uint32_t location_parent_id_buffer_id     = INVALID_ID;
    uint32_t target_location_id               = INVALID_ID;
    uint32_t target_character_or_ref_id       = INVALID_ID;

    uint8_t occupancy_mode                    = LOC_OCCUPANCY_AT_TARGET_LOCATION;
    uint8_t allowed_narreme_type_mask         = (1u << NARREME_TYPE_CHARACTER) | (1u << NARREME_TYPE_PROP);
    uint8_t max_location_hops                 = 0u;
    bool include_carried_inventory_props      = true;
    bool exclude_reference_self               = false;
    bool negate_result                        = false;
    uint8_t reserved_padding[18]              = {0};

    template <typename T_View>
    inline void configure_view(T_View &p_view, const TaskContextPOD &p_context, const GrantPartPOD *p_part) const noexcept {
        (void)p_part;
        if constexpr (requires { p_view.bind_secondary(p_part); }) {
            const uint32_t sec_id = (location_selection_buffer_id != INVALID_ID)
                ? location_selection_buffer_id
                : ((owner_character_id_buffer_id != INVALID_ID) ? owner_character_id_buffer_id : get_target_buffer_id());
            if (const GrantPartPOD *sec_part = p_context.get_grant_part(sec_id)) {
                p_view.bind_secondary(sec_part);
            }
        }
    }

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "target_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "current_location_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "owner_character_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "narreme_type_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_selection_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_csr_offsets_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_csr_neighbors_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_parent_id_buffer_id");
        narratives::detail::add_basic_ui_prop(
            props, "occupancy_mode", godot::Variant::INT, LOC_OCCUPANCY_AT_TARGET_LOCATION, godot::PROPERTY_HINT_ENUM,
            "At Target Location:0,In Selected Locations:1,Owned By Target Character:2,Co-Located With Narreme:3,Unplaced Narremes:4"
        );
        narratives::detail::add_basic_ui_prop(props, "target_location_id", godot::Variant::INT);
        narratives::detail::add_basic_ui_prop(props, "target_character_or_ref_id", godot::Variant::INT);
        narratives::detail::add_basic_ui_prop(props, "allowed_narreme_type_mask", godot::Variant::INT, 3, godot::PROPERTY_HINT_FLAGS, "Character,Prop,Location,Incident,Plot,Narrative");
        narratives::detail::add_basic_ui_prop(props, "max_location_hops", godot::Variant::INT, 0, godot::PROPERTY_HINT_RANGE, "0,8,1");
        narratives::detail::add_basic_ui_prop(props, "include_carried_inventory_props", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "exclude_reference_self", godot::Variant::BOOL, false);
        narratives::detail::add_basic_ui_prop(props, "negate_result", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (target_buffer_id != INVALID_ID)              return target_buffer_id;
        if (current_location_id_buffer_id != INVALID_ID) return current_location_id_buffer_id;
        return owner_character_id_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))                 target_buffer_id                 = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("current_location_id_buffer_id"))    current_location_id_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["current_location_id_buffer_id"]));
        if (p_props.has("owner_character_id_buffer_id"))     owner_character_id_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["owner_character_id_buffer_id"]));
        if (p_props.has("narreme_type_buffer_id"))           narreme_type_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["narreme_type_buffer_id"]));
        if (p_props.has("location_selection_buffer_id"))     location_selection_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_selection_buffer_id"]));
        if (p_props.has("location_csr_offsets_buffer_id"))   location_csr_offsets_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_csr_offsets_buffer_id"]));
        if (p_props.has("location_csr_neighbors_buffer_id")) location_csr_neighbors_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_csr_neighbors_buffer_id"]));
        if (p_props.has("location_parent_id_buffer_id"))     location_parent_id_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_parent_id_buffer_id"]));
        if (p_props.has("target_location_id"))               target_location_id               = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_location_id"]));
        if (p_props.has("target_character_or_ref_id"))       target_character_or_ref_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_character_or_ref_id"]));
        if (p_props.has("occupancy_mode"))                   occupancy_mode                   = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["occupancy_mode"]), 0, 4));
        if (p_props.has("allowed_narreme_type_mask"))        allowed_narreme_type_mask        = static_cast<uint8_t>(static_cast<int64_t>(p_props["allowed_narreme_type_mask"]) & 0x3F);
        if (p_props.has("max_location_hops"))                max_location_hops                = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["max_location_hops"]), 0, 8));
        if (p_props.has("include_carried_inventory_props"))  include_carried_inventory_props  = static_cast<bool>(p_props["include_carried_inventory_props"]);
        if (p_props.has("exclude_reference_self"))           exclude_reference_self           = static_cast<bool>(p_props["exclude_reference_self"]);
        if (p_props.has("negate_result"))                    negate_result                    = static_cast<bool>(p_props["negate_result"]);
    }

    template <QueryOp Op, typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context,
        const T_View &p_view
    ) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, int32_t>) {
            const uint32_t tgt_id = get_target_buffer_id();
            const uint32_t loc_id = (current_location_id_buffer_id != INVALID_ID) ? current_location_id_buffer_id : tgt_id;

            const GrantPartPOD *loc_part  = (loc_id != INVALID_ID)                           ? p_context.get_grant_part(loc_id)                           : nullptr;
            const GrantPartPOD *own_part  = (owner_character_id_buffer_id != INVALID_ID)     ? p_context.get_grant_part(owner_character_id_buffer_id)     : nullptr;
            const GrantPartPOD *typ_part  = (narreme_type_buffer_id != INVALID_ID)           ? p_context.get_grant_part(narreme_type_buffer_id)           : nullptr;
            const GrantPartPOD *lsel_part = (location_selection_buffer_id != INVALID_ID)     ? p_context.get_grant_part(location_selection_buffer_id)     : nullptr;
            const GrantPartPOD *coff_part = (location_csr_offsets_buffer_id != INVALID_ID)   ? p_context.get_grant_part(location_csr_offsets_buffer_id)   : nullptr;
            const GrantPartPOD *cnb_part  = (location_csr_neighbors_buffer_id != INVALID_ID) ? p_context.get_grant_part(location_csr_neighbors_buffer_id) : nullptr;
            const GrantPartPOD *lpar_part = (location_parent_id_buffer_id != INVALID_ID)     ? p_context.get_grant_part(location_parent_id_buffer_id)     : nullptr;

            const uint32_t *__restrict loc_ids = (loc_part && loc_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(loc_part->raw_base_ptr)
                : nullptr;
            const int64_t loc_cap = loc_ids ? static_cast<int64_t>(loc_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint32_t *__restrict owner_ids = (own_part && own_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(own_part->raw_base_ptr)
                : nullptr;
            const int64_t own_cap = owner_ids ? static_cast<int64_t>(own_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint8_t *__restrict typ_raw = (typ_part && typ_part->raw_base_ptr) ? typ_part->raw_base_ptr : nullptr;
            const uint32_t typ_stride         = typ_part ? typ_part->element_stride : 0u;
            const int64_t typ_cap             = (typ_part && typ_stride > 0u) ? static_cast<int64_t>(typ_part->capacity_bytes / typ_stride) : 0;

            const MemoryBufferSelectionPOD *loc_sel = (location_selection_buffer_id != INVALID_ID)
                ? p_context.get_selection(location_selection_buffer_id)
                : (lsel_part ? &lsel_part->selection : nullptr);

            const uint32_t *__restrict csr_offsets = (coff_part && coff_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(coff_part->raw_base_ptr)
                : nullptr;
            const int64_t coff_cap = csr_offsets ? static_cast<int64_t>(coff_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint32_t *__restrict csr_neighbors = (cnb_part && cnb_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(cnb_part->raw_base_ptr)
                : nullptr;
            const int64_t cnb_cap = csr_neighbors ? static_cast<int64_t>(cnb_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint32_t *__restrict loc_parents = (lpar_part && lpar_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(lpar_part->raw_base_ptr)
                : nullptr;
            const int64_t lpar_cap = loc_parents ? static_cast<int64_t>(lpar_part->capacity_bytes / sizeof(uint32_t)) : 0;

            auto resolve_effective_location = [&](int64_t idx) noexcept -> uint32_t {
                uint32_t lid = (loc_ids && idx >= 0 && idx < loc_cap) ? loc_ids[idx] : INVALID_ID;
                if (include_carried_inventory_props && owner_ids && idx >= 0 && idx < own_cap) {
                    const uint32_t owner_id = owner_ids[idx];
                    if (owner_id != INVALID_ID && loc_ids && static_cast<int64_t>(owner_id) < loc_cap) {
                        const uint32_t owner_loc = loc_ids[owner_id];
                        if (owner_loc != INVALID_ID) lid = owner_loc;
                    }
                }
                return lid;
            };

            auto is_location_in_selection = [&](uint32_t lid) noexcept -> bool {
                if (!loc_sel || lid == INVALID_ID) return false;
                const int64_t lidx = static_cast<int64_t>(lid);
                if (lidx < 0 || lidx >= loc_sel->capacity) return false;
                if (loc_sel->mode == SelectionMode::DENSE && loc_sel->data.bitset) {
                    return (loc_sel->data.bitset[lidx >> 6] & (1ULL << (lidx & 63))) != 0ULL;
                }
                if (loc_sel->mode == SelectionMode::SPARSE && loc_sel->data.indices) {
                    for (int64_t i = 0; i < loc_sel->element_count; ++i) {
                        if (loc_sel->data.indices[i] == lidx) return true;
                    }
                    return false;
                }
                if (loc_sel->mode == SelectionMode::RANGE) {
                    return lidx >= loc_sel->start_index && lidx < (loc_sel->start_index + loc_sel->element_count);
                }
                return false;
            };

            auto matches_location_within_hops = [&](uint32_t candidate_loc, uint32_t goal_loc) noexcept -> bool {
                if (candidate_loc == INVALID_ID || goal_loc == INVALID_ID) return false;
                if (candidate_loc == goal_loc) return true;
                if (max_location_hops == 0u) return false;

                if (loc_parents) {
                    uint32_t cur = candidate_loc;
                    for (uint8_t h = 0u; h < max_location_hops && cur != INVALID_ID; ++h) {
                        const int64_t cidx = static_cast<int64_t>(cur);
                        if (cidx < 0 || cidx >= lpar_cap) break;
                        const uint32_t par = loc_parents[cidx];
                        if (par == goal_loc) return true;
                        if (par == cur) break;
                        cur = par;
                    }
                }

                if (csr_offsets && csr_neighbors) {
                    uint32_t queue_nodes[32];
                    uint8_t queue_depths[32];
                    int32_t q_head = 0;
                    int32_t q_tail = 0;

                    queue_nodes[q_tail]  = goal_loc;
                    queue_depths[q_tail] = 0u;
                    ++q_tail;

                    while (q_head < q_tail) {
                        const uint32_t u  = queue_nodes[q_head];
                        const uint8_t dep = queue_depths[q_head];
                        ++q_head;

                        if (dep >= max_location_hops) continue;
                        const int64_t uidx = static_cast<int64_t>(u);
                        if (uidx < 0 || (uidx + 1) >= coff_cap) continue;

                        const uint32_t start_e = csr_offsets[uidx];
                        const uint32_t end_e   = std::min<uint32_t>(csr_offsets[uidx + 1], static_cast<uint32_t>(cnb_cap));
                        for (uint32_t e = start_e; e < end_e; ++e) {
                            const uint32_t nb = csr_neighbors[e];
                            if (nb == candidate_loc) return true;
                            if (q_tail < 32) {
                                bool seen = false;
                                for (int32_t k = 0; k < q_tail; ++k) {
                                    if (queue_nodes[k] == nb) { seen = true; break; }
                                }
                                if (!seen) {
                                    queue_nodes[q_tail]  = nb;
                                    queue_depths[q_tail] = static_cast<uint8_t>(dep + 1u);
                                    ++q_tail;
                                }
                            }
                        }
                    }
                }

                return false;
            };

            const uint32_t ref_location_id = (occupancy_mode == LOC_OCCUPANCY_CO_LOCATED_WITH_NARREME && target_character_or_ref_id != INVALID_ID)
                ? resolve_effective_location(static_cast<int64_t>(target_character_or_ref_id))
                : target_location_id;

            auto eval_row = [&](int64_t idx) noexcept -> bool {
                if (typ_raw && idx >= 0 && idx < typ_cap && allowed_narreme_type_mask != 0u) {
                    const uint8_t ntype = (typ_stride == sizeof(uint32_t))
                        ? static_cast<uint8_t>(reinterpret_cast<const uint32_t *>(typ_raw)[idx])
                        : typ_raw[idx];
                    if (ntype < 6u && ((allowed_narreme_type_mask & (1u << ntype)) == 0u)) {
                        return negate_result ? true : false;
                    }
                }

                bool match = false;
                switch (static_cast<LocationOccupancyQueryMode>(occupancy_mode)) {
                    case LOC_OCCUPANCY_AT_TARGET_LOCATION: {
                        const uint32_t eff_loc = resolve_effective_location(idx);
                        match = matches_location_within_hops(eff_loc, target_location_id);
                        break;
                    }
                    case LOC_OCCUPANCY_IN_SELECTED_LOCATIONS: {
                        const uint32_t eff_loc = resolve_effective_location(idx);
                        match = is_location_in_selection(eff_loc);
                        break;
                    }
                    case LOC_OCCUPANCY_OWNED_BY_TARGET_CHAR: {
                        if (owner_ids && idx >= 0 && idx < own_cap && target_character_or_ref_id != INVALID_ID) {
                            match = (owner_ids[idx] == target_character_or_ref_id);
                        }
                        break;
                    }
                    case LOC_OCCUPANCY_CO_LOCATED_WITH_NARREME: {
                        if (exclude_reference_self && static_cast<uint32_t>(idx) == target_character_or_ref_id) {
                            match = false;
                        } else {
                            const uint32_t eff_loc = resolve_effective_location(idx);
                            match = matches_location_within_hops(eff_loc, ref_location_id);
                        }
                        break;
                    }
                    case LOC_OCCUPANCY_UNPLACED_NARREMES: {
                        const uint32_t dir_loc = (loc_ids && idx >= 0 && idx < loc_cap) ? loc_ids[idx] : INVALID_ID;
                        const uint32_t dir_own = (owner_ids && idx >= 0 && idx < own_cap) ? owner_ids[idx] : INVALID_ID;
                        match = (dir_loc == INVALID_ID) && (dir_own == INVALID_ID);
                        break;
                    }
                    default:
                        break;
                }

                return negate_result ? !match : match;
            };

            narratives::detail::apply_query_op<Op>(r_selection, p_context, tgt_id, eval_row);
        }
    }
};

static_assert(sizeof(LocationOccupancyQueryLogic<>) == 64, "LocationOccupancyQueryLogic must be exactly 64 bytes!");

} // namespace ideam::core

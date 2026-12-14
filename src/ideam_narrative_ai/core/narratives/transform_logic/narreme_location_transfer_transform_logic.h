#pragma once

/**
 * @file narreme_location_transfer_transform_logic.h
 * @brief IdeamNarratives Transform Task (`N10`): Batched spatial location & prop possession transfers.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/narreme_symbolic_similarity_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_SPATIAL_TRANSFER_POD_DEFINED
#define IDEAM_NARRATIVES_SPATIAL_TRANSFER_POD_DEFINED

/** @brief Spatial/possession transfer operations supported by `NarremeLocationTransferTransformLogic` (N10). */
enum NarremeSpatialTransferOp : uint8_t {
    SPATIAL_OP_ENTER_LOCATION = 0,
    SPATIAL_OP_LEAVE_LOCATION = 1,
    SPATIAL_OP_PROP_TAKEN_BY  = 2,
    SPATIAL_OP_PROP_RELEASED  = 3,
    SPATIAL_OP_PROP_LOST      = 4,
    SPATIAL_OP_PROP_FOUND_BY  = 5
};

/** @brief Transition bitflags driving N11 spatial & possession signal emission. */
enum NarremeSpatialTransitionFlags : uint8_t {
    SPATIAL_TRANSITION_NONE             = 0u,
    SPATIAL_TRANSITION_LOCATION_ENTERED = 1u << 0,
    SPATIAL_TRANSITION_LOCATION_EXITED  = 1u << 1,
    SPATIAL_TRANSITION_PROP_TAKEN       = 1u << 2,
    SPATIAL_TRANSITION_PROP_RELEASED    = 1u << 3,
    SPATIAL_TRANSITION_PROP_LOST        = 1u << 4,
    SPATIAL_TRANSITION_PROP_FOUND       = 1u << 5
};

/** @brief 16-byte queued command record for batched location/possession transfers. */
struct alignas(16) NarremeSpatialTransferCommandPOD {
    uint32_t narreme_id  = INVALID_ID;
    uint32_t target_id   = INVALID_ID;
    uint8_t transfer_op  = SPATIAL_OP_ENTER_LOCATION;
    uint8_t narreme_type = NARREME_TYPE_CHARACTER;
    uint16_t flags       = 0u;
    uint32_t previous_id = INVALID_ID;
};

static_assert(sizeof(NarremeSpatialTransferCommandPOD) == 16, "NarremeSpatialTransferCommandPOD must be 16 bytes!");
static_assert(std::is_trivially_copyable_v<NarremeSpatialTransferCommandPOD>, "NarremeSpatialTransferCommandPOD must be trivially copyable!");

#endif // IDEAM_NARRATIVES_SPATIAL_TRANSFER_POD_DEFINED

/**
 * @brief Processes batched location and possession transfers across Characters, Props, and Locations.
 */
template <typename T = int32_t>
struct alignas(64) NarremeLocationTransferTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::INT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Narreme Location Transfer";
    static constexpr std::string_view ui_category  = "Spatial";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t location_id_buffer_id              = INVALID_ID;
    uint32_t possessor_id_buffer_id             = INVALID_ID;
    uint32_t pending_location_id_buffer_id      = INVALID_ID;
    uint32_t pending_possessor_id_buffer_id     = INVALID_ID;
    uint32_t previous_location_id_buffer_id     = INVALID_ID;
    uint32_t previous_possessor_id_buffer_id    = INVALID_ID;
    uint32_t narreme_type_buffer_id             = INVALID_ID;
    uint32_t spatial_transition_flags_buffer_id = INVALID_ID;
    uint32_t location_char_count_buffer_id      = INVALID_ID;
    uint32_t location_prop_count_buffer_id      = INVALID_ID;
    uint32_t transfer_command_ring_buffer_id    = INVALID_ID;
    uint32_t ring_cursor_buffer_id              = INVALID_ID;

    uint8_t default_transfer_op                 = SPATIAL_OP_ENTER_LOCATION;
    bool sync_possessed_prop_locations          = true;
    bool update_location_occupancy_counts       = true;
    bool clear_pending_after_apply              = true;
    bool wake_affected_narremes                 = true;
    uint8_t reserved_padding[11]                = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "location_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "possessor_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "pending_location_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "pending_possessor_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "previous_location_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "previous_possessor_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "narreme_type_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "spatial_transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_char_count_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_prop_count_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "transfer_command_ring_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "ring_cursor_buffer_id");
        narratives::detail::add_basic_ui_prop(
            props, "default_transfer_op", godot::Variant::INT, SPATIAL_OP_ENTER_LOCATION, godot::PROPERTY_HINT_ENUM,
            "Enter Location:0,Leave Location:1,Prop Taken By:2,Prop Released:3,Prop Become Lost:4,Prop Found By:5"
        );
        narratives::detail::add_basic_ui_prop(props, "sync_possessed_prop_locations", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "update_location_occupancy_counts", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "clear_pending_after_apply", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "wake_affected_narremes", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (location_id_buffer_id != INVALID_ID)  return location_id_buffer_id;
        if (possessor_id_buffer_id != INVALID_ID) return possessor_id_buffer_id;
        return transfer_command_ring_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("location_id_buffer_id")) {
            location_id_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_id_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && location_id_buffer_id == INVALID_ID) {
            location_id_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("possessor_id_buffer_id"))             possessor_id_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["possessor_id_buffer_id"]));
        if (p_props.has("pending_location_id_buffer_id"))      pending_location_id_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["pending_location_id_buffer_id"]));
        if (p_props.has("pending_possessor_id_buffer_id"))     pending_possessor_id_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["pending_possessor_id_buffer_id"]));
        if (p_props.has("previous_location_id_buffer_id"))     previous_location_id_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["previous_location_id_buffer_id"]));
        if (p_props.has("previous_possessor_id_buffer_id"))    previous_possessor_id_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["previous_possessor_id_buffer_id"]));
        if (p_props.has("narreme_type_buffer_id"))             narreme_type_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["narreme_type_buffer_id"]));
        if (p_props.has("spatial_transition_flags_buffer_id")) spatial_transition_flags_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["spatial_transition_flags_buffer_id"]));
        if (p_props.has("location_char_count_buffer_id"))      location_char_count_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_char_count_buffer_id"]));
        if (p_props.has("location_prop_count_buffer_id"))      location_prop_count_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_prop_count_buffer_id"]));
        if (p_props.has("transfer_command_ring_buffer_id"))    transfer_command_ring_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["transfer_command_ring_buffer_id"]));
        if (p_props.has("ring_cursor_buffer_id"))              ring_cursor_buffer_id              = static_cast<uint32_t>(static_cast<int64_t>(p_props["ring_cursor_buffer_id"]));
        if (p_props.has("default_transfer_op"))                default_transfer_op                = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["default_transfer_op"]), 0, 5));
        if (p_props.has("sync_possessed_prop_locations"))      sync_possessed_prop_locations      = static_cast<bool>(p_props["sync_possessed_prop_locations"]);
        if (p_props.has("update_location_occupancy_counts"))   update_location_occupancy_counts   = static_cast<bool>(p_props["update_location_occupancy_counts"]);
        if (p_props.has("clear_pending_after_apply"))          clear_pending_after_apply          = static_cast<bool>(p_props["clear_pending_after_apply"]);
        if (p_props.has("wake_affected_narremes"))             wake_affected_narremes             = static_cast<bool>(p_props["wake_affected_narremes"]);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, int32_t>) {
            const GrantPartPOD *loc_part   = (location_id_buffer_id != INVALID_ID)              ? p_context.get_grant_part(location_id_buffer_id)              : nullptr;
            const GrantPartPOD *pos_part   = (possessor_id_buffer_id != INVALID_ID)             ? p_context.get_grant_part(possessor_id_buffer_id)             : nullptr;
            const GrantPartPOD *ploc_part  = (pending_location_id_buffer_id != INVALID_ID)      ? p_context.get_grant_part(pending_location_id_buffer_id)      : nullptr;
            const GrantPartPOD *ppos_part  = (pending_possessor_id_buffer_id != INVALID_ID)     ? p_context.get_grant_part(pending_possessor_id_buffer_id)     : nullptr;
            const GrantPartPOD *pvloc_part = (previous_location_id_buffer_id != INVALID_ID)     ? p_context.get_grant_part(previous_location_id_buffer_id)     : nullptr;
            const GrantPartPOD *pvpos_part = (previous_possessor_id_buffer_id != INVALID_ID)    ? p_context.get_grant_part(previous_possessor_id_buffer_id)    : nullptr;
            const GrantPartPOD *ntyp_part  = (narreme_type_buffer_id != INVALID_ID)             ? p_context.get_grant_part(narreme_type_buffer_id)             : nullptr;
            const GrantPartPOD *trn_part   = (spatial_transition_flags_buffer_id != INVALID_ID) ? p_context.get_grant_part(spatial_transition_flags_buffer_id) : nullptr;
            const GrantPartPOD *lcc_part   = (location_char_count_buffer_id != INVALID_ID)      ? p_context.get_grant_part(location_char_count_buffer_id)      : nullptr;
            const GrantPartPOD *lpc_part   = (location_prop_count_buffer_id != INVALID_ID)      ? p_context.get_grant_part(location_prop_count_buffer_id)      : nullptr;
            const GrantPartPOD *rng_part   = (transfer_command_ring_buffer_id != INVALID_ID)    ? p_context.get_grant_part(transfer_command_ring_buffer_id)    : nullptr;
            const GrantPartPOD *rcur_part  = (ring_cursor_buffer_id != INVALID_ID)              ? p_context.get_grant_part(ring_cursor_buffer_id)              : nullptr;

            const GrantPartPOD *primary_part = loc_part ? loc_part : pos_part;
            if (!primary_part || !primary_part->raw_base_ptr) return;

            uint32_t *__restrict loc_ids        = (loc_part && loc_part->raw_base_ptr)     ? reinterpret_cast<uint32_t *>(loc_part->raw_base_ptr)   : nullptr;
            uint32_t *__restrict pos_ids        = (pos_part && pos_part->raw_base_ptr)     ? reinterpret_cast<uint32_t *>(pos_part->raw_base_ptr)   : nullptr;
            uint32_t *__restrict pend_locs      = (ploc_part && ploc_part->raw_base_ptr)   ? reinterpret_cast<uint32_t *>(ploc_part->raw_base_ptr)  : nullptr;
            uint32_t *__restrict pend_poss      = (ppos_part && ppos_part->raw_base_ptr)   ? reinterpret_cast<uint32_t *>(ppos_part->raw_base_ptr)  : nullptr;
            uint32_t *__restrict prev_locs      = (pvloc_part && pvloc_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(pvloc_part->raw_base_ptr) : nullptr;
            uint32_t *__restrict prev_poss      = (pvpos_part && pvpos_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(pvpos_part->raw_base_ptr) : nullptr;
            int32_t *__restrict loc_char_counts = (lcc_part && lcc_part->raw_base_ptr)     ? reinterpret_cast<int32_t *>(lcc_part->raw_base_ptr)    : nullptr;
            int32_t *__restrict loc_prop_counts = (lpc_part && lpc_part->raw_base_ptr)     ? reinterpret_cast<int32_t *>(lpc_part->raw_base_ptr)    : nullptr;

            const uint8_t *__restrict ntyp_raw = (ntyp_part && ntyp_part->raw_base_ptr) ? ntyp_part->raw_base_ptr : nullptr;
            const uint32_t ntyp_stride         = ntyp_part ? ntyp_part->element_stride : 0;
            const int64_t ntyp_cap             = (ntyp_raw && ntyp_stride > 0) ? static_cast<int64_t>(ntyp_part->capacity_bytes / ntyp_stride) : 0;

            uint8_t *__restrict trn_raw        = (trn_part && trn_part->raw_base_ptr) ? trn_part->raw_base_ptr : nullptr;
            const uint32_t trn_stride          = trn_part ? trn_part->element_stride : 0;
            const int64_t trn_cap              = (trn_raw && trn_stride > 0) ? static_cast<int64_t>(trn_part->capacity_bytes / trn_stride) : 0;

            const int64_t loc_cap   = loc_ids         ? static_cast<int64_t>(loc_part->capacity_bytes / sizeof(uint32_t))   : 0;
            const int64_t pos_cap   = pos_ids         ? static_cast<int64_t>(pos_part->capacity_bytes / sizeof(uint32_t))   : 0;
            const int64_t ploc_cap  = pend_locs       ? static_cast<int64_t>(ploc_part->capacity_bytes / sizeof(uint32_t))  : 0;
            const int64_t ppos_cap  = pend_poss       ? static_cast<int64_t>(ppos_part->capacity_bytes / sizeof(uint32_t))  : 0;
            const int64_t pvloc_cap = prev_locs       ? static_cast<int64_t>(pvloc_part->capacity_bytes / sizeof(uint32_t)) : 0;
            const int64_t pvpos_cap = prev_poss       ? static_cast<int64_t>(pvpos_part->capacity_bytes / sizeof(uint32_t)) : 0;
            const int64_t lcc_cap   = loc_char_counts ? static_cast<int64_t>(lcc_part->capacity_bytes / sizeof(int32_t))    : 0;
            const int64_t lpc_cap   = loc_prop_counts ? static_cast<int64_t>(lpc_part->capacity_bytes / sizeof(int32_t))    : 0;

            auto read_type = [&](int64_t idx, uint8_t fallback) noexcept -> uint8_t {
                if (!ntyp_raw || idx < 0 || idx >= ntyp_cap) return fallback;
                if (ntyp_stride == sizeof(int32_t)) return static_cast<uint8_t>(reinterpret_cast<const int32_t *>(ntyp_raw)[idx]);
                return ntyp_raw[idx];
            };

            auto add_transition_flag = [&](int64_t idx, uint8_t fbits) noexcept {
                if (!trn_raw || idx < 0 || idx >= trn_cap) return;
                if (trn_stride == sizeof(uint32_t)) reinterpret_cast<uint32_t *>(trn_raw)[idx] |= static_cast<uint32_t>(fbits);
                else                                trn_raw[idx] |= fbits;
            };

            auto adjust_occupancy = [&](uint32_t location_id, uint8_t ntype, int32_t delta) noexcept {
                if (!update_location_occupancy_counts || location_id == INVALID_ID) return;
                const int64_t lidx = static_cast<int64_t>(location_id);
                if (ntype == NARREME_TYPE_CHARACTER && loc_char_counts && lidx >= 0 && lidx < lcc_cap) {
                    loc_char_counts[lidx] = std::max<int32_t>(0, loc_char_counts[lidx] + delta);
                } else if (ntype == NARREME_TYPE_PROP && loc_prop_counts && lidx >= 0 && lidx < lpc_cap) {
                    loc_prop_counts[lidx] = std::max<int32_t>(0, loc_prop_counts[lidx] + delta);
                }
            };

            auto apply_transfer = [&](int64_t idx, uint32_t target_id, uint8_t op, uint8_t fallback_type) noexcept {
                const uint8_t ntype = read_type(idx, fallback_type);
                bool changed        = false;

                switch (op) {
                    case SPATIAL_OP_ENTER_LOCATION: {
                        if (!loc_ids || idx < 0 || idx >= loc_cap) break;
                        const uint32_t old_loc = loc_ids[idx];
                        if (old_loc == target_id) break;
                        if (prev_locs && idx < pvloc_cap) prev_locs[idx] = old_loc;

                        uint8_t flags = SPATIAL_TRANSITION_NONE;
                        if (old_loc != INVALID_ID) {
                            adjust_occupancy(old_loc, ntype, -1);
                            flags |= SPATIAL_TRANSITION_LOCATION_EXITED;
                        }
                        loc_ids[idx] = target_id;
                        if (target_id != INVALID_ID) {
                            adjust_occupancy(target_id, ntype, +1);
                            flags |= SPATIAL_TRANSITION_LOCATION_ENTERED;
                        }
                        add_transition_flag(idx, flags);
                        changed = true;
                        break;
                    }
                    case SPATIAL_OP_LEAVE_LOCATION: {
                        if (!loc_ids || idx < 0 || idx >= loc_cap) break;
                        const uint32_t old_loc = loc_ids[idx];
                        if (old_loc == INVALID_ID) break;
                        if (prev_locs && idx < pvloc_cap) prev_locs[idx] = old_loc;
                        adjust_occupancy(old_loc, ntype, -1);
                        loc_ids[idx] = INVALID_ID;
                        add_transition_flag(idx, SPATIAL_TRANSITION_LOCATION_EXITED);
                        changed = true;
                        break;
                    }
                    case SPATIAL_OP_PROP_TAKEN_BY:
                    case SPATIAL_OP_PROP_FOUND_BY: {
                        if (!pos_ids || idx < 0 || idx >= pos_cap || target_id == INVALID_ID) break;
                        const uint32_t old_pos = pos_ids[idx];
                        if (old_pos == target_id) break;
                        if (prev_poss && idx < pvpos_cap) prev_poss[idx] = old_pos;
                        pos_ids[idx]       = target_id;
                        const uint8_t flag = (old_pos == INVALID_ID || op == SPATIAL_OP_PROP_FOUND_BY)
                            ? SPATIAL_TRANSITION_PROP_FOUND
                            : SPATIAL_TRANSITION_PROP_TAKEN;
                        add_transition_flag(idx, flag);

                        if (sync_possessed_prop_locations && loc_ids && idx < loc_cap && static_cast<int64_t>(target_id) < loc_cap) {
                            const uint32_t char_loc = loc_ids[target_id];
                            if (loc_ids[idx] != char_loc) {
                                adjust_occupancy(loc_ids[idx], NARREME_TYPE_PROP, -1);
                                loc_ids[idx] = char_loc;
                                adjust_occupancy(char_loc, NARREME_TYPE_PROP, +1);
                            }
                        }
                        changed = true;
                        break;
                    }
                    case SPATIAL_OP_PROP_RELEASED: {
                        if (!pos_ids || idx < 0 || idx >= pos_cap) break;
                        const uint32_t old_pos = pos_ids[idx];
                        if (old_pos == INVALID_ID) break;
                        if (target_id != INVALID_ID && old_pos != target_id) break;
                        if (prev_poss && idx < pvpos_cap) prev_poss[idx] = old_pos;
                        pos_ids[idx] = INVALID_ID;
                        add_transition_flag(idx, SPATIAL_TRANSITION_PROP_RELEASED);
                        changed = true;
                        break;
                    }
                    case SPATIAL_OP_PROP_LOST: {
                        if (pos_ids && idx >= 0 && idx < pos_cap && pos_ids[idx] != INVALID_ID) {
                            if (prev_poss && idx < pvpos_cap) prev_poss[idx] = pos_ids[idx];
                            pos_ids[idx] = INVALID_ID;
                            add_transition_flag(idx, SPATIAL_TRANSITION_PROP_RELEASED);
                        }
                        if (loc_ids && idx >= 0 && idx < loc_cap && loc_ids[idx] != INVALID_ID) {
                            if (prev_locs && idx < pvloc_cap) prev_locs[idx] = loc_ids[idx];
                            adjust_occupancy(loc_ids[idx], NARREME_TYPE_PROP, -1);
                            loc_ids[idx] = INVALID_ID;
                        }
                        add_transition_flag(idx, SPATIAL_TRANSITION_PROP_LOST);
                        changed = true;
                        break;
                    }
                    default:
                        break;
                }

                if (changed && wake_affected_narremes) {
                    p_context.queue_selection_command(primary_part->buffer_id, idx);
                }
            };

            if (rng_part && rng_part->raw_base_ptr) {
                const NarremeSpatialTransferCommandPOD *__restrict cmds = reinterpret_cast<const NarremeSpatialTransferCommandPOD *>(rng_part->raw_base_ptr);
                const uint32_t ring_cap = static_cast<uint32_t>(rng_part->capacity_bytes / sizeof(NarremeSpatialTransferCommandPOD));
                if (ring_cap > 0u) {
                    uint32_t *__restrict cursors = (rcur_part && rcur_part->raw_base_ptr && rcur_part->capacity_bytes >= 2 * sizeof(uint32_t))
                        ? reinterpret_cast<uint32_t *>(rcur_part->raw_base_ptr)
                        : nullptr;
                    if (cursors) {
                        uint32_t r_idx       = cursors[0] % ring_cap;
                        const uint32_t w_idx = cursors[1] % ring_cap;
                        while (r_idx != w_idx) {
                            const NarremeSpatialTransferCommandPOD &cmd = cmds[r_idx];
                            if (cmd.narreme_id != INVALID_ID) {
                                apply_transfer(static_cast<int64_t>(cmd.narreme_id), cmd.target_id, cmd.transfer_op, cmd.narreme_type);
                            }
                            r_idx = (r_idx + 1u) % ring_cap;
                        }
                        cursors[0] = r_idx;
                    } else {
                        const uint32_t cnt = static_cast<uint32_t>(std::clamp<int64_t>(
                            rng_part->selection.element_count, 0, static_cast<int64_t>(ring_cap)
                        ));
                        for (uint32_t i = 0u; i < cnt; ++i) {
                            const NarremeSpatialTransferCommandPOD &cmd = cmds[i];
                            if (cmd.narreme_id != INVALID_ID) {
                                apply_transfer(static_cast<int64_t>(cmd.narreme_id), cmd.target_id, cmd.transfer_op, cmd.narreme_type);
                            }
                        }
                        const_cast<GrantPartPOD *>(rng_part)->selection.element_count = 0;
                    }
                }
            }

            const int64_t narreme_cap = std::max<int64_t>(loc_cap, pos_cap);
            if (narreme_cap > 0 && (pend_locs || pend_poss || sync_possessed_prop_locations)) {
                auto eval_narreme = [&](int64_t idx) noexcept {
                    if (pend_locs && idx < ploc_cap && pend_locs[idx] != INVALID_ID) {
                        apply_transfer(idx, pend_locs[idx], default_transfer_op, NARREME_TYPE_CHARACTER);
                        if (clear_pending_after_apply) pend_locs[idx] = INVALID_ID;
                    }
                    if (pend_poss && idx < ppos_cap && pend_poss[idx] != INVALID_ID) {
                        apply_transfer(idx, pend_poss[idx], SPATIAL_OP_PROP_TAKEN_BY, NARREME_TYPE_PROP);
                        if (clear_pending_after_apply) pend_poss[idx] = INVALID_ID;
                    }
                    if (sync_possessed_prop_locations && pos_ids && loc_ids && idx < pos_cap && idx < loc_cap) {
                        const uint32_t possessor = pos_ids[idx];
                        if (possessor != INVALID_ID && static_cast<int64_t>(possessor) < loc_cap) {
                            const uint32_t owner_loc = loc_ids[possessor];
                            if (loc_ids[idx] != owner_loc) {
                                apply_transfer(idx, owner_loc, SPATIAL_OP_ENTER_LOCATION, NARREME_TYPE_PROP);
                            }
                        }
                    }
                };
                narratives::detail::iterate_selection(primary_part->selection, narreme_cap, eval_narreme);
            }
        }
    }
};

static_assert(sizeof(NarremeLocationTransferTransformLogic<>) == 64, "NarremeLocationTransferTransformLogic must be exactly 64 bytes!");

} // namespace ideam::core

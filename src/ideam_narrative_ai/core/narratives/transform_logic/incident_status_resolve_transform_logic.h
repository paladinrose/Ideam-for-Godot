#pragma once

/**
 * @file incident_status_resolve_transform_logic.h
 * @brief IdeamNarratives Transform Task (`N7`): Reduces `Incident` child condition slices into `IncidentStatus`.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/bridge_view.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/symbolic_reference_resolve_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_INCIDENT_STATUS_DEFINED
#define IDEAM_NARRATIVES_INCIDENT_STATUS_DEFINED

/** @brief DOD IncidentStatus mirroring `ideam::godot_ext::IncidentStatus`. */
enum IncidentStatusDOD : int8_t {
    INCIDENT_STATUS_HAS_NOT_HAPPENED = 0,
    INCIDENT_STATUS_HAS_HAPPENED     = 1,
    INCIDENT_STATUS_CANNOT_HAPPEN    = 2
};

/** @brief Transition bitflags driving N11 `Incident` signal emission. */
enum IncidentTransitionFlags : uint8_t {
    INCIDENT_TRANSITION_NONE          = 0u,
    INCIDENT_TRANSITION_HAPPENED      = 1u << 0,
    INCIDENT_TRANSITION_CANNOT_HAPPEN = 1u << 1
};

#endif // IDEAM_NARRATIVES_INCIDENT_STATUS_DEFINED

/**
 * @brief Reduces each `Incident`'s child condition slice into `IncidentStatusDOD`.
 */
template <typename T = uint8_t>
struct alignas(64) IncidentStatusResolveTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = BridgeView<T, T, 1, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::NONE;
    static constexpr BufferLayoutType required_layouts    =
        BufferLayoutType::FLAT | BufferLayoutType::SOA |
        BufferLayoutType::AOS  | BufferLayoutType::TILED_SOA;
    static constexpr DataType required_types              = DataType::BYTE | DataType::INT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Incident Status Resolve";
    static constexpr std::string_view ui_category  = "Events";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t incident_status_buffer_id           = INVALID_ID;
    uint32_t cond_slice_offset_buffer_id         = INVALID_ID;
    uint32_t cond_slice_count_buffer_id          = INVALID_ID;
    uint32_t incident_cond_id_buffer_id          = INVALID_ID;
    uint32_t condition_status_buffer_id          = INVALID_ID;
    uint32_t incident_transition_flags_buffer_id = INVALID_ID;
    uint32_t dependent_plot_wake_buffer_id       = INVALID_ID;
    uint32_t resolved_count_buffer_id            = INVALID_ID;

    bool treat_unknown_as_not_met                = true;
    bool empty_conditions_means_happened         = true;
    bool allow_reevaluate_terminal               = false;
    bool wake_on_status_change                   = true;
    bool emit_transition_flags                   = true;
    uint8_t reserved_padding[27]                 = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "incident_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "cond_slice_offset_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "cond_slice_count_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "incident_cond_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "incident_transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "dependent_plot_wake_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "resolved_count_buffer_id");
        narratives::detail::add_basic_ui_prop(props, "treat_unknown_as_not_met", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "empty_conditions_means_happened", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "allow_reevaluate_terminal", godot::Variant::BOOL, false);
        narratives::detail::add_basic_ui_prop(props, "wake_on_status_change", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "emit_transition_flags", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (incident_status_buffer_id != INVALID_ID) return incident_status_buffer_id;
        return condition_status_buffer_id;
    }

    template <typename T_View>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline void configure_view(T_View &p_view, const TaskContextPOD &p_context, const GrantPartPOD *p_part) const noexcept {
        (void)p_part;
        if constexpr (requires { p_view.bind_secondary(p_part); }) {
            const uint32_t sec_id = (condition_status_buffer_id != INVALID_ID)
                ? condition_status_buffer_id
                : get_target_buffer_id();
            if (sec_id != INVALID_ID) {
                p_view.bind_secondary(p_context.get_grant_part(sec_id));
            }
        }
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("incident_status_buffer_id")) {
            incident_status_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["incident_status_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && incident_status_buffer_id == INVALID_ID) {
            incident_status_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("cond_slice_offset_buffer_id"))         cond_slice_offset_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["cond_slice_offset_buffer_id"]));
        if (p_props.has("cond_slice_count_buffer_id"))          cond_slice_count_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["cond_slice_count_buffer_id"]));
        if (p_props.has("incident_cond_id_buffer_id"))          incident_cond_id_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["incident_cond_id_buffer_id"]));
        if (p_props.has("condition_status_buffer_id"))          condition_status_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_status_buffer_id"]));
        if (p_props.has("incident_transition_flags_buffer_id")) incident_transition_flags_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["incident_transition_flags_buffer_id"]));
        if (p_props.has("dependent_plot_wake_buffer_id"))       dependent_plot_wake_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["dependent_plot_wake_buffer_id"]));
        if (p_props.has("resolved_count_buffer_id"))            resolved_count_buffer_id            = static_cast<uint32_t>(static_cast<int64_t>(p_props["resolved_count_buffer_id"]));
        if (p_props.has("treat_unknown_as_not_met"))            treat_unknown_as_not_met            = static_cast<bool>(p_props["treat_unknown_as_not_met"]);
        if (p_props.has("empty_conditions_means_happened"))     empty_conditions_means_happened     = static_cast<bool>(p_props["empty_conditions_means_happened"]);
        if (p_props.has("allow_reevaluate_terminal"))           allow_reevaluate_terminal           = static_cast<bool>(p_props["allow_reevaluate_terminal"]);
        if (p_props.has("wake_on_status_change"))               wake_on_status_change               = static_cast<bool>(p_props["wake_on_status_change"]);
        if (p_props.has("emit_transition_flags"))               emit_transition_flags               = static_cast<bool>(p_props["emit_transition_flags"]);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, uint8_t> || std::is_same_v<T, int32_t>) {
            const uint32_t ist_id        = get_target_buffer_id();
            const GrantPartPOD *ist_part = (ist_id != INVALID_ID) ? p_context.get_grant_part(ist_id) : nullptr;
            const GrantPartPOD *cst_part = (condition_status_buffer_id != INVALID_ID) ? p_context.get_grant_part(condition_status_buffer_id) : nullptr;
            if (!ist_part || !ist_part->raw_base_ptr || !cst_part || !cst_part->raw_base_ptr) return;

            const GrantPartPOD *coff_part = (cond_slice_offset_buffer_id != INVALID_ID)         ? p_context.get_grant_part(cond_slice_offset_buffer_id)         : nullptr;
            const GrantPartPOD *ccnt_part = (cond_slice_count_buffer_id != INVALID_ID)          ? p_context.get_grant_part(cond_slice_count_buffer_id)          : nullptr;
            const GrantPartPOD *cid_part  = (incident_cond_id_buffer_id != INVALID_ID)          ? p_context.get_grant_part(incident_cond_id_buffer_id)          : nullptr;
            const GrantPartPOD *trn_part  = (incident_transition_flags_buffer_id != INVALID_ID) ? p_context.get_grant_part(incident_transition_flags_buffer_id) : nullptr;
            const GrantPartPOD *rcnt_part = (resolved_count_buffer_id != INVALID_ID)            ? p_context.get_grant_part(resolved_count_buffer_id)            : nullptr;

            uint8_t *__restrict ist_raw       = ist_part->raw_base_ptr;
            const uint32_t ist_stride         = (ist_part->element_stride > 0) ? ist_part->element_stride : sizeof(T);
            const int64_t inc_cap             = static_cast<int64_t>(ist_part->capacity_bytes / ist_stride);

            const uint8_t *__restrict cst_raw = cst_part->raw_base_ptr;
            const uint32_t cst_stride         = (cst_part->element_stride > 0) ? cst_part->element_stride : sizeof(int8_t);
            const int64_t cst_cap             = static_cast<int64_t>(cst_part->capacity_bytes / cst_stride);
            if (inc_cap <= 0 || cst_cap <= 0) return;

            const uint32_t *__restrict cond_offsets = (coff_part && coff_part->raw_base_ptr) ? reinterpret_cast<const uint32_t *>(coff_part->raw_base_ptr) : nullptr;
            const int64_t coff_cap                  = cond_offsets ? static_cast<int64_t>(coff_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint8_t *__restrict ccnt_raw      = (ccnt_part && ccnt_part->raw_base_ptr) ? ccnt_part->raw_base_ptr : nullptr;
            const uint32_t ccnt_stride              = ccnt_part ? ccnt_part->element_stride : 0;
            const int64_t ccnt_cap                  = (ccnt_raw && ccnt_stride > 0) ? static_cast<int64_t>(ccnt_part->capacity_bytes / ccnt_stride) : 0;

            const uint32_t *__restrict cond_ids     = (cid_part && cid_part->raw_base_ptr) ? reinterpret_cast<const uint32_t *>(cid_part->raw_base_ptr) : nullptr;
            const int64_t cid_cap                   = cond_ids ? static_cast<int64_t>(cid_part->capacity_bytes / sizeof(uint32_t)) : 0;

            uint8_t *__restrict trn_raw             = (trn_part && trn_part->raw_base_ptr) ? trn_part->raw_base_ptr : nullptr;
            const uint32_t trn_stride               = trn_part ? trn_part->element_stride : 0;
            const int64_t trn_cap                   = (trn_raw && trn_stride > 0) ? static_cast<int64_t>(trn_part->capacity_bytes / trn_stride) : 0;

            uint32_t *__restrict resolved_counter   = (rcnt_part && rcnt_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(rcnt_part->raw_base_ptr) : nullptr;
            uint32_t newly_resolved_count           = 0u;

            auto read_inc_status = [&](int64_t idx) noexcept -> int8_t {
                if (ist_stride == sizeof(int32_t)) return static_cast<int8_t>(reinterpret_cast<const int32_t *>(ist_raw)[idx]);
                return reinterpret_cast<const int8_t *>(ist_raw)[idx];
            };

            auto write_inc_status = [&](int64_t idx, int8_t val) noexcept {
                if (ist_stride == sizeof(int32_t)) reinterpret_cast<int32_t *>(ist_raw)[idx] = static_cast<int32_t>(val);
                else                               reinterpret_cast<int8_t *>(ist_raw)[idx] = val;
            };

            auto read_cond_status = [&](int64_t cidx) noexcept -> int8_t {
                if (cst_stride == sizeof(int32_t)) return static_cast<int8_t>(reinterpret_cast<const int32_t *>(cst_raw)[cidx]);
                return reinterpret_cast<const int8_t *>(cst_raw)[cidx];
            };

            auto read_cond_count = [&](int64_t idx) noexcept -> uint32_t {
                if (!ccnt_raw || idx < 0 || idx >= ccnt_cap) return 1u;
                if (ccnt_stride == sizeof(uint32_t)) return reinterpret_cast<const uint32_t *>(ccnt_raw)[idx];
                return static_cast<uint32_t>(reinterpret_cast<const uint16_t *>(ccnt_raw)[idx]);
            };

            const uint32_t wake_id = (dependent_plot_wake_buffer_id != INVALID_ID)
                ? dependent_plot_wake_buffer_id
                : ist_part->buffer_id;

            auto eval_incident = [&](int64_t idx) noexcept {
                const int8_t cur_status = read_inc_status(idx);
                if (!allow_reevaluate_terminal &&
                    (cur_status == INCIDENT_STATUS_HAS_HAPPENED || cur_status == INCIDENT_STATUS_CANNOT_HAPPEN)) {
                    return;
                }

                const int64_t slice_off = (cond_offsets && idx < coff_cap) ? static_cast<int64_t>(cond_offsets[idx]) : idx;
                const int64_t slice_cnt = (ccnt_raw && idx < ccnt_cap)     ? static_cast<int64_t>(read_cond_count(idx)) : 1;

                if (slice_cnt <= 0) {
                    if (empty_conditions_means_happened && cur_status != INCIDENT_STATUS_HAS_HAPPENED) {
                        write_inc_status(idx, INCIDENT_STATUS_HAS_HAPPENED);
                        ++newly_resolved_count;
                        if (emit_transition_flags && trn_raw && idx < trn_cap) {
                            if (trn_stride == sizeof(uint32_t)) reinterpret_cast<uint32_t *>(trn_raw)[idx] |= INCIDENT_TRANSITION_HAPPENED;
                            else                                trn_raw[idx] |= INCIDENT_TRANSITION_HAPPENED;
                        }
                        if (wake_on_status_change) p_context.queue_selection_command(wake_id, idx);
                    }
                    return;
                }

                int8_t new_status = INCIDENT_STATUS_HAS_HAPPENED;

                for (int64_t k = 0; k < slice_cnt; ++k) {
                    const int64_t slot_idx = slice_off + k;
                    int64_t cidx           = slot_idx;
                    if (cond_ids) {
                        if (slot_idx < 0 || slot_idx >= cid_cap) continue;
                        const uint32_t mapped = cond_ids[slot_idx];
                        if (mapped == INVALID_ID) continue;
                        cidx = static_cast<int64_t>(mapped);
                    }
                    if (cidx < 0 || cidx >= cst_cap) continue;

                    const int8_t c_st = read_cond_status(cidx);
                    if (c_st == COND_STATUS_CANNOT_MEET) {
                        new_status = INCIDENT_STATUS_CANNOT_HAPPEN;
                        break;
                    }
                    if (c_st == COND_STATUS_NOT_MET || (treat_unknown_as_not_met && c_st == COND_STATUS_UNKNOWN)) {
                        new_status = INCIDENT_STATUS_HAS_NOT_HAPPENED;
                    }
                }

                if (new_status != cur_status) {
                    write_inc_status(idx, new_status);
                    if (new_status == INCIDENT_STATUS_HAS_HAPPENED || new_status == INCIDENT_STATUS_CANNOT_HAPPEN) {
                        ++newly_resolved_count;
                    }

                    if (emit_transition_flags && trn_raw && idx < trn_cap) {
                        uint8_t tflag = INCIDENT_TRANSITION_NONE;
                        if (new_status == INCIDENT_STATUS_HAS_HAPPENED)      tflag = INCIDENT_TRANSITION_HAPPENED;
                        else if (new_status == INCIDENT_STATUS_CANNOT_HAPPEN) tflag = INCIDENT_TRANSITION_CANNOT_HAPPEN;
                        if (tflag != INCIDENT_TRANSITION_NONE) {
                            if (trn_stride == sizeof(uint32_t)) reinterpret_cast<uint32_t *>(trn_raw)[idx] |= static_cast<uint32_t>(tflag);
                            else                                trn_raw[idx] |= tflag;
                        }
                    }

                    if (wake_on_status_change) {
                        p_context.queue_selection_command(wake_id, idx);
                    }
                }
            };

            narratives::detail::iterate_selection(ist_part->selection, inc_cap, eval_incident);

            if (resolved_counter) {
                *resolved_counter = newly_resolved_count;
            }
        }
    }
};

static_assert(sizeof(IncidentStatusResolveTransformLogic<>) == 64, "IncidentStatusResolveTransformLogic must be exactly 64 bytes!");

} // namespace ideam::core

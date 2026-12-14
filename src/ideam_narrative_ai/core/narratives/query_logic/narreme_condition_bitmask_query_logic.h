#pragma once

/**
 * @file narreme_condition_bitmask_query_logic.h
 * @brief IdeamNarratives Query Task (`N12`): Bitmask filtering across conditions, incidents, and plots.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/incident_status_resolve_transform_logic.h"
#include "core/narratives/transform_logic/plot_status_evaluate_transform_logic.h"
#include "core/narratives/transform_logic/symbolic_reference_resolve_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_CONDITION_BITMASK_QUERY_ENUMS_DEFINED
#define IDEAM_NARRATIVES_CONDITION_BITMASK_QUERY_ENUMS_DEFINED

/** @brief Target evaluation domains for `NarremeConditionBitmaskQueryLogic` (N12). */
enum NarremeConditionQueryDomain : uint8_t {
    COND_QUERY_DOMAIN_CONDITIONS = 0,
    COND_QUERY_DOMAIN_INCIDENTS  = 1,
    COND_QUERY_DOMAIN_PLOTS      = 2
};

/** @brief Bitmask values for `NarremeConditionStatusDOD` (-2..2), shifted by +2 (`1u << (status + 2)`). */
enum NarremeConditionStatusMask : uint8_t {
    COND_STATUS_MASK_NONE        = 0u,
    COND_STATUS_MASK_CANNOT_MEET = 1u << 0,
    COND_STATUS_MASK_NOT_MET     = 1u << 1,
    COND_STATUS_MASK_UNKNOWN     = 1u << 2,
    COND_STATUS_MASK_MET         = 1u << 3,
    COND_STATUS_MASK_PERMANENT   = 1u << 4,
    COND_STATUS_MASK_SATISFIED   = COND_STATUS_MASK_MET | COND_STATUS_MASK_PERMANENT,
    COND_STATUS_MASK_UNSATISFIED = COND_STATUS_MASK_CANNOT_MEET | COND_STATUS_MASK_NOT_MET | COND_STATUS_MASK_UNKNOWN,
    COND_STATUS_MASK_ALL         = 0x1Fu
};

/** @brief Bitmask values for `IncidentStatusDOD` (0..2) (`1u << status`). */
enum IncidentStatusMaskDOD : uint8_t {
    INCIDENT_STATUS_MASK_NONE              = 0u,
    INCIDENT_STATUS_MASK_HAVE_NOT_OCCURRED = 1u << 0,
    INCIDENT_STATUS_MASK_ONGOING           = 1u << 1,
    INCIDENT_STATUS_MASK_COMPLETE          = 1u << 2,
    INCIDENT_STATUS_MASK_ACTIVE            = INCIDENT_STATUS_MASK_HAVE_NOT_OCCURRED | INCIDENT_STATUS_MASK_ONGOING,
    INCIDENT_STATUS_MASK_ALL               = 0x07u
};

/** @brief Bitmask values for `PlotStatusDOD` (0..4) (`1u << status`). */
enum PlotStatusMaskDOD : uint8_t {
    PLOT_STATUS_MASK_NONE        = 0u,
    PLOT_STATUS_MASK_UNAVAILABLE = 1u << 0,
    PLOT_STATUS_MASK_AVAILABLE   = 1u << 1,
    PLOT_STATUS_MASK_IN_PROGRESS = 1u << 2,
    PLOT_STATUS_MASK_SUCCESS     = 1u << 3,
    PLOT_STATUS_MASK_FAILURE     = 1u << 4,
    PLOT_STATUS_MASK_OPEN        = PLOT_STATUS_MASK_AVAILABLE | PLOT_STATUS_MASK_IN_PROGRESS,
    PLOT_STATUS_MASK_TERMINAL    = PLOT_STATUS_MASK_SUCCESS | PLOT_STATUS_MASK_FAILURE,
    PLOT_STATUS_MASK_ALL         = 0x1Fu
};

/** @brief Slice reduction modes when evaluating prerequisite/causal condition slices for Incidents or Plots. */
enum ConditionSliceMatchMode : uint8_t {
    SLICE_MATCH_IGNORE                   = 0,
    SLICE_MATCH_ALL_IN_MASK              = 1,
    SLICE_MATCH_ANY_IN_MASK              = 2,
    SLICE_MATCH_ALL_MET_AT_LEAST_1_DIRTY = 3
};

#endif // IDEAM_NARRATIVES_CONDITION_BITMASK_QUERY_ENUMS_DEFINED

/**
 * @brief Filters Conditions, Incidents, or Plots matching a status bitmask and optional prerequisite/causal slices.
 */
template <typename T = int8_t>
struct alignas(64) NarremeConditionBitmaskQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::BYTE | DataType::INT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Narreme Condition Bitmask";
    static constexpr std::string_view ui_category  = "Conditions";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id                 = INVALID_ID;
    uint32_t status_buffer_id                 = INVALID_ID;
    uint32_t condition_row_buffer_id          = INVALID_ID;
    uint32_t prereq_cond_offset_buffer_id     = INVALID_ID;
    uint32_t prereq_cond_count_buffer_id      = INVALID_ID;
    uint32_t causal_cond_offset_buffer_id     = INVALID_ID;
    uint32_t causal_cond_count_buffer_id      = INVALID_ID;
    uint32_t condition_index_table_buffer_id  = INVALID_ID;
    uint32_t transition_flags_buffer_id       = INVALID_ID;
    uint32_t unresolved_symbolic_count_buf_id = INVALID_ID;

    uint8_t query_domain                   = COND_QUERY_DOMAIN_CONDITIONS;
    uint8_t required_condition_status_mask = COND_STATUS_MASK_SATISFIED;
    uint8_t required_incident_status_mask  = INCIDENT_STATUS_MASK_HAVE_NOT_OCCURRED;
    uint8_t required_plot_status_mask      = PLOT_STATUS_MASK_OPEN;
    uint8_t slice_match_mode               = SLICE_MATCH_ALL_IN_MASK;
    uint8_t required_transition_mask       = 0u;
    uint8_t condition_type_filter_mask     = 0x07u;
    bool require_zero_unresolved_symbolics = false;
    bool allow_empty_condition_slice       = false;
    bool negate_result                     = false;
    uint8_t reserved_padding[14]           = {0};

    template <typename T_View>
    inline void configure_view(T_View &p_view, const TaskContextPOD &p_context, const GrantPartPOD *p_part) const noexcept {
        (void)p_view;
        (void)p_context;
        (void)p_part;
    }

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "target_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_row_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "prereq_cond_offset_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "prereq_cond_count_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "causal_cond_offset_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "causal_cond_count_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_index_table_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "unresolved_symbolic_count_buf_id");
        narratives::detail::add_basic_ui_prop(
            props, "query_domain", godot::Variant::INT, COND_QUERY_DOMAIN_CONDITIONS, godot::PROPERTY_HINT_ENUM,
            "Conditions:0,Incidents:1,Plots:2"
        );
        narratives::detail::add_basic_ui_prop(
            props, "required_condition_status_mask", godot::Variant::INT, COND_STATUS_MASK_SATISFIED, godot::PROPERTY_HINT_FLAGS,
            "Cannot Meet (-2),Not Met (-1),Unknown (0),Met (1),Permanent (2)"
        );
        narratives::detail::add_basic_ui_prop(
            props, "required_incident_status_mask", godot::Variant::INT, INCIDENT_STATUS_MASK_HAVE_NOT_OCCURRED, godot::PROPERTY_HINT_FLAGS,
            "Have Not Occurred (0),Ongoing (1),Complete (2)"
        );
        narratives::detail::add_basic_ui_prop(
            props, "required_plot_status_mask", godot::Variant::INT, PLOT_STATUS_MASK_OPEN, godot::PROPERTY_HINT_FLAGS,
            "Unavailable (0),Available (1),In Progress (2),Success (3),Failure (4)"
        );
        narratives::detail::add_basic_ui_prop(
            props, "slice_match_mode", godot::Variant::INT, SLICE_MATCH_ALL_IN_MASK, godot::PROPERTY_HINT_ENUM,
            "Ignore Slices:0,All Conditions In Mask:1,Any Condition In Mask:2,All Met And At Least 1 Dirty:3"
        );
        narratives::detail::add_basic_ui_prop(props, "required_transition_mask", godot::Variant::INT, 0);
        narratives::detail::add_basic_ui_prop(
            props, "condition_type_filter_mask", godot::Variant::INT, 0x07, godot::PROPERTY_HINT_FLAGS,
            "Narrative Condition,Causal Condition,Gameplay Condition"
        );
        narratives::detail::add_basic_ui_prop(props, "require_zero_unresolved_symbolics", godot::Variant::BOOL, false);
        narratives::detail::add_basic_ui_prop(props, "allow_empty_condition_slice", godot::Variant::BOOL, false);
        narratives::detail::add_basic_ui_prop(props, "negate_result", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (target_buffer_id != INVALID_ID)        return target_buffer_id;
        if (status_buffer_id != INVALID_ID)        return status_buffer_id;
        if (condition_row_buffer_id != INVALID_ID) return condition_row_buffer_id;
        return transition_flags_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))                  target_buffer_id                  = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("status_buffer_id"))                  status_buffer_id                  = static_cast<uint32_t>(static_cast<int64_t>(p_props["status_buffer_id"]));
        if (p_props.has("condition_row_buffer_id"))           condition_row_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_row_buffer_id"]));
        if (p_props.has("prereq_cond_offset_buffer_id"))      prereq_cond_offset_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["prereq_cond_offset_buffer_id"]));
        if (p_props.has("prereq_cond_count_buffer_id"))       prereq_cond_count_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["prereq_cond_count_buffer_id"]));
        if (p_props.has("causal_cond_offset_buffer_id"))      causal_cond_offset_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["causal_cond_offset_buffer_id"]));
        if (p_props.has("causal_cond_count_buffer_id"))       causal_cond_count_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["causal_cond_count_buffer_id"]));
        if (p_props.has("condition_index_table_buffer_id"))   condition_index_table_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_index_table_buffer_id"]));
        if (p_props.has("transition_flags_buffer_id"))        transition_flags_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["transition_flags_buffer_id"]));
        if (p_props.has("unresolved_symbolic_count_buf_id"))  unresolved_symbolic_count_buf_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["unresolved_symbolic_count_buf_id"]));
        if (p_props.has("query_domain"))                      query_domain                      = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["query_domain"]), 0, 2));
        if (p_props.has("required_condition_status_mask"))    required_condition_status_mask    = static_cast<uint8_t>(static_cast<int64_t>(p_props["required_condition_status_mask"]) & 0x1F);
        if (p_props.has("required_incident_status_mask"))     required_incident_status_mask     = static_cast<uint8_t>(static_cast<int64_t>(p_props["required_incident_status_mask"]) & 0x07);
        if (p_props.has("required_plot_status_mask"))         required_plot_status_mask         = static_cast<uint8_t>(static_cast<int64_t>(p_props["required_plot_status_mask"]) & 0x1F);
        if (p_props.has("slice_match_mode"))                  slice_match_mode                  = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["slice_match_mode"]), 0, 3));
        if (p_props.has("required_transition_mask"))          required_transition_mask          = static_cast<uint8_t>(static_cast<int64_t>(p_props["required_transition_mask"]));
        if (p_props.has("condition_type_filter_mask"))        condition_type_filter_mask        = static_cast<uint8_t>(static_cast<int64_t>(p_props["condition_type_filter_mask"]) & 0x07);
        if (p_props.has("require_zero_unresolved_symbolics")) require_zero_unresolved_symbolics = static_cast<bool>(p_props["require_zero_unresolved_symbolics"]);
        if (p_props.has("allow_empty_condition_slice"))       allow_empty_condition_slice       = static_cast<bool>(p_props["allow_empty_condition_slice"]);
        if (p_props.has("negate_result"))                     negate_result                     = static_cast<bool>(p_props["negate_result"]);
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
        if constexpr (std::is_same_v<T, int8_t> || std::is_same_v<T, uint8_t> || std::is_same_v<T, int32_t>) {
            const uint32_t tgt_id = get_target_buffer_id();
            const uint32_t st_id  = (status_buffer_id != INVALID_ID) ? status_buffer_id : tgt_id;

            const GrantPartPOD *st_part   = (st_id != INVALID_ID)                            ? p_context.get_grant_part(st_id)                            : nullptr;
            const GrantPartPOD *crow_part = (condition_row_buffer_id != INVALID_ID)          ? p_context.get_grant_part(condition_row_buffer_id)          : st_part;
            const GrantPartPOD *poff_part = (prereq_cond_offset_buffer_id != INVALID_ID)     ? p_context.get_grant_part(prereq_cond_offset_buffer_id)     : nullptr;
            const GrantPartPOD *pcnt_part = (prereq_cond_count_buffer_id != INVALID_ID)      ? p_context.get_grant_part(prereq_cond_count_buffer_id)      : nullptr;
            const GrantPartPOD *coff_part = (causal_cond_offset_buffer_id != INVALID_ID)     ? p_context.get_grant_part(causal_cond_offset_buffer_id)     : nullptr;
            const GrantPartPOD *ccnt_part = (causal_cond_count_buffer_id != INVALID_ID)      ? p_context.get_grant_part(causal_cond_count_buffer_id)      : nullptr;
            const GrantPartPOD *idx_part  = (condition_index_table_buffer_id != INVALID_ID)  ? p_context.get_grant_part(condition_index_table_buffer_id)  : nullptr;
            const GrantPartPOD *trn_part  = (transition_flags_buffer_id != INVALID_ID)       ? p_context.get_grant_part(transition_flags_buffer_id)       : nullptr;
            const GrantPartPOD *sym_part  = (unresolved_symbolic_count_buf_id != INVALID_ID) ? p_context.get_grant_part(unresolved_symbolic_count_buf_id) : nullptr;

            const uint8_t *__restrict st_raw = (st_part && st_part->raw_base_ptr) ? st_part->raw_base_ptr : nullptr;
            const uint32_t st_stride         = st_part ? st_part->element_stride : 0u;
            const int64_t st_cap             = (st_part && st_stride > 0u) ? static_cast<int64_t>(st_part->capacity_bytes / st_stride) : 0;

            const uint8_t *__restrict crow_raw = (crow_part && crow_part->raw_base_ptr) ? crow_part->raw_base_ptr : nullptr;
            const uint32_t crow_stride         = crow_part ? crow_part->element_stride : 0u;
            const int64_t crow_cap             = (crow_part && crow_stride > 0u) ? static_cast<int64_t>(crow_part->capacity_bytes / crow_stride) : 0;

            const uint32_t *__restrict p_offsets = (poff_part && poff_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(poff_part->raw_base_ptr)
                : nullptr;
            const int64_t poff_cap = p_offsets ? static_cast<int64_t>(poff_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint8_t *__restrict pcnt_raw = (pcnt_part && pcnt_part->raw_base_ptr) ? pcnt_part->raw_base_ptr : nullptr;
            const uint32_t pcnt_stride         = pcnt_part ? pcnt_part->element_stride : 0u;
            const int64_t pcnt_cap             = (pcnt_part && pcnt_stride > 0u) ? static_cast<int64_t>(pcnt_part->capacity_bytes / pcnt_stride) : 0;

            const uint32_t *__restrict c_offsets = (coff_part && coff_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(coff_part->raw_base_ptr)
                : nullptr;
            const int64_t coff_cap = c_offsets ? static_cast<int64_t>(coff_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint8_t *__restrict ccnt_raw = (ccnt_part && ccnt_part->raw_base_ptr) ? ccnt_part->raw_base_ptr : nullptr;
            const uint32_t ccnt_stride         = ccnt_part ? ccnt_part->element_stride : 0u;
            const int64_t ccnt_cap             = (ccnt_part && ccnt_stride > 0u) ? static_cast<int64_t>(ccnt_part->capacity_bytes / ccnt_stride) : 0;

            const uint32_t *__restrict cond_indices = (idx_part && idx_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(idx_part->raw_base_ptr)
                : nullptr;
            const int64_t idx_cap = cond_indices ? static_cast<int64_t>(idx_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint8_t *__restrict trn_flags = (trn_part && trn_part->raw_base_ptr)
                ? reinterpret_cast<const uint8_t *>(trn_part->raw_base_ptr)
                : nullptr;
            const int64_t trn_cap = trn_flags ? static_cast<int64_t>(trn_part->capacity_bytes / sizeof(uint8_t)) : 0;

            const uint8_t *__restrict sym_raw = (sym_part && sym_part->raw_base_ptr) ? sym_part->raw_base_ptr : nullptr;
            const uint32_t sym_stride         = sym_part ? sym_part->element_stride : 0u;
            const int64_t sym_cap             = (sym_part && sym_stride > 0u) ? static_cast<int64_t>(sym_part->capacity_bytes / sym_stride) : 0;

            auto read_count = [](const uint8_t *raw, uint32_t stride, int64_t cap, int64_t idx) noexcept -> uint32_t {
                if (!raw || idx < 0 || idx >= cap) return 0u;
                if (stride == sizeof(uint32_t)) return reinterpret_cast<const uint32_t *>(raw)[idx];
                if (stride == sizeof(uint16_t)) return static_cast<uint32_t>(reinterpret_cast<const uint16_t *>(raw)[idx]);
                return static_cast<uint32_t>(raw[idx]);
            };

            auto cond_status_to_bit = [](int8_t st) noexcept -> uint8_t {
                const int32_t shifted = static_cast<int32_t>(st) + 2;
                if (shifted < 0 || shifted > 4) return 0u;
                return static_cast<uint8_t>(1u << shifted);
            };

            auto read_cond_entry = [&](uint32_t slot, int8_t &r_status, uint8_t &r_dirty, uint8_t &r_type) noexcept -> bool {
                uint32_t cid = slot;
                if (cond_indices) {
                    if (static_cast<int64_t>(slot) >= idx_cap) return false;
                    cid = cond_indices[slot];
                }
                if (!crow_raw || cid == INVALID_ID || static_cast<int64_t>(cid) >= crow_cap) return false;
                if (crow_stride == sizeof(ConditionEvaluationRowPOD)) {
                    const auto &row = reinterpret_cast<const ConditionEvaluationRowPOD *>(crow_raw)[cid];
                    r_status = row.current_status;
                    r_dirty  = row.status_dirty_flag;
                    r_type   = row.condition_type;
                } else if (crow_stride == sizeof(int32_t)) {
                    r_status = static_cast<int8_t>(reinterpret_cast<const int32_t *>(crow_raw)[cid]);
                    r_dirty  = (trn_flags && static_cast<int64_t>(cid) < trn_cap) ? trn_flags[cid] : 0u;
                    r_type   = CONDITION_TYPE_NARRATIVE;
                } else {
                    r_status = reinterpret_cast<const int8_t *>(crow_raw)[cid];
                    r_dirty  = (trn_flags && static_cast<int64_t>(cid) < trn_cap) ? trn_flags[cid] : 0u;
                    r_type   = CONDITION_TYPE_NARRATIVE;
                }
                if (trn_flags && static_cast<int64_t>(cid) < trn_cap) {
                    r_dirty |= trn_flags[cid];
                }
                return true;
            };

            auto eval_row = [&](int64_t idx) noexcept -> bool {
                bool result = false;

                if (require_zero_unresolved_symbolics && sym_raw && idx >= 0 && idx < sym_cap) {
                    if (read_count(sym_raw, sym_stride, sym_cap, idx) > 0u) {
                        return negate_result;
                    }
                }

                if (query_domain == COND_QUERY_DOMAIN_CONDITIONS) {
                    int8_t cst   = COND_STATUS_UNKNOWN;
                    uint8_t cflg = 0u;
                    uint8_t ctyp = CONDITION_TYPE_NARRATIVE;
                    if (crow_raw && idx >= 0 && idx < crow_cap) {
                        if (crow_stride == sizeof(ConditionEvaluationRowPOD)) {
                            const auto &row = reinterpret_cast<const ConditionEvaluationRowPOD *>(crow_raw)[idx];
                            cst  = row.current_status;
                            cflg = row.status_dirty_flag;
                            ctyp = row.condition_type;
                        } else if (crow_stride == sizeof(int32_t)) {
                            cst = static_cast<int8_t>(reinterpret_cast<const int32_t *>(crow_raw)[idx]);
                        } else {
                            cst = reinterpret_cast<const int8_t *>(crow_raw)[idx];
                        }
                    } else if (st_raw && idx >= 0 && idx < st_cap) {
                        cst = (st_stride == sizeof(int32_t))
                            ? static_cast<int8_t>(reinterpret_cast<const int32_t *>(st_raw)[idx])
                            : reinterpret_cast<const int8_t *>(st_raw)[idx];
                    } else {
                        return negate_result;
                    }

                    if (trn_flags && idx >= 0 && idx < trn_cap) {
                        cflg |= trn_flags[idx];
                    }

                    const bool type_ok = ((condition_type_filter_mask & (1u << (ctyp & 7u))) != 0u);
                    const bool mask_ok = ((cond_status_to_bit(cst) & required_condition_status_mask) != 0u);
                    const bool trn_ok  = (required_transition_mask == 0u) || ((cflg & required_transition_mask) != 0u);
                    result = type_ok && mask_ok && trn_ok;
                } else {
                    int8_t primary_st = 0;
                    if (st_raw && idx >= 0 && idx < st_cap) {
                        primary_st = (st_stride == sizeof(int32_t))
                            ? static_cast<int8_t>(reinterpret_cast<const int32_t *>(st_raw)[idx])
                            : reinterpret_cast<const int8_t *>(st_raw)[idx];
                    }

                    const uint8_t req_primary_mask = (query_domain == COND_QUERY_DOMAIN_INCIDENTS)
                        ? required_incident_status_mask
                        : required_plot_status_mask;
                    const uint8_t primary_bit = (primary_st >= 0 && primary_st < 7)
                        ? static_cast<uint8_t>(1u << primary_st)
                        : 0u;
                    bool primary_ok = (req_primary_mask == 0u) || ((primary_bit & req_primary_mask) != 0u);

                    if (primary_ok && required_transition_mask != 0u && trn_flags && idx >= 0 && idx < trn_cap) {
                        primary_ok = (trn_flags[idx] & required_transition_mask) != 0u;
                    }

                    if (!primary_ok) {
                        result = false;
                    } else if (slice_match_mode == SLICE_MATCH_IGNORE || (!p_offsets && !c_offsets)) {
                        result = true;
                    } else {
                        const uint32_t p_off = (p_offsets && idx >= 0 && idx < poff_cap) ? p_offsets[idx] : 0u;
                        const uint32_t p_cnt = read_count(pcnt_raw, pcnt_stride, pcnt_cap, idx);
                        const uint32_t c_off = (c_offsets && idx >= 0 && idx < coff_cap) ? c_offsets[idx] : 0u;
                        const uint32_t c_cnt = read_count(ccnt_raw, ccnt_stride, ccnt_cap, idx);
                        const uint32_t total = p_cnt + c_cnt;

                        if (total == 0u) {
                            result = allow_empty_condition_slice;
                        } else {
                            bool all_match = true;
                            bool any_match = false;
                            bool any_dirty = false;

                            auto check_slice = [&](uint32_t off, uint32_t cnt) noexcept {
                                for (uint32_t k = 0u; k < cnt; ++k) {
                                    int8_t cst   = COND_STATUS_UNKNOWN;
                                    uint8_t cflg = 0u;
                                    uint8_t ctyp = 0u;
                                    if (!read_cond_entry(off + k, cst, cflg, ctyp)) {
                                        all_match = false;
                                        continue;
                                    }
                                    const uint8_t target_mask = (slice_match_mode == SLICE_MATCH_ALL_MET_AT_LEAST_1_DIRTY)
                                        ? static_cast<uint8_t>(COND_STATUS_MASK_SATISFIED)
                                        : required_condition_status_mask;
                                    const bool m = ((cond_status_to_bit(cst) & target_mask) != 0u);
                                    if (m) any_match = true;
                                    else   all_match = false;
                                    if (cflg != 0u) any_dirty = true;
                                }
                            };

                            check_slice(p_off, p_cnt);
                            check_slice(c_off, c_cnt);

                            if (slice_match_mode == SLICE_MATCH_ALL_IN_MASK) {
                                result = all_match;
                            } else if (slice_match_mode == SLICE_MATCH_ANY_IN_MASK) {
                                result = any_match;
                            } else {
                                result = all_match && any_dirty;
                            }
                        }
                    }
                }

                return negate_result ? !result : result;
            };

            narratives::detail::apply_query_op<Op>(r_selection, p_context, tgt_id, eval_row);
        }
    }
};

static_assert(sizeof(NarremeConditionBitmaskQueryLogic<>) == 64, "NarremeConditionBitmaskQueryLogic must be exactly 64 bytes!");
static_assert(IsQueryLogic<NarremeConditionBitmaskQueryLogic<>>, "NarremeConditionBitmaskQueryLogic must satisfy IsQueryLogic.");

} // namespace ideam::core

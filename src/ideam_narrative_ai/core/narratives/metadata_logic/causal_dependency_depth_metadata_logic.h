#pragma once

/**
 * @file causal_dependency_depth_metadata_logic.h
 * @brief IdeamNarratives Metadata Task (`N15`): Topological causal depth tiers across Incidents and Causal_Conditions.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/stencil_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/causal_condition_wave_propagate_transform_logic.h"
#include "core/narratives/transform_logic/symbolic_reference_resolve_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_CAUSAL_DEPTH_METADATA_ENUMS_DEFINED
#define IDEAM_NARRATIVES_CAUSAL_DEPTH_METADATA_ENUMS_DEFINED

/** @brief Topological depth evaluation modes for `CausalDependencyDepthMetadataLogic` (N15). */
enum CausalDepthResolutionMode : uint8_t {
    CAUSAL_DEPTH_INCIDENT_CHAIN  = 0,
    CAUSAL_DEPTH_CONDITION_CHAIN = 1,
    CAUSAL_DEPTH_DIRECT_CSR      = 2
};

#endif // IDEAM_NARRATIVES_CAUSAL_DEPTH_METADATA_ENUMS_DEFINED

/**
 * @brief Computes topological causal depth across Incident -> Causal_Condition -> Incident chains via `StencilView`.
 */
template <typename T = int32_t>
struct alignas(64) CausalDependencyDepthMetadataLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = StencilView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR | BufferLayoutType::ANY_SPATIAL;
    static constexpr DataType required_types              = DataType::INT32;

    // --- Explicit Spatial Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Causal Dependency Depth";
    static constexpr std::string_view ui_category  = "Events";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id                = INVALID_ID;
    uint32_t causal_cond_offset_buffer_id    = INVALID_ID;
    uint32_t causal_cond_count_buffer_id     = INVALID_ID;
    uint32_t condition_index_table_buffer_id = INVALID_ID;
    uint32_t condition_row_buffer_id         = INVALID_ID;
    uint32_t parent_csr_offsets_buffer_id    = INVALID_ID;
    uint32_t parent_csr_ids_buffer_id        = INVALID_ID;
    uint32_t incident_status_buffer_id       = INVALID_ID;
    uint32_t output_depth_buffer_id          = INVALID_ID;
    int32_t partition_id_base_offset         = 0;

    uint8_t resolution_mode                  = CAUSAL_DEPTH_INCIDENT_CHAIN;
    uint8_t max_causal_depth                 = 16u;
    uint8_t cycle_fallback_depth             = 255u;
    bool write_depth_to_lod_levels           = true;
    bool write_depth_to_partition_ids        = true;
    bool skip_completed_cause_ancestors      = false;
    uint8_t reserved_padding[18]             = {0};

    template <typename T_View>
    inline void configure_view(T_View &p_view, const TaskContextPOD &p_context, const GrantPartPOD *p_part) const noexcept {
        (void)p_view;
        (void)p_context;
        (void)p_part;
    }

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "target_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "causal_cond_offset_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "causal_cond_count_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_index_table_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_row_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "parent_csr_offsets_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "parent_csr_ids_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "incident_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "output_depth_buffer_id");
        narratives::detail::add_basic_ui_prop(
            props, "resolution_mode", godot::Variant::INT, CAUSAL_DEPTH_INCIDENT_CHAIN, godot::PROPERTY_HINT_ENUM,
            "Incident Causal Slice Chain:0,Condition Row Chain:1,Direct Parent CSR:2"
        );
        narratives::detail::add_basic_ui_prop(props, "max_causal_depth", godot::Variant::INT, 16, godot::PROPERTY_HINT_RANGE, "1,32,1");
        narratives::detail::add_basic_ui_prop(props, "cycle_fallback_depth", godot::Variant::INT, 255, godot::PROPERTY_HINT_RANGE, "0,255,1");
        narratives::detail::add_basic_ui_prop(props, "partition_id_base_offset", godot::Variant::INT, 0);
        narratives::detail::add_basic_ui_prop(props, "write_depth_to_lod_levels", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "write_depth_to_partition_ids", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "skip_completed_cause_ancestors", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (target_buffer_id != INVALID_ID)             return target_buffer_id;
        if (causal_cond_offset_buffer_id != INVALID_ID) return causal_cond_offset_buffer_id;
        if (condition_row_buffer_id != INVALID_ID)      return condition_row_buffer_id;
        return output_depth_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))                target_buffer_id                = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("causal_cond_offset_buffer_id"))    causal_cond_offset_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["causal_cond_offset_buffer_id"]));
        if (p_props.has("causal_cond_count_buffer_id"))     causal_cond_count_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["causal_cond_count_buffer_id"]));
        if (p_props.has("condition_index_table_buffer_id")) condition_index_table_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_index_table_buffer_id"]));
        if (p_props.has("condition_row_buffer_id"))         condition_row_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_row_buffer_id"]));
        if (p_props.has("parent_csr_offsets_buffer_id"))    parent_csr_offsets_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["parent_csr_offsets_buffer_id"]));
        if (p_props.has("parent_csr_ids_buffer_id"))        parent_csr_ids_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["parent_csr_ids_buffer_id"]));
        if (p_props.has("incident_status_buffer_id"))       incident_status_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["incident_status_buffer_id"]));
        if (p_props.has("output_depth_buffer_id"))          output_depth_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["output_depth_buffer_id"]));
        if (p_props.has("partition_id_base_offset"))        partition_id_base_offset        = static_cast<int32_t>(static_cast<int64_t>(p_props["partition_id_base_offset"]));
        if (p_props.has("resolution_mode"))                 resolution_mode                 = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["resolution_mode"]), 0, 2));
        if (p_props.has("max_causal_depth"))                max_causal_depth                = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["max_causal_depth"]), 1, 32));
        if (p_props.has("cycle_fallback_depth"))            cycle_fallback_depth            = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["cycle_fallback_depth"]), 0, 255));
        if (p_props.has("write_depth_to_lod_levels"))       write_depth_to_lod_levels       = static_cast<bool>(p_props["write_depth_to_lod_levels"]);
        if (p_props.has("write_depth_to_partition_ids"))    write_depth_to_partition_ids    = static_cast<bool>(p_props["write_depth_to_partition_ids"]);
        if (p_props.has("skip_completed_cause_ancestors"))  skip_completed_cause_ancestors  = static_cast<bool>(p_props["skip_completed_cause_ancestors"]);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context,
        T_View &p_view
    ) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, int32_t>) {
            if (r_selection.element_count == 0) return;

            const GrantPartPOD *coff_part = (causal_cond_offset_buffer_id != INVALID_ID)    ? p_context.get_grant_part(causal_cond_offset_buffer_id)    : nullptr;
            const GrantPartPOD *ccnt_part = (causal_cond_count_buffer_id != INVALID_ID)     ? p_context.get_grant_part(causal_cond_count_buffer_id)     : nullptr;
            const GrantPartPOD *idx_part  = (condition_index_table_buffer_id != INVALID_ID) ? p_context.get_grant_part(condition_index_table_buffer_id) : nullptr;
            const GrantPartPOD *crow_part = (condition_row_buffer_id != INVALID_ID)         ? p_context.get_grant_part(condition_row_buffer_id)         : nullptr;
            const GrantPartPOD *poff_part = (parent_csr_offsets_buffer_id != INVALID_ID)    ? p_context.get_grant_part(parent_csr_offsets_buffer_id)    : nullptr;
            const GrantPartPOD *pid_part  = (parent_csr_ids_buffer_id != INVALID_ID)        ? p_context.get_grant_part(parent_csr_ids_buffer_id)        : nullptr;
            const GrantPartPOD *ist_part  = (incident_status_buffer_id != INVALID_ID)       ? p_context.get_grant_part(incident_status_buffer_id)       : nullptr;
            const GrantPartPOD *out_part  = (output_depth_buffer_id != INVALID_ID)          ? p_context.get_grant_part(output_depth_buffer_id)          : nullptr;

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

            const ConditionEvaluationRowPOD *__restrict cond_rows = (crow_part && crow_part->raw_base_ptr && crow_part->element_stride == sizeof(ConditionEvaluationRowPOD))
                ? reinterpret_cast<const ConditionEvaluationRowPOD *>(crow_part->raw_base_ptr)
                : nullptr;
            const int64_t crow_cap = cond_rows ? static_cast<int64_t>(crow_part->capacity_bytes / sizeof(ConditionEvaluationRowPOD)) : 0;

            const uint32_t *__restrict p_offsets = (poff_part && poff_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(poff_part->raw_base_ptr)
                : nullptr;
            const int64_t poff_cap = p_offsets ? static_cast<int64_t>(poff_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint32_t *__restrict p_ids = (pid_part && pid_part->raw_base_ptr)
                ? reinterpret_cast<const uint32_t *>(pid_part->raw_base_ptr)
                : nullptr;
            const int64_t pid_cap = p_ids ? static_cast<int64_t>(pid_part->capacity_bytes / sizeof(uint32_t)) : 0;

            const uint8_t *__restrict ist_raw = (ist_part && ist_part->raw_base_ptr) ? ist_part->raw_base_ptr : nullptr;
            const uint32_t ist_stride         = ist_part ? ist_part->element_stride : 0u;
            const int64_t ist_cap             = (ist_part && ist_stride > 0u) ? static_cast<int64_t>(ist_part->capacity_bytes / ist_stride) : 0;

            uint8_t *__restrict out_raw = (out_part && out_part->raw_base_ptr) ? out_part->raw_base_ptr : nullptr;
            const uint32_t out_stride   = out_part ? out_part->element_stride : 0u;
            const int64_t out_cap       = (out_part && out_stride > 0u) ? static_cast<int64_t>(out_part->capacity_bytes / out_stride) : 0;

            auto read_count = [](const uint8_t *raw, uint32_t stride, int64_t cap, int64_t idx) noexcept -> uint32_t {
                if (!raw || idx < 0 || idx >= cap) return 0u;
                if (stride == sizeof(uint32_t)) return reinterpret_cast<const uint32_t *>(raw)[idx];
                if (stride == sizeof(uint16_t)) return static_cast<uint32_t>(reinterpret_cast<const uint16_t *>(raw)[idx]);
                return static_cast<uint32_t>(raw[idx]);
            };

            auto is_incident_completed = [&](uint32_t inc_id) noexcept -> bool {
                if (!skip_completed_cause_ancestors || !ist_raw || inc_id == INVALID_ID || static_cast<int64_t>(inc_id) >= ist_cap) {
                    return false;
                }
                const int8_t st = (ist_stride == sizeof(int32_t))
                    ? static_cast<int8_t>(reinterpret_cast<const int32_t *>(ist_raw)[inc_id])
                    : reinterpret_cast<const int8_t *>(ist_raw)[inc_id];
                return st == 2;
            };

            auto resolve_cause_incident_from_slot = [&](uint32_t slot) noexcept -> uint32_t {
                uint32_t cid = slot;
                if (cond_indices) {
                    if (static_cast<int64_t>(slot) >= idx_cap) return INVALID_ID;
                    cid = cond_indices[slot];
                }
                if (!cond_rows || cid == INVALID_ID || static_cast<int64_t>(cid) >= crow_cap) return INVALID_ID;
                const ConditionEvaluationRowPOD &row = cond_rows[cid];
                if (row.condition_type != CONDITION_TYPE_CAUSAL) return INVALID_ID;
                return row.resolved_subject_id;
            };

            auto compute_incident_depth = [&](auto &self, uint32_t inc_id, uint32_t *path_stack, uint8_t path_len) noexcept -> uint8_t {
                if (inc_id == INVALID_ID || is_incident_completed(inc_id)) return 0u;

                for (uint8_t k = 0u; k < path_len; ++k) {
                    if (path_stack[k] == inc_id) {
                        return cycle_fallback_depth;
                    }
                }
                if (path_len >= max_causal_depth) {
                    return max_causal_depth;
                }

                path_stack[path_len] = inc_id;
                const uint8_t next_len = static_cast<uint8_t>(path_len + 1u);
                const int64_t iidx     = static_cast<int64_t>(inc_id);

                uint8_t max_parent_depth = 0u;
                bool has_active_parent   = false;

                if (resolution_mode == CAUSAL_DEPTH_DIRECT_CSR && p_offsets && p_ids) {
                    if (iidx >= 0 && (iidx + 1) < poff_cap) {
                        const uint32_t start_e = p_offsets[iidx];
                        const uint32_t end_e   = std::min<uint32_t>(p_offsets[iidx + 1], static_cast<uint32_t>(pid_cap));
                        for (uint32_t e = start_e; e < end_e; ++e) {
                            const uint32_t parent_inc = p_ids[e];
                            if (parent_inc == INVALID_ID || is_incident_completed(parent_inc)) continue;
                            has_active_parent  = true;
                            const uint8_t pdep = self(self, parent_inc, path_stack, next_len);
                            if (pdep == cycle_fallback_depth) return cycle_fallback_depth;
                            if (pdep > max_parent_depth) max_parent_depth = pdep;
                        }
                    }
                } else if (c_offsets && ccnt_raw && cond_rows) {
                    if (iidx >= 0 && iidx < coff_cap && iidx < ccnt_cap) {
                        const uint32_t off = c_offsets[iidx];
                        const uint32_t cnt = read_count(ccnt_raw, ccnt_stride, ccnt_cap, iidx);
                        for (uint32_t k = 0u; k < cnt; ++k) {
                            const uint32_t parent_inc = resolve_cause_incident_from_slot(off + k);
                            if (parent_inc == INVALID_ID || is_incident_completed(parent_inc)) continue;
                            has_active_parent  = true;
                            const uint8_t pdep = self(self, parent_inc, path_stack, next_len);
                            if (pdep == cycle_fallback_depth) return cycle_fallback_depth;
                            if (pdep > max_parent_depth) max_parent_depth = pdep;
                        }
                    }
                }

                if (!has_active_parent) return 0u;
                return static_cast<uint8_t>(std::min<uint32_t>(static_cast<uint32_t>(max_parent_depth) + 1u, max_causal_depth));
            };

            auto stamp_row = [&](int64_t idx) noexcept {
                if (idx < 0 || idx >= r_selection.capacity) return;

                uint32_t path_stack[33];
                uint8_t depth = 0u;

                if (resolution_mode == CAUSAL_DEPTH_CONDITION_CHAIN && cond_rows && idx < crow_cap) {
                    const ConditionEvaluationRowPOD &row = cond_rows[idx];
                    if (row.condition_type == CONDITION_TYPE_CAUSAL && row.resolved_subject_id != INVALID_ID &&
                        !is_incident_completed(row.resolved_subject_id)) {
                        const uint8_t inc_dep = compute_incident_depth(compute_incident_depth, row.resolved_subject_id, path_stack, 0u);
                        depth = (inc_dep == cycle_fallback_depth)
                            ? cycle_fallback_depth
                            : static_cast<uint8_t>(std::min<uint32_t>(static_cast<uint32_t>(inc_dep) + 1u, max_causal_depth));
                    }
                } else {
                    depth = compute_incident_depth(compute_incident_depth, static_cast<uint32_t>(idx), path_stack, 0u);
                }

                if (write_depth_to_lod_levels && r_selection.lod_levels) {
                    r_selection.lod_levels[idx] = depth;
                }
                if (write_depth_to_partition_ids && r_selection.partition_ids) {
                    r_selection.partition_ids[idx] = static_cast<int64_t>(partition_id_base_offset) + static_cast<int64_t>(depth);
                }
                if (out_raw && idx < out_cap) {
                    if (out_stride == sizeof(int32_t)) {
                        reinterpret_cast<int32_t *>(out_raw)[idx] = static_cast<int32_t>(depth);
                    } else {
                        out_raw[idx] = depth;
                    }
                }
            };

            narratives::detail::iterate_selection(r_selection, r_selection.capacity, stamp_row);
        }
    }
};

static_assert(sizeof(CausalDependencyDepthMetadataLogic<>) == 64, "CausalDependencyDepthMetadataLogic must be exactly 64 bytes!");
static_assert(IsMetadataLogic<CausalDependencyDepthMetadataLogic<>>, "CausalDependencyDepthMetadataLogic must satisfy IsMetadataLogic.");

} // namespace ideam::core

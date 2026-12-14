#pragma once

/**
 * @file symbolic_reference_resolve_transform_logic.h
 * @brief IdeamNarratives Transform Task (`N3`): Resolves symbolic handles in conditions and relationship CSR edges.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/narreme_symbolic_similarity_transform_logic.h"
#include "core/narratives/transform_logic/role_best_fit_assignment_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_CONDITION_TABLE_POD_DEFINED
#define IDEAM_NARRATIVES_CONDITION_TABLE_POD_DEFINED

/** @brief DOD condition status mirroring `GameplayConditionStatus` / `NarremeConditionStatus`. */
enum NarremeConditionStatusDOD : int8_t {
    COND_STATUS_CANNOT_MEET = -2,
    COND_STATUS_NOT_MET     = -1,
    COND_STATUS_UNKNOWN     = 0,
    COND_STATUS_MET         = 1,
    COND_STATUS_PERMANENT   = 2
};

/** @brief Condition archetype identifiers stored in `ConditionEvaluationTableBuffer::condition_type`. */
enum NarrativeConditionType : uint8_t {
    CONDITION_TYPE_NARRATIVE = 0,
    CONDITION_TYPE_CAUSAL    = 1,
    CONDITION_TYPE_GAMEPLAY  = 2
};

/** @brief 16-byte CSR edge entry for `NarrativeRelationshipCSRBuffer`. */
struct alignas(16) RelationshipEdgePOD {
    uint32_t target_narreme_id        = INVALID_ID;
    uint32_t relationship_title_token = 0u;
    float affinity_weight             = 1.0f;
    uint32_t flags                    = 0u;
};

static_assert(sizeof(RelationshipEdgePOD) == 16, "RelationshipEdgePOD must be 16 bytes!");
static_assert(std::is_trivially_copyable_v<RelationshipEdgePOD>, "RelationshipEdgePOD must be trivially copyable!");

/** @brief 32-byte aligned row descriptor for `ConditionEvaluationTableBuffer`. */
struct alignas(32) ConditionEvaluationRowPOD {
    uint32_t condition_id        = INVALID_ID;
    uint32_t subject_id          = INVALID_ID;
    uint32_t object_id           = INVALID_ID;
    uint32_t resolved_subject_id = INVALID_ID;
    uint32_t resolved_object_id  = INVALID_ID;
    uint16_t predicate_op        = 0u;
    uint8_t condition_type       = CONDITION_TYPE_NARRATIVE;
    int8_t expected_status       = COND_STATUS_MET;
    int8_t current_status        = COND_STATUS_UNKNOWN;
    uint8_t subject_is_symbolic  = 0u;
    uint8_t object_is_symbolic   = 0u;
    uint8_t status_dirty_flag    = 0u;
    uint8_t reserved_pad[4]      = {0};
};

static_assert(sizeof(ConditionEvaluationRowPOD) == 32, "ConditionEvaluationRowPOD must be 32 bytes!");
static_assert(std::is_trivially_copyable_v<ConditionEvaluationRowPOD>, "ConditionEvaluationRowPOD must be trivially copyable!");

#endif // IDEAM_NARRATIVES_CONDITION_TABLE_POD_DEFINED

/**
 * @brief Substitutes symbolic handles with bound literal IDs in condition & relationship buffers.
 */
template <typename T = int32_t>
struct alignas(64) SymbolicReferenceResolveTransformLogic {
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

    static constexpr std::string_view display_name = "Symbolic Reference Resolve";
    static constexpr std::string_view ui_category  = "Casting";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t subject_id_buffer_id            = INVALID_ID;
    uint32_t object_id_buffer_id             = INVALID_ID;
    uint32_t resolved_subject_id_buffer_id   = INVALID_ID;
    uint32_t resolved_object_id_buffer_id    = INVALID_ID;
    uint32_t subject_is_symbolic_buffer_id   = INVALID_ID;
    uint32_t object_is_symbolic_buffer_id    = INVALID_ID;
    uint32_t condition_status_buffer_id      = INVALID_ID;
    uint32_t symbolic_to_literal_buffer_id   = INVALID_ID;
    uint32_t previous_literal_buffer_id      = INVALID_ID;
    uint32_t assignment_replace_buffer_id    = INVALID_ID;
    uint32_t relationship_edge_pod_buffer_id = INVALID_ID;
    uint32_t symbolic_title_token_buffer_id  = INVALID_ID;

    uint8_t replacement_policy               = NARRATIVE_REPLACE_THOROUGH;
    int8_t unresolved_status_fallback        = COND_STATUS_CANNOT_MEET;
    bool clear_symbolic_flag_in_place        = false;
    bool update_status_on_unresolved         = true;
    bool reset_status_to_unknown_on_rebind   = true;
    bool wake_rebound_conditions             = true;
    uint8_t reserved_padding[10]             = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "subject_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "object_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "resolved_subject_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "resolved_object_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "subject_is_symbolic_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "object_is_symbolic_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "symbolic_to_literal_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "previous_literal_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "assignment_replace_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "relationship_edge_pod_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "symbolic_title_token_buffer_id");
        narratives::detail::add_basic_ui_prop(props, "replacement_policy", godot::Variant::INT, NARRATIVE_REPLACE_THOROUGH, godot::PROPERTY_HINT_ENUM, "Replace Symbolic:0,Replace Literal:1,Replace Thorough:2");
        narratives::detail::add_basic_ui_prop(props, "unresolved_status_fallback", godot::Variant::INT, COND_STATUS_CANNOT_MEET, godot::PROPERTY_HINT_ENUM, "Cannot Meet:-2,Not Met:-1,Unknown:0");
        narratives::detail::add_basic_ui_prop(props, "clear_symbolic_flag_in_place", godot::Variant::BOOL, false);
        narratives::detail::add_basic_ui_prop(props, "update_status_on_unresolved", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "reset_status_to_unknown_on_rebind", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "wake_rebound_conditions", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (resolved_subject_id_buffer_id != INVALID_ID) return resolved_subject_id_buffer_id;
        if (subject_id_buffer_id != INVALID_ID)          return subject_id_buffer_id;
        if (resolved_object_id_buffer_id != INVALID_ID)  return resolved_object_id_buffer_id;
        return object_id_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("subject_id_buffer_id")) {
            subject_id_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["subject_id_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && subject_id_buffer_id == INVALID_ID) {
            subject_id_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("object_id_buffer_id"))             object_id_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["object_id_buffer_id"]));
        if (p_props.has("resolved_subject_id_buffer_id"))   resolved_subject_id_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["resolved_subject_id_buffer_id"]));
        if (p_props.has("resolved_object_id_buffer_id"))    resolved_object_id_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["resolved_object_id_buffer_id"]));
        if (p_props.has("subject_is_symbolic_buffer_id"))   subject_is_symbolic_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["subject_is_symbolic_buffer_id"]));
        if (p_props.has("object_is_symbolic_buffer_id"))    object_is_symbolic_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["object_is_symbolic_buffer_id"]));
        if (p_props.has("condition_status_buffer_id"))      condition_status_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_status_buffer_id"]));
        if (p_props.has("symbolic_to_literal_buffer_id"))   symbolic_to_literal_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["symbolic_to_literal_buffer_id"]));
        if (p_props.has("previous_literal_buffer_id"))      previous_literal_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["previous_literal_buffer_id"]));
        if (p_props.has("assignment_replace_buffer_id"))    assignment_replace_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["assignment_replace_buffer_id"]));
        if (p_props.has("relationship_edge_pod_buffer_id")) relationship_edge_pod_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["relationship_edge_pod_buffer_id"]));
        if (p_props.has("symbolic_title_token_buffer_id"))  symbolic_title_token_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["symbolic_title_token_buffer_id"]));
        if (p_props.has("replacement_policy"))              replacement_policy              = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["replacement_policy"]), 0, 2));
        if (p_props.has("unresolved_status_fallback"))      unresolved_status_fallback      = static_cast<int8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["unresolved_status_fallback"]), -2, 0));
        if (p_props.has("clear_symbolic_flag_in_place"))    clear_symbolic_flag_in_place    = static_cast<bool>(p_props["clear_symbolic_flag_in_place"]);
        if (p_props.has("update_status_on_unresolved"))     update_status_on_unresolved     = static_cast<bool>(p_props["update_status_on_unresolved"]);
        if (p_props.has("reset_status_to_unknown_on_rebind")) reset_status_to_unknown_on_rebind = static_cast<bool>(p_props["reset_status_to_unknown_on_rebind"]);
        if (p_props.has("wake_rebound_conditions"))         wake_rebound_conditions         = static_cast<bool>(p_props["wake_rebound_conditions"]);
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
            const GrantPartPOD *map_part = (symbolic_to_literal_buffer_id != INVALID_ID) ? p_context.get_grant_part(symbolic_to_literal_buffer_id) : nullptr;
            if (!map_part || !map_part->raw_base_ptr) return;

            const GrantPartPOD *sub_part   = (subject_id_buffer_id != INVALID_ID)            ? p_context.get_grant_part(subject_id_buffer_id)            : nullptr;
            const GrantPartPOD *obj_part   = (object_id_buffer_id != INVALID_ID)             ? p_context.get_grant_part(object_id_buffer_id)             : nullptr;
            const GrantPartPOD *rsub_part  = (resolved_subject_id_buffer_id != INVALID_ID)   ? p_context.get_grant_part(resolved_subject_id_buffer_id)   : sub_part;
            const GrantPartPOD *robj_part  = (resolved_object_id_buffer_id != INVALID_ID)    ? p_context.get_grant_part(resolved_object_id_buffer_id)    : obj_part;
            const GrantPartPOD *ssym_part  = (subject_is_symbolic_buffer_id != INVALID_ID)   ? p_context.get_grant_part(subject_is_symbolic_buffer_id)   : nullptr;
            const GrantPartPOD *osym_part  = (object_is_symbolic_buffer_id != INVALID_ID)    ? p_context.get_grant_part(object_is_symbolic_buffer_id)    : nullptr;
            const GrantPartPOD *cstat_part = (condition_status_buffer_id != INVALID_ID)      ? p_context.get_grant_part(condition_status_buffer_id)      : nullptr;
            const GrantPartPOD *prev_part  = (previous_literal_buffer_id != INVALID_ID)      ? p_context.get_grant_part(previous_literal_buffer_id)      : nullptr;
            const GrantPartPOD *rpol_part  = (assignment_replace_buffer_id != INVALID_ID)    ? p_context.get_grant_part(assignment_replace_buffer_id)    : nullptr;
            const GrantPartPOD *redg_part  = (relationship_edge_pod_buffer_id != INVALID_ID) ? p_context.get_grant_part(relationship_edge_pod_buffer_id) : nullptr;
            const GrantPartPOD *stit_part  = (symbolic_title_token_buffer_id != INVALID_ID)  ? p_context.get_grant_part(symbolic_title_token_buffer_id)  : nullptr;

            const int32_t *__restrict sym_to_lit = reinterpret_cast<const int32_t *>(map_part->raw_base_ptr);
            const int64_t map_cap                = static_cast<int64_t>(map_part->capacity_bytes / sizeof(int32_t));
            if (map_cap <= 0) return;

            const int32_t *__restrict prev_literals = (prev_part && prev_part->raw_base_ptr) ? reinterpret_cast<const int32_t *>(prev_part->raw_base_ptr) : nullptr;
            const int64_t prev_cap                  = prev_literals ? static_cast<int64_t>(prev_part->capacity_bytes / sizeof(int32_t)) : 0;
            const uint8_t *__restrict rpol_raw      = (rpol_part && rpol_part->raw_base_ptr) ? rpol_part->raw_base_ptr : nullptr;
            const uint32_t rpol_stride              = rpol_part ? rpol_part->element_stride : 0;
            const int64_t rpol_cap                  = (rpol_raw && rpol_stride > 0) ? static_cast<int64_t>(rpol_part->capacity_bytes / rpol_stride) : 0;
            const uint32_t *__restrict sym_tokens   = (stit_part && stit_part->raw_base_ptr) ? reinterpret_cast<const uint32_t *>(stit_part->raw_base_ptr) : nullptr;
            const int64_t stit_cap                  = sym_tokens ? static_cast<int64_t>(stit_part->capacity_bytes / sizeof(uint32_t)) : 0;

            auto get_slot_policy = [&](int64_t slot_idx) noexcept -> uint8_t {
                if (!rpol_raw || slot_idx < 0 || slot_idx >= rpol_cap) return replacement_policy;
                if (rpol_stride == sizeof(int32_t)) return static_cast<uint8_t>(reinterpret_cast<const int32_t *>(rpol_raw)[slot_idx]);
                return rpol_raw[slot_idx];
            };

            auto resolve_handle = [&](uint32_t raw_id, bool is_sym, bool &r_unresolved, bool &r_rebound) noexcept -> uint32_t {
                r_unresolved = false;
                r_rebound    = false;
                if (raw_id == INVALID_ID) return INVALID_ID;

                if (is_sym) {
                    const int64_t sidx = static_cast<int64_t>(raw_id);
                    if (sidx < 0 || sidx >= map_cap) {
                        r_unresolved = true;
                        return INVALID_ID;
                    }
                    const uint8_t pol = get_slot_policy(sidx);
                    if (pol == NARRATIVE_REPLACE_SYMBOLIC || pol == NARRATIVE_REPLACE_THOROUGH) {
                        const int32_t mapped = sym_to_lit[sidx];
                        if (mapped >= 0 && static_cast<uint32_t>(mapped) != INVALID_ID) {
                            r_rebound = true;
                            return static_cast<uint32_t>(mapped);
                        }
                        r_unresolved = true;
                        return INVALID_ID;
                    }
                    return raw_id;
                }

                if (prev_literals && prev_cap > 0) {
                    const int64_t scan_cnt = std::min<int64_t>(map_cap, prev_cap);
                    for (int64_t s = 0; s < scan_cnt; ++s) {
                        const int32_t prev_lit = prev_literals[s];
                        if (prev_lit >= 0 && static_cast<uint32_t>(prev_lit) == raw_id) {
                            const uint8_t pol = get_slot_policy(s);
                            if (pol == NARRATIVE_REPLACE_LITERAL || pol == NARRATIVE_REPLACE_THOROUGH) {
                                const int32_t new_lit = sym_to_lit[s];
                                r_rebound = true;
                                if (new_lit >= 0 && static_cast<uint32_t>(new_lit) != INVALID_ID) {
                                    return static_cast<uint32_t>(new_lit);
                                }
                                r_unresolved = true;
                                return INVALID_ID;
                            }
                        }
                    }
                }

                return raw_id;
            };

            const GrantPartPOD *primary_cond_part = rsub_part ? rsub_part : (sub_part ? sub_part : robj_part);
            if (primary_cond_part && primary_cond_part->raw_base_ptr) {
                const uint32_t *__restrict src_subjects = (sub_part && sub_part->raw_base_ptr) ? reinterpret_cast<const uint32_t *>(sub_part->raw_base_ptr) : nullptr;
                const uint32_t *__restrict src_objects  = (obj_part && obj_part->raw_base_ptr) ? reinterpret_cast<const uint32_t *>(obj_part->raw_base_ptr) : nullptr;
                uint32_t *__restrict dst_subjects       = (rsub_part && rsub_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(rsub_part->raw_base_ptr)     : nullptr;
                uint32_t *__restrict dst_objects        = (robj_part && robj_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(robj_part->raw_base_ptr)     : nullptr;

                uint8_t *__restrict ssym_raw = (ssym_part && ssym_part->raw_base_ptr) ? ssym_part->raw_base_ptr : nullptr;
                const uint32_t ssym_stride   = ssym_part ? ssym_part->element_stride : 0;
                const int64_t ssym_cap       = (ssym_raw && ssym_stride > 0) ? static_cast<int64_t>(ssym_part->capacity_bytes / ssym_stride) : 0;

                uint8_t *__restrict osym_raw = (osym_part && osym_part->raw_base_ptr) ? osym_part->raw_base_ptr : nullptr;
                const uint32_t osym_stride   = osym_part ? osym_part->element_stride : 0;
                const int64_t osym_cap       = (osym_raw && osym_stride > 0) ? static_cast<int64_t>(osym_part->capacity_bytes / osym_stride) : 0;

                uint8_t *__restrict cstat_raw = (cstat_part && cstat_part->raw_base_ptr) ? cstat_part->raw_base_ptr : nullptr;
                const uint32_t cstat_stride   = cstat_part ? cstat_part->element_stride : 0;
                const int64_t cstat_cap       = (cstat_raw && cstat_stride > 0) ? static_cast<int64_t>(cstat_part->capacity_bytes / cstat_stride) : 0;

                int64_t cond_count = static_cast<int64_t>(primary_cond_part->capacity_bytes / sizeof(uint32_t));
                if (sub_part)  cond_count = std::min<int64_t>(cond_count, static_cast<int64_t>(sub_part->capacity_bytes / sizeof(uint32_t)));
                if (rsub_part) cond_count = std::min<int64_t>(cond_count, static_cast<int64_t>(rsub_part->capacity_bytes / sizeof(uint32_t)));
                if (obj_part)  cond_count = std::min<int64_t>(cond_count, static_cast<int64_t>(obj_part->capacity_bytes / sizeof(uint32_t)));
                if (robj_part) cond_count = std::min<int64_t>(cond_count, static_cast<int64_t>(robj_part->capacity_bytes / sizeof(uint32_t)));

                auto read_flag = [](const uint8_t *raw, uint32_t stride, int64_t idx) noexcept -> bool {
                    if (!raw) return false;
                    if (stride == sizeof(uint32_t)) return reinterpret_cast<const uint32_t *>(raw)[idx] != 0u;
                    return raw[idx] != 0u;
                };

                auto clear_flag = [](uint8_t *raw, uint32_t stride, int64_t idx) noexcept {
                    if (!raw) return;
                    if (stride == sizeof(uint32_t)) reinterpret_cast<uint32_t *>(raw)[idx] = 0u;
                    else                            raw[idx] = 0u;
                };

                auto write_status = [&](int64_t idx, int8_t st) noexcept {
                    if (!cstat_raw || idx < 0 || idx >= cstat_cap) return;
                    if (cstat_stride == sizeof(int32_t)) reinterpret_cast<int32_t *>(cstat_raw)[idx] = static_cast<int32_t>(st);
                    else                                 reinterpret_cast<int8_t *>(cstat_raw)[idx] = st;
                };

                const bool sub_in_place    = (dst_subjects == src_subjects);
                const bool obj_in_place    = (dst_objects == src_objects);
                const uint32_t wake_buf_id = get_target_buffer_id();

                auto eval_condition = [&](int64_t idx) noexcept {
                    bool any_unresolved = false;
                    bool any_rebound    = false;

                    if (src_subjects && dst_subjects) {
                        const bool is_sym       = (idx < ssym_cap) ? read_flag(ssym_raw, ssym_stride, idx) : (!prev_literals);
                        bool unres = false, reb = false;
                        const uint32_t prev_val = dst_subjects[idx];
                        const uint32_t res_val  = resolve_handle(src_subjects[idx], is_sym, unres, reb);
                        dst_subjects[idx]       = res_val;
                        if (res_val != prev_val) any_rebound = true;
                        any_unresolved = any_unresolved || unres;
                        any_rebound    = any_rebound || reb;

                        if (sub_in_place && clear_symbolic_flag_in_place && reb && !unres && idx < ssym_cap) {
                            clear_flag(ssym_raw, ssym_stride, idx);
                        }
                    }

                    if (src_objects && dst_objects) {
                        const bool is_sym = (idx < osym_cap) ? read_flag(osym_raw, osym_stride, idx) : false;
                        if (src_objects[idx] != INVALID_ID || is_sym) {
                            bool unres = false, reb = false;
                            const uint32_t prev_val = dst_objects[idx];
                            const uint32_t res_val  = resolve_handle(src_objects[idx], is_sym, unres, reb);
                            dst_objects[idx]        = res_val;
                            if (res_val != prev_val) any_rebound = true;
                            any_unresolved = any_unresolved || unres;
                            any_rebound    = any_rebound || reb;

                            if (obj_in_place && clear_symbolic_flag_in_place && reb && !unres && idx < osym_cap) {
                                clear_flag(osym_raw, osym_stride, idx);
                            }
                        }
                    }

                    if (any_unresolved && update_status_on_unresolved) {
                        write_status(idx, unresolved_status_fallback);
                    } else if (any_rebound && reset_status_to_unknown_on_rebind) {
                        write_status(idx, COND_STATUS_UNKNOWN);
                    }

                    if (any_rebound && wake_rebound_conditions && wake_buf_id != INVALID_ID) {
                        p_context.queue_selection_command(wake_buf_id, idx);
                    }
                };

                if (cond_count > 0) {
                    narratives::detail::iterate_selection(primary_cond_part->selection, cond_count, eval_condition);
                }
            }

            if (redg_part && redg_part->raw_base_ptr) {
                RelationshipEdgePOD *__restrict edges = reinterpret_cast<RelationshipEdgePOD *>(redg_part->raw_base_ptr);
                const int64_t edge_cap = static_cast<int64_t>(redg_part->capacity_bytes / sizeof(RelationshipEdgePOD));
                if (edge_cap > 0) {
                    auto eval_edge = [&](int64_t eidx) noexcept {
                        RelationshipEdgePOD &edge = edges[eidx];
                        const bool edge_is_sym    = (edge.flags & 1u) != 0u;
                        bool unres = false, reb = false;

                        if (sym_tokens && edge.relationship_title_token != 0u) {
                            const int64_t tok_cnt = std::min<int64_t>(map_cap, stit_cap);
                            for (int64_t s = 0; s < tok_cnt; ++s) {
                                if (sym_tokens[s] == edge.relationship_title_token) {
                                    const uint8_t pol = get_slot_policy(s);
                                    if (pol == NARRATIVE_REPLACE_SYMBOLIC || pol == NARRATIVE_REPLACE_THOROUGH) {
                                        const int32_t mapped   = sym_to_lit[s];
                                        edge.target_narreme_id = (mapped >= 0) ? static_cast<uint32_t>(mapped) : INVALID_ID;
                                        return;
                                    }
                                }
                            }
                        }

                        const uint32_t resolved = resolve_handle(edge.target_narreme_id, edge_is_sym, unres, reb);
                        if (reb || unres) {
                            edge.target_narreme_id = resolved;
                            if (clear_symbolic_flag_in_place && !unres) {
                                edge.flags &= ~1u;
                            }
                        }
                    };
                    narratives::detail::iterate_selection(redg_part->selection, edge_cap, eval_edge);
                }
            }
        }
    }
};

static_assert(sizeof(SymbolicReferenceResolveTransformLogic<>) == 64, "SymbolicReferenceResolveTransformLogic must be exactly 64 bytes!");

} // namespace ideam::core

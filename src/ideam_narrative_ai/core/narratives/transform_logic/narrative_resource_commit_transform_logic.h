#pragma once

/**
 * @file narrative_resource_commit_transform_logic.h
 * @brief IdeamNarratives Transform Task (`N11`): Boundary snapshot sync & `NarrativeSignalCommandPOD` ring emission.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/gameplay_condition_bridge_transform_logic.h"
#include "core/narratives/transform_logic/incident_status_resolve_transform_logic.h"
#include "core/narratives/transform_logic/narreme_location_transfer_transform_logic.h"
#include "core/narratives/transform_logic/narreme_symbolic_similarity_transform_logic.h"
#include "core/narratives/transform_logic/plot_status_evaluate_transform_logic.h"
#include "core/narratives/transform_logic/role_best_fit_assignment_transform_logic.h"
#include "core/narratives/transform_logic/symbolic_reference_resolve_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_RESOURCE_COMMIT_POD_DEFINED
#define IDEAM_NARRATIVES_RESOURCE_COMMIT_POD_DEFINED

/** @brief Synchronization directions supported by `NarrativeResourceCommitTransformLogic` (N11). */
enum NarrativeCommitSyncMode : uint8_t {
    NARRATIVE_SYNC_COMMIT_TO_GODOT     = 0,
    NARRATIVE_SYNC_PULL_FROM_GODOT     = 1,
    NARRATIVE_SYNC_BUILD_SNAPSHOT_ONLY = 2
};

/** @brief Story signal type codes queued into `NarrativeSignalCommandPOD` for main-thread dispatch. */
enum NarrativeStorySignalType : uint8_t {
    STORY_SIGNAL_NONE                   = 0,
    STORY_SIGNAL_INCIDENT_HAPPENED      = 1,
    STORY_SIGNAL_INCIDENT_CANNOT_HAPPEN = 2,
    STORY_SIGNAL_PLOT_BEGUN             = 3,
    STORY_SIGNAL_PLOT_COMPLETED         = 4,
    STORY_SIGNAL_PLOT_CANNOT_COMPLETE   = 5,
    STORY_SIGNAL_PLOT_FAILED            = 6,
    STORY_SIGNAL_CONDITION_MET          = 7,
    STORY_SIGNAL_CONDITION_UNMET        = 8,
    STORY_SIGNAL_CONDITION_CANNOT_MEET  = 9,
    STORY_SIGNAL_CONDITION_UNKNOWN      = 10,
    STORY_SIGNAL_ROLE_FILLED            = 11,
    STORY_SIGNAL_ROLE_VACATED           = 12,
    STORY_SIGNAL_LOCATION_ENTERED       = 13,
    STORY_SIGNAL_LOCATION_EXITED        = 14,
    STORY_SIGNAL_PROP_TAKEN             = 15,
    STORY_SIGNAL_PROP_RELEASED          = 16,
    STORY_SIGNAL_PROP_LOST              = 17,
    STORY_SIGNAL_PROP_FOUND             = 18
};

/** @brief 16-byte deferred main-thread signal dispatch record. */
struct alignas(16) NarrativeSignalCommandPOD {
    uint32_t source_id     = INVALID_ID;
    uint32_t related_id    = INVALID_ID;
    int32_t status_payload = 0;
    uint8_t signal_type    = STORY_SIGNAL_NONE;
    uint8_t narreme_type   = NARREME_TYPE_ANY;
    uint16_t reserved      = 0u;
};

static_assert(sizeof(NarrativeSignalCommandPOD) == 16, "NarrativeSignalCommandPOD must be 16 bytes!");
static_assert(std::is_trivially_copyable_v<NarrativeSignalCommandPOD>, "NarrativeSignalCommandPOD must be trivially copyable!");

/** @brief 32-byte pointer-free boundary snapshot synchronizing DOD tables with Godot Narrative resources. */
struct alignas(32) NarrativeTelemetrySnapshotPOD {
    uint32_t narreme_id         = INVALID_ID;
    uint32_t location_id        = INVALID_ID;
    uint32_t possessor_id       = INVALID_ID;
    int32_t assigned_literal_id = -1;
    int32_t fit_score           = NARRATIVE_MAX_DISCREPANCY_SCORE;
    int8_t incident_status      = INCIDENT_STATUS_HAS_NOT_HAPPENED;
    int8_t plot_status          = PLOT_STATUS_NOT_BEGUN;
    int8_t condition_status     = COND_STATUS_UNKNOWN;
    uint8_t narreme_type        = NARREME_TYPE_CHARACTER;
    uint8_t dirty_mask          = 0u;
    bool valid                  = false;
    uint8_t reserved_pad[6]     = {0};
};

static_assert(sizeof(NarrativeTelemetrySnapshotPOD) == 32, "NarrativeTelemetrySnapshotPOD must be 32 bytes!");
static_assert(std::is_trivially_copyable_v<NarrativeTelemetrySnapshotPOD>, "NarrativeTelemetrySnapshotPOD must be trivially copyable!");

#endif // IDEAM_NARRATIVES_RESOURCE_COMMIT_POD_DEFINED

/**
 * @brief Synchronizes dirty DOD state into `NarrativeTelemetrySnapshotPOD` and queues `NarrativeSignalCommandPOD`s.
 */
template <typename T = int32_t>
struct alignas(64) NarrativeResourceCommitTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::INT32 | DataType::BYTE;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Narrative Resource Commit";
    static constexpr std::string_view ui_category  = "Boundary";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t incident_status_buffer_id            = INVALID_ID;
    uint32_t plot_status_buffer_id                = INVALID_ID;
    uint32_t condition_status_buffer_id           = INVALID_ID;
    uint32_t symbolic_to_literal_buffer_id        = INVALID_ID;
    uint32_t location_id_buffer_id                = INVALID_ID;
    uint32_t possessor_id_buffer_id               = INVALID_ID;
    uint32_t incident_transition_flags_buffer_id  = INVALID_ID;
    uint32_t plot_transition_flags_buffer_id      = INVALID_ID;
    uint32_t condition_transition_flags_buffer_id = INVALID_ID;
    uint32_t assignment_dirty_flags_buffer_id     = INVALID_ID;
    uint32_t spatial_transition_flags_buffer_id   = INVALID_ID;
    uint32_t telemetry_snapshot_buffer_id         = INVALID_ID;
    uint32_t signal_command_ring_buffer_id        = INVALID_ID;
    uint32_t ring_cursor_buffer_id                = INVALID_ID;

    uint8_t sync_mode                             = NARRATIVE_SYNC_COMMIT_TO_GODOT;
    bool queue_story_signals                      = true;
    bool clear_transition_bits                    = true;
    bool build_telemetry_snapshots                = true;
    bool commit_dirty_only                        = false;
    uint8_t reserved_padding[3]                   = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_basic_ui_prop(props, "sync_mode", godot::Variant::INT, NARRATIVE_SYNC_COMMIT_TO_GODOT, godot::PROPERTY_HINT_ENUM, "Commit To Godot:0,Pull From Godot:1,Build Snapshot Only:2");
        narratives::detail::add_buffer_ui_prop(props, "incident_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "plot_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_status_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "symbolic_to_literal_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "location_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "possessor_id_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "incident_transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "plot_transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "condition_transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "assignment_dirty_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "spatial_transition_flags_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "telemetry_snapshot_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "signal_command_ring_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "ring_cursor_buffer_id");
        narratives::detail::add_basic_ui_prop(props, "queue_story_signals", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "clear_transition_bits", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "build_telemetry_snapshots", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "commit_dirty_only", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (telemetry_snapshot_buffer_id != INVALID_ID)  return telemetry_snapshot_buffer_id;
        if (incident_status_buffer_id != INVALID_ID)     return incident_status_buffer_id;
        if (plot_status_buffer_id != INVALID_ID)         return plot_status_buffer_id;
        if (symbolic_to_literal_buffer_id != INVALID_ID) return symbolic_to_literal_buffer_id;
        return condition_status_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("incident_status_buffer_id")) {
            incident_status_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["incident_status_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && incident_status_buffer_id == INVALID_ID) {
            incident_status_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("plot_status_buffer_id"))                plot_status_buffer_id                = static_cast<uint32_t>(static_cast<int64_t>(p_props["plot_status_buffer_id"]));
        if (p_props.has("condition_status_buffer_id"))           condition_status_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_status_buffer_id"]));
        if (p_props.has("symbolic_to_literal_buffer_id"))        symbolic_to_literal_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["symbolic_to_literal_buffer_id"]));
        if (p_props.has("location_id_buffer_id"))                location_id_buffer_id                = static_cast<uint32_t>(static_cast<int64_t>(p_props["location_id_buffer_id"]));
        if (p_props.has("possessor_id_buffer_id"))               possessor_id_buffer_id               = static_cast<uint32_t>(static_cast<int64_t>(p_props["possessor_id_buffer_id"]));
        if (p_props.has("incident_transition_flags_buffer_id"))  incident_transition_flags_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["incident_transition_flags_buffer_id"]));
        if (p_props.has("plot_transition_flags_buffer_id"))      plot_transition_flags_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["plot_transition_flags_buffer_id"]));
        if (p_props.has("condition_transition_flags_buffer_id")) condition_transition_flags_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["condition_transition_flags_buffer_id"]));
        if (p_props.has("assignment_dirty_flags_buffer_id"))     assignment_dirty_flags_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["assignment_dirty_flags_buffer_id"]));
        if (p_props.has("spatial_transition_flags_buffer_id"))   spatial_transition_flags_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["spatial_transition_flags_buffer_id"]));
        if (p_props.has("telemetry_snapshot_buffer_id"))         telemetry_snapshot_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["telemetry_snapshot_buffer_id"]));
        if (p_props.has("signal_command_ring_buffer_id"))        signal_command_ring_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["signal_command_ring_buffer_id"]));
        if (p_props.has("ring_cursor_buffer_id"))                ring_cursor_buffer_id                = static_cast<uint32_t>(static_cast<int64_t>(p_props["ring_cursor_buffer_id"]));
        if (p_props.has("sync_mode"))                            sync_mode                            = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["sync_mode"]), 0, 2));
        if (p_props.has("queue_story_signals"))                  queue_story_signals                  = static_cast<bool>(p_props["queue_story_signals"]);
        if (p_props.has("clear_transition_bits"))                clear_transition_bits                = static_cast<bool>(p_props["clear_transition_bits"]);
        if (p_props.has("build_telemetry_snapshots"))            build_telemetry_snapshots            = static_cast<bool>(p_props["build_telemetry_snapshots"]);
        if (p_props.has("commit_dirty_only"))                    commit_dirty_only                    = static_cast<bool>(p_props["commit_dirty_only"]);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, int32_t> || std::is_same_v<T, uint8_t>) {
            const GrantPartPOD *ist_part  = (incident_status_buffer_id != INVALID_ID)            ? p_context.get_grant_part(incident_status_buffer_id)            : nullptr;
            const GrantPartPOD *pst_part  = (plot_status_buffer_id != INVALID_ID)                ? p_context.get_grant_part(plot_status_buffer_id)                : nullptr;
            const GrantPartPOD *cst_part  = (condition_status_buffer_id != INVALID_ID)           ? p_context.get_grant_part(condition_status_buffer_id)           : nullptr;
            const GrantPartPOD *s2l_part  = (symbolic_to_literal_buffer_id != INVALID_ID)        ? p_context.get_grant_part(symbolic_to_literal_buffer_id)        : nullptr;
            const GrantPartPOD *loc_part  = (location_id_buffer_id != INVALID_ID)                ? p_context.get_grant_part(location_id_buffer_id)                : nullptr;
            const GrantPartPOD *pos_part  = (possessor_id_buffer_id != INVALID_ID)               ? p_context.get_grant_part(possessor_id_buffer_id)               : nullptr;
            const GrantPartPOD *itrn_part = (incident_transition_flags_buffer_id != INVALID_ID)  ? p_context.get_grant_part(incident_transition_flags_buffer_id)  : nullptr;
            const GrantPartPOD *ptrn_part = (plot_transition_flags_buffer_id != INVALID_ID)      ? p_context.get_grant_part(plot_transition_flags_buffer_id)      : nullptr;
            const GrantPartPOD *ctrn_part = (condition_transition_flags_buffer_id != INVALID_ID) ? p_context.get_grant_part(condition_transition_flags_buffer_id) : nullptr;
            const GrantPartPOD *adrt_part = (assignment_dirty_flags_buffer_id != INVALID_ID)     ? p_context.get_grant_part(assignment_dirty_flags_buffer_id)     : nullptr;
            const GrantPartPOD *strn_part = (spatial_transition_flags_buffer_id != INVALID_ID)   ? p_context.get_grant_part(spatial_transition_flags_buffer_id)   : nullptr;
            const GrantPartPOD *tel_part  = (telemetry_snapshot_buffer_id != INVALID_ID)         ? p_context.get_grant_part(telemetry_snapshot_buffer_id)         : nullptr;
            const GrantPartPOD *srng_part = (signal_command_ring_buffer_id != INVALID_ID)        ? p_context.get_grant_part(signal_command_ring_buffer_id)        : nullptr;
            const GrantPartPOD *rcur_part = (ring_cursor_buffer_id != INVALID_ID)                ? p_context.get_grant_part(ring_cursor_buffer_id)                : nullptr;

            const GrantPartPOD *primary_part = tel_part ? tel_part : (ist_part ? ist_part : (pst_part ? pst_part : (s2l_part ? s2l_part : cst_part)));
            if (!primary_part || !primary_part->raw_base_ptr) return;

            uint8_t *__restrict ist_raw   = (ist_part && ist_part->raw_base_ptr) ? ist_part->raw_base_ptr : nullptr;
            const uint32_t ist_stride     = ist_part ? ist_part->element_stride : 0;
            const int64_t ist_cap         = (ist_raw && ist_stride > 0) ? static_cast<int64_t>(ist_part->capacity_bytes / ist_stride) : 0;

            uint8_t *__restrict pst_raw   = (pst_part && pst_part->raw_base_ptr) ? pst_part->raw_base_ptr : nullptr;
            const uint32_t pst_stride     = pst_part ? pst_part->element_stride : 0;
            const int64_t pst_cap         = (pst_raw && pst_stride > 0) ? static_cast<int64_t>(pst_part->capacity_bytes / pst_stride) : 0;

            uint8_t *__restrict cst_raw   = (cst_part && cst_part->raw_base_ptr) ? cst_part->raw_base_ptr : nullptr;
            const uint32_t cst_stride     = cst_part ? cst_part->element_stride : 0;
            const int64_t cst_cap         = (cst_raw && cst_stride > 0) ? static_cast<int64_t>(cst_part->capacity_bytes / cst_stride) : 0;

            int32_t *__restrict sym_to_lit = (s2l_part && s2l_part->raw_base_ptr) ? reinterpret_cast<int32_t *>(s2l_part->raw_base_ptr)  : nullptr;
            const int64_t s2l_cap          = sym_to_lit ? static_cast<int64_t>(s2l_part->capacity_bytes / sizeof(int32_t)) : 0;

            uint32_t *__restrict loc_ids   = (loc_part && loc_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(loc_part->raw_base_ptr) : nullptr;
            const int64_t loc_cap          = loc_ids ? static_cast<int64_t>(loc_part->capacity_bytes / sizeof(uint32_t)) : 0;

            uint32_t *__restrict pos_ids   = (pos_part && pos_part->raw_base_ptr) ? reinterpret_cast<uint32_t *>(pos_part->raw_base_ptr) : nullptr;
            const int64_t pos_cap          = pos_ids ? static_cast<int64_t>(pos_part->capacity_bytes / sizeof(uint32_t)) : 0;

            uint8_t *__restrict itrn_raw  = (itrn_part && itrn_part->raw_base_ptr) ? itrn_part->raw_base_ptr : nullptr;
            const uint32_t itrn_stride    = itrn_part ? itrn_part->element_stride : 0;
            const int64_t itrn_cap        = (itrn_raw && itrn_stride > 0) ? static_cast<int64_t>(itrn_part->capacity_bytes / itrn_stride) : 0;

            uint8_t *__restrict ptrn_raw  = (ptrn_part && ptrn_part->raw_base_ptr) ? ptrn_part->raw_base_ptr : nullptr;
            const uint32_t ptrn_stride    = ptrn_part ? ptrn_part->element_stride : 0;
            const int64_t ptrn_cap        = (ptrn_raw && ptrn_stride > 0) ? static_cast<int64_t>(ptrn_part->capacity_bytes / ptrn_stride) : 0;

            uint8_t *__restrict ctrn_raw  = (ctrn_part && ctrn_part->raw_base_ptr) ? ctrn_part->raw_base_ptr : nullptr;
            const uint32_t ctrn_stride    = ctrn_part ? ctrn_part->element_stride : 0;
            const int64_t ctrn_cap        = (ctrn_raw && ctrn_stride > 0) ? static_cast<int64_t>(ctrn_part->capacity_bytes / ctrn_stride) : 0;

            uint8_t *__restrict adrt_raw  = (adrt_part && adrt_part->raw_base_ptr) ? adrt_part->raw_base_ptr : nullptr;
            const uint32_t adrt_stride    = adrt_part ? adrt_part->element_stride : 0;
            const int64_t adrt_cap        = (adrt_raw && adrt_stride > 0) ? static_cast<int64_t>(adrt_part->capacity_bytes / adrt_stride) : 0;

            uint8_t *__restrict strn_raw  = (strn_part && strn_part->raw_base_ptr) ? strn_part->raw_base_ptr : nullptr;
            const uint32_t strn_stride    = strn_part ? strn_part->element_stride : 0;
            const int64_t strn_cap        = (strn_raw && strn_stride > 0) ? static_cast<int64_t>(strn_part->capacity_bytes / strn_stride) : 0;

            NarrativeTelemetrySnapshotPOD *__restrict telemetry = (tel_part && tel_part->raw_base_ptr)
                ? reinterpret_cast<NarrativeTelemetrySnapshotPOD *>(tel_part->raw_base_ptr)
                : nullptr;
            const int64_t tel_cap = telemetry ? static_cast<int64_t>(tel_part->capacity_bytes / sizeof(NarrativeTelemetrySnapshotPOD)) : 0;

            NarrativeSignalCommandPOD *__restrict sig_ring = (srng_part && srng_part->raw_base_ptr)
                ? reinterpret_cast<NarrativeSignalCommandPOD *>(srng_part->raw_base_ptr)
                : nullptr;
            const uint32_t ring_cap           = sig_ring ? static_cast<uint32_t>(srng_part->capacity_bytes / sizeof(NarrativeSignalCommandPOD)) : 0u;
            uint32_t *__restrict ring_cursors = (rcur_part && rcur_part->raw_base_ptr && rcur_part->capacity_bytes >= 2 * sizeof(uint32_t))
                ? reinterpret_cast<uint32_t *>(rcur_part->raw_base_ptr)
                : nullptr;
            uint32_t local_write_idx          = ring_cursors ? ring_cursors[1] : 0u;
            const uint32_t local_read_idx     = ring_cursors ? ring_cursors[0] : 0u;

            auto read_i8 = [](const uint8_t *raw, uint32_t stride, int64_t idx, int8_t fallback) noexcept -> int8_t {
                if (!raw || idx < 0) return fallback;
                if (stride == sizeof(int32_t)) return static_cast<int8_t>(reinterpret_cast<const int32_t *>(raw)[idx]);
                return reinterpret_cast<const int8_t *>(raw)[idx];
            };

            auto write_i8 = [](uint8_t *raw, uint32_t stride, int64_t idx, int8_t val) noexcept {
                if (!raw || idx < 0) return;
                if (stride == sizeof(int32_t)) reinterpret_cast<int32_t *>(raw)[idx] = static_cast<int32_t>(val);
                else                           reinterpret_cast<int8_t *>(raw)[idx]  = val;
            };

            auto read_u8 = [](const uint8_t *raw, uint32_t stride, int64_t idx) noexcept -> uint8_t {
                if (!raw || idx < 0) return 0u;
                if (stride == sizeof(uint32_t)) return static_cast<uint8_t>(reinterpret_cast<const uint32_t *>(raw)[idx]);
                return raw[idx];
            };

            auto clear_u8 = [](uint8_t *raw, uint32_t stride, int64_t idx) noexcept {
                if (!raw || idx < 0) return;
                if (stride == sizeof(uint32_t)) reinterpret_cast<uint32_t *>(raw)[idx] = 0u;
                else                            raw[idx] = 0u;
            };

            const int64_t elem_count = static_cast<int64_t>(
                primary_part->capacity_bytes / (primary_part->element_stride > 0 ? primary_part->element_stride : sizeof(T))
            );
            if (elem_count <= 0) return;

            if (sync_mode == NARRATIVE_SYNC_PULL_FROM_GODOT) {
                if (!telemetry) return;
                const int64_t pull_cap = std::min<int64_t>(elem_count, tel_cap);
                auto pull_row = [&](int64_t idx) noexcept {
                    const NarrativeTelemetrySnapshotPOD &snap = telemetry[idx];
                    if (!snap.valid) return;
                    if (ist_raw && idx < ist_cap)    write_i8(ist_raw, ist_stride, idx, snap.incident_status);
                    if (pst_raw && idx < pst_cap)    write_i8(pst_raw, pst_stride, idx, snap.plot_status);
                    if (cst_raw && idx < cst_cap)    write_i8(cst_raw, cst_stride, idx, snap.condition_status);
                    if (sym_to_lit && idx < s2l_cap) sym_to_lit[idx] = snap.assigned_literal_id;
                    if (loc_ids && idx < loc_cap)    loc_ids[idx]    = snap.location_id;
                    if (pos_ids && idx < pos_cap)    pos_ids[idx]    = snap.possessor_id;
                };
                narratives::detail::iterate_selection(primary_part->selection, pull_cap, pull_row);
                return;
            }

            auto push_signal = [&](uint32_t src_id, uint32_t rel_id, int32_t payload, uint8_t sig_type, uint8_t ntype) noexcept {
                if (!queue_story_signals || sync_mode == NARRATIVE_SYNC_BUILD_SNAPSHOT_ONLY || !sig_ring || ring_cap == 0u) return;
                NarrativeSignalCommandPOD cmd{src_id, rel_id, payload, sig_type, ntype, 0u};
                if (ring_cursors) {
                    const uint32_t next_w = (local_write_idx + 1u) % ring_cap;
                    if (next_w == local_read_idx) return;
                    sig_ring[local_write_idx % ring_cap] = cmd;
                    local_write_idx = next_w;
                } else if (local_write_idx < ring_cap) {
                    sig_ring[local_write_idx++] = cmd;
                }
            };

            const bool should_clear = clear_transition_bits && (sync_mode == NARRATIVE_SYNC_COMMIT_TO_GODOT);

            auto commit_row = [&](int64_t idx) noexcept {
                const uint32_t uid = static_cast<uint32_t>(idx);
                const uint8_t itrn = (idx < itrn_cap) ? read_u8(itrn_raw, itrn_stride, idx) : 0u;
                const uint8_t ptrn = (idx < ptrn_cap) ? read_u8(ptrn_raw, ptrn_stride, idx) : 0u;
                const uint8_t ctrn = (idx < ctrn_cap) ? read_u8(ctrn_raw, ctrn_stride, idx) : 0u;
                const uint8_t adrt = (idx < adrt_cap) ? read_u8(adrt_raw, adrt_stride, idx) : 0u;
                const uint8_t strn = (idx < strn_cap) ? read_u8(strn_raw, strn_stride, idx) : 0u;

                const uint8_t combined_dirty = static_cast<uint8_t>(
                    (itrn != 0u ? 1u : 0u) |
                    (ptrn != 0u ? 2u : 0u) |
                    (ctrn != 0u ? 4u : 0u) |
                    (adrt != 0u ? 8u : 0u) |
                    (strn != 0u ? 16u : 0u)
                );

                if (commit_dirty_only && combined_dirty == 0u) return;

                const int8_t inc_st  = (idx < ist_cap) ? read_i8(ist_raw, ist_stride, idx, INCIDENT_STATUS_HAS_NOT_HAPPENED) : INCIDENT_STATUS_HAS_NOT_HAPPENED;
                const int8_t plt_st  = (idx < pst_cap) ? read_i8(pst_raw, pst_stride, idx, PLOT_STATUS_NOT_BEGUN)           : PLOT_STATUS_NOT_BEGUN;
                const int8_t cnd_st  = (idx < cst_cap) ? read_i8(cst_raw, cst_stride, idx, COND_STATUS_UNKNOWN)             : COND_STATUS_UNKNOWN;
                const int32_t asg_id = (sym_to_lit && idx < s2l_cap) ? sym_to_lit[idx] : -1;
                const uint32_t loc_v = (loc_ids && idx < loc_cap)    ? loc_ids[idx]    : INVALID_ID;
                const uint32_t pos_v = (pos_ids && idx < pos_cap)    ? pos_ids[idx]    : INVALID_ID;

                if (build_telemetry_snapshots && telemetry && idx < tel_cap) {
                    NarrativeTelemetrySnapshotPOD &snap = telemetry[idx];
                    snap.narreme_id          = uid;
                    snap.location_id         = loc_v;
                    snap.possessor_id        = pos_v;
                    snap.assigned_literal_id = asg_id;
                    snap.incident_status     = inc_st;
                    snap.plot_status         = plt_st;
                    snap.condition_status    = cnd_st;
                    snap.dirty_mask          = combined_dirty;
                    snap.valid               = true;
                }

                if (itrn != 0u) {
                    if ((itrn & INCIDENT_TRANSITION_HAPPENED) != 0u)      push_signal(uid, INVALID_ID, inc_st, STORY_SIGNAL_INCIDENT_HAPPENED, NARREME_TYPE_INCIDENT);
                    if ((itrn & INCIDENT_TRANSITION_CANNOT_HAPPEN) != 0u) push_signal(uid, INVALID_ID, inc_st, STORY_SIGNAL_INCIDENT_CANNOT_HAPPEN, NARREME_TYPE_INCIDENT);
                    if (should_clear) clear_u8(itrn_raw, itrn_stride, idx);
                }

                if (ptrn != 0u) {
                    if ((ptrn & PLOT_TRANSITION_BEGUN) != 0u)           push_signal(uid, INVALID_ID, plt_st, STORY_SIGNAL_PLOT_BEGUN, NARREME_TYPE_PLOT);
                    if ((ptrn & PLOT_TRANSITION_COMPLETED) != 0u)       push_signal(uid, INVALID_ID, plt_st, STORY_SIGNAL_PLOT_COMPLETED, NARREME_TYPE_PLOT);
                    if ((ptrn & PLOT_TRANSITION_CANNOT_COMPLETE) != 0u) push_signal(uid, INVALID_ID, plt_st, STORY_SIGNAL_PLOT_CANNOT_COMPLETE, NARREME_TYPE_PLOT);
                    if ((ptrn & PLOT_TRANSITION_FAILED) != 0u)          push_signal(uid, INVALID_ID, plt_st, STORY_SIGNAL_PLOT_FAILED, NARREME_TYPE_PLOT);
                    if (should_clear) clear_u8(ptrn_raw, ptrn_stride, idx);
                }

                if (ctrn != 0u) {
                    if ((ctrn & COND_TRANSITION_MET) != 0u)            push_signal(uid, INVALID_ID, cnd_st, STORY_SIGNAL_CONDITION_MET, NARREME_TYPE_ANY);
                    if ((ctrn & COND_TRANSITION_UNMET) != 0u)          push_signal(uid, INVALID_ID, cnd_st, STORY_SIGNAL_CONDITION_UNMET, NARREME_TYPE_ANY);
                    if ((ctrn & COND_TRANSITION_CANNOT_MEET) != 0u)    push_signal(uid, INVALID_ID, cnd_st, STORY_SIGNAL_CONDITION_CANNOT_MEET, NARREME_TYPE_ANY);
                    if ((ctrn & COND_TRANSITION_BECAME_UNKNOWN) != 0u) push_signal(uid, INVALID_ID, cnd_st, STORY_SIGNAL_CONDITION_UNKNOWN, NARREME_TYPE_ANY);
                    if (should_clear) clear_u8(ctrn_raw, ctrn_stride, idx);
                }

                if (adrt != 0u) {
                    const uint32_t rel_lit = (asg_id >= 0) ? static_cast<uint32_t>(asg_id) : INVALID_ID;
                    if ((adrt & ASSIGNMENT_DIRTY_VACATED) != 0u) push_signal(uid, rel_lit, asg_id, STORY_SIGNAL_ROLE_VACATED, NARREME_TYPE_NARRATIVE);
                    if ((adrt & ASSIGNMENT_DIRTY_FILLED) != 0u)  push_signal(uid, rel_lit, asg_id, STORY_SIGNAL_ROLE_FILLED, NARREME_TYPE_NARRATIVE);
                    if (should_clear) clear_u8(adrt_raw, adrt_stride, idx);
                }

                if (strn != 0u) {
                    if ((strn & SPATIAL_TRANSITION_LOCATION_EXITED) != 0u)  push_signal(uid, loc_v, 0, STORY_SIGNAL_LOCATION_EXITED, NARREME_TYPE_CHARACTER);
                    if ((strn & SPATIAL_TRANSITION_LOCATION_ENTERED) != 0u) push_signal(uid, loc_v, 0, STORY_SIGNAL_LOCATION_ENTERED, NARREME_TYPE_CHARACTER);
                    if ((strn & SPATIAL_TRANSITION_PROP_TAKEN) != 0u)       push_signal(uid, pos_v, 0, STORY_SIGNAL_PROP_TAKEN, NARREME_TYPE_PROP);
                    if ((strn & SPATIAL_TRANSITION_PROP_RELEASED) != 0u)    push_signal(uid, pos_v, 0, STORY_SIGNAL_PROP_RELEASED, NARREME_TYPE_PROP);
                    if ((strn & SPATIAL_TRANSITION_PROP_LOST) != 0u)        push_signal(uid, INVALID_ID, 0, STORY_SIGNAL_PROP_LOST, NARREME_TYPE_PROP);
                    if ((strn & SPATIAL_TRANSITION_PROP_FOUND) != 0u)       push_signal(uid, pos_v, 0, STORY_SIGNAL_PROP_FOUND, NARREME_TYPE_PROP);
                    if (should_clear) clear_u8(strn_raw, strn_stride, idx);
                }
            };

            narratives::detail::iterate_selection(primary_part->selection, elem_count, commit_row);

            if (ring_cursors) {
                ring_cursors[1] = local_write_idx;
            } else if (srng_part && !ring_cursors && queue_story_signals && sync_mode != NARRATIVE_SYNC_BUILD_SNAPSHOT_ONLY) {
                const_cast<GrantPartPOD *>(srng_part)->selection.element_count = static_cast<int64_t>(local_write_idx);
            }
        }
    }
};

static_assert(sizeof(NarrativeResourceCommitTransformLogic<>) == 64, "NarrativeResourceCommitTransformLogic must be exactly 64 bytes!");

} // namespace ideam::core

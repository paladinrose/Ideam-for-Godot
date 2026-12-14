#pragma once

/**
 * @file relationship_graph_traversal_query_logic.h
 * @brief IdeamNarratives Query Task (`N14`): CSR `Relationship` graph traversal selection filtering.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/bridge_view.h"
#include "core/memory/views/strategies.h"
#include "core/narratives/narratives_task_helpers.h"
#include "core/narratives/transform_logic/symbolic_reference_resolve_transform_logic.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

#ifndef IDEAM_NARRATIVES_RELATIONSHIP_GRAPH_QUERY_ENUMS_DEFINED
#define IDEAM_NARRATIVES_RELATIONSHIP_GRAPH_QUERY_ENUMS_DEFINED

/** @brief CSR graph traversal query modes for `RelationshipGraphTraversalQueryLogic` (N14). */
enum RelationshipTraversalQueryMode : uint8_t {
    REL_QUERY_OUTGOING_TO_TARGET     = 0,
    REL_QUERY_INCOMING_FROM_SOURCE   = 1,
    REL_QUERY_CONNECTED_TO_SELECTION = 2,
    REL_QUERY_HAS_ANY_MATCHING_EDGE  = 3,
    REL_QUERY_MUTUAL_RECIPROCAL_EDGE = 4
};

#endif // IDEAM_NARRATIVES_RELATIONSHIP_GRAPH_QUERY_ENUMS_DEFINED

/**
 * @brief Traverses `NarrativeRelationshipCSRBuffer` edges to select or cull connected Narremes.
 */
template <typename T = int32_t>
struct alignas(64) RelationshipGraphTraversalQueryLogic {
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

    static constexpr std::string_view display_name = "Relationship Graph Traversal";
    static constexpr std::string_view ui_category  = "Relationships";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id                   = INVALID_ID;
    uint32_t relationship_row_offsets_buffer_id = INVALID_ID;
    uint32_t relationship_edges_buffer_id       = INVALID_ID;
    uint32_t source_selection_buffer_id         = INVALID_ID;
    uint32_t narreme_type_buffer_id             = INVALID_ID;
    uint32_t required_relationship_token        = 0u;
    uint32_t source_or_target_narreme_id        = INVALID_ID;
    int16_t min_affinity_weight                 = -32768;
    int16_t max_affinity_weight                 = 32767;
    uint16_t required_edge_flags                = 0u;
    uint16_t min_matching_degree                = 1u;

    uint8_t traversal_mode                      = REL_QUERY_OUTGOING_TO_TARGET;
    uint8_t max_traversal_hops                  = 1u;
    uint8_t allowed_narreme_type_mask           = 0x3Fu;
    bool exclude_anchor_self                    = true;
    bool negate_result                          = false;
    uint8_t reserved_padding[23]                = {0};

    template <typename T_View>
    inline void configure_view(T_View &p_view, const TaskContextPOD &p_context, const GrantPartPOD *p_part) const noexcept {
        (void)p_part;
        if constexpr (requires { p_view.bind_secondary(p_part); }) {
            const uint32_t sec_id = (source_selection_buffer_id != INVALID_ID)
                ? source_selection_buffer_id
                : ((relationship_row_offsets_buffer_id != INVALID_ID) ? relationship_row_offsets_buffer_id : get_target_buffer_id());
            if (const GrantPartPOD *sec_part = p_context.get_grant_part(sec_id)) {
                p_view.bind_secondary(sec_part);
            }
        }
    }

    static godot::Array get_ui_properties() {
        godot::Array props;
        narratives::detail::add_buffer_ui_prop(props, "target_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "relationship_row_offsets_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "relationship_edges_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "source_selection_buffer_id");
        narratives::detail::add_buffer_ui_prop(props, "narreme_type_buffer_id");
        narratives::detail::add_basic_ui_prop(
            props, "traversal_mode", godot::Variant::INT, REL_QUERY_OUTGOING_TO_TARGET, godot::PROPERTY_HINT_ENUM,
            "Outgoing Edge To Target:0,Incoming From Source (Multi-Hop):1,Connected To Source Selection:2,Has Minimum Matching Degree:3,Mutual Reciprocal Edge:4"
        );
        narratives::detail::add_basic_ui_prop(props, "required_relationship_token", godot::Variant::INT, 0);
        narratives::detail::add_basic_ui_prop(props, "source_or_target_narreme_id", godot::Variant::INT);
        narratives::detail::add_basic_ui_prop(props, "min_affinity_weight", godot::Variant::INT, -32768, godot::PROPERTY_HINT_RANGE, "-32768,32767,1");
        narratives::detail::add_basic_ui_prop(props, "max_affinity_weight", godot::Variant::INT, 32767, godot::PROPERTY_HINT_RANGE, "-32768,32767,1");
        narratives::detail::add_basic_ui_prop(props, "required_edge_flags", godot::Variant::INT, 0);
        narratives::detail::add_basic_ui_prop(props, "min_matching_degree", godot::Variant::INT, 1, godot::PROPERTY_HINT_RANGE, "1,64,1");
        narratives::detail::add_basic_ui_prop(props, "max_traversal_hops", godot::Variant::INT, 1, godot::PROPERTY_HINT_RANGE, "1,4,1");
        narratives::detail::add_basic_ui_prop(
            props, "allowed_narreme_type_mask", godot::Variant::INT, 0x3F, godot::PROPERTY_HINT_FLAGS,
            "Character,Prop,Location,Incident,Plot,Narrative"
        );
        narratives::detail::add_basic_ui_prop(props, "exclude_anchor_self", godot::Variant::BOOL, true);
        narratives::detail::add_basic_ui_prop(props, "negate_result", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (target_buffer_id != INVALID_ID)                   return target_buffer_id;
        if (relationship_row_offsets_buffer_id != INVALID_ID) return relationship_row_offsets_buffer_id;
        return narreme_type_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))                   target_buffer_id                   = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("relationship_row_offsets_buffer_id")) relationship_row_offsets_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["relationship_row_offsets_buffer_id"]));
        if (p_props.has("relationship_edges_buffer_id"))       relationship_edges_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["relationship_edges_buffer_id"]));
        if (p_props.has("source_selection_buffer_id"))         source_selection_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["source_selection_buffer_id"]));
        if (p_props.has("narreme_type_buffer_id"))             narreme_type_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["narreme_type_buffer_id"]));
        if (p_props.has("required_relationship_token"))        required_relationship_token        = static_cast<uint32_t>(static_cast<int64_t>(p_props["required_relationship_token"]));
        if (p_props.has("source_or_target_narreme_id"))        source_or_target_narreme_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["source_or_target_narreme_id"]));
        if (p_props.has("min_affinity_weight"))                min_affinity_weight                = static_cast<int16_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["min_affinity_weight"]), -32768, 32767));
        if (p_props.has("max_affinity_weight"))                max_affinity_weight                = static_cast<int16_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["max_affinity_weight"]), -32768, 32767));
        if (p_props.has("required_edge_flags"))                required_edge_flags                = static_cast<uint16_t>(static_cast<int64_t>(p_props["required_edge_flags"]));
        if (p_props.has("min_matching_degree"))                min_matching_degree                = static_cast<uint16_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["min_matching_degree"]), 1, 65535));
        if (p_props.has("traversal_mode"))                     traversal_mode                     = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["traversal_mode"]), 0, 4));
        if (p_props.has("max_traversal_hops"))                 max_traversal_hops                 = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["max_traversal_hops"]), 1, 4));
        if (p_props.has("allowed_narreme_type_mask"))          allowed_narreme_type_mask          = static_cast<uint8_t>(static_cast<int64_t>(p_props["allowed_narreme_type_mask"]) & 0x3F);
        if (p_props.has("exclude_anchor_self"))                exclude_anchor_self                = static_cast<bool>(p_props["exclude_anchor_self"]);
        if (p_props.has("negate_result"))                      negate_result                      = static_cast<bool>(p_props["negate_result"]);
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

            const GrantPartPOD *off_part  = (relationship_row_offsets_buffer_id != INVALID_ID) ? p_context.get_grant_part(relationship_row_offsets_buffer_id) : nullptr;
            const GrantPartPOD *edg_part  = (relationship_edges_buffer_id != INVALID_ID)       ? p_context.get_grant_part(relationship_edges_buffer_id)       : nullptr;
            const GrantPartPOD *ssel_part = (source_selection_buffer_id != INVALID_ID)         ? p_context.get_grant_part(source_selection_buffer_id)         : nullptr;
            const GrantPartPOD *typ_part  = (narreme_type_buffer_id != INVALID_ID)             ? p_context.get_grant_part(narreme_type_buffer_id)             : nullptr;

            if (!off_part || !off_part->raw_base_ptr || !edg_part || !edg_part->raw_base_ptr) return;

            const uint32_t *__restrict csr_offsets = reinterpret_cast<const uint32_t *>(off_part->raw_base_ptr);
            const int64_t off_cap = static_cast<int64_t>(off_part->capacity_bytes / sizeof(uint32_t));

            const RelationshipEdgePOD *__restrict csr_edges = (edg_part->element_stride == sizeof(RelationshipEdgePOD))
                ? reinterpret_cast<const RelationshipEdgePOD *>(edg_part->raw_base_ptr)
                : nullptr;
            const int64_t edg_cap = csr_edges ? static_cast<int64_t>(edg_part->capacity_bytes / sizeof(RelationshipEdgePOD)) : 0;
            if (!csr_edges) return;

            const MemoryBufferSelectionPOD *src_sel = (source_selection_buffer_id != INVALID_ID)
                ? p_context.get_selection(source_selection_buffer_id)
                : (ssel_part ? &ssel_part->selection : nullptr);

            const uint8_t *__restrict typ_raw = (typ_part && typ_part->raw_base_ptr) ? typ_part->raw_base_ptr : nullptr;
            const uint32_t typ_stride         = typ_part ? typ_part->element_stride : 0u;
            const int64_t typ_cap             = (typ_part && typ_stride > 0u) ? static_cast<int64_t>(typ_part->capacity_bytes / typ_stride) : 0;

            auto edge_matches_criteria = [&](const RelationshipEdgePOD &edge) noexcept -> bool {
                if (edge.target_narreme_id == INVALID_ID) return false;
                if (required_relationship_token != 0u && edge.relationship_title_token != required_relationship_token) {
                    return false;
                }
                if (edge.affinity_weight < static_cast<float>(min_affinity_weight) ||
                    edge.affinity_weight > static_cast<float>(max_affinity_weight)) {
                    return false;
                }
                if (required_edge_flags != 0u && (edge.flags & required_edge_flags) != required_edge_flags) {
                    return false;
                }
                return true;
            };

            auto has_direct_edge = [&](uint32_t from_id, uint32_t to_id) noexcept -> bool {
                const int64_t fidx = static_cast<int64_t>(from_id);
                if (fidx < 0 || (fidx + 1) >= off_cap) return false;
                const uint32_t start_e = csr_offsets[fidx];
                const uint32_t end_e   = std::min<uint32_t>(csr_offsets[fidx + 1], static_cast<uint32_t>(edg_cap));
                for (uint32_t e = start_e; e < end_e; ++e) {
                    const RelationshipEdgePOD &edge = csr_edges[e];
                    if (edge.target_narreme_id == to_id && edge_matches_criteria(edge)) {
                        return true;
                    }
                }
                return false;
            };

            auto is_in_source_selection = [&](uint32_t nid) noexcept -> bool {
                if (!src_sel || nid == INVALID_ID) return false;
                const int64_t nidx = static_cast<int64_t>(nid);
                if (nidx < 0 || nidx >= src_sel->capacity) return false;
                if (src_sel->mode == SelectionMode::DENSE && src_sel->data.bitset) {
                    return (src_sel->data.bitset[nidx >> 6] & (1ULL << (nidx & 63))) != 0ULL;
                }
                if (src_sel->mode == SelectionMode::SPARSE && src_sel->data.indices) {
                    for (int64_t i = 0; i < src_sel->element_count; ++i) {
                        if (src_sel->data.indices[i] == nidx) return true;
                    }
                    return false;
                }
                if (src_sel->mode == SelectionMode::RANGE) {
                    return nidx >= src_sel->start_index && nidx < (src_sel->start_index + src_sel->element_count);
                }
                return false;
            };

            uint32_t reachable_nodes[64];
            int32_t reachable_count = 0;
            if (traversal_mode == REL_QUERY_INCOMING_FROM_SOURCE && source_or_target_narreme_id != INVALID_ID) {
                uint8_t reachable_depths[64];
                int32_t q_head = 0;
                reachable_nodes[reachable_count]  = source_or_target_narreme_id;
                reachable_depths[reachable_count] = 0u;
                ++reachable_count;

                while (q_head < reachable_count) {
                    const uint32_t u  = reachable_nodes[q_head];
                    const uint8_t dep = reachable_depths[q_head];
                    ++q_head;

                    if (dep >= max_traversal_hops) continue;
                    const int64_t uidx = static_cast<int64_t>(u);
                    if (uidx < 0 || (uidx + 1) >= off_cap) continue;

                    const uint32_t start_e = csr_offsets[uidx];
                    const uint32_t end_e   = std::min<uint32_t>(csr_offsets[uidx + 1], static_cast<uint32_t>(edg_cap));
                    for (uint32_t e = start_e; e < end_e; ++e) {
                        const RelationshipEdgePOD &edge = csr_edges[e];
                        if (!edge_matches_criteria(edge)) continue;
                        const uint32_t v = edge.target_narreme_id;
                        bool seen = false;
                        for (int32_t k = 0; k < reachable_count; ++k) {
                            if (reachable_nodes[k] == v) {
                                seen = true;
                                break;
                            }
                        }
                        if (!seen && reachable_count < 64) {
                            reachable_nodes[reachable_count]  = v;
                            reachable_depths[reachable_count] = static_cast<uint8_t>(dep + 1u);
                            ++reachable_count;
                        }
                    }
                }
            }

            auto eval_row = [&](int64_t idx) noexcept -> bool {
                const uint32_t uid = static_cast<uint32_t>(idx);
                if (exclude_anchor_self && source_or_target_narreme_id != INVALID_ID && uid == source_or_target_narreme_id &&
                    traversal_mode != REL_QUERY_HAS_ANY_MATCHING_EDGE) {
                    return negate_result;
                }

                if (typ_raw && idx >= 0 && idx < typ_cap && allowed_narreme_type_mask != 0u) {
                    const uint8_t ntype = (typ_stride == sizeof(uint32_t))
                        ? static_cast<uint8_t>(reinterpret_cast<const uint32_t *>(typ_raw)[idx])
                        : typ_raw[idx];
                    if (ntype < 6u && ((allowed_narreme_type_mask & (1u << ntype)) == 0u)) {
                        return negate_result;
                    }
                }

                bool match = false;
                switch (static_cast<RelationshipTraversalQueryMode>(traversal_mode)) {
                    case REL_QUERY_OUTGOING_TO_TARGET: {
                        if (source_or_target_narreme_id != INVALID_ID) {
                            match = has_direct_edge(uid, source_or_target_narreme_id);
                        }
                        break;
                    }
                    case REL_QUERY_INCOMING_FROM_SOURCE: {
                        if (max_traversal_hops <= 1u && source_or_target_narreme_id != INVALID_ID) {
                            match = has_direct_edge(source_or_target_narreme_id, uid);
                        } else {
                            for (int32_t k = (exclude_anchor_self ? 1 : 0); k < reachable_count; ++k) {
                                if (reachable_nodes[k] == uid) {
                                    match = true;
                                    break;
                                }
                            }
                        }
                        break;
                    }
                    case REL_QUERY_CONNECTED_TO_SELECTION: {
                        if (idx >= 0 && (idx + 1) < off_cap) {
                            const uint32_t start_e = csr_offsets[idx];
                            const uint32_t end_e   = std::min<uint32_t>(csr_offsets[idx + 1], static_cast<uint32_t>(edg_cap));
                            for (uint32_t e = start_e; e < end_e; ++e) {
                                const RelationshipEdgePOD &edge = csr_edges[e];
                                if (edge_matches_criteria(edge) && is_in_source_selection(edge.target_narreme_id)) {
                                    match = true;
                                    break;
                                }
                            }
                        }
                        break;
                    }
                    case REL_QUERY_HAS_ANY_MATCHING_EDGE: {
                        if (idx >= 0 && (idx + 1) < off_cap) {
                            const uint32_t start_e = csr_offsets[idx];
                            const uint32_t end_e   = std::min<uint32_t>(csr_offsets[idx + 1], static_cast<uint32_t>(edg_cap));
                            uint16_t count = 0u;
                            for (uint32_t e = start_e; e < end_e; ++e) {
                                if (edge_matches_criteria(csr_edges[e])) {
                                    if (++count >= min_matching_degree) {
                                        match = true;
                                        break;
                                    }
                                }
                            }
                        }
                        break;
                    }
                    case REL_QUERY_MUTUAL_RECIPROCAL_EDGE: {
                        if (source_or_target_narreme_id != INVALID_ID) {
                            match = has_direct_edge(uid, source_or_target_narreme_id) &&
                                    has_direct_edge(source_or_target_narreme_id, uid);
                        }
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

static_assert(sizeof(RelationshipGraphTraversalQueryLogic<>) == 64, "RelationshipGraphTraversalQueryLogic must be exactly 64 bytes!");
static_assert(IsQueryLogic<RelationshipGraphTraversalQueryLogic<>>, "RelationshipGraphTraversalQueryLogic must satisfy IsQueryLogic.");

} // namespace ideam::core

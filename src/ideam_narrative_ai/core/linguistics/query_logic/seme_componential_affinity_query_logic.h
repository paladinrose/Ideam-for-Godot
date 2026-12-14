#pragma once

/**
 * @file seme_componential_affinity_query_logic.h
 * @brief `IdeamLinguistics` Query Task (`LNG3`): Hybrid symbolic + Tversky/Jaccard seme affinity query.
 *
 * Matches candidate `SememeDescriptorPOD` / `LinguisticProfilePOD` rows against `LING_QUERY_CONTEXT_POD`
 * (`[0]` = required/query descriptor, `[1]` = excluded seme descriptor), writes scores to
 * `LING_SEMEME_AFFINITY_SCORE`, and filters sparse selection indices.
 *
 * @note Alignment & Layout: `alignas(64)`, 64 bytes, trivially copyable.
 */

#include "core/linguistics/linguistics_task_helpers.h"
#include "core/linguistics/semantic_lexicon_core.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/sparse_set_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

template <
    typename T = float,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SparseSetView
>
struct alignas(64) SemeComponentialAffinityQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::NONE;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types =
        DataType::INT32 | DataType::INT64 | DataType::FLOAT32 | DataType::BYTE;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Seme Componential Affinity & Tag Match Query";
    static constexpr std::string_view ui_category  = "Linguistics/SemanticQuery";

    uint32_t target_buffer_id                  = INVALID_ID;
    uint32_t sememe_descriptor_pod_buffer_id   = INVALID_ID;
    uint32_t query_context_pod_buffer_id       = INVALID_ID;
    uint32_t sememe_affinity_score_buffer_id   = INVALID_ID;
    uint64_t inline_required_symbolic_mask64   = 0ULL;
    uint64_t inline_excluded_symbolic_mask64   = 0ULL;
    float    threshold                         = 0.35f;
    float    nuclear_weight                    = 0.75f;
    float    peripheral_weight                 = 0.25f;
    bool     use_tversky_asymmetric_metric     = false;
    bool     require_all_symbolic_nuclear_bits = false;
    uint8_t  reserved_padding[18]              = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        linguistics::detail::add_buffer_ui_prop(props, "target_buffer_id");
        linguistics::detail::add_buffer_ui_prop(props, "sememe_descriptor_pod_buffer_id");
        linguistics::detail::add_buffer_ui_prop(props, "query_context_pod_buffer_id");
        linguistics::detail::add_buffer_ui_prop(props, "sememe_affinity_score_buffer_id");
        linguistics::detail::add_basic_ui_prop(
            props, "threshold", godot::Variant::FLOAT, 0.35, godot::PROPERTY_HINT_RANGE, "0.0,1.0,0.01"
        );
        linguistics::detail::add_basic_ui_prop(
            props, "use_tversky_asymmetric_metric", godot::Variant::BOOL, false
        );
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        if (target_buffer_id != INVALID_ID)                return target_buffer_id;
        if (sememe_affinity_score_buffer_id != INVALID_ID) return sememe_affinity_score_buffer_id;
        return sememe_descriptor_pod_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))                  target_buffer_id                  = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("sememe_descriptor_pod_buffer_id"))   sememe_descriptor_pod_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["sememe_descriptor_pod_buffer_id"]));
        if (p_props.has("query_context_pod_buffer_id"))       query_context_pod_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["query_context_pod_buffer_id"]));
        if (p_props.has("query_mask_buffer_id"))              query_context_pod_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["query_mask_buffer_id"]));
        if (p_props.has("sememe_affinity_score_buffer_id"))   sememe_affinity_score_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["sememe_affinity_score_buffer_id"]));
        if (p_props.has("inline_required_symbolic_mask64"))   inline_required_symbolic_mask64   = static_cast<uint64_t>(static_cast<int64_t>(p_props["inline_required_symbolic_mask64"]));
        if (p_props.has("inline_excluded_symbolic_mask64"))   inline_excluded_symbolic_mask64   = static_cast<uint64_t>(static_cast<int64_t>(p_props["inline_excluded_symbolic_mask64"]));
        if (p_props.has("threshold"))                         threshold                         = static_cast<float>(static_cast<double>(p_props["threshold"]));
        if (p_props.has("nuclear_weight"))                    nuclear_weight                    = static_cast<float>(static_cast<double>(p_props["nuclear_weight"]));
        if (p_props.has("peripheral_weight"))                 peripheral_weight                 = static_cast<float>(static_cast<double>(p_props["peripheral_weight"]));
        if (p_props.has("use_tversky_asymmetric_metric"))     use_tversky_asymmetric_metric     = static_cast<bool>(p_props["use_tversky_asymmetric_metric"]);
        if (p_props.has("require_all_symbolic_nuclear_bits")) require_all_symbolic_nuclear_bits = static_cast<bool>(p_props["require_all_symbolic_nuclear_bits"]);
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        const GrantPartPOD *cand_part  = p_ctx.get_grant_part(sememe_descriptor_pod_buffer_id);
        const GrantPartPOD *query_part = p_ctx.get_grant_part(query_context_pod_buffer_id);
        const GrantPartPOD *score_part = p_ctx.get_grant_part(sememe_affinity_score_buffer_id);
        const GrantPartPOD *tgt_part   = p_ctx.get_grant_part(get_target_buffer_id());

        if (!cand_part || !cand_part->raw_base_ptr) return;

        const auto *candidates = reinterpret_cast<const SememeDescriptorPOD *>(cand_part->raw_base_ptr);
        const size_t cand_cap  = cand_part->capacity_bytes / sizeof(SememeDescriptorPOD);

        SememeDescriptorPOD query_desc{};
        SememeDescriptorPOD excluded_desc{};
        if (query_part && query_part->raw_base_ptr && query_part->capacity_bytes >= sizeof(SememeDescriptorPOD)) {
            const auto *q_pods = reinterpret_cast<const SememeDescriptorPOD *>(query_part->raw_base_ptr);
            query_desc = q_pods[0];
            if (query_part->capacity_bytes >= 2u * sizeof(SememeDescriptorPOD)) {
                excluded_desc = q_pods[1];
            }
        }
        query_desc.nuclear_seme_words[0]    |= inline_required_symbolic_mask64;
        excluded_desc.nuclear_seme_words[0] |= inline_excluded_symbolic_mask64;

        auto *scores = (score_part && score_part->raw_base_ptr)
            ? reinterpret_cast<float *>(score_part->raw_base_ptr)
            : nullptr;
        const size_t score_cap = scores ? (score_part->capacity_bytes / sizeof(float)) : 0u;

        MemoryBufferSelectionPOD *sel = tgt_part ? const_cast<MemoryBufferSelectionPOD *>(&tgt_part->selection) : nullptr;
        int64_t out_sparse_count = 0;

        for (size_t i = 0; i < cand_cap; ++i) {
            const SememeDescriptorPOD &cand = candidates[i];
            float aff = 0.0f;

            const bool is_excluded = (excluded_desc.nuclear_seme_words[0] != 0ULL) &&
                                     ((cand.nuclear_seme_words[0] & excluded_desc.nuclear_seme_words[0]) != 0ULL);
            const bool missing_req = require_all_symbolic_nuclear_bits &&
                                     ((cand.nuclear_seme_words[0] & query_desc.nuclear_seme_words[0]) != query_desc.nuclear_seme_words[0]);

            if (!is_excluded && !missing_req) {
                if (use_tversky_asymmetric_metric) {
                    aff = SemanticLexiconCore::compute_descriptor_tversky_affinity(
                        query_desc, cand, nuclear_weight, peripheral_weight
                    );
                } else {
                    aff = SemanticLexiconCore::compute_descriptor_affinity(
                        query_desc, cand, nuclear_weight, peripheral_weight
                    );
                }
            }

            if (scores && i < score_cap) {
                scores[i] = aff;
            }

            if (sel && sel->data.indices && static_cast<int64_t>(i) < sel->capacity) {
                const bool passes = (aff >= threshold);
                if constexpr (Op == QueryOp::ADD) {
                    if (passes && out_sparse_count < sel->capacity) {
                        sel->data.indices[out_sparse_count++] = static_cast<int64_t>(i);
                    }
                } else {
                    if (passes && out_sparse_count < sel->capacity) {
                        sel->data.indices[out_sparse_count++] = static_cast<int64_t>(i);
                    }
                }
            }
        }

        if (sel && sel->data.indices) {
            sel->element_count = out_sparse_count;
        }
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const noexcept {
        (void)r_selection;
        T_ActiveView &mut_view = const_cast<T_ActiveView &>(p_view);
        execute<Op, T_ActiveView, T_ActiveStrategy>(p_ctx, mut_view);
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_query(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        execute<Op, T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }
};

static_assert(sizeof(SemeComponentialAffinityQueryLogic<>) == 64, "SemeComponentialAffinityQueryLogic must be 64 bytes!");
static_assert(std::is_trivially_copyable_v<SemeComponentialAffinityQueryLogic<>>, "SemeComponentialAffinityQueryLogic must be trivially copyable!");
static_assert(IsQueryLogic<SemeComponentialAffinityQueryLogic<>>, "SemeComponentialAffinityQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

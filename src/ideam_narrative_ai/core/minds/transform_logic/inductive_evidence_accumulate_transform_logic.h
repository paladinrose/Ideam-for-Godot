#pragma once

/**
 * @file inductive_evidence_accumulate_transform_logic.h
 * @brief IdeamMinds Transform Task (`MND7`): Asymptotic inductive evidence strength accumulation.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/atomic_view.h"
#include "core/memory/views/strategies.h"
#include "core/minds/mind_common.h"
#include "core/minds/minds_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <typename T = float>
struct alignas(64) InductiveEvidenceAccumulateTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = AtomicView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::NONE;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::FLOAT32 | DataType::INT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Inductive Evidence Accumulate";
    static constexpr std::string_view ui_category  = "Minds/Reasoning";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id                    = INVALID_ID;
    uint32_t belief_confidence_buffer_id         = INVALID_ID;
    uint32_t belief_catalogued_fact_id_buffer_id = INVALID_ID;
    uint32_t evidence_pod_buffer_id              = INVALID_ID;
    uint32_t observation_pod_buffer_id           = INVALID_ID;
    float base_evidence_step                     = 0.12f;
    float cogence_multiplier                     = 1.0f;
    float max_inductive_confidence               = 0.99f;
    uint8_t reserved_padding[32]                 = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        minds::detail::add_buffer_ui_prop(props, "target_buffer_id");
        minds::detail::add_buffer_ui_prop(props, "belief_confidence_buffer_id");
        minds::detail::add_buffer_ui_prop(props, "belief_catalogued_fact_id_buffer_id");
        minds::detail::add_buffer_ui_prop(props, "evidence_pod_buffer_id");
        minds::detail::add_buffer_ui_prop(props, "observation_pod_buffer_id");
        minds::detail::add_basic_ui_prop(props, "base_evidence_step", godot::Variant::FLOAT, 0.12f, godot::PROPERTY_HINT_RANGE, "0.0,1.0,0.01");
        return props;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))                    target_buffer_id                    = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("belief_confidence_buffer_id"))         belief_confidence_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["belief_confidence_buffer_id"]));
        if (p_props.has("belief_catalogued_fact_id_buffer_id")) belief_catalogued_fact_id_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["belief_catalogued_fact_id_buffer_id"]));
        if (p_props.has("evidence_pod_buffer_id"))              evidence_pod_buffer_id              = static_cast<uint32_t>(static_cast<int64_t>(p_props["evidence_pod_buffer_id"]));
        if (p_props.has("observation_pod_buffer_id"))           observation_pod_buffer_id           = static_cast<uint32_t>(static_cast<int64_t>(p_props["observation_pod_buffer_id"]));
        if (p_props.has("base_evidence_step"))                  base_evidence_step                  = static_cast<float>(static_cast<double>(p_props["base_evidence_step"]));
        if (p_props.has("cogence_multiplier"))                  cogence_multiplier                  = static_cast<float>(static_cast<double>(p_props["cogence_multiplier"]));
        if (p_props.has("max_inductive_confidence"))            max_inductive_confidence            = static_cast<float>(static_cast<double>(p_props["max_inductive_confidence"]));
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        if (target_buffer_id != INVALID_ID)            return target_buffer_id;
        if (belief_confidence_buffer_id != INVALID_ID) return belief_confidence_buffer_id;
        return evidence_pod_buffer_id;
    }

    template <typename T_View, typename T_Strategy>
    inline void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        (void)p_view;
        const GrantPartPOD *conf_part = p_context.get_grant_part(belief_confidence_buffer_id);
        const GrantPartPOD *cfid_part = p_context.get_grant_part(belief_catalogued_fact_id_buffer_id);
        const GrantPartPOD *ev_part   = p_context.get_grant_part(evidence_pod_buffer_id);

        if (!conf_part || !conf_part->raw_base_ptr) return;

        auto *confs          = reinterpret_cast<float *>(conf_part->raw_base_ptr);
        const int64_t b_cap  = static_cast<int64_t>(conf_part->capacity_bytes / sizeof(float));
        const auto *cat_fids = (cfid_part && cfid_part->raw_base_ptr) ? reinterpret_cast<const uint32_t *>(cfid_part->raw_base_ptr) : nullptr;
        auto *ev_rows        = (ev_part && ev_part->raw_base_ptr)     ? reinterpret_cast<EvidencePod *>(ev_part->raw_base_ptr)      : nullptr;
        const int64_t ev_cap = ev_rows ? static_cast<int64_t>(ev_part->capacity_bytes / sizeof(EvidencePod)) : 0;

        for (int64_t i = 0; i < b_cap; ++i) {
            const uint32_t fid = cat_fids ? cat_fids[i] : static_cast<uint32_t>(i + 1);
            float strength     = base_evidence_step;
            float cogence      = cogence_multiplier;

            if (ev_rows && ev_cap > 0) {
                for (int64_t e = 0; e < ev_cap; ++e) {
                    if (ev_rows[e].target_fact_id == fid) {
                        ++ev_rows[e].sample_count;
                        strength = std::max(strength, ev_rows[e].strength);
                        cogence  = ev_rows[e].cogence * cogence_multiplier;
                        break;
                    }
                }
            }

            const float delta = std::clamp(strength * cogence, 0.0f, 1.0f);
            confs[i] = std::clamp(confs[i] + (max_inductive_confidence - confs[i]) * delta, 0.0f, max_inductive_confidence);
        }
    }
};

static_assert(sizeof(InductiveEvidenceAccumulateTransformLogic<>) == 64, "InductiveEvidenceAccumulateTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<InductiveEvidenceAccumulateTransformLogic<>>, "InductiveEvidenceAccumulateTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core

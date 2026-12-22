#pragma once

/**
 * @file sdf_collider_rebake_budget_query_logic.h
 * @brief Rate-limited `QueryLogic` gating `render_tier_flags::NEEDS_PHYSICS_REBAKE` entities
 *        so live SDF carving never causes VR frame hitches when feeding
 *        `CollisionShapeMeshSyncTransformLogic` / `JoltConvexAndHeightmapShapeSyncTransformLogic`.
 *
 * Uses zero sibling-pack includes — reads only Tier 0 `core/primitives/render_tier_contract.h`
 * and `MemoryBufferSelectionPOD::group_masks[]`.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/physics/physics_task_helpers.h"
#include "core/primitives/render_tier_contract.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ideam::core {

/**
 * @brief Selects at most `max_rebakes_per_frame` closest/highest-priority entities with `NEEDS_PHYSICS_REBAKE`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) SDFColliderRebakeBudgetQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "SDF Collider Rebake Budget Gate";
    static constexpr std::string_view ui_category  = "Physics/Queries";

    static constexpr size_t kMaxBudgetSlots = 32u;

    // --- Strictly 64-Byte Cache-Aligned State ---
    uint32_t position_buffer_id    = INVALID_ID; // 4B
    uint32_t max_rebakes_per_frame = 2u;         // 4B
    float    viewer_x              = 0.0f;       // 4B
    float    viewer_y              = 0.0f;       // 4B -> 16B
    float    viewer_z              = 0.0f;       // 4B
    float    hero_distance_bonus   = 100.0f;     // 4B (lowers effective distance score for HERO_LIGHT_PRIORITY/FORCE_LIVE_SDF)
    uint8_t  clear_flag_on_admit   = 1u;         // 1B
    uint8_t  reserved_pad[39]      = {0u};       // 39B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        godot::Dictionary bp;
        bp["name"]        = "position_buffer_id";
        bp["type"]        = godot::Variant::INT;
        bp["hint_string"] = "buffer_option";
        props.push_back(bp);

        godot::Dictionary mp;
        mp["name"] = "max_rebakes_per_frame";
        mp["type"] = godot::Variant::INT;
        props.push_back(mp);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("position_buffer_id"))    position_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        else if (p_props.has("target_buffer_id")) position_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("max_rebakes_per_frame")) max_rebakes_per_frame = static_cast<uint32_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["max_rebakes_per_frame"]), 1, kMaxBudgetSlots));
        if (p_props.has("viewer_x"))              viewer_x              = static_cast<float>(static_cast<double>(p_props["viewer_x"]));
        if (p_props.has("viewer_y"))              viewer_y              = static_cast<float>(static_cast<double>(p_props["viewer_y"]));
        if (p_props.has("viewer_z"))              viewer_z              = static_cast<float>(static_cast<double>(p_props["viewer_z"]));
        if (p_props.has("hero_distance_bonus"))   hero_distance_bonus   = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["hero_distance_bonus"])));
        if (p_props.has("clear_flag_on_admit"))   clear_flag_on_admit   = static_cast<bool>(p_props["clear_flag_on_admit"]) ? 1u : 0u;
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const noexcept {
        (void)p_view;
        const GrantPartPOD *pos_part = physics::detail::resolve_primary_grant_part(p_ctx, position_buffer_id);
        if (!pos_part || !pos_part->raw_base_ptr || !r_selection.group_masks) {
            return;
        }
        const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
        const int64_t count = std::min<int64_t>(
            r_selection.capacity,
            static_cast<int64_t>(pos_part->capacity_bytes / stride)
        );
        const size_t budget = std::min<size_t>(std::max<uint32_t>(1u, max_rebakes_per_frame), kMaxBudgetSlots);

        struct Candidate {
            int64_t idx   = -1;
            float   score = 1.0e30f; // Lower score = higher priority
        };
        std::array<Candidate, kMaxBudgetSlots> best{};
        size_t best_count = 0u;

        for (int64_t i = 0; i < count; ++i) {
            const uint32_t mask = r_selection.group_masks[i];
            if ((mask & render_tier_flags::NEEDS_PHYSICS_REBAKE) == 0u) {
                continue;
            }
            godot::Vector3 pos;
            std::memcpy(&pos, pos_part->raw_base_ptr + static_cast<size_t>(i) * stride, sizeof(godot::Vector3));
            const float dx = pos.x - viewer_x;
            const float dy = pos.y - viewer_y;
            const float dz = pos.z - viewer_z;
            float score = std::sqrt(dx * dx + dy * dy + dz * dz);
            if ((mask & (render_tier_flags::HERO_LIGHT_PRIORITY | render_tier_flags::FORCE_LIVE_SDF)) != 0u) {
                score -= hero_distance_bonus;
            }

            if (best_count < budget) {
                best[best_count++] = {i, score};
            } else {
                size_t worst = 0u;
                for (size_t k = 1u; k < best_count; ++k) {
                    if (best[k].score > best[worst].score) {
                        worst = k;
                    }
                }
                if (score < best[worst].score) {
                    best[worst] = {i, score};
                }
            }
        }

        // First mark all non-admitted as false, then admitted as true
        for (int64_t i = 0; i < count; ++i) {
            bool admitted = false;
            for (size_t k = 0u; k < best_count; ++k) {
                if (best[k].idx == i) {
                    admitted = true;
                    break;
                }
            }
            physics::detail::apply_query_selection_match<Op>(r_selection, p_ctx, position_buffer_id, i, admitted);
            if (admitted && clear_flag_on_admit != 0u) {
                r_selection.group_masks[i] &= ~render_tier_flags::NEEDS_PHYSICS_REBAKE;
            }
        }
    }
};

static_assert(sizeof(SDFColliderRebakeBudgetQueryLogic<>) == 64, "SDFColliderRebakeBudgetQueryLogic must be 64 bytes.");
static_assert(IsQueryLogic<SDFColliderRebakeBudgetQueryLogic<>>, "SDFColliderRebakeBudgetQueryLogic must satisfy IsQueryLogic.");

} // namespace ideam::core

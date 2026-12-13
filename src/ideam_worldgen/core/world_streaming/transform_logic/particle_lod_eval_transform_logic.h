#pragma once

/**
 * @file particle_lod_eval_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic (`WS8`) for `IdeamWorldStreaming`.
 *
 * Evaluates cell residency, camera distance, frustum culling, active-emitter budgets,
 * and prewarm/amount-ratio LOD parameters for `ParticleEmitterPOD` entries.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/world_streaming/world_streaming_render_common.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) ParticleLodEvalTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types =
        DataType::BYTE | DataType::INT32 | DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "WS8 Particle Emitter LOD & Budget Eval";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id             = INVALID_ID; ///< `PARTICLE_EMITTER_POD` (`ParticleEmitterPOD`)
    uint32_t particle_pool_buffer_id      = INVALID_ID; ///< `PARTICLE_POOL_POD`
    uint32_t cell_record_buffer_id        = INVALID_ID; ///< `CELL_RECORD_POD`
    uint32_t cell_channel_state_buffer_id = INVALID_ID; ///< `CELL_CHANNEL_STATE_POD`
    uint32_t frustum_buffer_id            = INVALID_ID; ///< `FRUSTUM_POD`
    uint32_t config_buffer_id             = INVALID_ID; ///< `CONFIG_POD`
    uint32_t particle_channel_id          = 0u;
    uint8_t  reserved_padding[36]         = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "particle_pool_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_record_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_channel_state_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "frustum_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "particle_channel_id", godot::Variant::INT, static_cast<int64_t>(0));
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))             target_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("particle_pool_buffer_id"))      particle_pool_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["particle_pool_buffer_id"]));
        if (p_props.has("cell_record_buffer_id"))        cell_record_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_record_buffer_id"]));
        if (p_props.has("cell_channel_state_buffer_id")) cell_channel_state_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_channel_state_buffer_id"]));
        if (p_props.has("frustum_buffer_id"))            frustum_buffer_id            = static_cast<uint32_t>(static_cast<int64_t>(p_props["frustum_buffer_id"]));
        if (p_props.has("config_buffer_id"))             config_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        if (p_props.has("particle_channel_id"))          particle_channel_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["particle_channel_id"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;

        size_t emitter_cap = 0, pool_cap = 0, cell_cap = 0, state_cap = 0, frustum_cap = 0, cfg_cap = 0;
        auto *emitters       = worldgen::detail::resolve_worldgen_buffer_ptr<ParticleEmitterPOD>(p_ctx, target_buffer_id, emitter_cap);
        auto *pools          = worldgen::detail::resolve_worldgen_buffer_ptr<ParticlePoolPOD>(p_ctx, particle_pool_buffer_id, pool_cap);
        const auto *cells    = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellRecordPOD>(p_ctx, cell_record_buffer_id, cell_cap);
        const auto *states   = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellChannelStatePOD>(p_ctx, cell_channel_state_buffer_id, state_cap);
        const auto *frustums = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingFrustumPOD>(p_ctx, frustum_buffer_id, frustum_cap);
        const auto *configs  = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        if (!emitters || !pools) {
            return;
        }
        if (p_ctx.manager) {
            if (const MemoryBufferPOD *ebuf = p_ctx.manager->get_buffer(target_buffer_id)) {
                emitter_cap = static_cast<size_t>(std::max<int64_t>(0, ebuf->current_count));
            }
            if (const MemoryBufferPOD *pbuf = p_ctx.manager->get_buffer(particle_pool_buffer_id)) {
                pool_cap = static_cast<size_t>(std::max<int64_t>(0, pbuf->current_count));
            }
        }

        for (size_t p = 0u; p < pool_cap; ++p) {
            pools[p].active_count = 0u;
        }
        if (emitter_cap == 0u || pool_cap == 0u) {
            return;
        }

        StreamingFrustumPOD frustum{};
        if (frustums && frustum_cap > 0u) {
            frustum = frustums[0];
        }
        const bool has_frustum = (frustum.flags & WS_FRUSTUM_FLAG_VALID) != 0u;

        const uint32_t n_channels = (configs && cfg_cap > 0u && configs[0].active_channel_count > 0u)
            ? configs[0].active_channel_count
            : 1u;
        const uint32_t ch = (particle_channel_id < n_channels) ? particle_channel_id : 0u;

        for (size_t i = 0u; i < emitter_cap; ++i) {
            ParticleEmitterPOD &em = emitters[i];
            if ((em.flags & WS_PARTICLE_FLAG_ACTIVE) == 0u || em.pool_id >= pool_cap) {
                em.flags &= static_cast<uint8_t>(~(WS_PARTICLE_FLAG_EMITTING | WS_PARTICLE_FLAG_PREWARMED));
                em.amount_ratio = 0.0f;
                em.active_tier = STREAMING_INVALID_TIER;
                continue;
            }

            ParticlePoolPOD &pool = pools[em.pool_id];

            bool resident = true;
            uint8_t cell_tier = 0u;
            if (states && state_cap > 0u && em.cell_slot != INVALID_ID) {
                const size_t st_idx = static_cast<size_t>(em.cell_slot) * n_channels + ch;
                if (st_idx < state_cap) {
                    const StreamingCellChannelStatePOD &st = states[st_idx];
                    resident = (st.state == static_cast<uint8_t>(StreamingCellState::RESIDENT));
                    cell_tier = (st.current_tier != STREAMING_INVALID_TIER) ? st.current_tier : 0u;
                }
            }

            bool in_range = resident;
            const uint8_t lod_cnt = static_cast<uint8_t>(std::clamp<uint32_t>(pool.lod_count, 1u, WS_MAX_RENDER_LODS));
            uint8_t tier = std::min<uint8_t>(cell_tier, lod_cnt - 1u);

            if (in_range && has_frustum) {
                float ox = 0.0f, oy = 0.0f, oz = 0.0f;
                ws_particle_origin(em, ox, oy, oz);
                const float dx = ox - frustum.camera_pos[0];
                const float dy = oy - frustum.camera_pos[1];
                const float dz = oz - frustum.camera_pos[2];
                const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

                tier = STREAMING_INVALID_TIER;
                for (uint8_t t = 0u; t < lod_cnt; ++t) {
                    if (dist <= pool.tier_max_distances[t]) {
                        tier = t;
                        break;
                    }
                }
                if (tier == STREAMING_INVALID_TIER || !ws_frustum_test_sphere(frustum, ox, oy, oz, 8.0f)) {
                    in_range = false;
                }
            } else if (in_range && cells && em.cell_slot < cell_cap) {
                (void)cells; // Already ranked via WS2/WS3 cell tier
            }

            if (in_range && pool.active_count < pool.max_active_emitters) {
                pool.active_count++;
                if ((em.flags & WS_PARTICLE_FLAG_PREWARMED) == 0u) {
                    em.prewarm_seconds = pool.prewarm_time;
                    em.flags |= WS_PARTICLE_FLAG_PREWARMED;
                } else {
                    em.prewarm_seconds = 0.0f;
                }
                em.flags |= WS_PARTICLE_FLAG_EMITTING;
                em.active_tier = tier;
                em.amount_ratio = pool.tier_amount_ratios[tier];
            } else {
                em.flags &= static_cast<uint8_t>(~WS_PARTICLE_FLAG_EMITTING);
                if (!resident) {
                    em.flags &= static_cast<uint8_t>(~WS_PARTICLE_FLAG_PREWARMED);
                }
                em.amount_ratio = 0.0f;
                em.prewarm_seconds = 0.0f;
                em.active_tier = STREAMING_INVALID_TIER;
            }
        }
    }
};

static_assert(sizeof(ParticleLodEvalTransformLogic<>) == 64, "ParticleLodEvalTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<ParticleLodEvalTransformLogic<>>, "ParticleLodEvalTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

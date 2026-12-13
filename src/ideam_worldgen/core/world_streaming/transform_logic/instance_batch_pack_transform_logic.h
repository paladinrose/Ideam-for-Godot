#pragma once

/**
 * @file instance_batch_pack_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic (`WS7`) for `IdeamWorldStreaming`.
 *
 * Compacts visible `InstanceTransformPOD` matrices into contiguous per-`(pool, LOD)`
 * and HLOD slices inside `INSTANCE_BATCH_FLOATS` (`12 floats` per instance) for
 * direct `RenderingServer::multimesh_set_buffer()` upload.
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
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ideam::core {

template <
    typename T = float,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) InstanceBatchPackTransformLogic {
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

    static constexpr std::string_view display_name = "WS7 Instance MultiMesh Batch Pack";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id             = INVALID_ID; ///< `INSTANCE_BATCH_FLOATS` (`float`)
    uint32_t instance_transform_buffer_id = INVALID_ID; ///< `INSTANCE_TRANSFORM_POD`
    uint32_t visible_indices_buffer_id    = INVALID_ID; ///< `INSTANCE_VISIBLE_INDICES`
    uint32_t instance_pool_buffer_id      = INVALID_ID; ///< `INSTANCE_POOL_POD`
    uint32_t cell_channel_state_buffer_id = INVALID_ID; ///< `CELL_CHANNEL_STATE_POD`
    uint32_t config_buffer_id             = INVALID_ID; ///< `CONFIG_POD`
    uint32_t instancing_channel_id        = 0u;
    uint8_t  reserved_padding[36]         = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "instance_transform_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "visible_indices_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "instance_pool_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_channel_state_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "instancing_channel_id", godot::Variant::INT, static_cast<int64_t>(0));
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))             target_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("instance_transform_buffer_id")) instance_transform_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["instance_transform_buffer_id"]));
        if (p_props.has("visible_indices_buffer_id"))    visible_indices_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["visible_indices_buffer_id"]));
        if (p_props.has("instance_pool_buffer_id"))      instance_pool_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["instance_pool_buffer_id"]));
        if (p_props.has("cell_channel_state_buffer_id")) cell_channel_state_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_channel_state_buffer_id"]));
        if (p_props.has("config_buffer_id"))             config_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        if (p_props.has("instancing_channel_id"))        instancing_channel_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["instancing_channel_id"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;

        size_t batch_cap = 0, inst_cap = 0, vis_cap = 0, pool_cap = 0, state_cap = 0, cfg_cap = 0;
        auto *batch_floats    = worldgen::detail::resolve_worldgen_buffer_ptr<float>(p_ctx, target_buffer_id, batch_cap);
        const auto *instances = worldgen::detail::resolve_worldgen_buffer_ptr<const InstanceTransformPOD>(p_ctx, instance_transform_buffer_id, inst_cap);
        const auto *vis_idx   = worldgen::detail::resolve_worldgen_buffer_ptr<const uint32_t>(p_ctx, visible_indices_buffer_id, vis_cap);
        auto *pools           = worldgen::detail::resolve_worldgen_buffer_ptr<InstancePoolPOD>(p_ctx, instance_pool_buffer_id, pool_cap);
        const auto *states    = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellChannelStatePOD>(p_ctx, cell_channel_state_buffer_id, state_cap);
        const auto *configs   = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        MemoryBufferPOD *batch_buf = p_ctx.manager ? p_ctx.manager->get_buffer(target_buffer_id) : nullptr;
        if (batch_buf) {
            batch_buf->current_count = 0;
            batch_cap = static_cast<size_t>(std::max<int64_t>(0, batch_buf->max_elements));
        }

        if (!batch_floats || batch_cap == 0u || !pools) {
            return;
        }
        if (p_ctx.manager) {
            if (const MemoryBufferPOD *ibuf = p_ctx.manager->get_buffer(instance_transform_buffer_id)) {
                inst_cap = static_cast<size_t>(std::max<int64_t>(0, ibuf->current_count));
            }
            if (const MemoryBufferPOD *vbuf = p_ctx.manager->get_buffer(visible_indices_buffer_id)) {
                vis_cap = static_cast<size_t>(std::max<int64_t>(0, vbuf->current_count));
            }
            if (const MemoryBufferPOD *pbuf = p_ctx.manager->get_buffer(instance_pool_buffer_id)) {
                pool_cap = static_cast<size_t>(std::max<int64_t>(0, pbuf->current_count));
            }
        }

        for (size_t p = 0u; p < pool_cap; ++p) {
            for (uint32_t lod = 0u; lod < WS_MAX_RENDER_LODS; ++lod) {
                pools[p].batch_float_offset[lod] = 0u;
                pools[p].visible_count[lod]      = 0u;
            }
            pools[p].hlod_float_offset  = 0u;
            pools[p].hlod_visible_count = 0u;
        }

        if (!instances || inst_cap == 0u || !vis_idx || vis_cap == 0u || pool_cap == 0u) {
            return;
        }

        const uint32_t n_channels = (configs && cfg_cap > 0u && configs[0].active_channel_count > 0u)
            ? configs[0].active_channel_count
            : 1u;
        const uint32_t ch = (instancing_channel_id < n_channels) ? instancing_channel_id : 0u;

        auto resolve_lod = [&](const InstanceTransformPOD &p_inst, const InstancePoolPOD &p_pool) noexcept -> uint8_t {
            if ((p_inst.flags & WS_INSTANCE_FLAG_HLOD_PROXY) != 0u) {
                return WS_MAX_RENDER_LODS;
            }
            uint8_t tier = 0u;
            if (states && state_cap > 0u && p_inst.cell_slot != INVALID_ID) {
                const size_t st_idx = static_cast<size_t>(p_inst.cell_slot) * n_channels + ch;
                if (st_idx < state_cap && states[st_idx].current_tier != STREAMING_INVALID_TIER) {
                    tier = states[st_idx].current_tier;
                }
            }
            const uint8_t max_lod = static_cast<uint8_t>(
                std::clamp<uint32_t>(p_pool.lod_count, 1u, WS_MAX_RENDER_LODS) - 1u
            );
            return std::min<uint8_t>(tier, max_lod);
        };

        // Pass 1: count visible instances per (pool, lod)
        for (size_t v = 0u; v < vis_cap; ++v) {
            const uint32_t idx = vis_idx[v];
            if (idx >= inst_cap) continue;
            const InstanceTransformPOD &inst = instances[idx];
            if (inst.pool_id >= pool_cap) continue;
            InstancePoolPOD &pool = pools[inst.pool_id];
            const uint8_t lod = resolve_lod(inst, pool);
            if (lod >= WS_MAX_RENDER_LODS) {
                pool.hlod_visible_count++;
            } else {
                pool.visible_count[lod]++;
            }
        }

        // Pass 2: assign contiguous float offsets
        uint32_t float_cursor = 0u;
        uint32_t cursors[WS_MAX_INSTANCE_POOLS][WS_MAX_RENDER_LODS]{};
        uint32_t hlod_cursors[WS_MAX_INSTANCE_POOLS]{};

        for (size_t p = 0u; p < std::min<size_t>(pool_cap, WS_MAX_INSTANCE_POOLS); ++p) {
            for (uint32_t lod = 0u; lod < WS_MAX_RENDER_LODS; ++lod) {
                pools[p].batch_float_offset[lod] = float_cursor;
                cursors[p][lod] = float_cursor;
                const uint32_t need = pools[p].visible_count[lod] * 12u;
                const uint32_t avail = (float_cursor < batch_cap)
                    ? static_cast<uint32_t>(batch_cap - float_cursor)
                    : 0u;
                const uint32_t clamped_need = std::min(need, avail - (avail % 12u));
                pools[p].visible_count[lod] = clamped_need / 12u;
                float_cursor += clamped_need;
            }
            pools[p].hlod_float_offset = float_cursor;
            hlod_cursors[p] = float_cursor;
            const uint32_t need_h = pools[p].hlod_visible_count * 12u;
            const uint32_t avail_h = (float_cursor < batch_cap)
                ? static_cast<uint32_t>(batch_cap - float_cursor)
                : 0u;
            const uint32_t clamped_h = std::min(need_h, avail_h - (avail_h % 12u));
            pools[p].hlod_visible_count = clamped_h / 12u;
            float_cursor += clamped_h;
        }

        // Pass 3: scatter packed 12-float transforms into contiguous MultiMesh buffers
        for (size_t v = 0u; v < vis_cap; ++v) {
            const uint32_t idx = vis_idx[v];
            if (idx >= inst_cap) continue;
            const InstanceTransformPOD &inst = instances[idx];
            if (inst.pool_id >= pool_cap || inst.pool_id >= WS_MAX_INSTANCE_POOLS) continue;

            const InstancePoolPOD &pool = pools[inst.pool_id];
            const uint8_t lod = resolve_lod(inst, pool);
            if (lod >= WS_MAX_RENDER_LODS) {
                const uint32_t end_h = pool.hlod_float_offset + pool.hlod_visible_count * 12u;
                if (hlod_cursors[inst.pool_id] + 12u <= end_h) {
                    std::memcpy(&batch_floats[hlod_cursors[inst.pool_id]], inst.xform, 12u * sizeof(float));
                    hlod_cursors[inst.pool_id] += 12u;
                }
            } else {
                const uint32_t end_l = pool.batch_float_offset[lod] + pool.visible_count[lod] * 12u;
                if (cursors[inst.pool_id][lod] + 12u <= end_l) {
                    std::memcpy(&batch_floats[cursors[inst.pool_id][lod]], inst.xform, 12u * sizeof(float));
                    cursors[inst.pool_id][lod] += 12u;
                }
            }
        }

        if (batch_buf) {
            batch_buf->current_count = static_cast<int64_t>(float_cursor);
        }
    }
};

static_assert(sizeof(InstanceBatchPackTransformLogic<>) == 64, "InstanceBatchPackTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<InstanceBatchPackTransformLogic<>>, "InstanceBatchPackTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

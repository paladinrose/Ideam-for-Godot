#pragma once

/**
 * @file instance_frustum_cull_query_logic.h
 * @brief 64-byte cache-aligned QueryLogic (`WS6`) for `IdeamWorldStreaming`.
 *
 * Performs residency gating, visibility-distance culling, and 6-plane frustum sphere tests
 * across `InstanceTransformPOD` records, populating `INSTANCE_VISIBLE_INDICES`.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/world_streaming/world_streaming_render_common.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) InstanceFrustumCullQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types =
        DataType::BYTE | DataType::INT32 | DataType::FLOAT32;

    static constexpr bool supports_cull               = false;
    static constexpr bool supports_addition           = false;
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "WS6 Instance Frustum & Residency Cull";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id             = INVALID_ID; ///< `INSTANCE_TRANSFORM_POD` (`InstanceTransformPOD`)
    uint32_t frustum_buffer_id            = INVALID_ID; ///< `FRUSTUM_POD` (`StreamingFrustumPOD`)
    uint32_t cell_channel_state_buffer_id = INVALID_ID; ///< `CELL_CHANNEL_STATE_POD`
    uint32_t instance_pool_buffer_id      = INVALID_ID; ///< `INSTANCE_POOL_POD`
    uint32_t visible_indices_buffer_id    = INVALID_ID; ///< `INSTANCE_VISIBLE_INDICES` (`uint32_t`)
    uint32_t config_buffer_id             = INVALID_ID; ///< `CONFIG_POD`
    uint32_t instancing_channel_id        = 0u;
    float    global_cull_margin           = 0.0f;
    uint8_t  reserved_padding[32]         = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "frustum_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "cell_channel_state_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "instance_pool_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "visible_indices_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "instancing_channel_id", godot::Variant::INT, static_cast<int64_t>(0));
        worldgen::detail::append_worldgen_ui_prop(props, "global_cull_margin", godot::Variant::FLOAT, 0.0);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))             target_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("frustum_buffer_id"))            frustum_buffer_id            = static_cast<uint32_t>(static_cast<int64_t>(p_props["frustum_buffer_id"]));
        if (p_props.has("cell_channel_state_buffer_id")) cell_channel_state_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["cell_channel_state_buffer_id"]));
        if (p_props.has("instance_pool_buffer_id"))      instance_pool_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["instance_pool_buffer_id"]));
        if (p_props.has("visible_indices_buffer_id"))    visible_indices_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["visible_indices_buffer_id"]));
        if (p_props.has("config_buffer_id"))             config_buffer_id             = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
        if (p_props.has("instancing_channel_id"))        instancing_channel_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["instancing_channel_id"]));
        if (p_props.has("global_cull_margin"))           global_cull_margin           = std::max(0.0f, static_cast<float>(p_props["global_cull_margin"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(MemoryBufferSelectionPOD &r_selection, const TaskContextPOD &p_ctx, const T_ActiveView &p_view) const noexcept {
        (void)r_selection;
        (void)p_view;

        size_t inst_cap = 0, frustum_cap = 0, state_cap = 0, pool_cap = 0, vis_cap = 0, cfg_cap = 0;
        auto *instances      = worldgen::detail::resolve_worldgen_buffer_ptr<InstanceTransformPOD>(p_ctx, target_buffer_id, inst_cap);
        const auto *frustums = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingFrustumPOD>(p_ctx, frustum_buffer_id, frustum_cap);
        const auto *states   = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellChannelStatePOD>(p_ctx, cell_channel_state_buffer_id, state_cap);
        const auto *pools    = worldgen::detail::resolve_worldgen_buffer_ptr<const InstancePoolPOD>(p_ctx, instance_pool_buffer_id, pool_cap);
        auto *visible_idx    = worldgen::detail::resolve_worldgen_buffer_ptr<uint32_t>(p_ctx, visible_indices_buffer_id, vis_cap);
        const auto *configs  = worldgen::detail::resolve_worldgen_buffer_ptr<const WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        MemoryBufferPOD *vis_buf = p_ctx.manager ? p_ctx.manager->get_buffer(visible_indices_buffer_id) : nullptr;
        if (vis_buf) {
            vis_buf->current_count = 0;
            vis_cap = static_cast<size_t>(std::max<int64_t>(0, vis_buf->max_elements));
        }

        if (!instances || !visible_idx || vis_cap == 0u) {
            return;
        }
        if (p_ctx.manager) {
            if (const MemoryBufferPOD *ibuf = p_ctx.manager->get_buffer(target_buffer_id)) {
                inst_cap = static_cast<size_t>(std::max<int64_t>(0, ibuf->current_count));
            }
            if (const MemoryBufferPOD *pbuf = p_ctx.manager->get_buffer(instance_pool_buffer_id)) {
                pool_cap = static_cast<size_t>(std::max<int64_t>(0, pbuf->current_count));
            }
        }
        if (inst_cap == 0u) {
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
        const uint32_t ch = (instancing_channel_id < n_channels) ? instancing_channel_id : 0u;

        uint32_t visible_written = 0u;
        for (uint32_t i = 0u; i < static_cast<uint32_t>(inst_cap); ++i) {
            InstanceTransformPOD &inst = instances[i];
            inst.flags &= static_cast<uint8_t>(~WS_INSTANCE_FLAG_VISIBLE);

            if ((inst.flags & WS_INSTANCE_FLAG_ACTIVE) == 0u) {
                continue;
            }

            if (states && state_cap > 0u && inst.cell_slot != INVALID_ID &&
                (inst.flags & WS_INSTANCE_FLAG_HLOD_PROXY) == 0u) {
                const size_t st_idx = static_cast<size_t>(inst.cell_slot) * n_channels + ch;
                if (st_idx < state_cap &&
                    states[st_idx].state != static_cast<uint8_t>(StreamingCellState::RESIDENT)) {
                    continue;
                }
            }

            float pool_margin = 0.0f;
            float vis_end = 0.0f;
            if (pools && inst.pool_id < pool_cap) {
                pool_margin = pools[inst.pool_id].cull_margin;
                vis_end     = pools[inst.pool_id].visibility_end;
            }

            float ox = 0.0f, oy = 0.0f, oz = 0.0f;
            ws_instance_origin(inst, ox, oy, oz);

            if (has_frustum && vis_end > 0.0f) {
                const float dx = ox - frustum.camera_pos[0];
                const float dy = oy - frustum.camera_pos[1];
                const float dz = oz - frustum.camera_pos[2];
                if ((dx * dx + dy * dy + dz * dz) > (vis_end * vis_end)) {
                    continue;
                }
            }

            const float radius = inst.bounding_radius + pool_margin + global_cull_margin;
            if (!ws_frustum_test_sphere(frustum, ox, oy, oz, radius)) {
                continue;
            }

            inst.flags |= WS_INSTANCE_FLAG_VISIBLE;
            if (visible_written < vis_cap) {
                visible_idx[visible_written++] = i;
            }
        }

        if (vis_buf) {
            vis_buf->current_count = static_cast<int64_t>(visible_written);
        }
    }
};

static_assert(sizeof(InstanceFrustumCullQueryLogic<>) == 64, "InstanceFrustumCullQueryLogic must be 64 bytes!");
static_assert(IsQueryLogic<InstanceFrustumCullQueryLogic<>>, "InstanceFrustumCullQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core

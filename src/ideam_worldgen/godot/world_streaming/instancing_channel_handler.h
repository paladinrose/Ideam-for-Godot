#pragma once

/**
 * @file instancing_channel_handler.h
 * @brief `IStreamingChannelHandler` driving `RenderingServer` MultiMesh + HLOD RIDs at runtime
 *        and `MultiMeshInstance3D` mirrors with DOD write-back in editor/preview mode.
 */

#include "export.h"
#include "core/streaming/i_streaming_channel_handler.h"
#include "core/world_streaming/world_streaming_render_common.h"
#include "godot/world_streaming/instance_pool_resource.h"

#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/rid.hpp>

#include <cstdint>
#include <vector>

namespace ideam::core {
class WorldStreamingDOD;
}

namespace ideam::godot_ext {

/**
 * @brief Built-in instancing channel handler executing `WS5` (HLOD), `WS6` (frustum cull),
 *        and `WS7` (batch pack) and synchronizing `RenderingServer` MultiMesh RIDs or editor mirrors.
 */
class IDEAM_WORLDGEN_API InstancingChannelHandler : public core::IStreamingChannelHandler {
private:
    struct PoolRenderSlot {
        godot::RID multimesh_rids[core::WS_MAX_RENDER_LODS]{};
        godot::RID instance_rids[core::WS_MAX_RENDER_LODS]{};
        godot::RID hlod_multimesh_rid{};
        godot::RID hlod_instance_rid{};
        uint64_t mirror_node_ids[core::WS_MAX_RENDER_LODS]{};
        uint64_t hlod_mirror_node_id = 0u;
        godot::Ref<godot::MultiMesh> mirror_multimeshes[core::WS_MAX_RENDER_LODS];
        godot::Ref<godot::MultiMesh> hlod_mirror_multimesh;
        uint32_t capacity = 0u;
    };

    core::WorldStreamingDOD *dod_ = nullptr;
    uint64_t owner_node_id_       = 0u;
    uint32_t attached_channel_id_ = core::INVALID_ID;
    core::StreamingChannelDescPOD attached_desc_{};
    bool editor_mirror_enabled_   = false;
    bool attached_                = false;

    std::vector<godot::Ref<InstancePoolResource>> pools_;
    std::vector<PoolRenderSlot> render_slots_;
    godot::PackedFloat32Array staging_floats_;

    void _release_render_resources();
    void _create_render_resources();
    [[nodiscard]] godot::Node3D *_resolve_owner_node() const;

public:
    InstancingChannelHandler() = default;
    ~InstancingChannelHandler() override;

    void set_world_streaming_dod(core::WorldStreamingDOD *p_dod) noexcept { dod_ = p_dod; }
    void set_owner_node(godot::Node3D *p_owner) noexcept;
    void set_pools(const std::vector<godot::Ref<InstancePoolResource>> &p_pools);
    void set_editor_mirror_enabled(bool p_enabled);
    [[nodiscard]] bool is_editor_mirror_enabled() const noexcept { return editor_mirror_enabled_; }

    /** @brief Copies edited mirror `MultiMeshInstance3D` transforms back into DOD buffers and marks pages dirty. */
    uint32_t sync_editor_mirror_writeback();

    // --- IStreamingChannelHandler ---
    [[nodiscard]] uint32_t get_channel_type_hash() const noexcept override {
        return core::STREAMING_CHANNEL_TYPE_INSTANCING;
    }
    [[nodiscard]] const char *get_handler_name() const noexcept override {
        return "IdeamInstancingChannelHandler";
    }

    void on_channel_attached(const core::StreamingChannelDescPOD &p_desc, core::MemoryManagerDOD &p_memory) override;
    void on_channel_detached(uint32_t p_channel_id) override;

    void process_requests(
        uint32_t p_channel_id,
        std::span<const core::StreamingRequestPOD> p_requests,
        std::vector<core::StreamingCompletionPOD> &r_completions,
        core::MemoryManagerDOD &p_memory
    ) override;

    void on_frame_render_sync(uint32_t p_channel_id, core::MemoryManagerDOD &p_memory) override;
};

} // namespace ideam::godot_ext

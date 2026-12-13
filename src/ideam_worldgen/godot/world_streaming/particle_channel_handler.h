#pragma once

/**
 * @file particle_channel_handler.h
 * @brief `IStreamingChannelHandler` driving `RenderingServer` GPU particle RIDs at runtime
 *        and `GPUParticles3D` preview mirrors with DOD write-back in editor/preview mode.
 */

#include "export.h"
#include "core/streaming/i_streaming_channel_handler.h"
#include "core/world_streaming/world_streaming_render_common.h"
#include "godot/world_streaming/particle_stream_pool_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/rid.hpp>

#include <cstdint>
#include <vector>

namespace ideam::core {
class WorldStreamingDOD;
}

namespace ideam::godot_ext {

/**
 * @brief Optional extension interface discovered via `ToolRegistry` (`STREAMING_VFX_PARTICLE_EXT_SERVICE_ID`)
 *        allowing `IdeamVFX` (D3.4) to enrich streamed emitters per frame.
 */
struct IDEAM_WORLDGEN_API IParticleStreamingExtension {
    virtual ~IParticleStreamingExtension() = default;
    virtual void on_particle_emitter_sync(
        uint32_t p_emitter_index,
        const core::ParticleEmitterPOD &p_emitter,
        godot::RID p_particles_rid
    ) = 0;
};

/**
 * @brief Built-in particle channel handler executing `WS8` and driving `RenderingServer`
 *        particle start/stop, prewarm, amount-ratio, draw-pass mesh LODs, and editor mirrors.
 */
class IDEAM_WORLDGEN_API ParticleChannelHandler : public core::IStreamingChannelHandler {
private:
    struct EmitterRenderSlot {
        godot::RID particles_rid{};
        godot::RID instance_rid{};
        uint64_t mirror_node_id = 0u;
        uint16_t pool_id        = 0u;
        uint8_t applied_tier    = core::STREAMING_INVALID_TIER;
        bool applied_emitting   = false;
    };

    core::WorldStreamingDOD *dod_ = nullptr;
    uint64_t owner_node_id_       = 0u;
    uint32_t attached_channel_id_ = core::INVALID_ID;
    core::StreamingChannelDescPOD attached_desc_{};
    bool editor_mirror_enabled_   = false;
    bool attached_                = false;

    std::vector<godot::Ref<ParticleStreamPoolResource>> pools_;
    std::vector<EmitterRenderSlot> emitter_slots_;

    void _release_render_resources();
    void _sync_emitter_slot_count(size_t p_count);
    void _configure_emitter_slot(size_t p_idx, uint16_t p_pool_id);
    [[nodiscard]] godot::Node3D *_resolve_owner_node() const;

public:
    ParticleChannelHandler() = default;
    ~ParticleChannelHandler() override;

    void set_world_streaming_dod(core::WorldStreamingDOD *p_dod) noexcept { dod_ = p_dod; }
    void set_owner_node(godot::Node3D *p_owner) noexcept;
    void set_pools(const std::vector<godot::Ref<ParticleStreamPoolResource>> &p_pools);
    void set_editor_mirror_enabled(bool p_enabled);
    [[nodiscard]] bool is_editor_mirror_enabled() const noexcept { return editor_mirror_enabled_; }

    /** @brief Copies edited `GPUParticles3D` mirror transforms back into `ParticleEmitterPOD`. */
    uint32_t sync_editor_mirror_writeback();

    // --- IStreamingChannelHandler ---
    [[nodiscard]] uint32_t get_channel_type_hash() const noexcept override {
        return core::STREAMING_CHANNEL_TYPE_PARTICLES;
    }
    [[nodiscard]] const char *get_handler_name() const noexcept override {
        return "IdeamParticleChannelHandler";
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

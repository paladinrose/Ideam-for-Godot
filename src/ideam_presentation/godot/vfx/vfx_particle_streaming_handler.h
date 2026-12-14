#pragma once

/**
 * @file vfx_particle_streaming_handler.h
 * @brief `IStreamingChannelHandler` implementation for `IdeamVFX` (`"ideam.streaming.handler.vfx_particles"`)
 *        against Tier 0's D1.5a2 streaming contract, plus `ToolRegistry` extension helpers for
 *        `"ideam.vfx.particle_streaming_ext"` without cross-pack DLL edges to `ideam_worldgen`.
 */

#include "export.h"
#include "core/streaming/i_streaming_channel_handler.h"
#include "core/streaming/streaming_contract_types.h"
#include "core/vfx/vfx_common.h"

#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

class DataOrientedVFX;

inline constexpr uint32_t VFX_STREAMING_CHANNEL_TYPE_HASH = core::streaming_fnv1a32("vfx_particles");

/**
 * @brief Streaming channel handler managing VFX particle-cell residency, tier scaling,
 *        and DOD channel buffer write-back against the D1.5a2 streaming contract.
 */
class IDEAM_PRESENTATION_API VfxParticleStreamingHandler : public core::IStreamingChannelHandler {
private:
    struct ChannelState {
        core::StreamingChannelDescPOD desc{};
        std::unordered_map<uint64_t, core::VfxStreamCellRecordPOD> cells;
    };

    godot::ObjectID dod_vfx_id_;
    std::unordered_map<uint32_t, ChannelState> channels_;

    void _write_cell_to_channel_buffer(
        const ChannelState &p_channel,
        const core::VfxStreamCellRecordPOD &p_record,
        uint32_t p_cell_slot,
        core::MemoryManagerDOD &p_memory
    ) const;

public:
    VfxParticleStreamingHandler() = default;
    ~VfxParticleStreamingHandler() override = default;

    /** @brief Returns the process-wide `VfxParticleStreamingHandler` singleton owned by `ideam_presentation`. */
    static VfxParticleStreamingHandler &get_singleton();

    void bind_data_oriented_vfx(DataOrientedVFX *p_vfx) noexcept;
    [[nodiscard]] DataOrientedVFX *get_bound_data_oriented_vfx() const;

    /** @brief Computes normalized particle amount ratio and LOD scale for streaming tier `p_tier`. */
    [[nodiscard]] static godot::Dictionary resolve_tier_params(int32_t p_tier);

    /** @brief Returns diagnostics covering attached VFX streaming channels and resident cells. */
    [[nodiscard]] godot::Dictionary get_stats() const;

    /** @brief Returns total number of currently resident streamed VFX cells across all channels. */
    [[nodiscard]] uint32_t get_total_resident_cell_count() const noexcept;

    // --- IStreamingChannelHandler ---
    [[nodiscard]] uint32_t get_channel_type_hash() const noexcept override {
        return VFX_STREAMING_CHANNEL_TYPE_HASH;
    }

    [[nodiscard]] const char *get_handler_name() const noexcept override {
        return "IdeamVfxParticleStreamingHandler";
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

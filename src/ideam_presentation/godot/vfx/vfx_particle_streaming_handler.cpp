#include "godot/vfx/vfx_particle_streaming_handler.h"

#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "godot/vfx/data_oriented_vfx.h"

#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::godot_ext {

VfxParticleStreamingHandler &VfxParticleStreamingHandler::get_singleton() {
    static VfxParticleStreamingHandler instance;
    return instance;
}

void VfxParticleStreamingHandler::bind_data_oriented_vfx(DataOrientedVFX *p_vfx) noexcept {
    dod_vfx_id_ = p_vfx ? godot::ObjectID(p_vfx->get_instance_id()) : godot::ObjectID();
}

DataOrientedVFX *VfxParticleStreamingHandler::get_bound_data_oriented_vfx() const {
    if (!dod_vfx_id_.is_valid()) {
        return nullptr;
    }
    return godot::Object::cast_to<DataOrientedVFX>(godot::ObjectDB::get_instance(dod_vfx_id_));
}

godot::Dictionary VfxParticleStreamingHandler::resolve_tier_params(int32_t p_tier) {
    const int32_t tier = std::clamp<int32_t>(p_tier, 0, 7);
    const float ratio = std::clamp(1.0f / std::pow(1.6f, static_cast<float>(tier)), 0.05f, 1.0f);
    godot::Dictionary d;
    d["tier"]            = tier;
    d["amount_ratio"]    = ratio;
    d["lod_scale"]       = 1.0f + static_cast<float>(tier) * 0.15f;
    d["prewarm_seconds"] = (tier == 0) ? 0.5f : 0.0f;
    return d;
}

void VfxParticleStreamingHandler::on_channel_attached(
    const core::StreamingChannelDescPOD &p_desc,
    core::MemoryManagerDOD &p_memory
) {
    (void)p_memory;
    ChannelState &state = channels_[p_desc.channel_id];
    state.desc = p_desc;
}

void VfxParticleStreamingHandler::on_channel_detached(uint32_t p_channel_id) {
    channels_.erase(p_channel_id);
}

void VfxParticleStreamingHandler::_write_cell_to_channel_buffer(
    const ChannelState &p_channel,
    const core::VfxStreamCellRecordPOD &p_record,
    uint32_t p_cell_slot,
    core::MemoryManagerDOD &p_memory
) const {
    if (p_channel.desc.buffer_id == core::INVALID_ID ||
        p_cell_slot == core::INVALID_ID ||
        p_channel.desc.element_stride < sizeof(core::VfxStreamCellRecordPOD)) {
        return;
    }
    const core::MemoryBufferPOD *buf = p_memory.get_buffer(p_channel.desc.buffer_id);
    if (!buf || !buf->master_block_ptr) {
        return;
    }
    const size_t offset = static_cast<size_t>(p_cell_slot) * static_cast<size_t>(p_channel.desc.element_stride);
    if (offset + sizeof(core::VfxStreamCellRecordPOD) > buf->capacity_bytes) {
        return;
    }
    std::memcpy(buf->master_block_ptr + buf->memory_offset + offset, &p_record, sizeof(core::VfxStreamCellRecordPOD));
}

void VfxParticleStreamingHandler::process_requests(
    uint32_t p_channel_id,
    std::span<const core::StreamingRequestPOD> p_requests,
    std::vector<core::StreamingCompletionPOD> &r_completions,
    core::MemoryManagerDOD &p_memory
) {
    auto it = channels_.find(p_channel_id);
    if (it == channels_.end()) {
        return;
    }
    ChannelState &ch = it->second;

    for (const core::StreamingRequestPOD &req : p_requests) {
        core::StreamingCompletionPOD comp{};
        comp.cell_id            = req.cell_id;
        comp.cell_slot          = req.cell_slot;
        comp.channel_id         = req.channel_id;
        comp.sequence           = req.sequence;
        comp.page_or_tile_index = req.page_or_tile_index;
        comp.op_kind            = req.op_kind;
        comp.status_code        = static_cast<uint8_t>(core::StreamingStatusCode::OK);

        const auto op = static_cast<core::StreamingOpKind>(req.op_kind);
        if (op == core::StreamingOpKind::UNLOAD) {
            ch.cells.erase(req.cell_id);
            comp.achieved_tier = core::STREAMING_INVALID_TIER;
        } else {
            core::VfxStreamCellRecordPOD &rec = ch.cells[req.cell_id];
            rec.cell_id      = req.cell_id;
            rec.active_tier  = req.to_tier;
            rec.amount_ratio = std::clamp(1.0f / std::pow(1.6f, static_cast<float>(req.to_tier)), 0.05f, 1.0f);
            rec.flags        = core::vfx_emitter_flags::ENABLED | core::vfx_emitter_flags::EMITTING | core::vfx_emitter_flags::STREAMED_CELL;
            if (op == core::StreamingOpKind::LOAD || op == core::StreamingOpKind::TIER_UP) {
                rec.prewarm_seconds = (req.to_tier == 0u) ? 0.5f : 0.0f;
            }
            _write_cell_to_channel_buffer(ch, rec, req.cell_slot, p_memory);
            comp.achieved_tier     = req.to_tier;
            comp.bytes_transferred = sizeof(core::VfxStreamCellRecordPOD);
        }

        r_completions.push_back(comp);
    }
}

void VfxParticleStreamingHandler::on_frame_render_sync(uint32_t p_channel_id, core::MemoryManagerDOD &p_memory) {
    (void)p_channel_id;
    (void)p_memory;
}

uint32_t VfxParticleStreamingHandler::get_total_resident_cell_count() const noexcept {
    uint32_t total = 0u;
    for (const auto &kv : channels_) {
        total += static_cast<uint32_t>(kv.second.cells.size());
    }
    return total;
}

godot::Dictionary VfxParticleStreamingHandler::get_stats() const {
    godot::Dictionary d;
    d["handler_name"]         = get_handler_name();
    d["channel_type_hash"]    = get_channel_type_hash();
    d["attached_channels"]    = static_cast<int32_t>(channels_.size());
    d["resident_vfx_cells"]   = static_cast<int32_t>(get_total_resident_cell_count());
    d["vfx_coordinator_bound"] = (get_bound_data_oriented_vfx() != nullptr);
    return d;
}

} // namespace ideam::godot_ext

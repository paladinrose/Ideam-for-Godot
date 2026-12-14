#include "godot/networking/network_rollback_buffer_resource.h"

#include "core/memory/memory_manager_dod.h"
#include "core/utilities/hash_and_serialization.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace ideam::godot_ext {

void NetworkRollbackBufferResource::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_history_ticks", "ticks"), &NetworkRollbackBufferResource::set_max_history_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_history_ticks"), &NetworkRollbackBufferResource::get_max_history_ticks);
    godot::ClassDB::bind_method(godot::D_METHOD("set_bytes_per_frame", "bytes"), &NetworkRollbackBufferResource::set_bytes_per_frame);
    godot::ClassDB::bind_method(godot::D_METHOD("get_bytes_per_frame"), &NetworkRollbackBufferResource::get_bytes_per_frame);
    godot::ClassDB::bind_method(godot::D_METHOD("set_enable_checksums", "enabled"), &NetworkRollbackBufferResource::set_enable_checksums);
    godot::ClassDB::bind_method(godot::D_METHOD("get_enable_checksums"), &NetworkRollbackBufferResource::get_enable_checksums);
    godot::ClassDB::bind_method(godot::D_METHOD("set_deterministic_canonicalize", "enabled"), &NetworkRollbackBufferResource::set_deterministic_canonicalize);
    godot::ClassDB::bind_method(godot::D_METHOD("get_deterministic_canonicalize"), &NetworkRollbackBufferResource::get_deterministic_canonicalize);

    godot::ClassDB::bind_method(godot::D_METHOD("initialize_buffer"), &NetworkRollbackBufferResource::initialize_buffer);
    godot::ClassDB::bind_method(godot::D_METHOD("clear"), &NetworkRollbackBufferResource::clear);
    godot::ClassDB::bind_method(
        godot::D_METHOD("capture_tick_bytes", "tick", "state", "input_hash"),
        &NetworkRollbackBufferResource::capture_tick_bytes,
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("restore_tick_bytes", "tick"), &NetworkRollbackBufferResource::restore_tick_bytes);
    godot::ClassDB::bind_method(
        godot::D_METHOD("capture_dod_buffers", "memory", "tick", "buffer_ids", "input_hash"),
        &NetworkRollbackBufferResource::capture_dod_buffers,
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("restore_dod_buffers", "memory", "tick", "buffer_ids"),
        &NetworkRollbackBufferResource::restore_dod_buffers
    );
    godot::ClassDB::bind_method(godot::D_METHOD("has_tick", "tick"), &NetworkRollbackBufferResource::has_tick);
    godot::ClassDB::bind_method(godot::D_METHOD("get_tick_checksum", "tick"), &NetworkRollbackBufferResource::get_tick_checksum);
    godot::ClassDB::bind_method(godot::D_METHOD("get_tick_crc32", "tick"), &NetworkRollbackBufferResource::get_tick_crc32);
    godot::ClassDB::bind_method(
        godot::D_METHOD("compare_remote_checksum", "tick", "remote_checksum"),
        &NetworkRollbackBufferResource::compare_remote_checksum
    );
    godot::ClassDB::bind_method(godot::D_METHOD("get_oldest_tick"), &NetworkRollbackBufferResource::get_oldest_tick);
    godot::ClassDB::bind_method(godot::D_METHOD("get_latest_tick"), &NetworkRollbackBufferResource::get_latest_tick);
    godot::ClassDB::bind_method(godot::D_METHOD("get_frame_count"), &NetworkRollbackBufferResource::get_frame_count);

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "max_history_ticks", godot::PROPERTY_HINT_RANGE, "4,1024,1"), "set_max_history_ticks", "get_max_history_ticks");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "bytes_per_frame", godot::PROPERTY_HINT_RANGE, "256,16777216,256"), "set_bytes_per_frame", "get_bytes_per_frame");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "enable_checksums"), "set_enable_checksums", "get_enable_checksums");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "deterministic_canonicalize"), "set_deterministic_canonicalize", "get_deterministic_canonicalize");
}

void NetworkRollbackBufferResource::_ensure_initialized() const {
    if (!initialized_) {
        ring_.initialize(
            static_cast<uint32_t>(std::max(1, max_history_ticks_)),
            static_cast<uint32_t>(std::max(16, bytes_per_frame_))
        );
        initialized_ = true;
    }
}

void NetworkRollbackBufferResource::set_max_history_ticks(int p_ticks) {
    max_history_ticks_ = std::max(1, p_ticks);
    initialized_ = false;
    emit_changed();
}

void NetworkRollbackBufferResource::set_bytes_per_frame(int p_bytes) {
    bytes_per_frame_ = std::max(64, p_bytes);
    initialized_ = false;
    emit_changed();
}

bool NetworkRollbackBufferResource::initialize_buffer() {
    initialized_ = false;
    _ensure_initialized();
    return true;
}

void NetworkRollbackBufferResource::clear() {
    _ensure_initialized();
    ring_.clear();
}

bool NetworkRollbackBufferResource::capture_tick_bytes(int64_t p_tick, const godot::PackedByteArray &p_state, int64_t p_input_hash) {
    if (p_tick < 0) {
        return false;
    }
    _ensure_initialized();
    if (p_state.size() > static_cast<int64_t>(ring_.bytes_per_frame())) {
        return false;
    }
    return ring_.capture_frame(
        static_cast<uint64_t>(p_tick),
        std::span<const uint8_t>(p_state.ptr(), static_cast<size_t>(p_state.size())),
        0u,
        static_cast<uint64_t>(p_input_hash),
        enable_checksums_
    );
}

godot::PackedByteArray NetworkRollbackBufferResource::restore_tick_bytes(int64_t p_tick) const {
    godot::PackedByteArray out;
    if (p_tick < 0) {
        return out;
    }
    _ensure_initialized();
    const core::NetworkRollbackFrameHeaderPOD *hdr = ring_.find_header(static_cast<uint64_t>(p_tick));
    if (!hdr) {
        return out;
    }
    out.resize(static_cast<int64_t>(hdr->frame_byte_size));
    uint32_t copied = 0u;
    if (!ring_.restore_frame(static_cast<uint64_t>(p_tick), std::span<uint8_t>(out.ptrw(), static_cast<size_t>(out.size())), copied)) {
        out.clear();
    }
    return out;
}

bool NetworkRollbackBufferResource::capture_dod_buffers(
    const godot::Ref<MemoryManagerResource> &p_memory,
    int64_t p_tick,
    const godot::PackedInt32Array &p_buffer_ids,
    int64_t p_input_hash
) {
    if (p_memory.is_null() || p_tick < 0 || p_buffer_ids.is_empty()) {
        return false;
    }
    core::MemoryManagerDOD *mgr = p_memory->get_dod_manager();
    if (!mgr) {
        return false;
    }

    _ensure_initialized();
    size_t total_needed = 4u; // uint32_t buffer count
    for (int i = 0; i < p_buffer_ids.size(); ++i) {
        const core::MemoryBufferPOD *buf = mgr->get_buffer(static_cast<uint32_t>(p_buffer_ids[i]));
        if (!buf || !buf->master_block_ptr) {
            return false;
        }
        const size_t active_bytes = (buf->used_bytes > 0u) ? buf->used_bytes : buf->capacity_bytes;
        total_needed += 8u + active_bytes;
    }
    if (total_needed > ring_.bytes_per_frame()) {
        return false;
    }

    std::vector<uint8_t> packed(total_needed, 0u);
    core::BinaryPodWriter w(packed);
    if (!w.write_scalar<uint32_t>(static_cast<uint32_t>(p_buffer_ids.size()))) {
        return false;
    }
    for (int i = 0; i < p_buffer_ids.size(); ++i) {
        const uint32_t buf_id = static_cast<uint32_t>(p_buffer_ids[i]);
        const core::MemoryBufferPOD *buf = mgr->get_buffer(buf_id);
        const size_t active_bytes = (buf->used_bytes > 0u) ? buf->used_bytes : buf->capacity_bytes;
        if (!w.write_scalar<uint32_t>(buf_id) ||
            !w.write_scalar<uint32_t>(static_cast<uint32_t>(active_bytes)) ||
            !w.write_bytes(std::span<const uint8_t>(buf->master_block_ptr + buf->memory_offset, active_bytes))) {
            return false;
        }
    }

    return ring_.capture_frame(
        static_cast<uint64_t>(p_tick),
        w.written_span(),
        static_cast<uint32_t>(p_buffer_ids.size()),
        static_cast<uint64_t>(p_input_hash),
        enable_checksums_
    );
}

bool NetworkRollbackBufferResource::restore_dod_buffers(
    const godot::Ref<MemoryManagerResource> &p_memory,
    int64_t p_tick,
    const godot::PackedInt32Array &p_buffer_ids
) const {
    if (p_memory.is_null() || p_tick < 0) {
        return false;
    }
    core::MemoryManagerDOD *mgr = p_memory->get_dod_manager();
    if (!mgr) {
        return false;
    }
    _ensure_initialized();

    const core::NetworkRollbackFrameHeaderPOD *hdr = ring_.find_header(static_cast<uint64_t>(p_tick));
    if (!hdr || hdr->frame_byte_size < 4u) {
        return false;
    }
    std::vector<uint8_t> packed(hdr->frame_byte_size, 0u);
    uint32_t copied = 0u;
    if (!ring_.restore_frame(static_cast<uint64_t>(p_tick), packed, copied)) {
        return false;
    }

    core::BinaryPodReader r(std::span<const uint8_t>(packed.data(), copied));
    uint32_t count = 0u;
    if (!r.read_scalar<uint32_t>(count)) {
        return false;
    }

    for (uint32_t i = 0u; i < count; ++i) {
        uint32_t buf_id = core::INVALID_ID;
        uint32_t bytes  = 0u;
        if (!r.read_scalar<uint32_t>(buf_id) || !r.read_scalar<uint32_t>(bytes)) {
            return false;
        }
        bool allowed = p_buffer_ids.is_empty();
        for (int k = 0; k < p_buffer_ids.size() && !allowed; ++k) {
            if (static_cast<uint32_t>(p_buffer_ids[k]) == buf_id) {
                allowed = true;
            }
        }
        core::MemoryBufferPOD *buf = mgr->get_buffer(buf_id);
        if (!allowed || !buf || !buf->master_block_ptr || bytes > buf->capacity_bytes) {
            return false;
        }
        if (!r.read_bytes(std::span<uint8_t>(buf->master_block_ptr + buf->memory_offset, bytes))) {
            return false;
        }
        buf->used_bytes = bytes;
        if (buf->element_stride > 0u) {
            buf->current_count = static_cast<int64_t>(bytes / buf->element_stride);
        }
    }
    return true;
}

bool NetworkRollbackBufferResource::has_tick(int64_t p_tick) const {
    if (p_tick < 0) return false;
    _ensure_initialized();
    return ring_.find_header(static_cast<uint64_t>(p_tick)) != nullptr;
}

int64_t NetworkRollbackBufferResource::get_tick_checksum(int64_t p_tick) const {
    if (p_tick < 0) return 0;
    _ensure_initialized();
    const core::NetworkRollbackFrameHeaderPOD *hdr = ring_.find_header(static_cast<uint64_t>(p_tick));
    return hdr ? static_cast<int64_t>(hdr->state_fnv1a_64) : 0;
}

int64_t NetworkRollbackBufferResource::get_tick_crc32(int64_t p_tick) const {
    if (p_tick < 0) return 0;
    _ensure_initialized();
    const core::NetworkRollbackFrameHeaderPOD *hdr = ring_.find_header(static_cast<uint64_t>(p_tick));
    return hdr ? static_cast<int64_t>(hdr->state_crc32) : 0;
}

godot::Dictionary NetworkRollbackBufferResource::compare_remote_checksum(int64_t p_tick, int64_t p_remote_checksum) const {
    godot::Dictionary d;
    if (p_tick < 0) {
        d["tick_found"] = false;
        d["matched"]    = false;
        return d;
    }
    _ensure_initialized();
    const auto cmp = ring_.compare_remote_checksum(static_cast<uint64_t>(p_tick), static_cast<uint64_t>(p_remote_checksum));
    d["tick_found"]     = cmp.tick_found;
    d["matched"]        = cmp.matched;
    d["local_checksum"] = static_cast<int64_t>(cmp.local_fnv1a64);
    d["local_crc32"]    = static_cast<int64_t>(cmp.local_crc32);
    return d;
}

int64_t NetworkRollbackBufferResource::get_oldest_tick() const {
    _ensure_initialized();
    return static_cast<int64_t>(ring_.oldest_tick());
}

int64_t NetworkRollbackBufferResource::get_latest_tick() const {
    _ensure_initialized();
    return static_cast<int64_t>(ring_.latest_tick());
}

int NetworkRollbackBufferResource::get_frame_count() const {
    _ensure_initialized();
    return static_cast<int>(ring_.frame_count());
}

} // namespace ideam::godot_ext

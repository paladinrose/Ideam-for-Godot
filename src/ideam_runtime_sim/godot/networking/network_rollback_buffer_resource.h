#pragma once

/**
 * @file network_rollback_buffer_resource.h
 * @brief Godot `Resource` wrapping a circular POD rollback ring buffer with multi-buffer
 *        `MemoryManagerResource` snapshot/restore and deterministic desync checksum comparison.
 */

#include "export.h"
#include "core/networking/networking_ops.h"
#include "godot/memory/memory_manager_resource.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Circular POD rollback ring buffer supporting arbitrary byte snapshots and `MemoryManagerResource` arenas.
 */
class IDEAM_RUNTIME_SIM_API NetworkRollbackBufferResource : public godot::Resource {
    GDCLASS(NetworkRollbackBufferResource, godot::Resource)

private:
    int max_history_ticks_         = 64;
    int bytes_per_frame_           = 16384;
    bool enable_checksums_         = true;
    bool deterministic_canonicalize_ = true;

    mutable core::networking::RollbackRingCore ring_;
    mutable bool initialized_ = false;

    void _ensure_initialized() const;

protected:
    static void _bind_methods();

public:
    NetworkRollbackBufferResource() = default;
    ~NetworkRollbackBufferResource() override = default;

    void set_max_history_ticks(int p_ticks);
    [[nodiscard]] int get_max_history_ticks() const { return max_history_ticks_; }

    void set_bytes_per_frame(int p_bytes);
    [[nodiscard]] int get_bytes_per_frame() const { return bytes_per_frame_; }

    void set_enable_checksums(bool p_enabled) { enable_checksums_ = p_enabled; }
    [[nodiscard]] bool get_enable_checksums() const { return enable_checksums_; }

    void set_deterministic_canonicalize(bool p_enabled) { deterministic_canonicalize_ = p_enabled; }
    [[nodiscard]] bool get_deterministic_canonicalize() const { return deterministic_canonicalize_; }

    bool initialize_buffer();
    void clear();

    bool capture_tick_bytes(int64_t p_tick, const godot::PackedByteArray &p_state, int64_t p_input_hash = 0);
    [[nodiscard]] godot::PackedByteArray restore_tick_bytes(int64_t p_tick) const;

    bool capture_dod_buffers(
        const godot::Ref<MemoryManagerResource> &p_memory,
        int64_t p_tick,
        const godot::PackedInt32Array &p_buffer_ids,
        int64_t p_input_hash = 0
    );
    bool restore_dod_buffers(
        const godot::Ref<MemoryManagerResource> &p_memory,
        int64_t p_tick,
        const godot::PackedInt32Array &p_buffer_ids
    ) const;

    [[nodiscard]] bool has_tick(int64_t p_tick) const;
    [[nodiscard]] int64_t get_tick_checksum(int64_t p_tick) const;
    [[nodiscard]] int64_t get_tick_crc32(int64_t p_tick) const;
    [[nodiscard]] godot::Dictionary compare_remote_checksum(int64_t p_tick, int64_t p_remote_checksum) const;

    [[nodiscard]] int64_t get_oldest_tick() const;
    [[nodiscard]] int64_t get_latest_tick() const;
    [[nodiscard]] int get_frame_count() const;

    [[nodiscard]] core::networking::RollbackRingCore &get_ring_core() const {
        _ensure_initialized();
        return ring_;
    }
};

} // namespace ideam::godot_ext

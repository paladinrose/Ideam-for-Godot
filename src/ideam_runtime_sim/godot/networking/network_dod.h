#pragma once

/**
 * @file network_dod.h
 * @brief Master C++26 DOD coordinator for `IdeamNetworking` (`ideam_runtime_sim`).
 *
 * Owns/shares a `MemoryManagerDOD` and `TaskGraphDOD`, allocates contiguous entity-metadata,
 * current/baseline/interpolation state, dirty-bitset, rollback, input-ring, and scratch packet
 * buffers, manages O(1) `NetworkEntityID <-> LocalDODIndex` remapping, and coordinates
 * hardware-agnostic quantized packet encoding/decoding.
 */

#include "export.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/networking/networking_common.h"
#include "core/networking/networking_ops.h"

#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

namespace ideam::core {

class TaskGraphDOD;

/**
 * @brief Configurable row & byte capacities for `NetworkDOD` arenas.
 */
struct NetworkBufferCapacities {
    uint32_t max_entities            = 4096u;
    uint32_t max_entity_record_bytes = 256u;
    uint32_t rollback_history_ticks  = 64u;
    uint32_t rollback_bytes_per_tick = 16384u;
    uint32_t input_ring_capacity     = 512u;
    uint32_t packet_scratch_bytes    = 65536u;
};

/**
 * @brief Directory of `MemoryManagerDOD` buffer IDs managed by `NetworkDOD`.
 */
struct NetworkBufferManifest {
    uint32_t entity_meta_buffer_id         = INVALID_ID;
    uint32_t state_current_buffer_id       = INVALID_ID;
    uint32_t state_baseline_buffer_id      = INVALID_ID;
    uint32_t state_prev_interp_buffer_id   = INVALID_ID;
    uint32_t dirty_entity_bitset_buffer_id = INVALID_ID;
    uint32_t dirty_field_mask_buffer_id    = INVALID_ID;
    uint32_t rollback_ring_buffer_id       = INVALID_ID;
    uint32_t input_ring_buffer_id          = INVALID_ID;
    uint32_t packet_tx_scratch_buffer_id   = INVALID_ID;
    uint32_t packet_rx_scratch_buffer_id   = INVALID_ID;

    [[nodiscard]] constexpr bool is_initialized() const noexcept {
        return entity_meta_buffer_id != INVALID_ID &&
               state_current_buffer_id != INVALID_ID &&
               state_baseline_buffer_id != INVALID_ID &&
               dirty_entity_bitset_buffer_id != INVALID_ID &&
               dirty_field_mask_buffer_id != INVALID_ID;
    }
};

/**
 * @brief Master C++26 DOD coordinator for `IdeamNetworking`.
 */
class IDEAM_RUNTIME_SIM_API NetworkDOD {
private:
    std::shared_ptr<MemoryManagerDOD> memory_manager_;
    std::shared_ptr<TaskGraphDOD> default_task_graph_;

    NetworkBufferCapacities capacities_{};
    NetworkBufferManifest manifest_{};

    networking::NetworkEntityMap entity_map_;
    networking::WireSchemaCompiled compiled_schema_;
    networking::RollbackRingCore rollback_ring_;
    DeterministicChannelConfigPOD det_config_{};
    NetworkTelemetryPOD telemetry_{};

    std::unordered_map<int32_t, PeerReplicationStatePOD> peer_states_;
    uint32_t local_id_sequence_ = 1u;
    uint32_t tx_sequence_       = 1u;

    template <typename T>
    [[nodiscard]] T *_get_column_ptr(uint32_t p_buffer_id) const noexcept {
        if (!memory_manager_ || p_buffer_id == INVALID_ID) {
            return nullptr;
        }
        MemoryBufferPOD *buf = memory_manager_->get_buffer(p_buffer_id);
        if (!buf || !buf->master_block_ptr) {
            return nullptr;
        }
        return reinterpret_cast<T *>(buf->master_block_ptr + buf->memory_offset);
    }

    void _sync_buffer_count(uint32_t p_buffer_id, uint32_t p_count) noexcept;
    void _sync_entity_meta_column() noexcept;

public:
    explicit NetworkDOD(
        std::shared_ptr<MemoryManagerDOD> p_memory_manager = nullptr,
        const NetworkBufferCapacities &p_capacities = NetworkBufferCapacities{}
    );
    ~NetworkDOD() = default;

    NetworkDOD(const NetworkDOD &) = delete;
    NetworkDOD &operator=(const NetworkDOD &) = delete;
    NetworkDOD(NetworkDOD &&) noexcept = default;
    NetworkDOD &operator=(NetworkDOD &&) noexcept = default;

    bool initialize_buffers(const NetworkBufferCapacities &p_capacities = NetworkBufferCapacities{});
    void reset_all() noexcept;
    void sync_selection_ranges() noexcept;

    [[nodiscard]] std::shared_ptr<MemoryManagerDOD> get_memory_manager() const noexcept { return memory_manager_; }
    [[nodiscard]] MemoryManagerDOD *get_memory_manager_raw() const noexcept { return memory_manager_.get(); }
    [[nodiscard]] std::shared_ptr<TaskGraphDOD> get_default_task_graph() const noexcept { return default_task_graph_; }
    void set_default_task_graph(std::shared_ptr<TaskGraphDOD> p_graph) noexcept { default_task_graph_ = std::move(p_graph); }

    [[nodiscard]] const NetworkBufferCapacities &get_capacities() const noexcept { return capacities_; }
    [[nodiscard]] const NetworkBufferManifest &get_buffer_manifest() const noexcept { return manifest_; }

    void populate_task_buffer_dictionary(godot::Dictionary &r_props, bool p_overwrite_existing = false) const;

    // --- Compiled Schema & Determinism ---
    bool set_compiled_schema(const networking::WireSchemaCompiled &p_schema);
    [[nodiscard]] const networking::WireSchemaCompiled &get_compiled_schema() const noexcept { return compiled_schema_; }
    void set_deterministic_config(const DeterministicChannelConfigPOD &p_cfg) noexcept { det_config_ = p_cfg; }
    [[nodiscard]] const DeterministicChannelConfigPOD &get_deterministic_config() const noexcept { return det_config_; }

    // --- Entity Identity Mapping ---
    [[nodiscard]] uint64_t allocate_network_id(uint32_t p_owner_peer_id = 0u) noexcept;
    bool register_entity(
        uint64_t p_network_id,
        uint32_t p_local_index,
        int32_t p_authority_peer_id = 1,
        uint64_t p_interest_mask = ~0ULL,
        uint64_t p_spawn_tick = 0ULL
    );
    bool unregister_entity_by_net_id(uint64_t p_network_id) noexcept;
    bool unbind_local_index(uint32_t p_local_index) noexcept;
    bool rebind_local_index(uint64_t p_network_id, uint32_t p_new_local_index) noexcept;

    [[nodiscard]] networking::NetworkEntityMap &get_entity_map() noexcept { return entity_map_; }
    [[nodiscard]] const networking::NetworkEntityMap &get_entity_map() const noexcept { return entity_map_; }

    // --- Direct Buffer Accessors ---
    [[nodiscard]] NetworkEntityMetaPOD *get_entity_meta_ptr() const noexcept { return _get_column_ptr<NetworkEntityMetaPOD>(manifest_.entity_meta_buffer_id); }
    [[nodiscard]] uint8_t *get_state_current_ptr() const noexcept { return _get_column_ptr<uint8_t>(manifest_.state_current_buffer_id); }
    [[nodiscard]] uint8_t *get_state_baseline_ptr() const noexcept { return _get_column_ptr<uint8_t>(manifest_.state_baseline_buffer_id); }
    [[nodiscard]] uint8_t *get_state_prev_interp_ptr() const noexcept { return _get_column_ptr<uint8_t>(manifest_.state_prev_interp_buffer_id); }
    [[nodiscard]] uint64_t *get_dirty_entity_bitset_ptr() const noexcept { return _get_column_ptr<uint64_t>(manifest_.dirty_entity_bitset_buffer_id); }
    [[nodiscard]] uint64_t *get_dirty_field_masks_ptr() const noexcept { return _get_column_ptr<uint64_t>(manifest_.dirty_field_mask_buffer_id); }
    [[nodiscard]] uint8_t *get_tx_scratch_ptr() const noexcept { return _get_column_ptr<uint8_t>(manifest_.packet_tx_scratch_buffer_id); }
    [[nodiscard]] uint8_t *get_rx_scratch_ptr() const noexcept { return _get_column_ptr<uint8_t>(manifest_.packet_rx_scratch_buffer_id); }
    [[nodiscard]] size_t get_dirty_bitset_word_count() const noexcept { return (static_cast<size_t>(capacities_.max_entities) + 63u) >> 6; }

    // --- Dirty / Baseline / Packet Operations ---
    void mark_entity_dirty(uint32_t p_local_index, uint64_t p_field_mask = ~0ULL) noexcept;
    uint32_t compute_dirty_from_baseline() noexcept;
    void commit_baseline() noexcept;

    networking::EncodePacketResult encode_snapshot(
        uint64_t p_tick,
        int32_t p_target_peer_id,
        int32_t p_sender_peer_id,
        bool p_force_full,
        bool p_append_crc32,
        uint32_t p_max_packet_bytes,
        std::span<uint8_t> r_out_packet
    ) noexcept;

    networking::DecodePacketResult apply_snapshot_packet(std::span<const uint8_t> p_packet) noexcept;

    // --- Peer Tracking ---
    PeerReplicationStatePOD &get_or_create_peer(int32_t p_peer_id);
    [[nodiscard]] const PeerReplicationStatePOD *find_peer(int32_t p_peer_id) const noexcept;
    void remove_peer(int32_t p_peer_id) noexcept;
    void acknowledge_peer_tick(int32_t p_peer_id, uint64_t p_acked_tick, uint32_t p_ack_seq = 0u);

    // --- Rollback & Input Ring ---
    bool push_input_frame(const NetworkInputFramePOD &p_input) noexcept;
    bool pop_input_frame(NetworkInputFramePOD &r_out) noexcept;
    bool capture_rollback_frame(uint64_t p_tick, uint64_t p_input_hash = 0ULL) noexcept;
    bool restore_rollback_frame(uint64_t p_tick) noexcept;
    [[nodiscard]] networking::RollbackRingCore &get_rollback_ring() noexcept { return rollback_ring_; }
    [[nodiscard]] const networking::RollbackRingCore &get_rollback_ring() const noexcept { return rollback_ring_; }

    // --- Telemetry ---
    [[nodiscard]] NetworkTelemetryPOD &get_telemetry_mut() noexcept { return telemetry_; }
    [[nodiscard]] const NetworkTelemetryPOD &get_telemetry() const noexcept { return telemetry_; }
    [[nodiscard]] uint32_t next_tx_sequence() noexcept { return tx_sequence_++; }
};

} // namespace ideam::core

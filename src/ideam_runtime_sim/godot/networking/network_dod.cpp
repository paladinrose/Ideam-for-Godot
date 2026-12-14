#include "godot/networking/network_dod.h"

#include "core/tasks/task_graph_dod.h"

#include <algorithm>
#include <cstring>

namespace ideam::core {

namespace {

constexpr size_t DEFAULT_NET_MASTER_BLOCK_BYTES    = 16ULL * 1024ULL * 1024ULL;
constexpr size_t DEFAULT_NET_TRANSIENT_BLOCK_BYTES = 2ULL * 1024ULL * 1024ULL;

uint32_t alloc_net_buffer(
    MemoryManagerDOD &r_mgr,
    BufferLayoutType p_layout,
    size_t p_element_stride,
    size_t p_element_count,
    SelectionMode p_sel_mode = SelectionMode::RANGE
) {
    const size_t count = std::max<size_t>(1u, p_element_count);
    const size_t bytes = std::max<size_t>(64u, count * std::max<size_t>(1u, p_element_stride));
    const uint32_t id = (p_layout == BufferLayoutType::RING)
        ? r_mgr.create_buffer(p_layout, bytes, 64u)
        : r_mgr.create_shadowed_buffer(p_layout, bytes, static_cast<int64_t>(count), p_sel_mode);
    if (MemoryBufferPOD *buf = r_mgr.get_buffer(id)) {
        buf->element_stride = static_cast<uint32_t>(p_element_stride);
        buf->current_count  = 0;
        buf->used_bytes     = 0;
        if (buf->master_block_ptr) {
            std::memset(buf->master_block_ptr + buf->memory_offset, 0, bytes);
        }
    }
    return id;
}

} // namespace

NetworkDOD::NetworkDOD(
    std::shared_ptr<MemoryManagerDOD> p_memory_manager,
    const NetworkBufferCapacities &p_capacities
)
    : memory_manager_(std::move(p_memory_manager)),
      capacities_(p_capacities) {
    if (!memory_manager_) {
        memory_manager_ = std::make_shared<MemoryManagerDOD>(
            DEFAULT_NET_MASTER_BLOCK_BYTES,
            DEFAULT_NET_TRANSIENT_BLOCK_BYTES
        );
    }
    default_task_graph_ = std::make_shared<TaskGraphDOD>(memory_manager_.get());
    default_task_graph_->configure_command_arenas(64u * 1024u, 64u * 1024u);
    initialize_buffers(capacities_);
}

void NetworkDOD::_sync_buffer_count(uint32_t p_buffer_id, uint32_t p_count) noexcept {
    if (!memory_manager_ || p_buffer_id == INVALID_ID) {
        return;
    }
    if (MemoryBufferPOD *buf = memory_manager_->get_buffer(p_buffer_id)) {
        const int64_t clamped = std::min<int64_t>(static_cast<int64_t>(p_count), buf->max_elements);
        buf->current_count = clamped;
        buf->used_bytes    = static_cast<size_t>(clamped) * buf->element_stride;
    }
}

void NetworkDOD::_sync_entity_meta_column() noexcept {
    NetworkEntityMetaPOD *dst = get_entity_meta_ptr();
    if (!dst) {
        return;
    }
    std::memset(dst, 0, static_cast<size_t>(capacities_.max_entities) * sizeof(NetworkEntityMetaPOD));
    for (const NetworkEntityMetaPOD &m : entity_map_.metas()) {
        if ((m.flags & NET_ENTITY_ACTIVE) != 0u && m.local_index < capacities_.max_entities) {
            dst[m.local_index] = m;
        }
    }
}

bool NetworkDOD::initialize_buffers(const NetworkBufferCapacities &p_capacities) {
    capacities_.max_entities            = std::max<uint32_t>(16u, p_capacities.max_entities);
    capacities_.max_entity_record_bytes = std::max<uint32_t>(16u, p_capacities.max_entity_record_bytes);
    capacities_.rollback_history_ticks  = std::max<uint32_t>(4u, p_capacities.rollback_history_ticks);
    capacities_.rollback_bytes_per_tick = std::max<uint32_t>(256u, p_capacities.rollback_bytes_per_tick);
    capacities_.input_ring_capacity     = std::max<uint32_t>(16u, p_capacities.input_ring_capacity);
    capacities_.packet_scratch_bytes    = std::max<uint32_t>(1500u, p_capacities.packet_scratch_bytes);

    if (!memory_manager_) {
        memory_manager_ = std::make_shared<MemoryManagerDOD>(
            DEFAULT_NET_MASTER_BLOCK_BYTES,
            DEFAULT_NET_TRANSIENT_BLOCK_BYTES
        );
    }

    entity_map_.initialize(capacities_.max_entities);
    rollback_ring_.initialize(capacities_.rollback_history_ticks, capacities_.rollback_bytes_per_tick);
    peer_states_.clear();
    telemetry_ = NetworkTelemetryPOD{};

    MemoryManagerDOD &mgr = *memory_manager_;
    const size_t bitset_words = get_dirty_bitset_word_count();

    manifest_.entity_meta_buffer_id         = alloc_net_buffer(mgr, BufferLayoutType::AOS, sizeof(NetworkEntityMetaPOD), capacities_.max_entities);
    manifest_.state_current_buffer_id       = alloc_net_buffer(mgr, BufferLayoutType::FLAT, capacities_.max_entity_record_bytes, capacities_.max_entities);
    manifest_.state_baseline_buffer_id      = alloc_net_buffer(mgr, BufferLayoutType::FLAT, capacities_.max_entity_record_bytes, capacities_.max_entities);
    manifest_.state_prev_interp_buffer_id   = alloc_net_buffer(mgr, BufferLayoutType::FLAT, capacities_.max_entity_record_bytes, capacities_.max_entities);
    manifest_.dirty_entity_bitset_buffer_id = alloc_net_buffer(mgr, BufferLayoutType::FLAT, sizeof(uint64_t), bitset_words);
    manifest_.dirty_field_mask_buffer_id    = alloc_net_buffer(mgr, BufferLayoutType::FLAT, sizeof(uint64_t), capacities_.max_entities);
    manifest_.rollback_ring_buffer_id       = alloc_net_buffer(mgr, BufferLayoutType::FLAT, 1u, static_cast<size_t>(capacities_.rollback_history_ticks) * capacities_.rollback_bytes_per_tick);
    manifest_.input_ring_buffer_id          = alloc_net_buffer(mgr, BufferLayoutType::RING, sizeof(NetworkInputFramePOD), capacities_.input_ring_capacity);
    manifest_.packet_tx_scratch_buffer_id   = alloc_net_buffer(mgr, BufferLayoutType::FLAT, 1u, capacities_.packet_scratch_bytes);
    manifest_.packet_rx_scratch_buffer_id   = alloc_net_buffer(mgr, BufferLayoutType::FLAT, 1u, capacities_.packet_scratch_bytes);

    sync_selection_ranges();
    return manifest_.is_initialized();
}

void NetworkDOD::reset_all() noexcept {
    entity_map_.clear();
    rollback_ring_.clear();
    peer_states_.clear();
    telemetry_ = NetworkTelemetryPOD{};

    if (uint64_t *bs = get_dirty_entity_bitset_ptr()) {
        std::memset(bs, 0, get_dirty_bitset_word_count() * sizeof(uint64_t));
    }
    if (uint64_t *fm = get_dirty_field_masks_ptr()) {
        std::memset(fm, 0, static_cast<size_t>(capacities_.max_entities) * sizeof(uint64_t));
    }
    _sync_entity_meta_column();
    sync_selection_ranges();
}

void NetworkDOD::sync_selection_ranges() noexcept {
    const uint32_t active = entity_map_.active_count();
    _sync_buffer_count(manifest_.entity_meta_buffer_id, capacities_.max_entities);
    _sync_buffer_count(manifest_.state_current_buffer_id, capacities_.max_entities);
    _sync_buffer_count(manifest_.state_baseline_buffer_id, capacities_.max_entities);
    _sync_buffer_count(manifest_.state_prev_interp_buffer_id, capacities_.max_entities);
    _sync_buffer_count(manifest_.dirty_field_mask_buffer_id, capacities_.max_entities);
    telemetry_.total_entities_last_tick = active;
}

void NetworkDOD::populate_task_buffer_dictionary(godot::Dictionary &r_props, bool p_overwrite_existing) const {
    auto set_id = [&](const char *p_key, uint32_t p_id) {
        if (p_id == INVALID_ID) {
            return;
        }
        if (p_overwrite_existing || !r_props.has(p_key)) {
            r_props[p_key] = static_cast<int64_t>(p_id);
        }
    };
    set_id("target_buffer_id", manifest_.state_current_buffer_id);
    set_id("baseline_buffer_id", manifest_.state_baseline_buffer_id);
    set_id("dirty_mask_buffer_id", manifest_.dirty_field_mask_buffer_id);
    set_id("prev_buffer_id", manifest_.state_prev_interp_buffer_id);
    set_id("next_buffer_id", manifest_.state_current_buffer_id);
    set_id("output_byte_buffer_id", manifest_.packet_tx_scratch_buffer_id);
    set_id("input_byte_buffer_id", manifest_.packet_rx_scratch_buffer_id);
    set_id("snapshot_buffer_id", manifest_.rollback_ring_buffer_id);
}

bool NetworkDOD::set_compiled_schema(const networking::WireSchemaCompiled &p_schema) {
    if (!p_schema.is_valid()) {
        return false;
    }
    compiled_schema_ = p_schema;
    if (compiled_schema_.raw_entity_bytes > capacities_.max_entity_record_bytes) {
        NetworkBufferCapacities updated = capacities_;
        updated.max_entity_record_bytes = std::max<uint32_t>(compiled_schema_.raw_entity_bytes, 64u);
        updated.rollback_bytes_per_tick = std::max<uint32_t>(
            updated.rollback_bytes_per_tick,
            updated.max_entities * updated.max_entity_record_bytes
        );
        initialize_buffers(updated);
    }
    return true;
}

uint64_t NetworkDOD::allocate_network_id(uint32_t p_owner_peer_id) noexcept {
    return make_network_entity_id(p_owner_peer_id, local_id_sequence_++);
}

bool NetworkDOD::register_entity(
    uint64_t p_network_id,
    uint32_t p_local_index,
    int32_t p_authority_peer_id,
    uint64_t p_interest_mask,
    uint64_t p_spawn_tick
) {
    const bool ok = entity_map_.bind(
        p_network_id,
        p_local_index,
        p_authority_peer_id,
        p_interest_mask,
        compiled_schema_.schema_hash,
        p_spawn_tick,
        NET_ENTITY_ACTIVE | NET_ENTITY_INTERPOLATE
    );
    if (ok) {
        _sync_entity_meta_column();
        sync_selection_ranges();
    }
    return ok;
}

bool NetworkDOD::unregister_entity_by_net_id(uint64_t p_network_id) noexcept {
    const uint32_t local_idx = entity_map_.find_local_index(p_network_id);
    const bool ok = entity_map_.unbind_by_net_id(p_network_id);
    if (ok) {
        if (local_idx < capacities_.max_entities) {
            if (uint64_t *fm = get_dirty_field_masks_ptr()) {
                fm[local_idx] = 0ULL;
            }
            if (uint64_t *bs = get_dirty_entity_bitset_ptr()) {
                const size_t w = static_cast<size_t>(local_idx) >> 6;
                if (w < get_dirty_bitset_word_count()) {
                    bs[w] &= ~(1ULL << (local_idx & 63u));
                }
            }
        }
        _sync_entity_meta_column();
        sync_selection_ranges();
    }
    return ok;
}

bool NetworkDOD::unbind_local_index(uint32_t p_local_index) noexcept {
    const bool ok = entity_map_.unbind_by_local_index(p_local_index);
    if (ok) {
        _sync_entity_meta_column();
        sync_selection_ranges();
    }
    return ok;
}

bool NetworkDOD::rebind_local_index(uint64_t p_network_id, uint32_t p_new_local_index) noexcept {
    const bool ok = entity_map_.rebind_local_index(p_network_id, p_new_local_index);
    if (ok) {
        _sync_entity_meta_column();
    }
    return ok;
}

void NetworkDOD::mark_entity_dirty(uint32_t p_local_index, uint64_t p_field_mask) noexcept {
    if (p_local_index >= capacities_.max_entities) {
        return;
    }
    if (uint64_t *fm = get_dirty_field_masks_ptr()) {
        fm[p_local_index] |= p_field_mask;
    }
    if (uint64_t *bs = get_dirty_entity_bitset_ptr()) {
        const size_t w = static_cast<size_t>(p_local_index) >> 6;
        if (w < get_dirty_bitset_word_count()) {
            bs[w] |= (1ULL << (p_local_index & 63u));
        }
    }
}

uint32_t NetworkDOD::compute_dirty_from_baseline() noexcept {
    const uint32_t dirty = networking::compute_dirty_bitsets_batch(
        compiled_schema_,
        get_state_current_ptr(),
        get_state_baseline_ptr(),
        capacities_.max_entities,
        entity_map_,
        get_dirty_entity_bitset_ptr(),
        get_dirty_bitset_word_count(),
        get_dirty_field_masks_ptr(),
        det_config_.canonicalize_floats != 0u
    );
    telemetry_.dirty_entities_last_tick = dirty;
    telemetry_.total_entities_last_tick = entity_map_.active_count();
    return dirty;
}

void NetworkDOD::commit_baseline() noexcept {
    uint8_t *cur  = get_state_current_ptr();
    uint8_t *base = get_state_baseline_ptr();
    if (cur && base && compiled_schema_.is_valid()) {
        const size_t bytes = static_cast<size_t>(capacities_.max_entities) * compiled_schema_.raw_entity_bytes;
        std::memcpy(base, cur, bytes);
    }
    if (uint64_t *bs = get_dirty_entity_bitset_ptr()) {
        std::memset(bs, 0, get_dirty_bitset_word_count() * sizeof(uint64_t));
    }
    if (uint64_t *fm = get_dirty_field_masks_ptr()) {
        std::memset(fm, 0, static_cast<size_t>(capacities_.max_entities) * sizeof(uint64_t));
    }
}

networking::EncodePacketResult NetworkDOD::encode_snapshot(
    uint64_t p_tick,
    int32_t p_target_peer_id,
    int32_t p_sender_peer_id,
    bool p_force_full,
    bool p_append_crc32,
    uint32_t p_max_packet_bytes,
    std::span<uint8_t> r_out_packet
) noexcept {
    uint64_t peer_interest = ~0ULL;
    uint64_t baseline_tick = 0ULL;
    uint32_t ack_seq       = 0u;
    if (p_target_peer_id > 0) {
        if (const PeerReplicationStatePOD *peer = find_peer(p_target_peer_id)) {
            peer_interest = peer->interest_mask;
            baseline_tick = peer->last_acked_tick;
            ack_seq       = peer->last_ack_sequence;
        }
    }

    const networking::EncodePacketResult res = networking::encode_snapshot_packet(
        compiled_schema_,
        entity_map_,
        get_state_current_ptr(),
        capacities_.max_entities,
        get_dirty_entity_bitset_ptr(),
        get_dirty_bitset_word_count(),
        get_dirty_field_masks_ptr(),
        p_tick,
        baseline_tick,
        p_sender_peer_id,
        next_tx_sequence(),
        ack_seq,
        peer_interest,
        0,
        p_force_full,
        p_append_crc32,
        det_config_.canonicalize_floats != 0u,
        p_max_packet_bytes,
        r_out_packet
    );

    if (res.ok) {
        ++telemetry_.packets_encoded;
        telemetry_.bytes_encoded   += res.bytes_written;
        telemetry_.raw_state_bytes += res.raw_bytes_represented;
    }
    return res;
}

networking::DecodePacketResult NetworkDOD::apply_snapshot_packet(std::span<const uint8_t> p_packet) noexcept {
    networking::DecodePacketResult res = networking::decode_snapshot_packet(
        compiled_schema_,
        entity_map_,
        p_packet,
        get_state_current_ptr(),
        capacities_.max_entities,
        get_state_prev_interp_ptr(),
        nullptr
    );
    if (res.ok) {
        ++telemetry_.packets_decoded;
        telemetry_.bytes_decoded += p_packet.size();
    } else if (res.schema_mismatch) {
        ++telemetry_.schema_mismatches;
    }
    return res;
}

PeerReplicationStatePOD &NetworkDOD::get_or_create_peer(int32_t p_peer_id) {
    auto it = peer_states_.find(p_peer_id);
    if (it != peer_states_.end()) {
        return it->second;
    }
    PeerReplicationStatePOD state{};
    state.peer_id          = p_peer_id;
    state.interest_mask    = ~0ULL;
    state.max_packet_bytes = NETWORK_DEFAULT_MTU_BYTES;
    return peer_states_.emplace(p_peer_id, state).first->second;
}

const PeerReplicationStatePOD *NetworkDOD::find_peer(int32_t p_peer_id) const noexcept {
    auto it = peer_states_.find(p_peer_id);
    return (it != peer_states_.end()) ? &it->second : nullptr;
}

void NetworkDOD::remove_peer(int32_t p_peer_id) noexcept {
    peer_states_.erase(p_peer_id);
}

void NetworkDOD::acknowledge_peer_tick(int32_t p_peer_id, uint64_t p_acked_tick, uint32_t p_ack_seq) {
    PeerReplicationStatePOD &peer = get_or_create_peer(p_peer_id);
    if (p_acked_tick > peer.last_acked_tick) {
        peer.last_acked_tick = p_acked_tick;
    }
    if (p_ack_seq > peer.last_ack_sequence) {
        peer.last_ack_sequence = p_ack_seq;
    }
}

bool NetworkDOD::push_input_frame(const NetworkInputFramePOD &p_input) noexcept {
    if (!memory_manager_ || manifest_.input_ring_buffer_id == INVALID_ID) {
        return false;
    }
    return memory_manager_->ring_push(manifest_.input_ring_buffer_id, &p_input, sizeof(NetworkInputFramePOD));
}

bool NetworkDOD::pop_input_frame(NetworkInputFramePOD &r_out) noexcept {
    if (!memory_manager_ || manifest_.input_ring_buffer_id == INVALID_ID) {
        return false;
    }
    return memory_manager_->ring_pop(manifest_.input_ring_buffer_id, &r_out, sizeof(NetworkInputFramePOD));
}

bool NetworkDOD::capture_rollback_frame(uint64_t p_tick, uint64_t p_input_hash) noexcept {
    const uint8_t *cur = get_state_current_ptr();
    if (!cur || !compiled_schema_.is_valid()) {
        return false;
    }
    const size_t bytes = std::min<size_t>(
        static_cast<size_t>(capacities_.max_entities) * compiled_schema_.raw_entity_bytes,
        rollback_ring_.bytes_per_frame()
    );
    return rollback_ring_.capture_frame(
        p_tick,
        std::span<const uint8_t>(cur, bytes),
        entity_map_.active_count(),
        p_input_hash,
        true
    );
}

bool NetworkDOD::restore_rollback_frame(uint64_t p_tick) noexcept {
    uint8_t *cur = get_state_current_ptr();
    if (!cur || !compiled_schema_.is_valid()) {
        return false;
    }
    const size_t max_bytes = static_cast<size_t>(capacities_.max_entities) * compiled_schema_.raw_entity_bytes;
    uint32_t copied = 0u;
    const bool ok = rollback_ring_.restore_frame(p_tick, std::span<uint8_t>(cur, max_bytes), copied);
    if (ok) {
        ++telemetry_.rollbacks_triggered;
    }
    return ok;
}

} // namespace ideam::core

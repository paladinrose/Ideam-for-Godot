#pragma once

/**
 * @file networking_ops.h
 * @brief Coarse `IDEAM_RUNTIME_SIM_API` wire-schema compilation, `NetworkEntityID <-> LocalDODIndex`
 *        remapping, dirty-bitset delta encoding/decoding, POD rollback ring buffers, and state interpolation.
 *
 * Pure C++26 DOD implementation compiled under `pure_core_env` with ZERO `godot_cpp` dependencies.
 */

#include "export.h"
#include "core/networking/networking_common.h"
#include "core/networking/networking_determinism.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core::networking {

/**
 * @brief Compiled flat wire schema with deterministic 64-bit `schema_hash` and record layout.
 */
struct WireSchemaCompiled {
    std::vector<WireFieldDescPOD> fields;
    uint64_t schema_hash              = 0ULL;
    uint32_t raw_entity_bytes         = 0u;
    uint32_t max_wire_bits_per_entity = 0u;
    bool deterministic_safe           = false;

    [[nodiscard]] bool is_valid() const noexcept {
        return !fields.empty() && fields.size() <= NETWORK_MAX_SCHEMA_FIELDS && schema_hash != 0ULL && raw_entity_bytes > 0u;
    }
};

/**
 * @brief Result returned by `encode_snapshot_packet`, `encode_checksum_packet`, etc.
 */
struct EncodePacketResult {
    size_t bytes_written          = 0u;
    uint32_t entities_encoded     = 0u;
    uint64_t raw_bytes_represented = 0ULL;
    bool truncated_by_budget      = false;
    bool ok                       = false;
};

/**
 * @brief Result returned by `decode_snapshot_packet`.
 */
struct DecodePacketResult {
    NetworkPacketHeaderPOD header{};
    uint32_t entities_applied = 0u;
    bool ok                   = false;
    bool schema_mismatch      = false;
    bool crc_mismatch         = false;
    bool truncated_payload    = false;
    std::vector<uint64_t> unknown_network_ids;
};

/**
 * @brief Result returned by `RollbackRingCore::compare_remote_checksum`.
 */
struct ChecksumCompareResult {
    bool tick_found        = false;
    bool matched           = false;
    uint64_t local_fnv1a64 = 0ULL;
    uint32_t local_crc32   = 0u;
};

/**
 * @brief Compiles `WireFieldDescPOD` descriptors into a packed record layout & FNV-1a64 `schema_hash`.
 */
IDEAM_RUNTIME_SIM_API bool compile_wire_schema(
    std::span<const WireFieldDescPOD> p_fields,
    WireSchemaCompiled &r_out
);

/**
 * @brief O(1) bidirectional `NetworkEntityID <-> LocalDODIndex` flat hash map & dense metadata table.
 *
 * Handles dynamic entity spawn/despawn and local DOD arena compaction (`rebind_local_index`)
 * without pointer chasing or heap allocations on lookups.
 */
class IDEAM_RUNTIME_SIM_API NetworkEntityMap {
private:
    struct HashBucket {
        uint64_t network_id = INVALID_NETWORK_ENTITY_ID;
        uint32_t meta_slot  = INVALID_ID;
        uint8_t state       = 0u; // 0 = empty, 1 = occupied, 2 = tombstone
    };

    std::vector<HashBucket> net_to_meta_;
    std::vector<NetworkEntityMetaPOD> metas_;
    std::vector<uint32_t> local_to_meta_;
    uint32_t active_count_ = 0u;

    void _rehash(size_t p_min_buckets);
    [[nodiscard]] uint32_t _lookup_meta_slot(uint64_t p_network_id) const noexcept;

public:
    void initialize(uint32_t p_max_local_entities);
    void clear() noexcept;

    bool bind(
        uint64_t p_network_id,
        uint32_t p_local_index,
        int32_t p_authority_peer_id = 1,
        uint64_t p_interest_mask = ~0ULL,
        uint64_t p_schema_hash = 0ULL,
        uint64_t p_spawn_tick = 0ULL,
        uint32_t p_flags = NET_ENTITY_ACTIVE
    );

    bool unbind_by_net_id(uint64_t p_network_id) noexcept;
    bool unbind_by_local_index(uint32_t p_local_index) noexcept;
    bool rebind_local_index(uint64_t p_network_id, uint32_t p_new_local_index) noexcept;

    [[nodiscard]] uint32_t find_local_index(uint64_t p_network_id) const noexcept;
    [[nodiscard]] uint64_t find_network_id(uint32_t p_local_index) const noexcept;
    [[nodiscard]] NetworkEntityMetaPOD *find_meta_by_net_id(uint64_t p_network_id) noexcept;
    [[nodiscard]] const NetworkEntityMetaPOD *find_meta_by_net_id(uint64_t p_network_id) const noexcept;
    [[nodiscard]] NetworkEntityMetaPOD *find_meta_by_local(uint32_t p_local_index) noexcept;
    [[nodiscard]] const NetworkEntityMetaPOD *find_meta_by_local(uint32_t p_local_index) const noexcept;

    [[nodiscard]] uint32_t active_count() const noexcept { return active_count_; }
    [[nodiscard]] uint32_t local_capacity() const noexcept { return static_cast<uint32_t>(local_to_meta_.size()); }
    [[nodiscard]] std::span<const NetworkEntityMetaPOD> metas() const noexcept { return metas_; }
    [[nodiscard]] std::span<NetworkEntityMetaPOD> metas_mut() noexcept { return metas_; }
};

/**
 * @brief Compares `p_current_records` against `p_baseline_records` per field epsilon and
 *        populates `r_dirty_entity_bitset` (1 bit per local slot) & `r_dirty_field_masks` (`uint64_t` per slot).
 * @return Number of dirty entity slots detected.
 */
IDEAM_RUNTIME_SIM_API uint32_t compute_dirty_bitsets_batch(
    const WireSchemaCompiled &p_schema,
    const uint8_t *p_current_records,
    const uint8_t *p_baseline_records,
    uint32_t p_entity_capacity,
    const NetworkEntityMap &p_entity_map,
    uint64_t *r_dirty_entity_bitset,
    size_t p_bitset_word_count,
    uint64_t *r_dirty_field_masks,
    bool p_canonicalize_floats = false
) noexcept;

/**
 * @brief Encodes a hardware-agnostic quantized full or dirty-bitset delta snapshot packet.
 * @note Never dumps raw padded DOD buffers; respects `p_max_packet_bytes`, interest masks,
 *       authority filters, and optional trailing IEEE CRC-32.
 */
IDEAM_RUNTIME_SIM_API EncodePacketResult encode_snapshot_packet(
    const WireSchemaCompiled &p_schema,
    const NetworkEntityMap &p_entity_map,
    const uint8_t *p_current_records,
    uint32_t p_entity_capacity,
    const uint64_t *p_dirty_entity_bitset,
    size_t p_bitset_word_count,
    const uint64_t *p_dirty_field_masks,
    uint64_t p_tick,
    uint64_t p_baseline_tick,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    uint32_t p_ack_sequence,
    uint64_t p_peer_interest_mask,
    int32_t p_authority_filter_peer,
    bool p_force_full,
    bool p_append_crc32,
    bool p_deterministic_canonicalize,
    uint32_t p_max_packet_bytes,
    std::span<uint8_t> r_out_packet
) noexcept;

/**
 * @brief Validates header/schema/CRC-32 and decodes a snapshot packet into `r_target_records`,
 *        remapping `NetworkEntityID -> LocalDODIndex` via `p_entity_map`.
 */
IDEAM_RUNTIME_SIM_API DecodePacketResult decode_snapshot_packet(
    const WireSchemaCompiled &p_schema,
    const NetworkEntityMap &p_entity_map,
    std::span<const uint8_t> p_packet,
    uint8_t *r_target_records,
    uint32_t p_entity_capacity,
    uint8_t *r_prev_interp_records = nullptr,
    uint64_t *r_applied_field_masks = nullptr
) noexcept;

/**
 * @brief Encodes a canonical `STATE_CHECKSUM` packet for deterministic lockstep/rollback verification.
 */
IDEAM_RUNTIME_SIM_API size_t encode_checksum_packet(
    uint64_t p_tick,
    uint64_t p_schema_hash,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    uint64_t p_state_fnv1a64,
    uint32_t p_state_crc32,
    bool p_append_crc32,
    std::span<uint8_t> r_out_packet
) noexcept;

/**
 * @brief Decodes a `STATE_CHECKSUM` packet.
 */
IDEAM_RUNTIME_SIM_API bool decode_checksum_packet(
    std::span<const uint8_t> p_packet,
    NetworkPacketHeaderPOD &r_header,
    uint64_t &r_state_fnv1a64,
    uint32_t &r_state_crc32
) noexcept;

/**
 * @brief Encodes a deterministic `NetworkInputFramePOD` packet.
 */
IDEAM_RUNTIME_SIM_API size_t encode_input_frame_packet(
    const NetworkInputFramePOD &p_input,
    uint64_t p_schema_hash,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    bool p_append_crc32,
    std::span<uint8_t> r_out_packet
) noexcept;

/**
 * @brief Decodes a deterministic `NetworkInputFramePOD` packet.
 */
IDEAM_RUNTIME_SIM_API bool decode_input_frame_packet(
    std::span<const uint8_t> p_packet,
    NetworkPacketHeaderPOD &r_header,
    NetworkInputFramePOD &r_input
) noexcept;

/**
 * @brief Encodes an `ACK_FRAME` packet acknowledging a peer's tick and sequence.
 */
IDEAM_RUNTIME_SIM_API size_t encode_ack_packet(
    uint64_t p_acked_tick,
    uint64_t p_schema_hash,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    uint32_t p_ack_sequence,
    bool p_append_crc32,
    std::span<uint8_t> r_out_packet
) noexcept;

/**
 * @brief Validates packet magic/version and trailing CRC-32 (if `NET_PKT_HAS_CRC32` is set).
 */
IDEAM_RUNTIME_SIM_API bool validate_packet_integrity(
    std::span<const uint8_t> p_packet,
    NetworkPacketHeaderPOD &r_header,
    bool &r_crc_ok
) noexcept;

/**
 * @brief Contiguous circular POD rollback ring buffer supporting arbitrary frame sizes and desync digests.
 */
class IDEAM_RUNTIME_SIM_API RollbackRingCore {
private:
    std::vector<NetworkRollbackFrameHeaderPOD> headers_;
    std::vector<uint8_t> storage_;
    uint32_t max_frames_      = 0u;
    uint32_t bytes_per_frame_ = 0u;
    uint32_t write_cursor_    = 0u;
    uint32_t count_           = 0u;

public:
    void initialize(uint32_t p_max_frames, uint32_t p_bytes_per_frame);
    void clear() noexcept;

    bool capture_frame(
        uint64_t p_tick,
        std::span<const uint8_t> p_state_bytes,
        uint32_t p_entity_count = 0u,
        uint64_t p_input_fnv1a64 = 0ULL,
        bool p_compute_digests = true
    ) noexcept;

    bool restore_frame(uint64_t p_tick, std::span<uint8_t> r_out_state, uint32_t &r_bytes_copied) const noexcept;
    [[nodiscard]] const NetworkRollbackFrameHeaderPOD *find_header(uint64_t p_tick) const noexcept;
    [[nodiscard]] ChecksumCompareResult compare_remote_checksum(uint64_t p_tick, uint64_t p_remote_fnv1a64) const noexcept;

    [[nodiscard]] uint32_t max_frames() const noexcept { return max_frames_; }
    [[nodiscard]] uint32_t bytes_per_frame() const noexcept { return bytes_per_frame_; }
    [[nodiscard]] uint32_t frame_count() const noexcept { return count_; }
    [[nodiscard]] uint64_t oldest_tick() const noexcept;
    [[nodiscard]] uint64_t latest_tick() const noexcept;
};

/**
 * @brief Computes canonical FNV-1a64 and IEEE CRC-32 digests over contiguous state bytes,
 *        optionally canonicalizing IEEE-754 floats according to `p_schema`.
 */
IDEAM_RUNTIME_SIM_API void compute_canonical_state_digest(
    const WireSchemaCompiled *p_optional_schema,
    std::span<const uint8_t> p_state_bytes,
    uint32_t p_entity_count,
    bool p_canonicalize_floats,
    bool p_flush_subnormals,
    uint64_t &r_fnv1a64,
    uint32_t &r_crc32
) noexcept;

/**
 * @brief Interpolates fields flagged with `WIRE_FIELD_INTERPOLATE` between `p_prev_records`
 *        and `p_target_records` into `r_out_records` using factor `p_alpha`.
 */
IDEAM_RUNTIME_SIM_API void interpolate_state_records_batch(
    const WireSchemaCompiled &p_schema,
    const uint8_t *p_prev_records,
    const uint8_t *p_target_records,
    uint8_t *r_out_records,
    uint32_t p_entity_count,
    float p_alpha
) noexcept;

} // namespace ideam::core::networking

#pragma once

/**
 * @file networking_common.h
 * @brief Pure C++26 PODs, wire-format enums, bit-packing streams, and quantization math for `IdeamNetworking`.
 *
 * Designed around two governing goals:
 * 1. Hardware-agnostic canonical little-endian wire schemas (never transmitting raw padded `MemoryBufferPOD` slices).
 * 2. Self-evident, zero-allocation bit-level packing, quantization, and deterministic POD layouts.
 *
 * @note Layer: Pure C++26 (`ideam_runtime_sim/core/networking`), zero `godot-cpp` dependencies.
 * @note Thread-safety: Stateless inline helpers and stack-local cursors are fully reentrant.
 */

#include "core/memory/memory_common.h"
#include "core/utilities/hash_and_serialization.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace ideam::core {

inline constexpr uint32_t NETWORK_WIRE_MAGIC          = 0x49444E54u; // "IDNT"
inline constexpr uint16_t NETWORK_PROTOCOL_VERSION    = 1u;
inline constexpr uint32_t NETWORK_WIRE_HEADER_BYTES   = 48u;
inline constexpr uint32_t NETWORK_MAX_SCHEMA_FIELDS   = 64u;
inline constexpr uint64_t INVALID_NETWORK_ENTITY_ID   = 0ULL;
inline constexpr uint32_t NETWORK_DEFAULT_MTU_BYTES   = 1200u;
inline constexpr uint32_t NETWORK_CHUNK_HEADER_BYTES  = 16u;

/**
 * @brief Supported scalar, vector, quaternion, color, and fixed-byte wire field types.
 */
enum class WireFieldType : uint8_t {
    BOOL        = 0,
    INT32       = 1,
    UINT32      = 2,
    INT64       = 3,
    FLOAT32     = 4,
    FLOAT64     = 5,
    VECTOR2     = 6,
    VECTOR3     = 7,
    VECTOR4     = 8,
    QUATERNION  = 9,
    COLOR       = 10,
    BYTES_FIXED = 11
};

/**
 * @brief Per-field wire compression / quantization encoding strategy.
 */
enum class WireQuantizationMode : uint8_t {
    RAW_IEEE_LE        = 0,
    QUANTIZED_U8       = 1,
    QUANTIZED_U16      = 2,
    QUANTIZED_U32      = 3,
    HALF_FLOAT_16      = 4,
    SMALLEST_THREE_QUAT = 5,
    VARINT_LEB128      = 6,
    VARINT_ZIGZAG      = 7,
    FIXED_POINT_Q16_16 = 8,
    FIXED_POINT_Q32_32 = 9
};

/**
 * @brief Canonical packet payload types carried inside `NetworkPacketHeaderPOD`.
 */
enum class NetworkPacketType : uint8_t {
    SNAPSHOT_FULL    = 0,
    SNAPSHOT_DELTA   = 1,
    INPUT_FRAME      = 2,
    STATE_CHECKSUM   = 3,
    ACK_FRAME        = 4,
    ENTITY_LIFECYCLE = 5,
    MTU_CHUNK        = 6,
    CUSTOM_RAW       = 7
};

/**
 * @brief Transport / topology orchestration modes supported by `DataOrientedNetworking`.
 */
enum class NetworkTopologyMode : uint8_t {
    MODE_MANUAL                 = 0,
    MODE_SCENE_MULTIPLAYER      = 1,
    MODE_PACKET_PEER            = 2,
    MODE_STREAM_PEER            = 3,
    MODE_DETERMINISTIC_ROLLBACK = 4
};

/**
 * @brief Transport reliability hint mapped onto Godot's `MultiplayerPeer::TransferMode`.
 */
enum class NetworkTransferHint : uint8_t {
    TRANSFER_UNRELIABLE         = 0,
    TRANSFER_UNRELIABLE_ORDERED = 1,
    TRANSFER_RELIABLE           = 2
};

/**
 * @brief Bitmask flags in `NetworkPacketHeaderPOD::flags`.
 */
enum NetworkPacketFlags : uint16_t {
    NET_PKT_NONE               = 0u,
    NET_PKT_HAS_CRC32          = 1u << 0,
    NET_PKT_STRICT_DETERMINISM = 1u << 1,
    NET_PKT_BITPACKED          = 1u << 2,
    NET_PKT_IS_BASELINE        = 1u << 3,
    NET_PKT_IS_FRAGMENT        = 1u << 4
};

/**
 * @brief Bitmask flags in `NetworkEntityMetaPOD::flags`.
 */
enum NetworkEntityFlags : uint32_t {
    NET_ENTITY_NONE            = 0u,
    NET_ENTITY_ACTIVE          = 1u << 0,
    NET_ENTITY_LOCAL_AUTHORITY = 1u << 1,
    NET_ENTITY_DIRTY           = 1u << 2,
    NET_ENTITY_INTERPOLATE     = 1u << 3,
    NET_ENTITY_DETERMINISTIC   = 1u << 4,
    NET_ENTITY_PENDING_DESPAWN = 1u << 5
};

/**
 * @brief Wire field flags inside `WireFieldDescPOD::flags`.
 */
enum WireFieldFlags : uint8_t {
    WIRE_FIELD_NONE         = 0u,
    WIRE_FIELD_INTERPOLATE  = 1u << 0,
    WIRE_FIELD_DETERMINISTIC = 1u << 1,
    WIRE_FIELD_ALWAYS_SEND  = 1u << 2
};

// ============================================================================
// 64-Byte Cache-Line Aligned DOD Networking PODs
// ============================================================================

/**
 * @brief In-memory representation of a canonical wire packet header.
 * @note Serialized field-by-field via `write_packet_header` / `read_packet_header`
 *       (never transmitted via raw `memcpy`).
 */
struct alignas(64) NetworkPacketHeaderPOD {
    uint32_t magic            = NETWORK_WIRE_MAGIC;
    uint16_t protocol_version = NETWORK_PROTOCOL_VERSION;
    uint8_t packet_type       = static_cast<uint8_t>(NetworkPacketType::SNAPSHOT_DELTA);
    uint8_t reserved_u8       = 0u;
    uint64_t tick             = 0ULL;
    uint64_t baseline_tick    = 0ULL;
    uint64_t schema_hash      = 0ULL;
    int32_t sender_peer_id    = 0;
    uint16_t flags            = NET_PKT_BITPACKED;
    uint16_t entity_count     = 0u;
    uint32_t payload_bytes    = 0u;
    uint32_t sequence         = 0u;
    uint32_t ack_sequence     = 0u;
    uint32_t crc32            = 0u;
    uint8_t reserved[8]       = {};
};
static_assert(std::is_trivially_copyable_v<NetworkPacketHeaderPOD>, "NetworkPacketHeaderPOD must be trivially copyable!");
static_assert(sizeof(NetworkPacketHeaderPOD) == 64, "NetworkPacketHeaderPOD must be exactly 64 bytes!");

/**
 * @brief Pure C++26 descriptor for one field in a compiled wire schema.
 */
struct alignas(64) WireFieldDescPOD {
    uint64_t field_hash        = 0ULL;
    uint8_t field_type         = static_cast<uint8_t>(WireFieldType::FLOAT32);
    uint8_t quantization_mode  = static_cast<uint8_t>(WireQuantizationMode::RAW_IEEE_LE);
    uint8_t component_count    = 1u;
    uint8_t flags              = WIRE_FIELD_INTERPOLATE;
    uint16_t fixed_byte_len    = 4u;
    uint16_t reserved_u16      = 0u;
    float min_value            = -1000.0f;
    float max_value            = 1000.0f;
    float change_epsilon       = 0.0001f;
    float priority_weight      = 1.0f;
    uint32_t dod_buffer_id     = INVALID_ID;
    uint32_t dod_column_offset = 0u;
    uint32_t dod_column_stride = 0u;
    uint32_t record_byte_offset = 0u;
    uint32_t record_byte_size  = 4u;
    uint8_t reserved[12]       = {};
};
static_assert(std::is_trivially_copyable_v<WireFieldDescPOD>, "WireFieldDescPOD must be trivially copyable!");
static_assert(sizeof(WireFieldDescPOD) == 64, "WireFieldDescPOD must be exactly 64 bytes!");

/**
 * @brief Per-entity replication & identity mapping metadata stored in contiguous DOD arrays.
 */
struct alignas(64) NetworkEntityMetaPOD {
    uint64_t network_id          = INVALID_NETWORK_ENTITY_ID;
    uint64_t schema_hash         = 0ULL;
    uint64_t interest_group_mask = ~0ULL;
    uint64_t spawn_tick          = 0ULL;
    uint64_t last_dirty_tick     = 0ULL;
    uint32_t local_index         = INVALID_ID;
    int32_t authority_peer_id    = 1;
    uint32_t flags               = NET_ENTITY_NONE;
    float priority_base          = 1.0f;
    float priority_accum         = 0.0f;
    uint32_t reserved            = 0u;
};
static_assert(std::is_trivially_copyable_v<NetworkEntityMetaPOD>, "NetworkEntityMetaPOD must be trivially copyable!");
static_assert(sizeof(NetworkEntityMetaPOD) == 64, "NetworkEntityMetaPOD must be exactly 64 bytes!");

/**
 * @brief Per-remote-peer replication tracking (ack baseline, interest, MTU budget, RTT).
 */
struct alignas(64) PeerReplicationStatePOD {
    uint64_t last_acked_tick      = 0ULL;
    uint64_t last_sent_tick       = 0ULL;
    uint64_t interest_mask        = ~0ULL;
    uint64_t bytes_sent_total     = 0ULL;
    uint64_t bytes_received_total = 0ULL;
    int32_t peer_id               = 0;
    uint32_t max_packet_bytes     = NETWORK_DEFAULT_MTU_BYTES;
    float rtt_ms                  = 0.0f;
    float packet_loss_ratio       = 0.0f;
    uint32_t last_ack_sequence    = 0u;
    uint32_t flags                = 0u;
};
static_assert(std::is_trivially_copyable_v<PeerReplicationStatePOD>, "PeerReplicationStatePOD must be trivially copyable!");
static_assert(sizeof(PeerReplicationStatePOD) == 64, "PeerReplicationStatePOD must be exactly 64 bytes!");

/**
 * @brief Circular rollback ring frame header locking tick, ring byte slice, and state digests.
 */
struct alignas(64) NetworkRollbackFrameHeaderPOD {
    uint64_t tick              = 0ULL;
    uint64_t frame_byte_offset = 0ULL;
    uint64_t state_fnv1a_64    = 0ULL;
    uint64_t input_fnv1a_64    = 0ULL;
    uint32_t frame_byte_size   = 0u;
    uint32_t state_crc32       = 0u;
    uint32_t entity_count      = 0u;
    uint32_t flags             = 0u;
    uint8_t reserved[16]       = {};
};
static_assert(std::is_trivially_copyable_v<NetworkRollbackFrameHeaderPOD>, "NetworkRollbackFrameHeaderPOD must be trivially copyable!");
static_assert(sizeof(NetworkRollbackFrameHeaderPOD) == 64, "NetworkRollbackFrameHeaderPOD must be exactly 64 bytes!");

/**
 * @brief Deterministic fixed-point input frame POD for lockstep / rollback prediction.
 */
struct alignas(64) NetworkInputFramePOD {
    uint64_t tick             = 0ULL;
    uint64_t input_mask       = 0ULL;
    int32_t peer_id           = 0;
    int32_t axis_x_q16        = 0;
    int32_t axis_y_q16        = 0;
    int32_t axis_z_q16        = 0;
    int32_t aim_x_q16         = 0;
    int32_t aim_y_q16         = 0;
    uint8_t payload_bytes[20] = {};
    uint8_t payload_len       = 0u;
    uint8_t flags             = 0u;
    uint16_t reserved         = 0u;
};
static_assert(std::is_trivially_copyable_v<NetworkInputFramePOD>, "NetworkInputFramePOD must be trivially copyable!");
static_assert(sizeof(NetworkInputFramePOD) == 64, "NetworkInputFramePOD must be exactly 64 bytes!");

/**
 * @brief Configuration for the `strict_ieee` deterministic channel & rollback scheduler.
 */
struct alignas(64) DeterministicChannelConfigPOD {
    uint64_t session_seed           = 0x494445414D4E4554ULL;
    uint32_t tick_rate_hz           = 60u;
    uint32_t input_delay_ticks      = 2u;
    uint32_t max_rollback_ticks     = 64u;
    uint32_t checksum_interval_ticks = 15u;
    uint8_t require_strict_ieee_build = 0u;
    uint8_t canonicalize_floats     = 1u;
    uint8_t use_fixed_point_wire    = 0u;
    uint8_t flush_subnormals        = 1u;
    uint8_t reserved[36]            = {};
};
static_assert(std::is_trivially_copyable_v<DeterministicChannelConfigPOD>, "DeterministicChannelConfigPOD must be trivially copyable!");
static_assert(sizeof(DeterministicChannelConfigPOD) == 64, "DeterministicChannelConfigPOD must be exactly 64 bytes!");

/**
 * @brief Runtime packet, compression, rollback, and desync telemetry snapshot.
 */
struct alignas(64) NetworkTelemetryPOD {
    uint64_t packets_encoded          = 0ULL;
    uint64_t packets_decoded          = 0ULL;
    uint64_t bytes_encoded            = 0ULL;
    uint64_t bytes_decoded            = 0ULL;
    uint64_t raw_state_bytes          = 0ULL;
    uint32_t dirty_entities_last_tick = 0u;
    uint32_t total_entities_last_tick = 0u;
    uint32_t rollbacks_triggered      = 0u;
    uint32_t max_rollback_depth       = 0u;
    uint32_t checksum_matches         = 0u;
    uint16_t checksum_mismatches      = 0u;
    uint16_t schema_mismatches        = 0u;
};
static_assert(std::is_trivially_copyable_v<NetworkTelemetryPOD>, "NetworkTelemetryPOD must be trivially copyable!");
static_assert(sizeof(NetworkTelemetryPOD) == 64, "NetworkTelemetryPOD must be exactly 64 bytes!");

// ============================================================================
// NetworkEntityID Helpers
// ============================================================================

[[nodiscard]] constexpr uint64_t make_network_entity_id(uint32_t p_owner_peer_id, uint32_t p_local_seq) noexcept {
    const uint64_t id = (static_cast<uint64_t>(p_owner_peer_id) << 32) | static_cast<uint64_t>(p_local_seq);
    return (id == INVALID_NETWORK_ENTITY_ID) ? 1ULL : id;
}

[[nodiscard]] constexpr uint32_t extract_network_entity_owner(uint64_t p_network_id) noexcept {
    return static_cast<uint32_t>(p_network_id >> 32);
}

[[nodiscard]] constexpr uint32_t extract_network_entity_seq(uint64_t p_network_id) noexcept {
    return static_cast<uint32_t>(p_network_id & 0xFFFFFFFFULL);
}

// ============================================================================
// Wire Field Sizing & Quantization Helpers (Pure C++26, Inline)
// ============================================================================

[[nodiscard]] constexpr uint8_t wire_field_component_count(WireFieldType p_type) noexcept {
    switch (p_type) {
        case WireFieldType::VECTOR2:    return 2u;
        case WireFieldType::VECTOR3:    return 3u;
        case WireFieldType::VECTOR4:
        case WireFieldType::QUATERNION:
        case WireFieldType::COLOR:      return 4u;
        default:                        return 1u;
    }
}

[[nodiscard]] constexpr uint32_t wire_field_raw_byte_size(WireFieldType p_type, uint16_t p_fixed_bytes = 4u) noexcept {
    switch (p_type) {
        case WireFieldType::BOOL:        return 1u;
        case WireFieldType::INT32:       return 4u;
        case WireFieldType::UINT32:      return 4u;
        case WireFieldType::INT64:       return 8u;
        case WireFieldType::FLOAT32:     return 4u;
        case WireFieldType::FLOAT64:     return 8u;
        case WireFieldType::VECTOR2:     return 8u;
        case WireFieldType::VECTOR3:     return 12u;
        case WireFieldType::VECTOR4:     return 16u;
        case WireFieldType::QUATERNION:  return 16u;
        case WireFieldType::COLOR:       return 16u;
        case WireFieldType::BYTES_FIXED: return std::max<uint32_t>(1u, p_fixed_bytes);
        default:                         return 4u;
    }
}

[[nodiscard]] constexpr uint32_t wire_field_max_bit_width(const WireFieldDescPOD &p_desc) noexcept {
    const auto ftype = static_cast<WireFieldType>(p_desc.field_type);
    const auto qmode = static_cast<WireQuantizationMode>(p_desc.quantization_mode);
    const uint32_t comps = std::max<uint32_t>(1u, wire_field_component_count(ftype));

    if (ftype == WireFieldType::BOOL) {
        return 1u;
    }
    if (ftype == WireFieldType::BYTES_FIXED) {
        return std::max<uint32_t>(1u, p_desc.fixed_byte_len) * 8u;
    }
    if (ftype == WireFieldType::QUATERNION && qmode == WireQuantizationMode::SMALLEST_THREE_QUAT) {
        return 48u; // 2-bit largest index + 3 x 15-bit signed normalized components + 1 parity bit
    }

    switch (qmode) {
        case WireQuantizationMode::QUANTIZED_U8:       return comps * 8u;
        case WireQuantizationMode::QUANTIZED_U16:      return comps * 16u;
        case WireQuantizationMode::QUANTIZED_U32:      return comps * 32u;
        case WireQuantizationMode::HALF_FLOAT_16:      return comps * 16u;
        case WireQuantizationMode::SMALLEST_THREE_QUAT:return 48u;
        case WireQuantizationMode::VARINT_LEB128:
        case WireQuantizationMode::VARINT_ZIGZAG:      return (ftype == WireFieldType::INT64) ? 80u : 40u;
        case WireQuantizationMode::FIXED_POINT_Q16_16: return comps * 32u;
        case WireQuantizationMode::FIXED_POINT_Q32_32: return comps * 64u;
        case WireQuantizationMode::RAW_IEEE_LE:
        default:
            return wire_field_raw_byte_size(ftype, p_desc.fixed_byte_len) * 8u;
    }
}

[[nodiscard]] inline uint32_t quantize_float_unsigned(float p_value, float p_min, float p_max, uint8_t p_bits) noexcept {
    if (p_bits == 0u || p_bits > 32u) {
        return 0u;
    }
    const float span = p_max - p_min;
    if (!(span > 0.0f) || !std::isfinite(p_value)) {
        return 0u;
    }
    const double norm = std::clamp(static_cast<double>(p_value - p_min) / static_cast<double>(span), 0.0, 1.0);
    const uint64_t max_q = (p_bits == 32u) ? 0xFFFFFFFFULL : ((1ULL << p_bits) - 1ULL);
    return static_cast<uint32_t>(std::llround(norm * static_cast<double>(max_q)));
}

[[nodiscard]] inline float dequantize_float_unsigned(uint32_t p_quant, float p_min, float p_max, uint8_t p_bits) noexcept {
    if (p_bits == 0u || p_bits > 32u) {
        return p_min;
    }
    const double max_q = (p_bits == 32u) ? static_cast<double>(0xFFFFFFFFULL) : static_cast<double>((1ULL << p_bits) - 1ULL);
    const double norm  = static_cast<double>(p_quant) / max_q;
    return static_cast<float>(static_cast<double>(p_min) + norm * static_cast<double>(p_max - p_min));
}

/**
 * @brief Deterministic software IEEE-754 binary32 -> binary16 conversion (round-to-nearest-even).
 */
[[nodiscard]] inline uint16_t float32_to_half16(float p_value) noexcept {
    const uint32_t fbits = std::bit_cast<uint32_t>(p_value);
    const uint32_t sign  = (fbits >> 16) & 0x8000u;
    const uint32_t abs_f = fbits & 0x7FFFFFFFu;

    if (abs_f >= 0x7F800000u) {
        if (abs_f > 0x7F800000u) {
            return static_cast<uint16_t>(sign | 0x7E00u); // Canonical quiet NaN
        }
        return static_cast<uint16_t>(sign | 0x7C00u); // Infinity
    }
    if (abs_f > 0x477FE000u) {
        return static_cast<uint16_t>(sign | 0x7BFFu); // Clamp overflow to max finite half
    }
    if (abs_f < 0x38800000u) {
        if (abs_f < 0x33000000u) {
            return static_cast<uint16_t>(sign); // Underflow to signed zero
        }
        const uint32_t exp  = abs_f >> 23;
        const uint32_t mant = (abs_f & 0x007FFFFFu) | 0x00800000u;
        const uint32_t shift = 126u - exp;
        const uint32_t half_m = (mant + (1u << (shift - 1u))) >> shift;
        return static_cast<uint16_t>(sign | half_m);
    }

    const uint32_t exp  = ((abs_f >> 23) - 112u) << 10;
    const uint32_t mant = abs_f & 0x007FFFFFu;
    const uint32_t round_bias = 0x00000FFFu + ((mant >> 13) & 1u);
    return static_cast<uint16_t>(sign | ((exp | (mant >> 13)) + ((mant + round_bias) >> 23)));
}

/**
 * @brief Deterministic software IEEE-754 binary16 -> binary32 conversion.
 */
[[nodiscard]] inline float half16_to_float32(uint16_t p_half) noexcept {
    const uint32_t sign = static_cast<uint32_t>(p_half & 0x8000u) << 16;
    const uint32_t exp  = (p_half >> 10) & 0x1Fu;
    const uint32_t mant = p_half & 0x03FFu;

    uint32_t fbits = 0u;
    if (exp == 0u) {
        if (mant == 0u) {
            fbits = sign;
        } else {
            uint32_t m = mant;
            uint32_t e = 113u;
            while ((m & 0x0400u) == 0u) {
                m <<= 1;
                --e;
            }
            m &= 0x03FFu;
            fbits = sign | (e << 23) | (m << 13);
        }
    } else if (exp == 31u) {
        fbits = sign | 0x7F800000u | (mant << 13);
    } else {
        fbits = sign | ((exp + 112u) << 23) | (mant << 13);
    }
    return std::bit_cast<float>(fbits);
}

/**
 * @brief Packs a normalized unit quaternion `(x, y, z, w)` into 48 bits (smallest-three encoding).
 */
[[nodiscard]] inline uint64_t pack_quat_smallest_three_48(float p_x, float p_y, float p_z, float p_w) noexcept {
    const float len_sq = p_x * p_x + p_y * p_y + p_z * p_z + p_w * p_w;
    float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (len_sq > 1e-12f && std::isfinite(len_sq)) {
        const float inv = 1.0f / std::sqrt(len_sq);
        q[0] = p_x * inv;
        q[1] = p_y * inv;
        q[2] = p_z * inv;
        q[3] = p_w * inv;
    }

    uint32_t max_idx = 0u;
    float max_abs    = std::abs(q[0]);
    for (uint32_t i = 1u; i < 4u; ++i) {
        const float a = std::abs(q[i]);
        if (a > max_abs) {
            max_abs = a;
            max_idx = i;
        }
    }
    const float sign = (q[max_idx] < 0.0f) ? -1.0f : 1.0f;

    constexpr float INV_SQRT2_RANGE = 1.41421356237f; // Components in [-1/sqrt(2), +1/sqrt(2)]
    uint64_t packed = static_cast<uint64_t>(max_idx & 0x3u);
    uint32_t shift  = 2u;
    for (uint32_t i = 0u; i < 4u; ++i) {
        if (i == max_idx) {
            continue;
        }
        const float val = q[i] * sign;
        const uint32_t qi = quantize_float_unsigned(val, -1.0f / INV_SQRT2_RANGE, 1.0f / INV_SQRT2_RANGE, 15u);
        packed |= (static_cast<uint64_t>(qi & 0x7FFFu) << shift);
        shift += 15u;
    }
    return packed;
}

/**
 * @brief Unpacks a 48-bit smallest-three quaternion into `(x, y, z, w)`.
 */
inline void unpack_quat_smallest_three_48(uint64_t p_packed, float &r_x, float &r_y, float &r_z, float &r_w) noexcept {
    constexpr float INV_SQRT2 = 0.7071067811865475f;
    const uint32_t max_idx = static_cast<uint32_t>(p_packed & 0x3ULL);
    float q[4] = {};
    float sum_sq = 0.0f;
    uint32_t shift = 2u;

    for (uint32_t i = 0u; i < 4u; ++i) {
        if (i == max_idx) {
            continue;
        }
        const uint32_t qi = static_cast<uint32_t>((p_packed >> shift) & 0x7FFFULL);
        shift += 15u;
        q[i] = dequantize_float_unsigned(qi, -INV_SQRT2, INV_SQRT2, 15u);
        sum_sq += q[i] * q[i];
    }
    q[max_idx] = std::sqrt(std::max(0.0f, 1.0f - sum_sq));

    r_x = q[0];
    r_y = q[1];
    r_z = q[2];
    r_w = q[3];
}

// ============================================================================
// Zero-Allocation Bounds-Checked Little-Endian BitStream Writer / Reader
// ============================================================================

/**
 * @brief Bounds-checked little-endian bit-packing cursor over a caller-owned byte span.
 */
class BitStreamWriter {
private:
    std::span<uint8_t> buffer_{};
    size_t bit_cursor_ = 0u;

public:
    constexpr explicit BitStreamWriter(std::span<uint8_t> p_buffer) noexcept : buffer_(p_buffer) {}

    [[nodiscard]] constexpr size_t bits_written() const noexcept { return bit_cursor_; }
    [[nodiscard]] constexpr size_t bytes_written() const noexcept { return (bit_cursor_ + 7u) >> 3; }
    [[nodiscard]] constexpr size_t total_bits() const noexcept { return buffer_.size() * 8u; }
    [[nodiscard]] constexpr size_t bits_remaining() const noexcept {
        return (bit_cursor_ <= total_bits()) ? (total_bits() - bit_cursor_) : 0u;
    }
    [[nodiscard]] constexpr std::span<const uint8_t> written_span() const noexcept {
        return buffer_.first(bytes_written());
    }

    [[nodiscard]] inline bool write_bits(uint64_t p_value, uint8_t p_bit_count) noexcept {
        if (p_bit_count == 0u) {
            return true;
        }
        if (p_bit_count > 64u || p_bit_count > bits_remaining()) {
            return false;
        }
        uint64_t v = p_value;
        uint8_t rem = p_bit_count;
        while (rem > 0u) {
            const size_t byte_idx = bit_cursor_ >> 3;
            const uint8_t bit_off = static_cast<uint8_t>(bit_cursor_ & 7u);
            const uint8_t take    = static_cast<uint8_t>(std::min<uint8_t>(rem, static_cast<uint8_t>(8u - bit_off)));
            const uint8_t mask    = static_cast<uint8_t>(((1u << take) - 1u) << bit_off);
            const uint8_t chunk   = static_cast<uint8_t>((v & ((1ULL << take) - 1ULL)) << bit_off);
            buffer_[byte_idx]     = static_cast<uint8_t>((buffer_[byte_idx] & ~mask) | chunk);
            bit_cursor_ += take;
            v >>= take;
            rem -= take;
        }
        return true;
    }

    [[nodiscard]] inline bool write_bit(bool p_bit) noexcept {
        return write_bits(p_bit ? 1ULL : 0ULL, 1u);
    }

    [[nodiscard]] inline bool align_to_byte() noexcept {
        const size_t rem = bit_cursor_ & 7u;
        if (rem == 0u) {
            return true;
        }
        return write_bits(0ULL, static_cast<uint8_t>(8u - rem));
    }

    [[nodiscard]] inline bool write_bytes(std::span<const uint8_t> p_bytes) noexcept {
        if (!align_to_byte()) {
            return false;
        }
        const size_t byte_pos = bit_cursor_ >> 3;
        if (p_bytes.size() > (buffer_.size() - byte_pos)) {
            return false;
        }
        if (!p_bytes.empty()) {
            std::memcpy(buffer_.data() + byte_pos, p_bytes.data(), p_bytes.size());
            bit_cursor_ += p_bytes.size() * 8u;
        }
        return true;
    }

    [[nodiscard]] inline bool write_float32(float p_value) noexcept {
        return write_bits(static_cast<uint64_t>(std::bit_cast<uint32_t>(p_value)), 32u);
    }

    [[nodiscard]] inline bool write_float64(double p_value) noexcept {
        return write_bits(std::bit_cast<uint64_t>(p_value), 64u);
    }

    [[nodiscard]] inline bool write_varint_u64(uint64_t p_value) noexcept {
        uint64_t v = p_value;
        while (v >= 0x80ULL) {
            if (!write_bits((v & 0x7FULL) | 0x80ULL, 8u)) {
                return false;
            }
            v >>= 7;
        }
        return write_bits(v & 0x7FULL, 8u);
    }

    [[nodiscard]] inline bool write_zigzag_i64(int64_t p_value) noexcept {
        const uint64_t u = static_cast<uint64_t>((p_value << 1) ^ (p_value >> 63));
        return write_varint_u64(u);
    }
};

/**
 * @brief Bounds-checked little-endian bit-unpacking cursor over a caller-owned byte span.
 */
class BitStreamReader {
private:
    std::span<const uint8_t> buffer_{};
    size_t bit_cursor_ = 0u;

public:
    constexpr explicit BitStreamReader(std::span<const uint8_t> p_buffer) noexcept : buffer_(p_buffer) {}

    [[nodiscard]] constexpr size_t bits_read() const noexcept { return bit_cursor_; }
    [[nodiscard]] constexpr size_t bytes_read() const noexcept { return (bit_cursor_ + 7u) >> 3; }
    [[nodiscard]] constexpr size_t total_bits() const noexcept { return buffer_.size() * 8u; }
    [[nodiscard]] constexpr size_t bits_remaining() const noexcept {
        return (bit_cursor_ <= total_bits()) ? (total_bits() - bit_cursor_) : 0u;
    }

    [[nodiscard]] inline bool read_bits(uint8_t p_bit_count, uint64_t &r_out) noexcept {
        if (p_bit_count == 0u) {
            r_out = 0ULL;
            return true;
        }
        if (p_bit_count > 64u || p_bit_count > bits_remaining()) {
            return false;
        }
        uint64_t out   = 0ULL;
        uint8_t shift  = 0u;
        uint8_t rem    = p_bit_count;
        while (rem > 0u) {
            const size_t byte_idx = bit_cursor_ >> 3;
            const uint8_t bit_off = static_cast<uint8_t>(bit_cursor_ & 7u);
            const uint8_t take    = static_cast<uint8_t>(std::min<uint8_t>(rem, static_cast<uint8_t>(8u - bit_off)));
            const uint64_t mask   = (1ULL << take) - 1ULL;
            const uint64_t chunk  = (static_cast<uint64_t>(buffer_[byte_idx]) >> bit_off) & mask;
            out |= (chunk << shift);
            bit_cursor_ += take;
            shift += take;
            rem -= take;
        }
        r_out = out;
        return true;
    }

    [[nodiscard]] inline bool read_bit(bool &r_out) noexcept {
        uint64_t b = 0ULL;
        if (!read_bits(1u, b)) {
            return false;
        }
        r_out = (b != 0ULL);
        return true;
    }

    [[nodiscard]] inline bool align_to_byte() noexcept {
        const size_t rem = bit_cursor_ & 7u;
        if (rem == 0u) {
            return true;
        }
        const size_t pad = 8u - rem;
        if (pad > bits_remaining()) {
            return false;
        }
        bit_cursor_ += pad;
        return true;
    }

    [[nodiscard]] inline bool read_bytes(std::span<uint8_t> r_out) noexcept {
        if (!align_to_byte()) {
            return false;
        }
        const size_t byte_pos = bit_cursor_ >> 3;
        if (r_out.size() > (buffer_.size() - byte_pos)) {
            return false;
        }
        if (!r_out.empty()) {
            std::memcpy(r_out.data(), buffer_.data() + byte_pos, r_out.size());
            bit_cursor_ += r_out.size() * 8u;
        }
        return true;
    }

    [[nodiscard]] inline bool read_float32(float &r_out) noexcept {
        uint64_t bits = 0ULL;
        if (!read_bits(32u, bits)) {
            return false;
        }
        r_out = std::bit_cast<float>(static_cast<uint32_t>(bits));
        return true;
    }

    [[nodiscard]] inline bool read_float64(double &r_out) noexcept {
        uint64_t bits = 0ULL;
        if (!read_bits(64u, bits)) {
            return false;
        }
        r_out = std::bit_cast<double>(bits);
        return true;
    }

    [[nodiscard]] inline bool read_varint_u64(uint64_t &r_out) noexcept {
        uint64_t out = 0ULL;
        uint32_t shift = 0u;
        for (int i = 0; i < 10; ++i) {
            uint64_t b = 0ULL;
            if (!read_bits(8u, b)) {
                return false;
            }
            out |= ((b & 0x7FULL) << shift);
            if ((b & 0x80ULL) == 0ULL) {
                r_out = out;
                return true;
            }
            shift += 7u;
        }
        return false;
    }

    [[nodiscard]] inline bool read_zigzag_i64(int64_t &r_out) noexcept {
        uint64_t u = 0ULL;
        if (!read_varint_u64(u)) {
            return false;
        }
        r_out = static_cast<int64_t>((u >> 1) ^ (~(u & 1ULL) + 1ULL));
        return true;
    }
};

// ============================================================================
// Canonical Wire Packet Header Serialization (48 Packed Bytes, Zero Padding)
// ============================================================================

[[nodiscard]] inline bool write_packet_header(BinaryPodWriter &r_writer, const NetworkPacketHeaderPOD &p_hdr) noexcept {
    return r_writer.write_scalar<uint32_t>(p_hdr.magic) &&
           r_writer.write_scalar<uint16_t>(p_hdr.protocol_version) &&
           r_writer.write_scalar<uint8_t>(p_hdr.packet_type) &&
           r_writer.write_scalar<uint8_t>(p_hdr.reserved_u8) &&
           r_writer.write_scalar<uint64_t>(p_hdr.tick) &&
           r_writer.write_scalar<uint64_t>(p_hdr.baseline_tick) &&
           r_writer.write_scalar<uint64_t>(p_hdr.schema_hash) &&
           r_writer.write_scalar<int32_t>(p_hdr.sender_peer_id) &&
           r_writer.write_scalar<uint16_t>(p_hdr.flags) &&
           r_writer.write_scalar<uint16_t>(p_hdr.entity_count) &&
           r_writer.write_scalar<uint32_t>(p_hdr.payload_bytes) &&
           r_writer.write_scalar<uint32_t>(p_hdr.sequence) &&
           r_writer.write_scalar<uint32_t>(p_hdr.ack_sequence);
}

[[nodiscard]] inline bool read_packet_header(BinaryPodReader &r_reader, NetworkPacketHeaderPOD &r_hdr) noexcept {
    return r_reader.read_scalar<uint32_t>(r_hdr.magic) &&
           r_reader.read_scalar<uint16_t>(r_hdr.protocol_version) &&
           r_reader.read_scalar<uint8_t>(r_hdr.packet_type) &&
           r_reader.read_scalar<uint8_t>(r_hdr.reserved_u8) &&
           r_reader.read_scalar<uint64_t>(r_hdr.tick) &&
           r_reader.read_scalar<uint64_t>(r_hdr.baseline_tick) &&
           r_reader.read_scalar<uint64_t>(r_hdr.schema_hash) &&
           r_reader.read_scalar<int32_t>(r_hdr.sender_peer_id) &&
           r_reader.read_scalar<uint16_t>(r_hdr.flags) &&
           r_reader.read_scalar<uint16_t>(r_hdr.entity_count) &&
           r_reader.read_scalar<uint32_t>(r_hdr.payload_bytes) &&
           r_reader.read_scalar<uint32_t>(r_hdr.sequence) &&
           r_reader.read_scalar<uint32_t>(r_hdr.ack_sequence);
}

} // namespace ideam::core

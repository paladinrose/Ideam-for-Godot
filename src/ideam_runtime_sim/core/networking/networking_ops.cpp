#include "core/networking/networking_ops.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::core::networking {

namespace {

constexpr size_t align_up_pow2(size_t p_val, size_t p_align) noexcept {
    return (p_val + (p_align - 1u)) & ~(p_align - 1u);
}

[[nodiscard]] inline uint64_t mix_hash_u64(uint64_t p_h, uint64_t p_val) noexcept {
    for (int i = 0; i < 8; ++i) {
        p_h ^= static_cast<uint8_t>((p_val >> (i * 8)) & 0xFFULL);
        p_h *= 1099511628211ULL;
    }
    return p_h;
}

[[nodiscard]] inline float read_f32(const uint8_t *p_ptr) noexcept {
    float v = 0.0f;
    std::memcpy(&v, p_ptr, sizeof(float));
    return v;
}

inline void write_f32(uint8_t *p_ptr, float p_val) noexcept {
    std::memcpy(p_ptr, &p_val, sizeof(float));
}

[[nodiscard]] inline double read_f64(const uint8_t *p_ptr) noexcept {
    double v = 0.0;
    std::memcpy(&v, p_ptr, sizeof(double));
    return v;
}

inline void write_f64(uint8_t *p_ptr, double p_val) noexcept {
    std::memcpy(p_ptr, &p_val, sizeof(double));
}

[[nodiscard]] inline int32_t read_i32(const uint8_t *p_ptr) noexcept {
    int32_t v = 0;
    std::memcpy(&v, p_ptr, sizeof(int32_t));
    return v;
}

inline void write_i32(uint8_t *p_ptr, int32_t p_val) noexcept {
    std::memcpy(p_ptr, &p_val, sizeof(int32_t));
}

[[nodiscard]] inline uint32_t read_u32(const uint8_t *p_ptr) noexcept {
    uint32_t v = 0u;
    std::memcpy(&v, p_ptr, sizeof(uint32_t));
    return v;
}

inline void write_u32(uint8_t *p_ptr, uint32_t p_val) noexcept {
    std::memcpy(p_ptr, &p_val, sizeof(uint32_t));
}

[[nodiscard]] inline int64_t read_i64(const uint8_t *p_ptr) noexcept {
    int64_t v = 0;
    std::memcpy(&v, p_ptr, sizeof(int64_t));
    return v;
}

inline void write_i64(uint8_t *p_ptr, int64_t p_val) noexcept {
    std::memcpy(p_ptr, &p_val, sizeof(int64_t));
}

[[nodiscard]] inline bool float_changed(float p_a, float p_b, float p_eps, bool p_canon) noexcept {
    const float a = p_canon ? canonicalize_float32(p_a) : p_a;
    const float b = p_canon ? canonicalize_float32(p_b) : p_b;
    if (p_eps <= 0.0f) {
        return std::bit_cast<uint32_t>(a) != std::bit_cast<uint32_t>(b);
    }
    if (std::isnan(a) != std::isnan(b)) {
        return true;
    }
    return std::abs(a - b) > p_eps;
}

[[nodiscard]] inline bool field_differs(
    const WireFieldDescPOD &p_f,
    const uint8_t *p_cur,
    const uint8_t *p_base,
    bool p_canon
) noexcept {
    if ((p_f.flags & WIRE_FIELD_ALWAYS_SEND) != 0u) {
        return true;
    }
    const auto ftype = static_cast<WireFieldType>(p_f.field_type);
    const float eps  = p_f.change_epsilon;

    switch (ftype) {
        case WireFieldType::BOOL:
            return (*p_cur != 0u) != (*p_base != 0u);
        case WireFieldType::INT32:
        case WireFieldType::UINT32:
            return read_u32(p_cur) != read_u32(p_base);
        case WireFieldType::INT64:
            return read_i64(p_cur) != read_i64(p_base);
        case WireFieldType::FLOAT32:
            return float_changed(read_f32(p_cur), read_f32(p_base), eps, p_canon);
        case WireFieldType::FLOAT64: {
            const double a = p_canon ? canonicalize_float64(read_f64(p_cur)) : read_f64(p_cur);
            const double b = p_canon ? canonicalize_float64(read_f64(p_base)) : read_f64(p_base);
            if (eps <= 0.0f) {
                return std::bit_cast<uint64_t>(a) != std::bit_cast<uint64_t>(b);
            }
            return std::abs(a - b) > static_cast<double>(eps);
        }
        case WireFieldType::VECTOR2:
        case WireFieldType::VECTOR3:
        case WireFieldType::VECTOR4:
        case WireFieldType::QUATERNION:
        case WireFieldType::COLOR: {
            const uint8_t comps = wire_field_component_count(ftype);
            for (uint8_t c = 0u; c < comps; ++c) {
                if (float_changed(read_f32(p_cur + c * 4u), read_f32(p_base + c * 4u), eps, p_canon)) {
                    return true;
                }
            }
            return false;
        }
        case WireFieldType::BYTES_FIXED:
            return std::memcmp(p_cur, p_base, p_f.record_byte_size) != 0;
        default:
            return true;
    }
}

[[nodiscard]] inline bool encode_float_scalar(
    BitStreamWriter &r_bs,
    float p_val,
    WireQuantizationMode p_qmode,
    float p_min,
    float p_max,
    bool p_canon
) noexcept {
    const float v = p_canon ? canonicalize_float32(p_val) : p_val;
    switch (p_qmode) {
        case WireQuantizationMode::QUANTIZED_U8:
            return r_bs.write_bits(quantize_float_unsigned(v, p_min, p_max, 8u), 8u);
        case WireQuantizationMode::QUANTIZED_U16:
            return r_bs.write_bits(quantize_float_unsigned(v, p_min, p_max, 16u), 16u);
        case WireQuantizationMode::QUANTIZED_U32:
            return r_bs.write_bits(quantize_float_unsigned(v, p_min, p_max, 32u), 32u);
        case WireQuantizationMode::HALF_FLOAT_16:
            return r_bs.write_bits(float32_to_half16(v), 16u);
        case WireQuantizationMode::FIXED_POINT_Q16_16:
            return r_bs.write_bits(static_cast<uint32_t>(fixed_q16_from_float(v)), 32u);
        case WireQuantizationMode::FIXED_POINT_Q32_32:
            return r_bs.write_bits(static_cast<uint64_t>(fixed_q32_from_double(static_cast<double>(v))), 64u);
        case WireQuantizationMode::RAW_IEEE_LE:
        default:
            return r_bs.write_float32(v);
    }
}

[[nodiscard]] inline bool decode_float_scalar(
    BitStreamReader &r_bs,
    WireQuantizationMode p_qmode,
    float p_min,
    float p_max,
    float &r_val
) noexcept {
    uint64_t bits = 0ULL;
    switch (p_qmode) {
        case WireQuantizationMode::QUANTIZED_U8:
            if (!r_bs.read_bits(8u, bits)) return false;
            r_val = dequantize_float_unsigned(static_cast<uint32_t>(bits), p_min, p_max, 8u);
            return true;
        case WireQuantizationMode::QUANTIZED_U16:
            if (!r_bs.read_bits(16u, bits)) return false;
            r_val = dequantize_float_unsigned(static_cast<uint32_t>(bits), p_min, p_max, 16u);
            return true;
        case WireQuantizationMode::QUANTIZED_U32:
            if (!r_bs.read_bits(32u, bits)) return false;
            r_val = dequantize_float_unsigned(static_cast<uint32_t>(bits), p_min, p_max, 32u);
            return true;
        case WireQuantizationMode::HALF_FLOAT_16:
            if (!r_bs.read_bits(16u, bits)) return false;
            r_val = half16_to_float32(static_cast<uint16_t>(bits));
            return true;
        case WireQuantizationMode::FIXED_POINT_Q16_16:
            if (!r_bs.read_bits(32u, bits)) return false;
            r_val = fixed_q16_to_float(static_cast<int32_t>(static_cast<uint32_t>(bits)));
            return true;
        case WireQuantizationMode::FIXED_POINT_Q32_32:
            if (!r_bs.read_bits(64u, bits)) return false;
            r_val = static_cast<float>(fixed_q32_to_double(static_cast<int64_t>(bits)));
            return true;
        case WireQuantizationMode::RAW_IEEE_LE:
        default:
            return r_bs.read_float32(r_val);
    }
}

[[nodiscard]] inline bool encode_field_to_bitstream(
    BitStreamWriter &r_bs,
    const WireFieldDescPOD &p_f,
    const uint8_t *p_src,
    bool p_canon
) noexcept {
    const auto ftype = static_cast<WireFieldType>(p_f.field_type);
    const auto qmode = static_cast<WireQuantizationMode>(p_f.quantization_mode);

    switch (ftype) {
        case WireFieldType::BOOL:
            return r_bs.write_bit(*p_src != 0u);
        case WireFieldType::INT32: {
            const int32_t v = read_i32(p_src);
            if (qmode == WireQuantizationMode::VARINT_ZIGZAG) {
                return r_bs.write_zigzag_i64(v);
            }
            if (qmode == WireQuantizationMode::VARINT_LEB128) {
                return r_bs.write_varint_u64(static_cast<uint32_t>(v));
            }
            return r_bs.write_bits(static_cast<uint32_t>(v), 32u);
        }
        case WireFieldType::UINT32: {
            const uint32_t v = read_u32(p_src);
            if (qmode == WireQuantizationMode::VARINT_LEB128 || qmode == WireQuantizationMode::VARINT_ZIGZAG) {
                return r_bs.write_varint_u64(v);
            }
            return r_bs.write_bits(v, 32u);
        }
        case WireFieldType::INT64: {
            const int64_t v = read_i64(p_src);
            if (qmode == WireQuantizationMode::VARINT_ZIGZAG) {
                return r_bs.write_zigzag_i64(v);
            }
            if (qmode == WireQuantizationMode::VARINT_LEB128) {
                return r_bs.write_varint_u64(static_cast<uint64_t>(v));
            }
            return r_bs.write_bits(static_cast<uint64_t>(v), 64u);
        }
        case WireFieldType::FLOAT32:
            return encode_float_scalar(r_bs, read_f32(p_src), qmode, p_f.min_value, p_f.max_value, p_canon);
        case WireFieldType::FLOAT64: {
            const double v = p_canon ? canonicalize_float64(read_f64(p_src)) : read_f64(p_src);
            if (qmode == WireQuantizationMode::FIXED_POINT_Q32_32) {
                return r_bs.write_bits(static_cast<uint64_t>(fixed_q32_from_double(v)), 64u);
            }
            if (qmode == WireQuantizationMode::FIXED_POINT_Q16_16) {
                return r_bs.write_bits(static_cast<uint32_t>(fixed_q16_from_float(static_cast<float>(v))), 32u);
            }
            return r_bs.write_float64(v);
        }
        case WireFieldType::QUATERNION:
            if (qmode == WireQuantizationMode::SMALLEST_THREE_QUAT) {
                const uint64_t packed = pack_quat_smallest_three_48(
                    read_f32(p_src + 0u), read_f32(p_src + 4u), read_f32(p_src + 8u), read_f32(p_src + 12u)
                );
                return r_bs.write_bits(packed, 48u);
            }
            [[fallthrough]];
        case WireFieldType::VECTOR2:
        case WireFieldType::VECTOR3:
        case WireFieldType::VECTOR4:
        case WireFieldType::COLOR: {
            const uint8_t comps = wire_field_component_count(ftype);
            for (uint8_t c = 0u; c < comps; ++c) {
                if (!encode_float_scalar(r_bs, read_f32(p_src + c * 4u), qmode, p_f.min_value, p_f.max_value, p_canon)) {
                    return false;
                }
            }
            return true;
        }
        case WireFieldType::BYTES_FIXED:
            return r_bs.write_bytes(std::span<const uint8_t>(p_src, p_f.record_byte_size));
        default:
            return false;
    }
}

[[nodiscard]] inline bool decode_field_from_bitstream(
    BitStreamReader &r_bs,
    const WireFieldDescPOD &p_f,
    uint8_t *r_dst
) noexcept {
    const auto ftype = static_cast<WireFieldType>(p_f.field_type);
    const auto qmode = static_cast<WireQuantizationMode>(p_f.quantization_mode);

    switch (ftype) {
        case WireFieldType::BOOL: {
            bool b = false;
            if (!r_bs.read_bit(b)) return false;
            *r_dst = b ? 1u : 0u;
            return true;
        }
        case WireFieldType::INT32: {
            if (qmode == WireQuantizationMode::VARINT_ZIGZAG) {
                int64_t v = 0;
                if (!r_bs.read_zigzag_i64(v)) return false;
                write_i32(r_dst, static_cast<int32_t>(v));
                return true;
            }
            if (qmode == WireQuantizationMode::VARINT_LEB128) {
                uint64_t v = 0ULL;
                if (!r_bs.read_varint_u64(v)) return false;
                write_i32(r_dst, static_cast<int32_t>(static_cast<uint32_t>(v)));
                return true;
            }
            uint64_t bits = 0ULL;
            if (!r_bs.read_bits(32u, bits)) return false;
            write_i32(r_dst, static_cast<int32_t>(static_cast<uint32_t>(bits)));
            return true;
        }
        case WireFieldType::UINT32: {
            if (qmode == WireQuantizationMode::VARINT_LEB128 || qmode == WireQuantizationMode::VARINT_ZIGZAG) {
                uint64_t v = 0ULL;
                if (!r_bs.read_varint_u64(v)) return false;
                write_u32(r_dst, static_cast<uint32_t>(v));
                return true;
            }
            uint64_t bits = 0ULL;
            if (!r_bs.read_bits(32u, bits)) return false;
            write_u32(r_dst, static_cast<uint32_t>(bits));
            return true;
        }
        case WireFieldType::INT64: {
            if (qmode == WireQuantizationMode::VARINT_ZIGZAG) {
                int64_t v = 0;
                if (!r_bs.read_zigzag_i64(v)) return false;
                write_i64(r_dst, v);
                return true;
            }
            if (qmode == WireQuantizationMode::VARINT_LEB128) {
                uint64_t v = 0ULL;
                if (!r_bs.read_varint_u64(v)) return false;
                write_i64(r_dst, static_cast<int64_t>(v));
                return true;
            }
            uint64_t bits = 0ULL;
            if (!r_bs.read_bits(64u, bits)) return false;
            write_i64(r_dst, static_cast<int64_t>(bits));
            return true;
        }
        case WireFieldType::FLOAT32: {
            float v = 0.0f;
            if (!decode_float_scalar(r_bs, qmode, p_f.min_value, p_f.max_value, v)) return false;
            write_f32(r_dst, v);
            return true;
        }
        case WireFieldType::FLOAT64: {
            if (qmode == WireQuantizationMode::FIXED_POINT_Q32_32) {
                uint64_t bits = 0ULL;
                if (!r_bs.read_bits(64u, bits)) return false;
                write_f64(r_dst, fixed_q32_to_double(static_cast<int64_t>(bits)));
                return true;
            }
            if (qmode == WireQuantizationMode::FIXED_POINT_Q16_16) {
                uint64_t bits = 0ULL;
                if (!r_bs.read_bits(32u, bits)) return false;
                write_f64(r_dst, static_cast<double>(fixed_q16_to_float(static_cast<int32_t>(static_cast<uint32_t>(bits)))));
                return true;
            }
            double v = 0.0;
            if (!r_bs.read_float64(v)) return false;
            write_f64(r_dst, v);
            return true;
        }
        case WireFieldType::QUATERNION:
            if (qmode == WireQuantizationMode::SMALLEST_THREE_QUAT) {
                uint64_t packed = 0ULL;
                if (!r_bs.read_bits(48u, packed)) return false;
                float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
                unpack_quat_smallest_three_48(packed, x, y, z, w);
                write_f32(r_dst + 0u, x);
                write_f32(r_dst + 4u, y);
                write_f32(r_dst + 8u, z);
                write_f32(r_dst + 12u, w);
                return true;
            }
            [[fallthrough]];
        case WireFieldType::VECTOR2:
        case WireFieldType::VECTOR3:
        case WireFieldType::VECTOR4:
        case WireFieldType::COLOR: {
            const uint8_t comps = wire_field_component_count(ftype);
            for (uint8_t c = 0u; c < comps; ++c) {
                float v = 0.0f;
                if (!decode_float_scalar(r_bs, qmode, p_f.min_value, p_f.max_value, v)) return false;
                write_f32(r_dst + c * 4u, v);
            }
            return true;
        }
        case WireFieldType::BYTES_FIXED:
            return r_bs.read_bytes(std::span<uint8_t>(r_dst, p_f.record_byte_size));
        default:
            return false;
    }
}

[[nodiscard]] inline size_t finalize_packet_with_crc(
    std::span<uint8_t> r_packet_buf,
    NetworkPacketHeaderPOD &r_hdr,
    size_t p_payload_bytes,
    bool p_append_crc32
) noexcept {
    r_hdr.payload_bytes = static_cast<uint32_t>(p_payload_bytes);
    if (p_append_crc32) {
        r_hdr.flags |= NET_PKT_HAS_CRC32;
    } else {
        r_hdr.flags &= static_cast<uint16_t>(~NET_PKT_HAS_CRC32);
    }

    const size_t body_end = NETWORK_WIRE_HEADER_BYTES + p_payload_bytes;
    const size_t total_end = p_append_crc32 ? (body_end + sizeof(uint32_t)) : body_end;
    if (total_end > r_packet_buf.size()) {
        return 0u;
    }

    BinaryPodWriter hdr_writer(r_packet_buf.first(NETWORK_WIRE_HEADER_BYTES));
    if (!write_packet_header(hdr_writer, r_hdr)) {
        return 0u;
    }

    if (p_append_crc32) {
        const uint32_t crc = crc32_ieee(r_packet_buf.first(body_end));
        r_hdr.crc32 = crc;
        BinaryPodWriter crc_writer(r_packet_buf.subspan(body_end, sizeof(uint32_t)));
        if (!crc_writer.write_scalar<uint32_t>(crc)) {
            return 0u;
        }
    }
    return total_end;
}

} // namespace

// ============================================================================
// Wire Schema Compilation
// ============================================================================

bool compile_wire_schema(std::span<const WireFieldDescPOD> p_fields, WireSchemaCompiled &r_out) {
    r_out.fields.clear();
    r_out.schema_hash              = 0ULL;
    r_out.raw_entity_bytes         = 0u;
    r_out.max_wire_bits_per_entity = 0u;
    r_out.deterministic_safe       = false;

    if (p_fields.empty() || p_fields.size() > NETWORK_MAX_SCHEMA_FIELDS) {
        return false;
    }

    r_out.fields.reserve(p_fields.size());
    uint64_t hash = 14695981039346656037ULL;
    size_t offset = 0u;
    uint32_t bits = 0u;
    bool det_safe = true;

    for (size_t i = 0u; i < p_fields.size(); ++i) {
        WireFieldDescPOD f = p_fields[i];
        const auto ftype   = static_cast<WireFieldType>(f.field_type);
        const auto qmode   = static_cast<WireQuantizationMode>(f.quantization_mode);
        f.component_count  = wire_field_component_count(ftype);

        const uint32_t raw_sz = wire_field_raw_byte_size(ftype, f.fixed_byte_len);
        const size_t align = (raw_sz >= 8u) ? 8u : ((raw_sz >= 4u) ? 4u : 1u);
        offset = align_up_pow2(offset, align);

        f.record_byte_offset = static_cast<uint32_t>(offset);
        f.record_byte_size   = raw_sz;
        offset += raw_sz;

        bits += wire_field_max_bit_width(f);

        const bool is_float_type =
            (ftype == WireFieldType::FLOAT32 || ftype == WireFieldType::FLOAT64 ||
             ftype == WireFieldType::VECTOR2 || ftype == WireFieldType::VECTOR3 ||
             ftype == WireFieldType::VECTOR4 || ftype == WireFieldType::QUATERNION ||
             ftype == WireFieldType::COLOR);
        if (is_float_type &&
            qmode == WireQuantizationMode::RAW_IEEE_LE &&
            (f.flags & WIRE_FIELD_DETERMINISTIC) == 0u) {
            det_safe = false;
        }

        hash = mix_hash_u64(hash, f.field_hash);
        hash = mix_hash_u64(hash, static_cast<uint64_t>(f.field_type) |
                                      (static_cast<uint64_t>(f.quantization_mode) << 8) |
                                      (static_cast<uint64_t>(f.fixed_byte_len) << 16));
        hash = mix_hash_u64(hash, static_cast<uint64_t>(std::bit_cast<uint32_t>(f.min_value)));
        hash = mix_hash_u64(hash, static_cast<uint64_t>(std::bit_cast<uint32_t>(f.max_value)));

        r_out.fields.push_back(f);
    }

    offset = align_up_pow2(offset, 4u);
    r_out.raw_entity_bytes         = static_cast<uint32_t>(offset);
    r_out.max_wire_bits_per_entity = bits;
    r_out.schema_hash              = (hash == 0ULL) ? 1ULL : hash;
    r_out.deterministic_safe       = det_safe;
    return true;
}

// ============================================================================
// NetworkEntityMap
// ============================================================================

void NetworkEntityMap::_rehash(size_t p_min_buckets) {
    size_t cap = 64u;
    while (cap < p_min_buckets) {
        cap <<= 1u;
    }
    std::vector<HashBucket> new_table(cap);
    const size_t mask = cap - 1u;

    for (uint32_t i = 0u; i < static_cast<uint32_t>(metas_.size()); ++i) {
        const NetworkEntityMetaPOD &m = metas_[i];
        if ((m.flags & NET_ENTITY_ACTIVE) == 0u || m.network_id == INVALID_NETWORK_ENTITY_ID) {
            continue;
        }
        size_t idx = static_cast<size_t>(mix_hash_u64(14695981039346656037ULL, m.network_id)) & mask;
        while (new_table[idx].state == 1u) {
            idx = (idx + 1u) & mask;
        }
        new_table[idx].network_id = m.network_id;
        new_table[idx].meta_slot  = i;
        new_table[idx].state      = 1u;
    }

    net_to_meta_ = std::move(new_table);
}

uint32_t NetworkEntityMap::_lookup_meta_slot(uint64_t p_network_id) const noexcept {
    if (p_network_id == INVALID_NETWORK_ENTITY_ID || net_to_meta_.empty()) {
        return INVALID_ID;
    }
    const size_t mask = net_to_meta_.size() - 1u;
    size_t idx = static_cast<size_t>(mix_hash_u64(14695981039346656037ULL, p_network_id)) & mask;
    for (size_t probe = 0u; probe < net_to_meta_.size(); ++probe) {
        const HashBucket &b = net_to_meta_[idx];
        if (b.state == 0u) {
            return INVALID_ID;
        }
        if (b.state == 1u && b.network_id == p_network_id) {
            return b.meta_slot;
        }
        idx = (idx + 1u) & mask;
    }
    return INVALID_ID;
}

void NetworkEntityMap::initialize(uint32_t p_max_local_entities) {
    const uint32_t cap = std::max<uint32_t>(1u, p_max_local_entities);
    metas_.clear();
    metas_.reserve(cap);
    local_to_meta_.assign(cap, INVALID_ID);
    active_count_ = 0u;
    _rehash(static_cast<size_t>(cap) * 2u);
}

void NetworkEntityMap::clear() noexcept {
    metas_.clear();
    std::fill(local_to_meta_.begin(), local_to_meta_.end(), INVALID_ID);
    for (HashBucket &b : net_to_meta_) {
        b = HashBucket{};
    }
    active_count_ = 0u;
}

bool NetworkEntityMap::bind(
    uint64_t p_network_id,
    uint32_t p_local_index,
    int32_t p_authority_peer_id,
    uint64_t p_interest_mask,
    uint64_t p_schema_hash,
    uint64_t p_spawn_tick,
    uint32_t p_flags
) {
    if (p_network_id == INVALID_NETWORK_ENTITY_ID || p_local_index >= local_to_meta_.size()) {
        return false;
    }

    const uint32_t existing_net = _lookup_meta_slot(p_network_id);
    if (existing_net != INVALID_ID) {
        NetworkEntityMetaPOD &m = metas_[existing_net];
        if (m.local_index < local_to_meta_.size() && local_to_meta_[m.local_index] == existing_net) {
            local_to_meta_[m.local_index] = INVALID_ID;
        }
        if (local_to_meta_[p_local_index] != INVALID_ID && local_to_meta_[p_local_index] != existing_net) {
            unbind_by_local_index(p_local_index);
        }
        m.local_index         = p_local_index;
        m.authority_peer_id   = p_authority_peer_id;
        m.interest_group_mask = p_interest_mask;
        m.schema_hash         = p_schema_hash;
        m.flags               = p_flags | NET_ENTITY_ACTIVE;
        local_to_meta_[p_local_index] = existing_net;
        return true;
    }

    if (local_to_meta_[p_local_index] != INVALID_ID) {
        unbind_by_local_index(p_local_index);
    }

    if ((active_count_ + 1u) * 2u >= net_to_meta_.size()) {
        _rehash(std::max<size_t>(64u, net_to_meta_.size() * 2u));
    }

    const uint32_t slot = static_cast<uint32_t>(metas_.size());
    NetworkEntityMetaPOD meta{};
    meta.network_id          = p_network_id;
    meta.local_index         = p_local_index;
    meta.authority_peer_id   = p_authority_peer_id;
    meta.interest_group_mask = p_interest_mask;
    meta.schema_hash         = p_schema_hash;
    meta.spawn_tick          = p_spawn_tick;
    meta.flags               = p_flags | NET_ENTITY_ACTIVE;
    metas_.push_back(meta);
    local_to_meta_[p_local_index] = slot;
    ++active_count_;

    const size_t mask = net_to_meta_.size() - 1u;
    size_t idx = static_cast<size_t>(mix_hash_u64(14695981039346656037ULL, p_network_id)) & mask;
    while (net_to_meta_[idx].state == 1u) {
        idx = (idx + 1u) & mask;
    }
    net_to_meta_[idx].network_id = p_network_id;
    net_to_meta_[idx].meta_slot  = slot;
    net_to_meta_[idx].state      = 1u;
    return true;
}

bool NetworkEntityMap::unbind_by_net_id(uint64_t p_network_id) noexcept {
    if (p_network_id == INVALID_NETWORK_ENTITY_ID || net_to_meta_.empty()) {
        return false;
    }
    const size_t mask = net_to_meta_.size() - 1u;
    size_t idx = static_cast<size_t>(mix_hash_u64(14695981039346656037ULL, p_network_id)) & mask;
    for (size_t probe = 0u; probe < net_to_meta_.size(); ++probe) {
        HashBucket &b = net_to_meta_[idx];
        if (b.state == 0u) {
            return false;
        }
        if (b.state == 1u && b.network_id == p_network_id) {
            const uint32_t slot = b.meta_slot;
            b.state      = 2u;
            b.network_id = INVALID_NETWORK_ENTITY_ID;
            b.meta_slot  = INVALID_ID;
            if (slot < metas_.size()) {
                NetworkEntityMetaPOD &m = metas_[slot];
                if (m.local_index < local_to_meta_.size() && local_to_meta_[m.local_index] == slot) {
                    local_to_meta_[m.local_index] = INVALID_ID;
                }
                m.flags       = NET_ENTITY_NONE;
                m.network_id  = INVALID_NETWORK_ENTITY_ID;
                m.local_index = INVALID_ID;
            }
            if (active_count_ > 0u) {
                --active_count_;
            }
            return true;
        }
        idx = (idx + 1u) & mask;
    }
    return false;
}

bool NetworkEntityMap::unbind_by_local_index(uint32_t p_local_index) noexcept {
    if (p_local_index >= local_to_meta_.size()) {
        return false;
    }
    const uint32_t slot = local_to_meta_[p_local_index];
    if (slot == INVALID_ID || slot >= metas_.size()) {
        return false;
    }
    return unbind_by_net_id(metas_[slot].network_id);
}

bool NetworkEntityMap::rebind_local_index(uint64_t p_network_id, uint32_t p_new_local_index) noexcept {
    if (p_new_local_index >= local_to_meta_.size()) {
        return false;
    }
    const uint32_t slot = _lookup_meta_slot(p_network_id);
    if (slot == INVALID_ID || slot >= metas_.size()) {
        return false;
    }
    if (local_to_meta_[p_new_local_index] != INVALID_ID && local_to_meta_[p_new_local_index] != slot) {
        return false;
    }
    NetworkEntityMetaPOD &m = metas_[slot];
    if (m.local_index < local_to_meta_.size() && local_to_meta_[m.local_index] == slot) {
        local_to_meta_[m.local_index] = INVALID_ID;
    }
    m.local_index = p_new_local_index;
    local_to_meta_[p_new_local_index] = slot;
    return true;
}

uint32_t NetworkEntityMap::find_local_index(uint64_t p_network_id) const noexcept {
    const uint32_t slot = _lookup_meta_slot(p_network_id);
    if (slot == INVALID_ID || slot >= metas_.size()) {
        return INVALID_ID;
    }
    return metas_[slot].local_index;
}

uint64_t NetworkEntityMap::find_network_id(uint32_t p_local_index) const noexcept {
    if (p_local_index >= local_to_meta_.size()) {
        return INVALID_NETWORK_ENTITY_ID;
    }
    const uint32_t slot = local_to_meta_[p_local_index];
    if (slot == INVALID_ID || slot >= metas_.size()) {
        return INVALID_NETWORK_ENTITY_ID;
    }
    return metas_[slot].network_id;
}

NetworkEntityMetaPOD *NetworkEntityMap::find_meta_by_net_id(uint64_t p_network_id) noexcept {
    const uint32_t slot = _lookup_meta_slot(p_network_id);
    return (slot < metas_.size()) ? &metas_[slot] : nullptr;
}

const NetworkEntityMetaPOD *NetworkEntityMap::find_meta_by_net_id(uint64_t p_network_id) const noexcept {
    const uint32_t slot = _lookup_meta_slot(p_network_id);
    return (slot < metas_.size()) ? &metas_[slot] : nullptr;
}

NetworkEntityMetaPOD *NetworkEntityMap::find_meta_by_local(uint32_t p_local_index) noexcept {
    if (p_local_index >= local_to_meta_.size()) {
        return nullptr;
    }
    const uint32_t slot = local_to_meta_[p_local_index];
    return (slot < metas_.size()) ? &metas_[slot] : nullptr;
}

const NetworkEntityMetaPOD *NetworkEntityMap::find_meta_by_local(uint32_t p_local_index) const noexcept {
    if (p_local_index >= local_to_meta_.size()) {
        return nullptr;
    }
    const uint32_t slot = local_to_meta_[p_local_index];
    return (slot < metas_.size()) ? &metas_[slot] : nullptr;
}

// ============================================================================
// Dirty-Bitset Diff & Wire Packet Encode / Decode
// ============================================================================

uint32_t compute_dirty_bitsets_batch(
    const WireSchemaCompiled &p_schema,
    const uint8_t *p_current_records,
    const uint8_t *p_baseline_records,
    uint32_t p_entity_capacity,
    const NetworkEntityMap &p_entity_map,
    uint64_t *r_dirty_entity_bitset,
    size_t p_bitset_word_count,
    uint64_t *r_dirty_field_masks,
    bool p_canonicalize_floats
) noexcept {
    if (!p_schema.is_valid() || !p_current_records || !p_baseline_records ||
        !r_dirty_entity_bitset || !r_dirty_field_masks) {
        return 0u;
    }

    const size_t stride = p_schema.raw_entity_bytes;
    const size_t field_count = p_schema.fields.size();
    uint32_t dirty_count = 0u;

    for (const NetworkEntityMetaPOD &meta : p_entity_map.metas()) {
        if ((meta.flags & NET_ENTITY_ACTIVE) == 0u || meta.local_index >= p_entity_capacity) {
            continue;
        }
        const uint32_t idx  = meta.local_index;
        const size_t word   = static_cast<size_t>(idx) >> 6;
        if (word >= p_bitset_word_count) {
            continue;
        }

        const uint8_t *cur  = p_current_records + static_cast<size_t>(idx) * stride;
        const uint8_t *base = p_baseline_records + static_cast<size_t>(idx) * stride;

        uint64_t fmask = r_dirty_field_masks[idx];
        for (size_t fi = 0u; fi < field_count; ++fi) {
            const WireFieldDescPOD &f = p_schema.fields[fi];
            if (field_differs(f, cur + f.record_byte_offset, base + f.record_byte_offset, p_canonicalize_floats)) {
                fmask |= (1ULL << fi);
            }
        }

        r_dirty_field_masks[idx] = fmask;
        const uint64_t bit = 1ULL << (idx & 63u);
        if (fmask != 0ULL) {
            r_dirty_entity_bitset[word] |= bit;
            ++dirty_count;
        } else {
            r_dirty_entity_bitset[word] &= ~bit;
        }
    }
    return dirty_count;
}

EncodePacketResult encode_snapshot_packet(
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
) noexcept {
    EncodePacketResult res{};
    const size_t crc_reserve = p_append_crc32 ? sizeof(uint32_t) : 0u;
    const size_t max_bytes = (p_max_packet_bytes > 0u)
        ? std::min<size_t>(p_max_packet_bytes, r_out_packet.size())
        : r_out_packet.size();

    if (!p_schema.is_valid() || !p_current_records || max_bytes < (NETWORK_WIRE_HEADER_BYTES + crc_reserve)) {
        return res;
    }

    const size_t payload_budget = max_bytes - NETWORK_WIRE_HEADER_BYTES - crc_reserve;
    std::span<uint8_t> payload_span = r_out_packet.subspan(NETWORK_WIRE_HEADER_BYTES, payload_budget);
    BitStreamWriter bs(payload_span);

    const uint8_t field_count = static_cast<uint8_t>(p_schema.fields.size());
    const uint64_t all_fields_mask = (field_count >= 64u) ? ~0ULL : ((1ULL << field_count) - 1ULL);
    const size_t stride = p_schema.raw_entity_bytes;

    for (const NetworkEntityMetaPOD &meta : p_entity_map.metas()) {
        if ((meta.flags & NET_ENTITY_ACTIVE) == 0u || meta.local_index >= p_entity_capacity) {
            continue;
        }
        if ((meta.interest_group_mask & p_peer_interest_mask) == 0ULL) {
            continue;
        }
        if (p_authority_filter_peer > 0 && meta.authority_peer_id != p_authority_filter_peer) {
            continue;
        }

        const uint32_t idx = meta.local_index;
        uint64_t fmask     = all_fields_mask;

        if (!p_force_full) {
            if (p_dirty_entity_bitset) {
                const size_t word = static_cast<size_t>(idx) >> 6;
                if (word >= p_bitset_word_count || (p_dirty_entity_bitset[word] & (1ULL << (idx & 63u))) == 0ULL) {
                    continue;
                }
            }
            if (p_dirty_field_masks) {
                fmask = p_dirty_field_masks[idx] & all_fields_mask;
                if (fmask == 0ULL) {
                    continue;
                }
            }
        }

        const size_t bits_needed = 64u + field_count + static_cast<size_t>(p_schema.max_wire_bits_per_entity) + 8u;
        if (bs.bits_remaining() < bits_needed) {
            res.truncated_by_budget = true;
            break;
        }

        if (!bs.write_bits(meta.network_id, 64u) || !bs.write_bits(fmask, field_count)) {
            res.truncated_by_budget = true;
            break;
        }

        const uint8_t *rec = p_current_records + static_cast<size_t>(idx) * stride;
        bool write_ok = true;
        for (uint8_t fi = 0u; fi < field_count; ++fi) {
            if ((fmask & (1ULL << fi)) == 0ULL) {
                continue;
            }
            const WireFieldDescPOD &f = p_schema.fields[fi];
            if (!encode_field_to_bitstream(bs, f, rec + f.record_byte_offset, p_deterministic_canonicalize)) {
                write_ok = false;
                break;
            }
        }
        if (!write_ok) {
            res.truncated_by_budget = true;
            break;
        }

        ++res.entities_encoded;
        res.raw_bytes_represented += stride;
    }

    NetworkPacketHeaderPOD hdr{};
    hdr.magic            = NETWORK_WIRE_MAGIC;
    hdr.protocol_version = NETWORK_PROTOCOL_VERSION;
    hdr.packet_type      = static_cast<uint8_t>(p_force_full ? NetworkPacketType::SNAPSHOT_FULL : NetworkPacketType::SNAPSHOT_DELTA);
    hdr.tick             = p_tick;
    hdr.baseline_tick    = p_baseline_tick;
    hdr.schema_hash      = p_schema.schema_hash;
    hdr.sender_peer_id   = p_sender_peer_id;
    hdr.flags            = NET_PKT_BITPACKED |
                           (p_force_full ? NET_PKT_IS_BASELINE : 0u) |
                           (p_deterministic_canonicalize ? NET_PKT_STRICT_DETERMINISM : 0u);
    hdr.entity_count     = static_cast<uint16_t>(std::min<uint32_t>(res.entities_encoded, 0xFFFFu));
    hdr.sequence         = p_sequence;
    hdr.ack_sequence     = p_ack_sequence;

    const size_t total = finalize_packet_with_crc(r_out_packet, hdr, bs.bytes_written(), p_append_crc32);
    if (total == 0u) {
        res.ok = false;
        return res;
    }
    res.bytes_written = total;
    res.ok            = true;
    return res;
}

bool validate_packet_integrity(
    std::span<const uint8_t> p_packet,
    NetworkPacketHeaderPOD &r_header,
    bool &r_crc_ok
) noexcept {
    r_crc_ok = false;
    if (p_packet.size() < NETWORK_WIRE_HEADER_BYTES) {
        return false;
    }
    BinaryPodReader reader(p_packet.first(NETWORK_WIRE_HEADER_BYTES));
    if (!read_packet_header(reader, r_header)) {
        return false;
    }
    if (r_header.magic != NETWORK_WIRE_MAGIC || r_header.protocol_version != NETWORK_PROTOCOL_VERSION) {
        return false;
    }

    const bool has_crc = (r_header.flags & NET_PKT_HAS_CRC32) != 0u;
    const size_t expected_min = NETWORK_WIRE_HEADER_BYTES + static_cast<size_t>(r_header.payload_bytes) +
                                (has_crc ? sizeof(uint32_t) : 0u);
    if (p_packet.size() < expected_min) {
        return false;
    }

    if (has_crc) {
        const size_t crc_offset = NETWORK_WIRE_HEADER_BYTES + static_cast<size_t>(r_header.payload_bytes);
        uint32_t wire_crc = 0u;
        BinaryPodReader crc_reader(p_packet.subspan(crc_offset, sizeof(uint32_t)));
        if (!crc_reader.read_scalar<uint32_t>(wire_crc)) {
            return false;
        }
        r_header.crc32 = wire_crc;
        const uint32_t calc = crc32_ieee(p_packet.first(crc_offset));
        r_crc_ok = (calc == wire_crc);
        return r_crc_ok;
    }

    r_crc_ok = true;
    return true;
}

DecodePacketResult decode_snapshot_packet(
    const WireSchemaCompiled &p_schema,
    const NetworkEntityMap &p_entity_map,
    std::span<const uint8_t> p_packet,
    uint8_t *r_target_records,
    uint32_t p_entity_capacity,
    uint8_t *r_prev_interp_records,
    uint64_t *r_applied_field_masks
) noexcept {
    DecodePacketResult res{};
    bool crc_ok = false;
    if (!validate_packet_integrity(p_packet, res.header, crc_ok)) {
        res.crc_mismatch      = !crc_ok && (res.header.magic == NETWORK_WIRE_MAGIC);
        res.truncated_payload = (res.header.magic == NETWORK_WIRE_MAGIC) && crc_ok;
        return res;
    }
    if (!p_schema.is_valid() || !r_target_records) {
        return res;
    }
    if (res.header.schema_hash != p_schema.schema_hash) {
        res.schema_mismatch = true;
        return res;
    }

    const std::span<const uint8_t> payload = p_packet.subspan(NETWORK_WIRE_HEADER_BYTES, res.header.payload_bytes);
    BitStreamReader bs(payload);
    const uint8_t field_count = static_cast<uint8_t>(p_schema.fields.size());
    const size_t stride = p_schema.raw_entity_bytes;

    // Temporary scratch record so unknown entities still advance the bitstream cleanly.
    uint8_t scratch_rec[2048] = {};

    for (uint16_t ei = 0u; ei < res.header.entity_count; ++ei) {
        uint64_t net_id = INVALID_NETWORK_ENTITY_ID;
        uint64_t fmask  = 0ULL;
        if (!bs.read_bits(64u, net_id) || !bs.read_bits(field_count, fmask)) {
            res.truncated_payload = true;
            return res;
        }

        const uint32_t local_idx = p_entity_map.find_local_index(net_id);
        const bool valid_local   = (local_idx != INVALID_ID && local_idx < p_entity_capacity);
        uint8_t *dst_rec = valid_local
            ? (r_target_records + static_cast<size_t>(local_idx) * stride)
            : scratch_rec;

        if (valid_local && r_prev_interp_records) {
            std::memcpy(r_prev_interp_records + static_cast<size_t>(local_idx) * stride, dst_rec, stride);
        }

        for (uint8_t fi = 0u; fi < field_count; ++fi) {
            if ((fmask & (1ULL << fi)) == 0ULL) {
                continue;
            }
            const WireFieldDescPOD &f = p_schema.fields[fi];
            uint8_t *field_dst = valid_local ? (dst_rec + f.record_byte_offset) : scratch_rec;
            if (!valid_local && f.record_byte_size > sizeof(scratch_rec)) {
                res.truncated_payload = true;
                return res;
            }
            if (!decode_field_from_bitstream(bs, f, field_dst)) {
                res.truncated_payload = true;
                return res;
            }
        }

        if (valid_local) {
            if (r_applied_field_masks) {
                r_applied_field_masks[local_idx] |= fmask;
            }
            ++res.entities_applied;
        } else {
            res.unknown_network_ids.push_back(net_id);
        }
    }

    res.ok = true;
    return res;
}

size_t encode_checksum_packet(
    uint64_t p_tick,
    uint64_t p_schema_hash,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    uint64_t p_state_fnv1a64,
    uint32_t p_state_crc32,
    bool p_append_crc32,
    std::span<uint8_t> r_out_packet
) noexcept {
    constexpr size_t PAYLOAD_SZ = 12u;
    const size_t needed = NETWORK_WIRE_HEADER_BYTES + PAYLOAD_SZ + (p_append_crc32 ? 4u : 0u);
    if (r_out_packet.size() < needed) {
        return 0u;
    }
    BinaryPodWriter w(r_out_packet.subspan(NETWORK_WIRE_HEADER_BYTES, PAYLOAD_SZ));
    if (!w.write_scalar<uint64_t>(p_state_fnv1a64) || !w.write_scalar<uint32_t>(p_state_crc32)) {
        return 0u;
    }

    NetworkPacketHeaderPOD hdr{};
    hdr.packet_type    = static_cast<uint8_t>(NetworkPacketType::STATE_CHECKSUM);
    hdr.tick           = p_tick;
    hdr.schema_hash    = p_schema_hash;
    hdr.sender_peer_id = p_sender_peer_id;
    hdr.flags          = NET_PKT_STRICT_DETERMINISM;
    hdr.sequence       = p_sequence;
    return finalize_packet_with_crc(r_out_packet, hdr, w.bytes_written(), p_append_crc32);
}

bool decode_checksum_packet(
    std::span<const uint8_t> p_packet,
    NetworkPacketHeaderPOD &r_header,
    uint64_t &r_state_fnv1a64,
    uint32_t &r_state_crc32
) noexcept {
    bool crc_ok = false;
    if (!validate_packet_integrity(p_packet, r_header, crc_ok)) {
        return false;
    }
    if (r_header.packet_type != static_cast<uint8_t>(NetworkPacketType::STATE_CHECKSUM) ||
        r_header.payload_bytes < 12u) {
        return false;
    }
    BinaryPodReader r(p_packet.subspan(NETWORK_WIRE_HEADER_BYTES, r_header.payload_bytes));
    return r.read_scalar<uint64_t>(r_state_fnv1a64) && r.read_scalar<uint32_t>(r_state_crc32);
}

size_t encode_input_frame_packet(
    const NetworkInputFramePOD &p_input,
    uint64_t p_schema_hash,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    bool p_append_crc32,
    std::span<uint8_t> r_out_packet
) noexcept {
    const uint8_t plen = std::min<uint8_t>(p_input.payload_len, 20u);
    const size_t payload_sz = 42u + plen;
    const size_t needed = NETWORK_WIRE_HEADER_BYTES + payload_sz + (p_append_crc32 ? 4u : 0u);
    if (r_out_packet.size() < needed) {
        return 0u;
    }

    BinaryPodWriter w(r_out_packet.subspan(NETWORK_WIRE_HEADER_BYTES, payload_sz));
    const bool ok =
        w.write_scalar<uint64_t>(p_input.tick) &&
        w.write_scalar<uint64_t>(p_input.input_mask) &&
        w.write_scalar<int32_t>(p_input.peer_id) &&
        w.write_scalar<int32_t>(p_input.axis_x_q16) &&
        w.write_scalar<int32_t>(p_input.axis_y_q16) &&
        w.write_scalar<int32_t>(p_input.axis_z_q16) &&
        w.write_scalar<int32_t>(p_input.aim_x_q16) &&
        w.write_scalar<int32_t>(p_input.aim_y_q16) &&
        w.write_scalar<uint8_t>(plen) &&
        w.write_scalar<uint8_t>(p_input.flags) &&
        w.write_bytes(std::span<const uint8_t>(p_input.payload_bytes, plen));
    if (!ok) {
        return 0u;
    }

    NetworkPacketHeaderPOD hdr{};
    hdr.packet_type    = static_cast<uint8_t>(NetworkPacketType::INPUT_FRAME);
    hdr.tick           = p_input.tick;
    hdr.schema_hash    = p_schema_hash;
    hdr.sender_peer_id = p_sender_peer_id;
    hdr.flags          = NET_PKT_STRICT_DETERMINISM;
    hdr.sequence       = p_sequence;
    return finalize_packet_with_crc(r_out_packet, hdr, w.bytes_written(), p_append_crc32);
}

bool decode_input_frame_packet(
    std::span<const uint8_t> p_packet,
    NetworkPacketHeaderPOD &r_header,
    NetworkInputFramePOD &r_input
) noexcept {
    bool crc_ok = false;
    if (!validate_packet_integrity(p_packet, r_header, crc_ok)) {
        return false;
    }
    if (r_header.packet_type != static_cast<uint8_t>(NetworkPacketType::INPUT_FRAME) ||
        r_header.payload_bytes < 42u) {
        return false;
    }
    r_input = NetworkInputFramePOD{};
    BinaryPodReader r(p_packet.subspan(NETWORK_WIRE_HEADER_BYTES, r_header.payload_bytes));
    if (!r.read_scalar<uint64_t>(r_input.tick) ||
        !r.read_scalar<uint64_t>(r_input.input_mask) ||
        !r.read_scalar<int32_t>(r_input.peer_id) ||
        !r.read_scalar<int32_t>(r_input.axis_x_q16) ||
        !r.read_scalar<int32_t>(r_input.axis_y_q16) ||
        !r.read_scalar<int32_t>(r_input.axis_z_q16) ||
        !r.read_scalar<int32_t>(r_input.aim_x_q16) ||
        !r.read_scalar<int32_t>(r_input.aim_y_q16) ||
        !r.read_scalar<uint8_t>(r_input.payload_len) ||
        !r.read_scalar<uint8_t>(r_input.flags)) {
        return false;
    }
    const uint8_t plen = std::min<uint8_t>(r_input.payload_len, 20u);
    r_input.payload_len = plen;
    return r.read_bytes(std::span<uint8_t>(r_input.payload_bytes, plen));
}

size_t encode_ack_packet(
    uint64_t p_acked_tick,
    uint64_t p_schema_hash,
    int32_t p_sender_peer_id,
    uint32_t p_sequence,
    uint32_t p_ack_sequence,
    bool p_append_crc32,
    std::span<uint8_t> r_out_packet
) noexcept {
    NetworkPacketHeaderPOD hdr{};
    hdr.packet_type    = static_cast<uint8_t>(NetworkPacketType::ACK_FRAME);
    hdr.tick           = p_acked_tick;
    hdr.baseline_tick  = p_acked_tick;
    hdr.schema_hash    = p_schema_hash;
    hdr.sender_peer_id = p_sender_peer_id;
    hdr.flags          = NET_PKT_NONE;
    hdr.sequence       = p_sequence;
    hdr.ack_sequence   = p_ack_sequence;
    return finalize_packet_with_crc(r_out_packet, hdr, 0u, p_append_crc32);
}

// ============================================================================
// RollbackRingCore & Canonical State Digests
// ============================================================================

void RollbackRingCore::initialize(uint32_t p_max_frames, uint32_t p_bytes_per_frame) {
    max_frames_      = std::max<uint32_t>(1u, p_max_frames);
    bytes_per_frame_ = std::max<uint32_t>(16u, p_bytes_per_frame);
    headers_.assign(max_frames_, NetworkRollbackFrameHeaderPOD{});
    storage_.assign(static_cast<size_t>(max_frames_) * static_cast<size_t>(bytes_per_frame_), 0u);
    write_cursor_ = 0u;
    count_        = 0u;
}

void RollbackRingCore::clear() noexcept {
    std::fill(headers_.begin(), headers_.end(), NetworkRollbackFrameHeaderPOD{});
    write_cursor_ = 0u;
    count_        = 0u;
}

bool RollbackRingCore::capture_frame(
    uint64_t p_tick,
    std::span<const uint8_t> p_state_bytes,
    uint32_t p_entity_count,
    uint64_t p_input_fnv1a64,
    bool p_compute_digests
) noexcept {
    if (max_frames_ == 0u || p_state_bytes.size() > bytes_per_frame_) {
        return false;
    }

    // Overwrite existing tick entry if re-simulating during rollback.
    uint32_t target_slot = write_cursor_;
    bool overwriting_existing = false;
    for (uint32_t i = 0u; i < count_; ++i) {
        const uint32_t idx = (write_cursor_ + max_frames_ - 1u - i) % max_frames_;
        if (headers_[idx].tick == p_tick && (headers_[idx].flags & 1u) != 0u) {
            target_slot = idx;
            overwriting_existing = true;
            break;
        }
    }

    const size_t offset = static_cast<size_t>(target_slot) * static_cast<size_t>(bytes_per_frame_);
    if (!p_state_bytes.empty()) {
        std::memcpy(storage_.data() + offset, p_state_bytes.data(), p_state_bytes.size());
    }

    NetworkRollbackFrameHeaderPOD &hdr = headers_[target_slot];
    hdr.tick              = p_tick;
    hdr.frame_byte_offset = offset;
    hdr.frame_byte_size   = static_cast<uint32_t>(p_state_bytes.size());
    hdr.input_fnv1a_64    = p_input_fnv1a64;
    hdr.entity_count      = p_entity_count;
    hdr.flags             = 1u;

    if (p_compute_digests) {
        hdr.state_fnv1a_64 = hash_fnv1a_64(p_state_bytes);
        hdr.state_crc32    = crc32_ieee(p_state_bytes);
    } else {
        hdr.state_fnv1a_64 = 0ULL;
        hdr.state_crc32    = 0u;
    }

    if (!overwriting_existing) {
        write_cursor_ = (write_cursor_ + 1u) % max_frames_;
        if (count_ < max_frames_) {
            ++count_;
        }
    }
    return true;
}

const NetworkRollbackFrameHeaderPOD *RollbackRingCore::find_header(uint64_t p_tick) const noexcept {
    for (uint32_t i = 0u; i < count_; ++i) {
        const uint32_t idx = (write_cursor_ + max_frames_ - 1u - i) % max_frames_;
        const NetworkRollbackFrameHeaderPOD &hdr = headers_[idx];
        if ((hdr.flags & 1u) != 0u && hdr.tick == p_tick) {
            return &hdr;
        }
    }
    return nullptr;
}

bool RollbackRingCore::restore_frame(
    uint64_t p_tick,
    std::span<uint8_t> r_out_state,
    uint32_t &r_bytes_copied
) const noexcept {
    r_bytes_copied = 0u;
    const NetworkRollbackFrameHeaderPOD *hdr = find_header(p_tick);
    if (!hdr || r_out_state.size() < hdr->frame_byte_size) {
        return false;
    }
    if (hdr->frame_byte_size > 0u) {
        std::memcpy(r_out_state.data(), storage_.data() + hdr->frame_byte_offset, hdr->frame_byte_size);
    }
    r_bytes_copied = hdr->frame_byte_size;
    return true;
}

ChecksumCompareResult RollbackRingCore::compare_remote_checksum(uint64_t p_tick, uint64_t p_remote_fnv1a64) const noexcept {
    ChecksumCompareResult res{};
    const NetworkRollbackFrameHeaderPOD *hdr = find_header(p_tick);
    if (!hdr) {
        return res;
    }
    res.tick_found    = true;
    res.local_fnv1a64 = hdr->state_fnv1a_64;
    res.local_crc32   = hdr->state_crc32;
    res.matched       = (hdr->state_fnv1a_64 == p_remote_fnv1a64);
    return res;
}

uint64_t RollbackRingCore::oldest_tick() const noexcept {
    if (count_ == 0u) {
        return 0ULL;
    }
    const uint32_t oldest_idx = (write_cursor_ + max_frames_ - count_) % max_frames_;
    return headers_[oldest_idx].tick;
}

uint64_t RollbackRingCore::latest_tick() const noexcept {
    if (count_ == 0u) {
        return 0ULL;
    }
    const uint32_t latest_idx = (write_cursor_ + max_frames_ - 1u) % max_frames_;
    return headers_[latest_idx].tick;
}

void compute_canonical_state_digest(
    const WireSchemaCompiled *p_optional_schema,
    std::span<const uint8_t> p_state_bytes,
    uint32_t p_entity_count,
    bool p_canonicalize_floats,
    bool p_flush_subnormals,
    uint64_t &r_fnv1a64,
    uint32_t &r_crc32
) noexcept {
    if (!p_optional_schema || !p_optional_schema->is_valid() || !p_canonicalize_floats) {
        r_fnv1a64 = hash_fnv1a_64(p_state_bytes);
        r_crc32   = crc32_ieee(p_state_bytes);
        return;
    }

    uint64_t fnv = 14695981039346656037ULL;
    uint32_t crc = 0u;
    const size_t stride = p_optional_schema->raw_entity_bytes;
    const uint32_t max_n = static_cast<uint32_t>(std::min<size_t>(p_entity_count, p_state_bytes.size() / stride));

    auto feed_bytes = [&](const uint8_t *p_ptr, size_t p_len) {
        for (size_t i = 0u; i < p_len; ++i) {
            fnv ^= p_ptr[i];
            fnv *= 1099511628211ULL;
        }
        crc = crc32_ieee(std::span<const uint8_t>(p_ptr, p_len), crc);
    };

    for (uint32_t ei = 0u; ei < max_n; ++ei) {
        const uint8_t *rec = p_state_bytes.data() + static_cast<size_t>(ei) * stride;
        for (const WireFieldDescPOD &f : p_optional_schema->fields) {
            const uint8_t *fptr = rec + f.record_byte_offset;
            const auto ftype    = static_cast<WireFieldType>(f.field_type);
            if (ftype == WireFieldType::FLOAT32 || ftype == WireFieldType::VECTOR2 ||
                ftype == WireFieldType::VECTOR3 || ftype == WireFieldType::VECTOR4 ||
                ftype == WireFieldType::QUATERNION || ftype == WireFieldType::COLOR) {
                const uint8_t comps = wire_field_component_count(ftype);
                for (uint8_t c = 0u; c < comps; ++c) {
                    const float cf = canonicalize_float32(read_f32(fptr + c * 4u), p_flush_subnormals);
                    const uint32_t bits = std::bit_cast<uint32_t>(cf);
                    feed_bytes(reinterpret_cast<const uint8_t *>(&bits), sizeof(bits));
                }
            } else if (ftype == WireFieldType::FLOAT64) {
                const double cd = canonicalize_float64(read_f64(fptr), p_flush_subnormals);
                const uint64_t bits = std::bit_cast<uint64_t>(cd);
                feed_bytes(reinterpret_cast<const uint8_t *>(&bits), sizeof(bits));
            } else {
                feed_bytes(fptr, f.record_byte_size);
            }
        }
    }

    r_fnv1a64 = fnv;
    r_crc32   = crc;
}

void interpolate_state_records_batch(
    const WireSchemaCompiled &p_schema,
    const uint8_t *p_prev_records,
    const uint8_t *p_target_records,
    uint8_t *r_out_records,
    uint32_t p_entity_count,
    float p_alpha
) noexcept {
    if (!p_schema.is_valid() || !p_prev_records || !p_target_records || !r_out_records || p_entity_count == 0u) {
        return;
    }
    const float t = std::clamp(p_alpha, 0.0f, 1.0f);
    const size_t stride = p_schema.raw_entity_bytes;

    for (uint32_t ei = 0u; ei < p_entity_count; ++ei) {
        const uint8_t *prev = p_prev_records + static_cast<size_t>(ei) * stride;
        const uint8_t *targ = p_target_records + static_cast<size_t>(ei) * stride;
        uint8_t *out        = r_out_records + static_cast<size_t>(ei) * stride;

        for (const WireFieldDescPOD &f : p_schema.fields) {
            const uint8_t *pf = prev + f.record_byte_offset;
            const uint8_t *tf = targ + f.record_byte_offset;
            uint8_t *of       = out + f.record_byte_offset;

            if ((f.flags & WIRE_FIELD_INTERPOLATE) == 0u || t >= 1.0f) {
                std::memcpy(of, tf, f.record_byte_size);
                continue;
            }
            if (t <= 0.0f) {
                std::memcpy(of, pf, f.record_byte_size);
                continue;
            }

            const auto ftype = static_cast<WireFieldType>(f.field_type);
            if (ftype == WireFieldType::FLOAT32 || ftype == WireFieldType::VECTOR2 ||
                ftype == WireFieldType::VECTOR3 || ftype == WireFieldType::VECTOR4 ||
                ftype == WireFieldType::COLOR) {
                const uint8_t comps = wire_field_component_count(ftype);
                for (uint8_t c = 0u; c < comps; ++c) {
                    const float a = read_f32(pf + c * 4u);
                    const float b = read_f32(tf + c * 4u);
                    write_f32(of + c * 4u, a + (b - a) * t);
                }
            } else if (ftype == WireFieldType::QUATERNION) {
                float ax = read_f32(pf + 0u), ay = read_f32(pf + 4u), az = read_f32(pf + 8u), aw = read_f32(pf + 12u);
                float bx = read_f32(tf + 0u), by = read_f32(tf + 4u), bz = read_f32(tf + 8u), bw = read_f32(tf + 12u);
                const float dot = ax * bx + ay * by + az * bz + aw * bw;
                if (dot < 0.0f) {
                    bx = -bx; by = -by; bz = -bz; bw = -bw;
                }
                float rx = ax + (bx - ax) * t;
                float ry = ay + (by - ay) * t;
                float rz = az + (bz - az) * t;
                float rw = aw + (bw - aw) * t;
                const float len = std::sqrt(rx * rx + ry * ry + rz * rz + rw * rw);
                if (len > 1e-8f) {
                    const float inv = 1.0f / len;
                    rx *= inv; ry *= inv; rz *= inv; rw *= inv;
                } else {
                    rx = 0.0f; ry = 0.0f; rz = 0.0f; rw = 1.0f;
                }
                write_f32(of + 0u, rx); write_f32(of + 4u, ry); write_f32(of + 8u, rz); write_f32(of + 12u, rw);
            } else if (ftype == WireFieldType::FLOAT64) {
                const double a = read_f64(pf);
                const double b = read_f64(tf);
                write_f64(of, a + (b - a) * static_cast<double>(t));
            } else {
                std::memcpy(of, tf, f.record_byte_size);
            }
        }
    }
}

} // namespace ideam::core::networking

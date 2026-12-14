#include "godot/networking/network_transport_bridge.h"

#include "core/networking/networking_ops.h"
#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/classes/multiplayer_peer.hpp>
#include <godot_cpp/classes/scene_multiplayer.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

namespace {

godot::MultiplayerPeer::TransferMode to_godot_transfer_mode(int p_mode) noexcept {
    switch (p_mode) {
        case NetworkTransportBridge::TRANSFER_UNRELIABLE:
            return godot::MultiplayerPeer::TRANSFER_MODE_UNRELIABLE;
        case NetworkTransportBridge::TRANSFER_RELIABLE:
            return godot::MultiplayerPeer::TRANSFER_MODE_RELIABLE;
        case NetworkTransportBridge::TRANSFER_UNRELIABLE_ORDERED:
        default:
            return godot::MultiplayerPeer::TRANSFER_MODE_UNRELIABLE_ORDERED;
    }
}

constexpr uint32_t CHUNK_MAGIC = 0x49444348u; // "IDCH"

} // namespace

void NetworkTransportBridge::_bind_methods() {
    BIND_CONSTANT(TRANSFER_UNRELIABLE);
    BIND_CONSTANT(TRANSFER_UNRELIABLE_ORDERED);
    BIND_CONSTANT(TRANSFER_RELIABLE);

    godot::ClassDB::bind_method(
        godot::D_METHOD("send_via_multiplayer", "api", "peer_id", "packet", "transfer_mode", "channel"),
        &NetworkTransportBridge::send_via_multiplayer,
        DEFVAL(TRANSFER_UNRELIABLE_ORDERED),
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("broadcast_via_multiplayer", "api", "packet", "transfer_mode", "channel"),
        &NetworkTransportBridge::broadcast_via_multiplayer,
        DEFVAL(TRANSFER_UNRELIABLE_ORDERED),
        DEFVAL(0)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("send_via_packet_peer", "peer", "packet"),
        &NetworkTransportBridge::send_via_packet_peer
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("poll_packet_peer", "peer", "max_packets"),
        &NetworkTransportBridge::poll_packet_peer,
        DEFVAL(64)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("send_framed_stream", "stream", "packet"),
        &NetworkTransportBridge::send_framed_stream
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("poll_framed_stream", "stream", "max_packets"),
        &NetworkTransportBridge::poll_framed_stream,
        DEFVAL(64)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("reset_stream_buffer"), &NetworkTransportBridge::reset_stream_buffer);
    godot::ClassDB::bind_method(godot::D_METHOD("inspect_packet_header", "packet"), &NetworkTransportBridge::inspect_packet_header);
    godot::ClassDB::bind_method(godot::D_METHOD("validate_packet_crc", "packet"), &NetworkTransportBridge::validate_packet_crc);
    godot::ClassDB::bind_method(
        godot::D_METHOD("split_into_mtu_chunks", "packet", "max_mtu_bytes"),
        &NetworkTransportBridge::split_into_mtu_chunks,
        DEFVAL(1200)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("feed_mtu_chunk", "chunk"), &NetworkTransportBridge::feed_mtu_chunk);
    godot::ClassDB::bind_method(godot::D_METHOD("clear_pending_chunks"), &NetworkTransportBridge::clear_pending_chunks);
}

bool NetworkTransportBridge::send_via_multiplayer(
    const godot::Ref<godot::MultiplayerAPI> &p_api,
    int32_t p_peer_id,
    const godot::PackedByteArray &p_packet,
    int p_transfer_mode,
    int32_t p_channel
) const {
    if (p_api.is_null() || p_packet.is_empty()) {
        return false;
    }
    const auto gmode = to_godot_transfer_mode(p_transfer_mode);
    if (godot::SceneMultiplayer *sm = godot::Object::cast_to<godot::SceneMultiplayer>(p_api.ptr())) {
        return sm->send_bytes(p_packet, p_peer_id, gmode, p_channel) == godot::OK;
    }
    godot::Ref<godot::MultiplayerPeer> peer = p_api->get_multiplayer_peer();
    if (peer.is_null()) {
        return false;
    }
    peer->set_target_peer(p_peer_id);
    peer->set_transfer_channel(p_channel);
    peer->set_transfer_mode(gmode);
    return peer->put_packet(p_packet) == godot::OK;
}

int NetworkTransportBridge::broadcast_via_multiplayer(
    const godot::Ref<godot::MultiplayerAPI> &p_api,
    const godot::PackedByteArray &p_packet,
    int p_transfer_mode,
    int32_t p_channel
) const {
    if (p_api.is_null() || p_packet.is_empty()) {
        return 0;
    }
    return send_via_multiplayer(p_api, 0, p_packet, p_transfer_mode, p_channel) ? 1 : 0;
}

bool NetworkTransportBridge::send_via_packet_peer(
    const godot::Ref<godot::PacketPeer> &p_peer,
    const godot::PackedByteArray &p_packet
) const {
    if (p_peer.is_null() || p_packet.is_empty()) {
        return false;
    }
    return p_peer->put_packet(p_packet) == godot::OK;
}

godot::TypedArray<godot::PackedByteArray> NetworkTransportBridge::poll_packet_peer(
    const godot::Ref<godot::PacketPeer> &p_peer,
    int32_t p_max_packets
) const {
    godot::TypedArray<godot::PackedByteArray> packets;
    if (p_peer.is_null() || p_max_packets <= 0) {
        return packets;
    }
    int32_t count = 0;
    while (count < p_max_packets && p_peer->get_available_packet_count() > 0) {
        godot::PackedByteArray pkt = p_peer->get_packet();
        if (p_peer->get_packet_error() != godot::OK) {
            break;
        }
        if (!pkt.is_empty()) {
            packets.push_back(pkt);
        }
        ++count;
    }
    return packets;
}

bool NetworkTransportBridge::send_framed_stream(
    const godot::Ref<godot::StreamPeer> &p_stream,
    const godot::PackedByteArray &p_packet
) const {
    if (p_stream.is_null() || p_packet.is_empty()) {
        return false;
    }
    const uint32_t len = static_cast<uint32_t>(p_packet.size());
    godot::PackedByteArray framed;
    framed.resize(4 + static_cast<int64_t>(len));
    core::BinaryPodWriter w(std::span<uint8_t>(framed.ptrw(), 4u));
    if (!w.write_scalar<uint32_t>(len)) {
        return false;
    }
    std::memcpy(framed.ptrw() + 4, p_packet.ptr(), len);
    return p_stream->put_data(framed) == godot::OK;
}

godot::TypedArray<godot::PackedByteArray> NetworkTransportBridge::poll_framed_stream(
    const godot::Ref<godot::StreamPeer> &p_stream,
    int32_t p_max_packets
) {
    godot::TypedArray<godot::PackedByteArray> packets;
    if (p_stream.is_null() || p_max_packets <= 0) {
        return packets;
    }
    const int32_t avail = p_stream->get_available_bytes();
    if (avail > 0) {
        const godot::Array res = p_stream->get_partial_data(avail);
        if (res.size() == 2 && static_cast<int>(res[0]) == godot::OK) {
            const godot::PackedByteArray chunk = res[1];
            if (!chunk.is_empty()) {
                const size_t old_sz = stream_rx_accum_.size();
                stream_rx_accum_.resize(old_sz + static_cast<size_t>(chunk.size()));
                std::memcpy(stream_rx_accum_.data() + old_sz, chunk.ptr(), static_cast<size_t>(chunk.size()));
            }
        }
    }

    size_t read_off = 0u;
    int32_t count = 0;
    while (count < p_max_packets && (stream_rx_accum_.size() - read_off) >= 4u) {
        uint32_t pkt_len = 0u;
        core::BinaryPodReader r(std::span<const uint8_t>(stream_rx_accum_.data() + read_off, 4u));
        if (!r.read_scalar<uint32_t>(pkt_len)) {
            break;
        }
        if (pkt_len == 0u || pkt_len > 16u * 1024u * 1024u) {
            stream_rx_accum_.clear();
            return packets;
        }
        if ((stream_rx_accum_.size() - read_off - 4u) < pkt_len) {
            break;
        }
        godot::PackedByteArray pkt;
        pkt.resize(static_cast<int64_t>(pkt_len));
        std::memcpy(pkt.ptrw(), stream_rx_accum_.data() + read_off + 4u, pkt_len);
        packets.push_back(pkt);
        read_off += 4u + pkt_len;
        ++count;
    }
    if (read_off > 0u) {
        stream_rx_accum_.erase(stream_rx_accum_.begin(), stream_rx_accum_.begin() + static_cast<ptrdiff_t>(read_off));
    }
    return packets;
}

void NetworkTransportBridge::reset_stream_buffer() {
    stream_rx_accum_.clear();
}

godot::Dictionary NetworkTransportBridge::inspect_packet_header(const godot::PackedByteArray &p_packet) const {
    godot::Dictionary d;
    core::NetworkPacketHeaderPOD hdr{};
    bool crc_ok = false;
    const bool valid = core::networking::validate_packet_integrity(
        std::span<const uint8_t>(p_packet.ptr(), static_cast<size_t>(p_packet.size())),
        hdr,
        crc_ok
    );
    d["valid"]            = valid;
    d["crc_ok"]           = crc_ok;
    d["magic"]            = static_cast<int64_t>(hdr.magic);
    d["protocol_version"] = static_cast<int>(hdr.protocol_version);
    d["packet_type"]      = static_cast<int>(hdr.packet_type);
    d["tick"]             = static_cast<int64_t>(hdr.tick);
    d["baseline_tick"]    = static_cast<int64_t>(hdr.baseline_tick);
    d["schema_hash"]      = static_cast<int64_t>(hdr.schema_hash);
    d["sender_peer_id"]   = static_cast<int>(hdr.sender_peer_id);
    d["flags"]            = static_cast<int>(hdr.flags);
    d["entity_count"]     = static_cast<int>(hdr.entity_count);
    d["payload_bytes"]    = static_cast<int64_t>(hdr.payload_bytes);
    d["sequence"]         = static_cast<int64_t>(hdr.sequence);
    d["ack_sequence"]     = static_cast<int64_t>(hdr.ack_sequence);
    d["crc32"]            = static_cast<int64_t>(hdr.crc32);
    return d;
}

bool NetworkTransportBridge::validate_packet_crc(const godot::PackedByteArray &p_packet) const {
    core::NetworkPacketHeaderPOD hdr{};
    bool crc_ok = false;
    return core::networking::validate_packet_integrity(
        std::span<const uint8_t>(p_packet.ptr(), static_cast<size_t>(p_packet.size())),
        hdr,
        crc_ok
    ) && crc_ok;
}

godot::TypedArray<godot::PackedByteArray> NetworkTransportBridge::split_into_mtu_chunks(
    const godot::PackedByteArray &p_packet,
    int32_t p_max_mtu_bytes
) {
    godot::TypedArray<godot::PackedByteArray> out;
    if (p_packet.is_empty()) {
        return out;
    }
    const int32_t mtu = std::max<int32_t>(64, p_max_mtu_bytes);
    if (p_packet.size() <= mtu) {
        out.push_back(p_packet);
        return out;
    }

    const int32_t payload_cap = mtu - static_cast<int32_t>(core::NETWORK_CHUNK_HEADER_BYTES);
    const uint16_t chunk_count = static_cast<uint16_t>((p_packet.size() + payload_cap - 1) / payload_cap);
    const uint32_t group_id    = next_chunk_group_id_++;

    for (uint16_t ci = 0u; ci < chunk_count; ++ci) {
        const int64_t start = static_cast<int64_t>(ci) * payload_cap;
        const int64_t len   = std::min<int64_t>(payload_cap, p_packet.size() - start);
        godot::PackedByteArray chunk;
        chunk.resize(static_cast<int64_t>(core::NETWORK_CHUNK_HEADER_BYTES) + len);
        core::BinaryPodWriter w(std::span<uint8_t>(chunk.ptrw(), core::NETWORK_CHUNK_HEADER_BYTES));
        (void)w.write_scalar<uint32_t>(CHUNK_MAGIC);
        (void)w.write_scalar<uint32_t>(group_id);
        (void)w.write_scalar<uint16_t>(ci);
        (void)w.write_scalar<uint16_t>(chunk_count);
        (void)w.write_scalar<uint32_t>(static_cast<uint32_t>(len));
        std::memcpy(chunk.ptrw() + core::NETWORK_CHUNK_HEADER_BYTES, p_packet.ptr() + start, static_cast<size_t>(len));
        out.push_back(chunk);
    }
    return out;
}

godot::PackedByteArray NetworkTransportBridge::feed_mtu_chunk(const godot::PackedByteArray &p_chunk) {
    godot::PackedByteArray empty;
    if (p_chunk.size() < static_cast<int64_t>(core::NETWORK_CHUNK_HEADER_BYTES)) {
        return empty;
    }
    core::BinaryPodReader r(std::span<const uint8_t>(p_chunk.ptr(), core::NETWORK_CHUNK_HEADER_BYTES));
    uint32_t magic = 0u, group_id = 0u, payload_len = 0u;
    uint16_t chunk_idx = 0u, chunk_count = 0u;
    if (!r.read_scalar<uint32_t>(magic) ||
        !r.read_scalar<uint32_t>(group_id) ||
        !r.read_scalar<uint16_t>(chunk_idx) ||
        !r.read_scalar<uint16_t>(chunk_count) ||
        !r.read_scalar<uint32_t>(payload_len)) {
        return empty;
    }
    if (magic != CHUNK_MAGIC || chunk_count == 0u || chunk_idx >= chunk_count ||
        static_cast<int64_t>(core::NETWORK_CHUNK_HEADER_BYTES + payload_len) > p_chunk.size()) {
        return empty;
    }

    ChunkAssembly &asm_entry = pending_chunks_[group_id];
    if (asm_entry.chunk_count != chunk_count) {
        asm_entry.chunk_count    = chunk_count;
        asm_entry.received_count = 0u;
        asm_entry.chunks.assign(chunk_count, {});
        asm_entry.received_flags.assign(chunk_count, 0u);
    }
    if (asm_entry.received_flags[chunk_idx] == 0u) {
        asm_entry.received_flags[chunk_idx] = 1u;
        asm_entry.chunks[chunk_idx].assign(
            p_chunk.ptr() + core::NETWORK_CHUNK_HEADER_BYTES,
            p_chunk.ptr() + core::NETWORK_CHUNK_HEADER_BYTES + payload_len
        );
        ++asm_entry.received_count;
    }
    if (asm_entry.received_count < asm_entry.chunk_count) {
        return empty;
    }

    size_t total_len = 0u;
    for (const auto &c : asm_entry.chunks) {
        total_len += c.size();
    }
    godot::PackedByteArray result;
    result.resize(static_cast<int64_t>(total_len));
    size_t cursor = 0u;
    for (const auto &c : asm_entry.chunks) {
        if (!c.empty()) {
            std::memcpy(result.ptrw() + cursor, c.data(), c.size());
            cursor += c.size();
        }
    }
    pending_chunks_.erase(group_id);
    return result;
}

void NetworkTransportBridge::clear_pending_chunks() {
    pending_chunks_.clear();
}

} // namespace ideam::godot_ext

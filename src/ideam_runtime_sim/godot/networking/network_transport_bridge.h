#pragma once

/**
 * @file network_transport_bridge.h
 * @brief Universal Godot networking transport adapter supporting `SceneMultiplayer`,
 *        `MultiplayerAPI`, `MultiplayerPeer`/`PacketPeer`, `StreamPeer`, and MTU chunking.
 */

#include "export.h"
#include "core/networking/networking_common.h"

#include <godot_cpp/classes/multiplayer_api.hpp>
#include <godot_cpp/classes/packet_peer.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/stream_peer.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Unified transport adapter bridging DOD wire packets with every Godot networking API.
 */
class IDEAM_RUNTIME_SIM_API NetworkTransportBridge : public godot::RefCounted {
    GDCLASS(NetworkTransportBridge, godot::RefCounted)

public:
    enum TransferHintConst : int64_t {
        TRANSFER_UNRELIABLE         = static_cast<int64_t>(core::NetworkTransferHint::TRANSFER_UNRELIABLE),
        TRANSFER_UNRELIABLE_ORDERED = static_cast<int64_t>(core::NetworkTransferHint::TRANSFER_UNRELIABLE_ORDERED),
        TRANSFER_RELIABLE           = static_cast<int64_t>(core::NetworkTransferHint::TRANSFER_RELIABLE)
    };

private:
    struct ChunkAssembly {
        uint16_t chunk_count = 0u;
        uint16_t received_count = 0u;
        std::vector<std::vector<uint8_t>> chunks;
        std::vector<uint8_t> received_flags;
    };

    std::vector<uint8_t> stream_rx_accum_;
    std::unordered_map<uint32_t, ChunkAssembly> pending_chunks_;
    uint32_t next_chunk_group_id_ = 1u;

protected:
    static void _bind_methods();

public:
    NetworkTransportBridge() = default;
    ~NetworkTransportBridge() override = default;

    // --- SceneMultiplayer / MultiplayerAPI ---
    bool send_via_multiplayer(
        const godot::Ref<godot::MultiplayerAPI> &p_api,
        int32_t p_peer_id,
        const godot::PackedByteArray &p_packet,
        int p_transfer_mode = TRANSFER_UNRELIABLE_ORDERED,
        int32_t p_channel = 0
    ) const;

    int broadcast_via_multiplayer(
        const godot::Ref<godot::MultiplayerAPI> &p_api,
        const godot::PackedByteArray &p_packet,
        int p_transfer_mode = TRANSFER_UNRELIABLE_ORDERED,
        int32_t p_channel = 0
    ) const;

    // --- PacketPeer / MultiplayerPeer ---
    bool send_via_packet_peer(
        const godot::Ref<godot::PacketPeer> &p_peer,
        const godot::PackedByteArray &p_packet
    ) const;

    [[nodiscard]] godot::TypedArray<godot::PackedByteArray> poll_packet_peer(
        const godot::Ref<godot::PacketPeer> &p_peer,
        int32_t p_max_packets = 64
    ) const;

    // --- StreamPeer (TCP / TLS / StreamPeerBuffer) Length-Prefixed Framing ---
    bool send_framed_stream(
        const godot::Ref<godot::StreamPeer> &p_stream,
        const godot::PackedByteArray &p_packet
    ) const;

    [[nodiscard]] godot::TypedArray<godot::PackedByteArray> poll_framed_stream(
        const godot::Ref<godot::StreamPeer> &p_stream,
        int32_t p_max_packets = 64
    );
    void reset_stream_buffer();

    // --- Packet Inspection & MTU Chunking / Reassembly ---
    [[nodiscard]] godot::Dictionary inspect_packet_header(const godot::PackedByteArray &p_packet) const;
    [[nodiscard]] bool validate_packet_crc(const godot::PackedByteArray &p_packet) const;

    [[nodiscard]] godot::TypedArray<godot::PackedByteArray> split_into_mtu_chunks(
        const godot::PackedByteArray &p_packet,
        int32_t p_max_mtu_bytes = 1200
    );
    [[nodiscard]] godot::PackedByteArray feed_mtu_chunk(const godot::PackedByteArray &p_chunk);
    void clear_pending_chunks();
};

} // namespace ideam::godot_ext

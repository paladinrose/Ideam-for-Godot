#pragma once

/**
 * @file communications_dod_common.h
 * @brief Foundational pure C++26 DOD buffer slots, stage flags, capacities, and table-driven
 *        manifest specifications for `IdeamCommunications`.
 *
 * Implements the 4-Wave Shannon-Weaver & Sacks-Schegloff-Jefferson DOD pipeline:
 *   - Wave 1 (`COMM_STAGE_WAVE_1_DISCOURSE_TURN_ALLOCATION`): `COM1` `DiscourseTurnAllocationMetadataLogic`
 *   - Wave 2 (`COMM_STAGE_WAVE_2_CHANNEL_SNR_AUDIBILITY_QUERY`): `COM2` `ChannelSNRAudibilityQueryLogic`
 *   - Wave 3 (`COMM_STAGE_WAVE_3_NOISY_MEDIUM_PHONEME_DEGRADE`): `COM3` `NoisyMediumPhonemeDegradeTransformLogic`
 *   - Wave 4 (`COMM_STAGE_WAVE_4_RECEIVER_DECODE_AND_MIND_HANDOFF`): `COM4` `ReceiverEpistemicHandoffTransformLogic`
 */

#include "core/communications/noisy_channel_transceiver.h"
#include "core/graphs/ideam_graph_dod.h"
#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/tasks/query_logic/query_logic_traits.h"
#include "core/tasks/registration/ideam_task_registry.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ideam::core {

// ============================================================================
// 1. Pipeline Stage Bitflags & Execution Configuration
// ============================================================================

/** @brief Composable bitmask flags representing the 4 waves in `CommunicationsDOD`. */
enum CommunicationsPipelineStageFlags : uint32_t {
    COMM_STAGE_NONE                                    = 0u,
    COMM_STAGE_WAVE_1_DISCOURSE_TURN_ALLOCATION        = 1u << 0, ///< COM1: Sacks-Schegloff-Jefferson turn allocation
    COMM_STAGE_WAVE_2_CHANNEL_SNR_AUDIBILITY_QUERY     = 1u << 1, ///< COM2: Transmitter + Medium + Receiver SNR & audibility cull
    COMM_STAGE_WAVE_3_NOISY_MEDIUM_PHONEME_DEGRADE     = 1u << 2, ///< COM3: Tiered Place/Manner/Voicing articulatory bit-flipping
    COMM_STAGE_WAVE_4_RECEIVER_DECODE_AND_MIND_HANDOFF = 1u << 3, ///< COM4: Phonetic DTW decode & EpistemicHandoffPOD

    COMM_STAGE_DEFAULT_PIPELINE_MASK =
        COMM_STAGE_WAVE_1_DISCOURSE_TURN_ALLOCATION |
        COMM_STAGE_WAVE_2_CHANNEL_SNR_AUDIBILITY_QUERY |
        COMM_STAGE_WAVE_3_NOISY_MEDIUM_PHONEME_DEGRADE |
        COMM_STAGE_WAVE_4_RECEIVER_DECODE_AND_MIND_HANDOFF,

    COMM_STAGE_ALL_MASK = COMM_STAGE_DEFAULT_PIPELINE_MASK
};

/** @brief Optional overrides when instantiating a Communications task node in `TaskGraphDOD`. */
struct CommunicationsNodeExecutionConfig {
    MemoryView view            = MemoryView::SingleElementView;
    MemoryStrategy strategy    = MemoryStrategy::FlatStrategy;
    MemoryTypes element_type   = MemoryTypes::INT32;
    QueryOp query_op           = QueryOp::CULL;
    int32_t execution_priority = 0;
    bool use_registry_factory  = false;
    std::span<const GrantPartPOD> custom_requirements{};
};

/** @brief Topological handle returned for each injected wave stage in `TaskGraphDOD`. */
struct CommunicationsStageAnchor {
    CommunicationsPipelineStageFlags stage = COMM_STAGE_NONE;
    NodeID entry_node                      = INVALID_ID;
    NodeID exit_node                       = INVALID_ID;
    std::vector<NodeID> nodes;

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return entry_node != INVALID_ID && exit_node != INVALID_ID;
    }
};

/** @brief Describes the set of `CommunicationsStageAnchor`s injected into a `TaskGraphDOD`. */
struct CommunicationsPipelineTopology {
    NodeID first_node = INVALID_ID;
    NodeID last_node  = INVALID_ID;
    std::vector<CommunicationsStageAnchor> stages;

    [[nodiscard]] const CommunicationsStageAnchor *get_stage_anchor(CommunicationsPipelineStageFlags p_stage) const noexcept {
        for (const auto &anchor : stages) {
            if (anchor.stage == p_stage) {
                return &anchor;
            }
        }
        return nullptr;
    }

    [[nodiscard]] bool has_stage(CommunicationsPipelineStageFlags p_stage) const noexcept {
        const CommunicationsStageAnchor *anchor = get_stage_anchor(p_stage);
        return anchor != nullptr && anchor->is_valid();
    }
};

// ============================================================================
// 2. Buffer Capacities & Table-Driven Buffer Slot Manifest
// ============================================================================

enum class CommunicationsCapacityKind : uint8_t {
    MAX_SIGNAL_PACKETS = 0,
    MAX_PHONEME_STREAM_LEN,
    MAX_TRANSMITTERS,
    MAX_MEDIUMS,
    MAX_RECEIVERS,
    MAX_DISCOURSE_PARTICIPANTS,
    MAX_DISCOURSE_TURNS,
    COUNT
};

enum class CommunicationsTableGroup : uint8_t {
    SIGNAL_AND_PHONEME_STREAM = 0,
    TRANSCEIVER_AND_MEDIUM_STATE,
    DISCOURSE_TURN_STATE,
    EPISTEMIC_MIND_HANDOFF,
    COUNT
};

/** @brief Configurable arena capacity presets for `CommunicationsDOD`. */
struct CommunicationsBufferCapacities {
    int64_t max_signal_packets         = 512;
    int64_t max_phoneme_stream_len     = 16384;
    int64_t max_transmitters           = 256;
    int64_t max_mediums                = 64;
    int64_t max_receivers              = 256;
    int64_t max_discourse_participants = 256;
    int64_t max_discourse_turns        = 128;

    [[nodiscard]] constexpr int64_t resolve(CommunicationsCapacityKind p_kind) const noexcept {
        switch (p_kind) {
            case CommunicationsCapacityKind::MAX_SIGNAL_PACKETS:         return max_signal_packets;
            case CommunicationsCapacityKind::MAX_PHONEME_STREAM_LEN:     return max_phoneme_stream_len;
            case CommunicationsCapacityKind::MAX_TRANSMITTERS:           return max_transmitters;
            case CommunicationsCapacityKind::MAX_MEDIUMS:                return max_mediums;
            case CommunicationsCapacityKind::MAX_RECEIVERS:              return max_receivers;
            case CommunicationsCapacityKind::MAX_DISCOURSE_PARTICIPANTS: return max_discourse_participants;
            case CommunicationsCapacityKind::MAX_DISCOURSE_TURNS:        return max_discourse_turns;
            default:                                                     return 256;
        }
    }
};

/**
 * @brief Typed DOD buffer slots for the 15-slot `IdeamCommunications` arena.
 */
enum class CommunicationsBufferSlot : uint8_t {
    COMM_SIGNAL_PACKET_POD         = 0,  ///< `SignalPacketPOD` (64B)
    COMM_PHONEME_CSR_OFFSETS       = 1,  ///< `uint32_t` CSR word/packet phoneme offsets
    COMM_PHONEME_FEATURE_STREAM    = 2,  ///< `uint16_t` 16-bit PanPhon articulatory masks (in-flight / degraded)
    COMM_DECODED_SEMEME_STREAM     = 3,  ///< `uint32_t` decoded `SememeID` stream
    COMM_TRANSMITTER_STATE_POD     = 4,  ///< `TransmitterStatePOD` (32B)
    COMM_TRANSMISSION_MEDIUM_POD   = 5,  ///< `TransmissionMediumPOD` (32B)
    COMM_RECEIVER_STATE_POD        = 6,  ///< `ReceiverStatePOD` (32B)
    COMM_DISCOURSE_PARTICIPANT_POD = 7,  ///< `DiscourseParticipantPOD` (32B)
    COMM_DISCOURSE_TURN_STATE_POD  = 8,  ///< `DiscourseTurnStatePOD` (32B)
    COMM_PROSODY_SAMPLE_POD        = 9,  ///< `ProsodySamplePOD` (16B)
    COMM_EFFECTIVE_SNR_DB          = 10, ///< `float` SOA effective SNR (dB) per packet
    COMM_NOISE_TIER_MASK           = 11, ///< `uint32_t` SOA `NoiseVulnerabilityTier` per packet
    COMM_EPISTEMIC_HANDOFF_POD     = 12, ///< `EpistemicHandoffPOD` (32B) for `IdeamMinds`
    COMM_LEXEME_POD_TABLE          = 13, ///< `LexemePOD` (32B) reference lexicon table
    COMM_LEXEME_PHONEME_CSR_MASKS  = 14, ///< `uint16_t` reference lexicon CSR phoneme masks
    COUNT                          = 15,

    // Legacy scaffold aliases
    PRIMARY_DESCRIPTOR_POD = COMM_SIGNAL_PACKET_POD,
    SECONDARY_SLICE_CSR    = COMM_PHONEME_CSR_OFFSETS,
    FEATURE_BITMASK_STREAM = COMM_PHONEME_FEATURE_STREAM,
    DECODED_SEMEME_STREAM  = COMM_DECODED_SEMEME_STREAM
};

inline constexpr size_t COMMUNICATIONS_BUFFER_SLOT_COUNT = static_cast<size_t>(CommunicationsBufferSlot::COUNT);

/** @brief Compile-time specification entry for a `CommunicationsBufferSlot`. */
struct CommunicationsBufferSpec {
    CommunicationsBufferSlot   slot;
    std::string_view           canonical_name;
    std::string_view           buffer_name;
    std::string_view           group_name;
    DataType                   data_type;
    size_t                     element_bytes;
    CommunicationsCapacityKind capacity_kind;
    CommunicationsTableGroup   table_group;

    [[nodiscard]] constexpr bool matches_name(std::string_view p_query) const noexcept {
        if (p_query.empty()) return false;
        return canonical_name == p_query || buffer_name == p_query;
    }
};

inline constexpr std::array<CommunicationsBufferSpec, COMMUNICATIONS_BUFFER_SLOT_COUNT>
COMMUNICATIONS_BUFFER_SPECS = {{
    { CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD,         "signal_packet_buffer_id",            "Comm_SignalPacketPOD",        "Comm_SignalStream",     DataType::BYTE,    sizeof(SignalPacketPOD),         CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::SIGNAL_AND_PHONEME_STREAM },
    { CommunicationsBufferSlot::COMM_PHONEME_CSR_OFFSETS,       "phoneme_csr_offsets_buffer_id",      "Comm_PhonemeCSROffsets",      "Comm_SignalStream",     DataType::INT32,   sizeof(uint32_t),                CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::SIGNAL_AND_PHONEME_STREAM },
    { CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM,    "phoneme_feature_stream_id",          "Comm_PhonemeFeatureStream",   "Comm_SignalStream",     DataType::BYTE,    sizeof(uint16_t),                CommunicationsCapacityKind::MAX_PHONEME_STREAM_LEN,     CommunicationsTableGroup::SIGNAL_AND_PHONEME_STREAM },
    { CommunicationsBufferSlot::COMM_DECODED_SEMEME_STREAM,     "decoded_sememe_stream_buffer_id",    "Comm_DecodedSememeStream",    "Comm_SignalStream",     DataType::INT32,   sizeof(uint32_t),                CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::SIGNAL_AND_PHONEME_STREAM },
    { CommunicationsBufferSlot::COMM_TRANSMITTER_STATE_POD,     "transmitter_state_buffer_id",        "Comm_TransmitterStatePOD",    "Comm_TransceiverState", DataType::BYTE,    sizeof(TransmitterStatePOD),     CommunicationsCapacityKind::MAX_TRANSMITTERS,           CommunicationsTableGroup::TRANSCEIVER_AND_MEDIUM_STATE },
    { CommunicationsBufferSlot::COMM_TRANSMISSION_MEDIUM_POD,   "transmission_medium_buffer_id",      "Comm_TransmissionMediumPOD",  "Comm_TransceiverState", DataType::BYTE,    sizeof(TransmissionMediumPOD),   CommunicationsCapacityKind::MAX_MEDIUMS,                CommunicationsTableGroup::TRANSCEIVER_AND_MEDIUM_STATE },
    { CommunicationsBufferSlot::COMM_RECEIVER_STATE_POD,        "receiver_state_buffer_id",           "Comm_ReceiverStatePOD",       "Comm_TransceiverState", DataType::BYTE,    sizeof(ReceiverStatePOD),        CommunicationsCapacityKind::MAX_RECEIVERS,              CommunicationsTableGroup::TRANSCEIVER_AND_MEDIUM_STATE },
    { CommunicationsBufferSlot::COMM_DISCOURSE_PARTICIPANT_POD, "discourse_participant_buffer_id",    "Comm_DiscourseParticipantPOD","Comm_DiscourseState",   DataType::BYTE,    sizeof(DiscourseParticipantPOD), CommunicationsCapacityKind::MAX_DISCOURSE_PARTICIPANTS, CommunicationsTableGroup::DISCOURSE_TURN_STATE },
    { CommunicationsBufferSlot::COMM_DISCOURSE_TURN_STATE_POD,  "discourse_turn_state_buffer_id",     "Comm_DiscourseTurnStatePOD",  "Comm_DiscourseState",   DataType::BYTE,    sizeof(DiscourseTurnStatePOD),   CommunicationsCapacityKind::MAX_DISCOURSE_TURNS,        CommunicationsTableGroup::DISCOURSE_TURN_STATE },
    { CommunicationsBufferSlot::COMM_PROSODY_SAMPLE_POD,        "prosody_sample_buffer_id",           "Comm_ProsodySamplePOD",       "Comm_SignalStream",     DataType::BYTE,    sizeof(ProsodySamplePOD),        CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::SIGNAL_AND_PHONEME_STREAM },
    { CommunicationsBufferSlot::COMM_EFFECTIVE_SNR_DB,          "effective_snr_out_buffer_id",        "Comm_EffectiveSNR_dB",        "Comm_TransceiverState", DataType::FLOAT32, sizeof(float),                   CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::TRANSCEIVER_AND_MEDIUM_STATE },
    { CommunicationsBufferSlot::COMM_NOISE_TIER_MASK,           "noise_tier_out_buffer_id",           "Comm_NoiseTierMask",          "Comm_TransceiverState", DataType::INT32,   sizeof(uint32_t),                CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::TRANSCEIVER_AND_MEDIUM_STATE },
    { CommunicationsBufferSlot::COMM_EPISTEMIC_HANDOFF_POD,     "epistemic_handoff_buffer_id",        "Comm_EpistemicHandoffPOD",    "Comm_EpistemicHandoff", DataType::BYTE,    sizeof(EpistemicHandoffPOD),     CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::EPISTEMIC_MIND_HANDOFF },
    { CommunicationsBufferSlot::COMM_LEXEME_POD_TABLE,          "lexeme_pod_buffer_id",               "Comm_LexemePODTable",         "Comm_EpistemicHandoff", DataType::BYTE,    sizeof(LexemePOD),               CommunicationsCapacityKind::MAX_SIGNAL_PACKETS,         CommunicationsTableGroup::EPISTEMIC_MIND_HANDOFF },
    { CommunicationsBufferSlot::COMM_LEXEME_PHONEME_CSR_MASKS,  "lexeme_phoneme_csr_masks_buffer_id", "Comm_LexemePhonemeCSRMasks",  "Comm_EpistemicHandoff", DataType::BYTE,    sizeof(uint16_t),                CommunicationsCapacityKind::MAX_PHONEME_STREAM_LEN,     CommunicationsTableGroup::EPISTEMIC_MIND_HANDOFF }
}};

[[nodiscard]] consteval bool validate_communications_buffer_specs() noexcept {
    for (size_t i = 0; i < COMMUNICATIONS_BUFFER_SPECS.size(); ++i) {
        if (static_cast<size_t>(COMMUNICATIONS_BUFFER_SPECS[i].slot) != i) return false;
        if (COMMUNICATIONS_BUFFER_SPECS[i].canonical_name.empty()) return false;
        if (COMMUNICATIONS_BUFFER_SPECS[i].element_bytes == 0) return false;
    }
    return true;
}
static_assert(validate_communications_buffer_specs(), "COMMUNICATIONS_BUFFER_SPECS must align 1:1 with CommunicationsBufferSlot!");

/** @brief Fixed-size manifest mapping `CommunicationsBufferSlot` to runtime `MemoryManagerDOD` buffer IDs. */
struct CommunicationsBufferManifest {
    std::array<uint32_t, COMMUNICATIONS_BUFFER_SLOT_COUNT> buffer_ids = []() consteval {
        std::array<uint32_t, COMMUNICATIONS_BUFFER_SLOT_COUNT> arr{};
        arr.fill(INVALID_ID);
        return arr;
    }();

    [[nodiscard]] constexpr uint32_t &operator[](CommunicationsBufferSlot p_slot) noexcept {
        return buffer_ids[static_cast<size_t>(p_slot)];
    }

    [[nodiscard]] constexpr const uint32_t &operator[](CommunicationsBufferSlot p_slot) const noexcept {
        return buffer_ids[static_cast<size_t>(p_slot)];
    }

    [[nodiscard]] constexpr uint32_t get(CommunicationsBufferSlot p_slot) const noexcept {
        const size_t idx = static_cast<size_t>(p_slot);
        return (idx < COMMUNICATIONS_BUFFER_SLOT_COUNT) ? buffer_ids[idx] : INVALID_ID;
    }

    constexpr void set(CommunicationsBufferSlot p_slot, uint32_t p_buffer_id) noexcept {
        const size_t idx = static_cast<size_t>(p_slot);
        if (idx < COMMUNICATIONS_BUFFER_SLOT_COUNT) {
            buffer_ids[idx] = p_buffer_id;
        }
    }

    [[nodiscard]] constexpr bool has(CommunicationsBufferSlot p_slot) const noexcept {
        return get(p_slot) != INVALID_ID;
    }

    constexpr void reset() noexcept {
        buffer_ids.fill(INVALID_ID);
    }

    [[nodiscard]] constexpr uint32_t get_by_name(std::string_view p_name) const noexcept {
        for (size_t i = 0; i < COMMUNICATIONS_BUFFER_SLOT_COUNT; ++i) {
            if (COMMUNICATIONS_BUFFER_SPECS[i].matches_name(p_name)) {
                return buffer_ids[i];
            }
        }
        return INVALID_ID;
    }

    [[nodiscard]] constexpr bool is_initialized() const noexcept {
        return has(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD) &&
               has(CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM) &&
               has(CommunicationsBufferSlot::COMM_EPISTEMIC_HANDOFF_POD);
    }
};

} // namespace ideam::core

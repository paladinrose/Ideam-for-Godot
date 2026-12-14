#include "godot/communications/communications_dod.h"

#include "core/tasks/metadata_task.h"
#include "core/tasks/query_task.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "core/tasks/transform_task.h"

#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

namespace ideam::core {

namespace {

template <typename T_Elem>
bool copy_span_to_buffer(MemoryManagerDOD *p_mem, uint32_t p_buf_id, std::span<const T_Elem> p_src) {
    if (!p_mem || p_buf_id == INVALID_ID) return false;
    MemoryBufferPOD *buf = p_mem->get_buffer(p_buf_id);
    if (!buf || !buf->master_block_ptr) return false;
    const size_t max_elems = static_cast<size_t>(std::max<int64_t>(0, buf->max_elements));
    const size_t count     = std::min<size_t>(p_src.size(), max_elems);
    if (count > 0) {
        std::memcpy(buf->master_block_ptr + buf->memory_offset, p_src.data(), count * sizeof(T_Elem));
    }
    buf->current_count = static_cast<int64_t>(count);
    return true;
}

template <typename T_Elem>
void read_buffer_to_vector(const MemoryManagerDOD *p_mem, uint32_t p_buf_id, std::vector<T_Elem> &r_out) {
    r_out.clear();
    if (!p_mem || p_buf_id == INVALID_ID) return;
    const MemoryBufferPOD *buf = const_cast<MemoryManagerDOD *>(p_mem)->get_buffer(p_buf_id);
    if (!buf || !buf->master_block_ptr || buf->current_count <= 0) return;
    const size_t count = static_cast<size_t>(std::min<int64_t>(buf->current_count, buf->max_elements));
    r_out.resize(count);
    std::memcpy(r_out.data(), buf->master_block_ptr + buf->memory_offset, count * sizeof(T_Elem));
}

struct CommSlotAccessSpec {
    CommunicationsBufferSlot slot = CommunicationsBufferSlot::COUNT;
    BufferAccessMode access       = BufferAccessMode::READ;
};

template <typename T_Logic>
struct CommTaskDescriptor;

#define DEFINE_COMM_TASK_DESCRIPTOR(LogicStruct, EnumVal, S0, A0, S1, A1, S2, A2, S3, A3) \
    template <typename T>                                                                 \
    struct CommTaskDescriptor<LogicStruct<T>> {                                           \
        static constexpr auto logic_id = EnumVal;                                         \
        static constexpr std::array<CommSlotAccessSpec, 4> default_grants = {{            \
            {CommunicationsBufferSlot::S0, BufferAccessMode::A0},                          \
            {CommunicationsBufferSlot::S1, BufferAccessMode::A1},                          \
            {CommunicationsBufferSlot::S2, BufferAccessMode::A2},                          \
            {CommunicationsBufferSlot::S3, BufferAccessMode::A3}                           \
        }};                                                                               \
    }

DEFINE_COMM_TASK_DESCRIPTOR(DiscourseTurnAllocationMetadataLogic, CommunicationsMetadataLogicID::DiscourseTurnAllocation,
    COMM_DISCOURSE_TURN_STATE_POD, READ_WRITE, COMM_DISCOURSE_PARTICIPANT_POD, READ_WRITE, COMM_SIGNAL_PACKET_POD, READ_WRITE, COMM_PROSODY_SAMPLE_POD, READ);
DEFINE_COMM_TASK_DESCRIPTOR(ChannelSNRAudibilityQueryLogic, CommunicationsQueryLogicID::ChannelSNRAudibility,
    COMM_SIGNAL_PACKET_POD, READ_WRITE, COMM_TRANSMITTER_STATE_POD, READ, COMM_TRANSMISSION_MEDIUM_POD, READ, COMM_RECEIVER_STATE_POD, READ);
DEFINE_COMM_TASK_DESCRIPTOR(NoisyMediumPhonemeDegradeTransformLogic, CommunicationsTransformLogicID::NoisyMediumPhonemeDegrade,
    COMM_PHONEME_FEATURE_STREAM, READ_WRITE, COMM_SIGNAL_PACKET_POD, READ_WRITE, COMM_TRANSMISSION_MEDIUM_POD, READ, COMM_PROSODY_SAMPLE_POD, READ);
DEFINE_COMM_TASK_DESCRIPTOR(ReceiverEpistemicHandoffTransformLogic, CommunicationsTransformLogicID::ReceiverEpistemicHandoff,
    COMM_EPISTEMIC_HANDOFF_POD, READ_WRITE, COMM_SIGNAL_PACKET_POD, READ_WRITE, COMM_PHONEME_FEATURE_STREAM, READ, COMM_DECODED_SEMEME_STREAM, READ_WRITE);

#undef DEFINE_COMM_TASK_DESCRIPTOR

} // namespace

void CommunicationsDOD::populate_task_buffer_dictionary(godot::Dictionary &r_props, bool p_overwrite_existing) const {
    auto set_key = [&](std::string_view p_key, uint32_t p_val) {
        if (p_key.empty() || p_val == INVALID_ID) return;
        const godot::String key_str(std::string(p_key).c_str());
        if (p_overwrite_existing || !r_props.has(key_str)) {
            r_props[key_str] = static_cast<int64_t>(p_val);
        }
    };
    for (size_t i = 0; i < COMMUNICATIONS_BUFFER_SLOT_COUNT; ++i) {
        const uint32_t buf_id = manifest_.buffer_ids[i];
        set_key(COMMUNICATIONS_BUFFER_SPECS[i].canonical_name, buf_id);
        set_key(COMMUNICATIONS_BUFFER_SPECS[i].buffer_name, buf_id);
    }
}

GrantPartPOD CommunicationsDOD::make_buffer_requirement(uint32_t p_buffer_id, BufferAccessMode p_access) const noexcept {
    if (memory_manager_ && p_buffer_id != INVALID_ID) {
        if (const MemoryBufferPOD *buf = memory_manager_->get_buffer(p_buffer_id)) {
            return make_grant_requirement(
                p_buffer_id,
                p_access,
                buf->element_stride,
                buf->max_elements,
                (buf->layout_type == BufferLayoutType::SPARSE_SET) ? SelectionMode::SPARSE : SelectionMode::RANGE
            );
        }
    }
    return make_grant_requirement(p_buffer_id, p_access, sizeof(uint32_t), 0);
}

void CommunicationsDOD::_bind_default_logic_buffers(void *r_logic_bytes, size_t p_size, const void *p_default_bytes) const noexcept {
    auto *dst       = static_cast<uint32_t *>(r_logic_bytes);
    const auto *src = static_cast<const uint32_t *>(p_default_bytes);
    for (size_t i = 0, n = p_size / sizeof(uint32_t); i < n; ++i) {
        if (dst[i] == INVALID_ID && src[i] != INVALID_ID) {
            dst[i] = src[i];
        }
    }
}

bool CommunicationsDOD::initialize_communications_memory(MemoryManagerDOD *p_mem) {
    if (!p_mem) return false;
    memory_manager_ = p_mem;
    manifest_.reset();

    for (size_t i = 0; i < COMMUNICATIONS_BUFFER_SPECS.size(); ++i) {
        const CommunicationsBufferSpec &spec = COMMUNICATIONS_BUFFER_SPECS[i];
        const int64_t cap = capacities_.resolve(spec.capacity_kind);
        const size_t safe_cap = static_cast<size_t>(std::max<int64_t>(1, cap));
        const size_t total_bytes = safe_cap * static_cast<size_t>(spec.element_bytes);
        const uint32_t buf_id = p_mem->create_buffer(BufferLayoutType::FLAT, total_bytes, 64u);
        if (MemoryBufferPOD *buf = p_mem->get_buffer(buf_id)) {
            buf->max_elements   = static_cast<int64_t>(safe_cap);
            buf->current_count  = 0;
            buf->element_stride = static_cast<uint32_t>(spec.element_bytes);
        }
        manifest_.set(spec.slot, buf_id);
    }
    return manifest_.has(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD);
}

bool CommunicationsDOD::stage_transmitters(std::span<const TransmitterStatePOD> p_transmitters) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_TRANSMITTER_STATE_POD), p_transmitters);
}

bool CommunicationsDOD::stage_mediums(std::span<const TransmissionMediumPOD> p_mediums) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_TRANSMISSION_MEDIUM_POD), p_mediums);
}

bool CommunicationsDOD::stage_receivers(std::span<const ReceiverStatePOD> p_receivers) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_RECEIVER_STATE_POD), p_receivers);
}

bool CommunicationsDOD::stage_signal_packets(std::span<const SignalPacketPOD> p_packets) {
    const bool ok = copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD), p_packets);
    if (ok && memory_manager_) {
        if (MemoryBufferPOD *ho_buf = memory_manager_->get_buffer(get_buffer_id(CommunicationsBufferSlot::COMM_EPISTEMIC_HANDOFF_POD))) {
            ho_buf->current_count = static_cast<int64_t>(p_packets.size());
        }
        if (MemoryBufferPOD *snr_buf = memory_manager_->get_buffer(get_buffer_id(CommunicationsBufferSlot::COMM_EFFECTIVE_SNR_DB))) {
            snr_buf->current_count = static_cast<int64_t>(p_packets.size());
        }
        if (MemoryBufferPOD *tier_buf = memory_manager_->get_buffer(get_buffer_id(CommunicationsBufferSlot::COMM_NOISE_TIER_MASK))) {
            tier_buf->current_count = static_cast<int64_t>(p_packets.size());
        }
    }
    return ok;
}

bool CommunicationsDOD::stage_phoneme_stream(std::span<const uint16_t> p_phoneme_masks) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM), p_phoneme_masks);
}

bool CommunicationsDOD::stage_discourse_participants(std::span<const DiscourseParticipantPOD> p_participants) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_DISCOURSE_PARTICIPANT_POD), p_participants);
}

bool CommunicationsDOD::stage_discourse_turns(std::span<const DiscourseTurnStatePOD> p_turns) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_DISCOURSE_TURN_STATE_POD), p_turns);
}

bool CommunicationsDOD::stage_prosody_samples(std::span<const ProsodySamplePOD> p_samples) {
    return copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_PROSODY_SAMPLE_POD), p_samples);
}

bool CommunicationsDOD::stage_lexicon_reference_tables(const SemanticLexiconCore &p_lexicon) {
    const auto &lexemes = p_lexicon.lexemes();
    const auto &masks   = p_lexicon.lexeme_phoneme_feature_csr();
    const bool ok1 = copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_LEXEME_POD_TABLE), std::span<const LexemePOD>(lexemes));
    const bool ok2 = copy_span_to_buffer(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_LEXEME_PHONEME_CSR_MASKS), std::span<const uint16_t>(masks));
    return ok1 && ok2;
}

bool CommunicationsDOD::execute_full_pipeline_direct(uint32_t p_stage_mask) {
    if (!memory_manager_) return false;

    TaskContextPOD ctx{};
    ctx.manager = memory_manager_;
    SingleElementView<uint32_t, FlatStrategy> dummy_view{};

    // Wave 1: COM1 DiscourseTurnAllocationMetadataLogic
    if ((p_stage_mask & COMM_STAGE_WAVE_1_DISCOURSE_TURN_ALLOCATION) != 0u) {
        DiscourseTurnAllocationMetadataLogic<> com1{};
        com1.target_buffer_id                = get_buffer_id(CommunicationsBufferSlot::COMM_DISCOURSE_TURN_STATE_POD);
        com1.discourse_turn_state_buffer_id  = get_buffer_id(CommunicationsBufferSlot::COMM_DISCOURSE_TURN_STATE_POD);
        com1.discourse_participant_buffer_id = get_buffer_id(CommunicationsBufferSlot::COMM_DISCOURSE_PARTICIPANT_POD);
        com1.signal_packet_buffer_id         = get_buffer_id(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD);
        com1.execute_metadata<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
    }

    // Wave 2: COM2 ChannelSNRAudibilityQueryLogic
    if ((p_stage_mask & COMM_STAGE_WAVE_2_CHANNEL_SNR_AUDIBILITY_QUERY) != 0u) {
        ChannelSNRAudibilityQueryLogic<> com2{};
        com2.target_buffer_id              = get_buffer_id(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD);
        com2.transmitter_state_buffer_id   = get_buffer_id(CommunicationsBufferSlot::COMM_TRANSMITTER_STATE_POD);
        com2.transmission_medium_buffer_id = get_buffer_id(CommunicationsBufferSlot::COMM_TRANSMISSION_MEDIUM_POD);
        com2.receiver_state_buffer_id      = get_buffer_id(CommunicationsBufferSlot::COMM_RECEIVER_STATE_POD);
        com2.effective_snr_out_buffer_id   = get_buffer_id(CommunicationsBufferSlot::COMM_EFFECTIVE_SNR_DB);
        com2.noise_tier_out_buffer_id      = get_buffer_id(CommunicationsBufferSlot::COMM_NOISE_TIER_MASK);
        com2.min_audible_snr_db            = min_audible_snr_db_;
        com2.execute_query<QueryOp::CULL, SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
    }

    // Wave 3: COM3 NoisyMediumPhonemeDegradeTransformLogic
    if ((p_stage_mask & COMM_STAGE_WAVE_3_NOISY_MEDIUM_PHONEME_DEGRADE) != 0u) {
        NoisyMediumPhonemeDegradeTransformLogic<> com3{};
        com3.target_buffer_id              = get_buffer_id(CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM);
        com3.signal_packet_buffer_id       = get_buffer_id(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD);
        com3.phoneme_feature_stream_id     = get_buffer_id(CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM);
        com3.transmission_medium_buffer_id = get_buffer_id(CommunicationsBufferSlot::COMM_TRANSMISSION_MEDIUM_POD);
        com3.prosody_sample_buffer_id      = get_buffer_id(CommunicationsBufferSlot::COMM_PROSODY_SAMPLE_POD);
        com3.random_seed                   = random_seed_;
        com3.execute_transform<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
    }

    // Wave 4: COM4 ReceiverEpistemicHandoffTransformLogic
    if ((p_stage_mask & COMM_STAGE_WAVE_4_RECEIVER_DECODE_AND_MIND_HANDOFF) != 0u) {
        ReceiverEpistemicHandoffTransformLogic<> com4{};
        com4.target_buffer_id                   = get_buffer_id(CommunicationsBufferSlot::COMM_EPISTEMIC_HANDOFF_POD);
        com4.signal_packet_buffer_id            = get_buffer_id(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD);
        com4.phoneme_feature_stream_id          = get_buffer_id(CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM);
        com4.receiver_state_buffer_id           = get_buffer_id(CommunicationsBufferSlot::COMM_RECEIVER_STATE_POD);
        com4.lexeme_pod_buffer_id               = get_buffer_id(CommunicationsBufferSlot::COMM_LEXEME_POD_TABLE);
        com4.lexeme_phoneme_csr_masks_buffer_id = get_buffer_id(CommunicationsBufferSlot::COMM_LEXEME_PHONEME_CSR_MASKS);
        com4.decoded_sememe_stream_buffer_id    = get_buffer_id(CommunicationsBufferSlot::COMM_DECODED_SEMEME_STREAM);
        com4.unintelligible_distance_ceiling    = unintelligible_distance_ceiling_;
        com4.expectation_semantic_bias          = expectation_semantic_bias_;
        com4.execute_transform<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
    }

    return true;
}

template <typename T_Logic>
NodeID CommunicationsDOD::add_communications_task_node(
    TaskGraphDOD &r_graph,
    const T_Logic &p_logic_override,
    const CommunicationsNodeExecutionConfig &p_config
) const {
    using Desc = CommTaskDescriptor<T_Logic>;

    godot::Dictionary props;
    populate_task_buffer_dictionary(props, true);

    T_Logic default_logic{};
    default_logic.apply_properties(props);

    T_Logic resolved_logic = p_logic_override;
    _bind_default_logic_buffers(&resolved_logic, sizeof(T_Logic), &default_logic);

    const NodeID node_id = r_graph.add_task_node(IsQueryLogic<T_Logic> ? TaskTypeDOD::QUERY_CULLER : TaskTypeDOD::NATIVE_CPU);
    r_graph.set_node_priority(node_id, p_config.execution_priority);

    std::unique_ptr<INativeTask> task;
    if (p_config.use_registry_factory) {
        if (auto *reg = IdeamTaskRegistry::get_singleton()) {
            const godot::StringName domain(COMMUNICATIONS_TASK_DOMAIN_NAME);
            const uint32_t lid = static_cast<uint32_t>(Desc::logic_id);
            const uint32_t vid = static_cast<uint32_t>(p_config.view);
            const uint32_t sid = static_cast<uint32_t>(p_config.strategy);
            const uint32_t tid = static_cast<uint32_t>(p_config.element_type);
            if constexpr (IsMetadataLogic<T_Logic>) {
                task = reg->create_metadata_task(domain, lid, vid, sid, tid);
            } else if constexpr (IsQueryLogic<T_Logic>) {
                task = reg->create_query_task(domain, static_cast<uint32_t>(p_config.query_op), lid, vid, sid, tid);
            } else {
                task = reg->create_transform_task(domain, lid, vid, sid, tid);
            }
        }
        if (task) {
            props["target_buffer_id"] = static_cast<int64_t>(resolved_logic.get_target_buffer_id());
            task->apply_properties(props);
        }
    }

    if (!task) {
        if constexpr (IsMetadataLogic<T_Logic>) {
            task = std::make_unique<MetadataTask<T_Logic>>(resolved_logic);
        } else if constexpr (IsQueryLogic<T_Logic>) {
            if (p_config.query_op == QueryOp::ADD && T_Logic::supports_addition) {
                task = std::make_unique<QueryTask<T_Logic, QueryOp::ADD>>(resolved_logic);
            } else {
                task = std::make_unique<QueryTask<T_Logic, QueryOp::CULL>>(resolved_logic);
            }
        } else {
            task = std::make_unique<TransformTask<T_Logic>>(resolved_logic);
        }
    }

    r_graph.configure_native_interface(node_id, std::move(task));

    std::vector<GrantPartPOD> reqs;
    if (!p_config.custom_requirements.empty()) {
        reqs.assign(p_config.custom_requirements.begin(), p_config.custom_requirements.end());
    } else {
        reqs.reserve(Desc::default_grants.size());
        for (const CommSlotAccessSpec &spec : Desc::default_grants) {
            const uint32_t buf_id = manifest_.get(spec.slot);
            if (buf_id != INVALID_ID) {
                reqs.push_back(make_buffer_requirement(buf_id, spec.access));
            }
        }
    }

    r_graph.set_node_requirements(node_id, reqs);
    return node_id;
}

#define INSTANTIATE_COMM_TASK_NODE(LogicType) \
    template NodeID CommunicationsDOD::add_communications_task_node<LogicType>( \
        TaskGraphDOD &, const LogicType &, const CommunicationsNodeExecutionConfig &) const

INSTANTIATE_COMM_TASK_NODE(DiscourseTurnAllocationMetadataLogic<>);
INSTANTIATE_COMM_TASK_NODE(ChannelSNRAudibilityQueryLogic<>);
INSTANTIATE_COMM_TASK_NODE(NoisyMediumPhonemeDegradeTransformLogic<>);
INSTANTIATE_COMM_TASK_NODE(ReceiverEpistemicHandoffTransformLogic<>);

#undef INSTANTIATE_COMM_TASK_NODE

CommunicationsPipelineTopology CommunicationsDOD::inject_pipeline_stages(
    TaskGraphDOD &r_graph,
    uint32_t p_stage_mask,
    bool p_auto_connect_stages
) {
    CommunicationsPipelineTopology topo{};
    auto append_stage = [&](CommunicationsPipelineStageFlags p_flag, NodeID p_node) {
        if (p_node == INVALID_ID) return;
        CommunicationsStageAnchor anchor{p_flag, p_node, p_node, {p_node}};
        if (p_auto_connect_stages && !topo.stages.empty()) {
            r_graph.connect_nodes(topo.stages.back().exit_node, 0, anchor.entry_node, 0);
        }
        if (topo.first_node == INVALID_ID) topo.first_node = anchor.entry_node;
        topo.last_node = anchor.exit_node;
        topo.stages.push_back(std::move(anchor));
    };

    if (p_stage_mask & COMM_STAGE_WAVE_1_DISCOURSE_TURN_ALLOCATION) {
        append_stage(COMM_STAGE_WAVE_1_DISCOURSE_TURN_ALLOCATION,
            add_communications_task_node(r_graph, DiscourseTurnAllocationMetadataLogic<>{}, exec_config_));
    }
    if (p_stage_mask & COMM_STAGE_WAVE_2_CHANNEL_SNR_AUDIBILITY_QUERY) {
        ChannelSNRAudibilityQueryLogic<> q{};
        q.min_audible_snr_db = min_audible_snr_db_;
        append_stage(COMM_STAGE_WAVE_2_CHANNEL_SNR_AUDIBILITY_QUERY,
            add_communications_task_node(r_graph, q, exec_config_));
    }
    if (p_stage_mask & COMM_STAGE_WAVE_3_NOISY_MEDIUM_PHONEME_DEGRADE) {
        NoisyMediumPhonemeDegradeTransformLogic<> d{};
        d.random_seed = random_seed_;
        append_stage(COMM_STAGE_WAVE_3_NOISY_MEDIUM_PHONEME_DEGRADE,
            add_communications_task_node(r_graph, d, exec_config_));
    }
    if (p_stage_mask & COMM_STAGE_WAVE_4_RECEIVER_DECODE_AND_MIND_HANDOFF) {
        ReceiverEpistemicHandoffTransformLogic<> h{};
        h.unintelligible_distance_ceiling = unintelligible_distance_ceiling_;
        h.expectation_semantic_bias       = expectation_semantic_bias_;
        append_stage(COMM_STAGE_WAVE_4_RECEIVER_DECODE_AND_MIND_HANDOFF,
            add_communications_task_node(r_graph, h, exec_config_));
    }

    topology_ = topo;
    return topo;
}

void CommunicationsDOD::read_signal_packets(std::vector<SignalPacketPOD> &r_out) const {
    read_buffer_to_vector(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_SIGNAL_PACKET_POD), r_out);
}

void CommunicationsDOD::read_degraded_phoneme_stream(std::vector<uint16_t> &r_out) const {
    read_buffer_to_vector(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_PHONEME_FEATURE_STREAM), r_out);
}

void CommunicationsDOD::read_epistemic_handoffs(std::vector<EpistemicHandoffPOD> &r_out) const {
    read_buffer_to_vector(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_EPISTEMIC_HANDOFF_POD), r_out);
}

void CommunicationsDOD::read_discourse_turns(std::vector<DiscourseTurnStatePOD> &r_out) const {
    read_buffer_to_vector(memory_manager_, get_buffer_id(CommunicationsBufferSlot::COMM_DISCOURSE_TURN_STATE_POD), r_out);
}

} // namespace ideam::core

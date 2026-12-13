#include "godot/world_streaming/world_streaming_dod.h"

#include "core/memory/memory_grant_pod.h"
#include "core/memory/paged_grant_accessor.h"
#include "core/memory/views/ring_view.h"
#include "core/world_streaming/metadata_logic/streaming_cell_hash_partition_metadata_logic.h"
#include "core/world_streaming/metadata_logic/streaming_target_relevance_metadata_logic.h"
#include "core/world_streaming/query_logic/instance_frustum_cull_query_logic.h"
#include "core/world_streaming/query_logic/streaming_request_budget_query_logic.h"
#include "core/world_streaming/transform_logic/hlod_cluster_aggregate_transform_logic.h"
#include "core/world_streaming/transform_logic/instance_batch_pack_transform_logic.h"
#include "core/world_streaming/transform_logic/particle_lod_eval_transform_logic.h"
#include "core/world_streaming/transform_logic/streaming_channel_residency_transform_logic.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace ideam::core {

namespace {

template <typename T_Elem>
bool copy_span_to_flat_buffer(MemoryManagerDOD *p_mem, uint32_t p_buf_id, std::span<const T_Elem> p_src) {
    if (!p_mem || p_buf_id == INVALID_ID) return false;
    MemoryBufferPOD *buf = p_mem->get_buffer(p_buf_id);
    if (!buf || !buf->master_block_ptr) return false;
    const size_t max_elems = static_cast<size_t>(std::max<int64_t>(0, buf->max_elements));
    const size_t count     = std::min<size_t>(p_src.size(), max_elems);
    if (count > 0u) {
        std::memcpy(buf->master_block_ptr + buf->memory_offset, p_src.data(), count * sizeof(T_Elem));
    }
    buf->current_count = static_cast<int64_t>(count);
    return true;
}

template <typename T_Elem>
void read_flat_buffer_to_vector(const MemoryManagerDOD *p_mem, uint32_t p_buf_id, std::vector<T_Elem> &r_out) {
    r_out.clear();
    if (!p_mem || p_buf_id == INVALID_ID) return;
    const MemoryBufferPOD *buf = p_mem->get_buffer(p_buf_id);
    if (!buf || !buf->master_block_ptr || buf->current_count <= 0) return;
    const size_t count = static_cast<size_t>(std::min<int64_t>(buf->current_count, buf->max_elements));
    r_out.resize(count);
    std::memcpy(r_out.data(), buf->master_block_ptr + buf->memory_offset, count * sizeof(T_Elem));
}

} // namespace

WorldStreamingDOD::~WorldStreamingDOD() {
    async_pager_.stop();
    for (const auto &kv : handlers_by_type_) {
        if (kv.second) {
            for (uint32_t ch = 0u; ch < static_cast<uint32_t>(kernel_.channels().size()); ++ch) {
                if (kernel_.channels()[ch].channel_type_hash == kv.first) {
                    kv.second->on_channel_detached(ch);
                }
            }
        }
    }
}

bool WorldStreamingDOD::initialize_dod_buffers(
    MemoryManagerDOD *p_mem,
    const WorldStreamingBufferCapacities &p_caps
) {
    if (!p_mem) return false;
    memory_manager_ = p_mem;
    capacities_     = p_caps;
    manifest_.reset();

    for (size_t i = 0; i < WS_BUFFER_SPECS.size(); ++i) {
        const WorldStreamingBufferSpec &spec = WS_BUFFER_SPECS[i];
        int64_t cap = capacities_.resolve(spec.capacity_kind);
        if (spec.slot == WorldStreamingBufferSlot::GRAPH_ADJ_OFFSETS) {
            cap += 1;
        }
        const size_t safe_cap    = static_cast<size_t>(std::max<int64_t>(1, cap));
        const size_t total_bytes = safe_cap * spec.element_bytes;
        const uint32_t buf_id    = p_mem->create_buffer(spec.layout, total_bytes, 64u);
        if (MemoryBufferPOD *buf = p_mem->get_buffer(buf_id)) {
            buf->max_elements   = static_cast<int64_t>(safe_cap);
            buf->current_count  = 0;
            buf->element_stride = static_cast<uint32_t>(spec.element_bytes);
        }
        manifest_.set(spec.slot, buf_id);
    }

    return manifest_.has(WorldStreamingBufferSlot::CELL_RECORD_POD) &&
           manifest_.has(WorldStreamingBufferSlot::REQUEST_RING) &&
           manifest_.has(WorldStreamingBufferSlot::COMPLETION_RING);
}

bool WorldStreamingDOD::initialize_render_buffers(const WorldStreamingRenderCapacities &p_caps) {
    if (!memory_manager_) return false;
    render_capacities_ = p_caps;
    if (has_render_buffers()) {
        return true;
    }
    render_manifest_.reset();

    for (size_t i = 0u; i < WS_RENDER_BUFFER_SPECS.size(); ++i) {
        const WorldStreamingRenderBufferSpec &spec = WS_RENDER_BUFFER_SPECS[i];
        const size_t safe_cap    = static_cast<size_t>(std::max<int64_t>(1, render_capacities_.resolve(spec.capacity_kind)));
        const size_t total_bytes = safe_cap * spec.element_bytes;
        const uint32_t buf_id    = memory_manager_->create_buffer(spec.layout, total_bytes, 64u);
        if (MemoryBufferPOD *buf = memory_manager_->get_buffer(buf_id)) {
            buf->max_elements   = static_cast<int64_t>(safe_cap);
            buf->current_count  = 0;
            buf->element_stride = static_cast<uint32_t>(spec.element_bytes);
        }
        render_manifest_.set(spec.slot, buf_id);
    }

    return has_render_buffers();
}

bool WorldStreamingDOD::allocate_channel_buffers() {
    if (!memory_manager_) return false;

    const auto channels = kernel_.channels();
    channel_buffer_ids_.assign(channels.size(), INVALID_ID);

    for (uint32_t ch_id = 0u; ch_id < static_cast<uint32_t>(channels.size()); ++ch_id) {
        const StreamingChannelDescPOD &ch = channels[ch_id];
        const auto layout = static_cast<BufferLayoutType>(ch.layout_type);
        const uint32_t elem_stride = std::max<uint32_t>(4u, ch.element_stride);
        uint32_t buf_id = INVALID_ID;

        if (layout == BufferLayoutType::PAGED) {
            const uint32_t raw_page = std::max<uint32_t>(4096u, ch.page_size_bytes);
            const uint32_t page_size = std::bit_ceil(raw_page);
            const uint32_t max_virtual_pages = std::max<uint32_t>(
                1u, static_cast<uint32_t>(std::max<int64_t>(capacities_.max_cells, ch.max_cells_resident))
            );
            const uint32_t pool_pages = std::min<uint32_t>(
                max_virtual_pages, std::max<uint32_t>(1u, ch.max_cells_resident)
            );

            buf_id = memory_manager_->create_buffer(
                BufferLayoutType::PAGED,
                static_cast<size_t>(pool_pages) * page_size,
                64u
            );
            if (buf_id != INVALID_ID) {
                memory_manager_->configure_paged(buf_id, page_size, max_virtual_pages, /*p_commit_all=*/false);
                memory_manager_->configure_paged_pool(buf_id, pool_pages);
                if (MemoryBufferPOD *buf = memory_manager_->get_buffer(buf_id)) {
                    buf->element_stride = elem_stride;
                    buf->max_elements = static_cast<int64_t>(
                        (static_cast<size_t>(max_virtual_pages) * page_size) / elem_stride
                    );
                    buf->current_count = buf->max_elements;
                }
            }
        } else if (layout == BufferLayoutType::TILED_SOA) {
            const uint32_t ept = std::max<uint32_t>(1u, ch.elements_per_cell);
            const uint32_t max_tiles = std::max<uint32_t>(1u, ch.max_cells_resident);
            const size_t tile_bytes = MemoryUtilities::align_to(static_cast<size_t>(ept) * elem_stride, 64u);
            buf_id = memory_manager_->create_buffer(BufferLayoutType::TILED_SOA, max_tiles * tile_bytes, 64u);
            if (buf_id != INVALID_ID) {
                if (MemoryBufferPOD *buf = memory_manager_->get_buffer(buf_id)) {
                    buf->max_elements = static_cast<int64_t>(max_tiles) * static_cast<int64_t>(ept);
                    buf->element_stride = elem_stride;
                }
                memory_manager_->configure_tiled_soa(buf_id, ept);
                ColumnMetadata col{};
                col.id = 0u;
                col.data_type = DataType::CUSTOM;
                col.type_size = elem_stride;
                col.alignment = 16u;
                memory_manager_->configure_buffer_columns(buf_id, {col});
            }
        } else {
            const BufferLayoutType safe_layout = (layout == BufferLayoutType::NONE || layout == BufferLayoutType::RING)
                ? BufferLayoutType::FLAT
                : layout;
            const size_t max_elems = static_cast<size_t>(std::max<uint32_t>(1u, ch.max_cells_resident)) *
                                     static_cast<size_t>(std::max<uint32_t>(1u, ch.elements_per_cell));
            buf_id = memory_manager_->create_buffer(safe_layout, max_elems * elem_stride, 64u);
            if (buf_id != INVALID_ID) {
                if (MemoryBufferPOD *buf = memory_manager_->get_buffer(buf_id)) {
                    buf->max_elements = static_cast<int64_t>(max_elems);
                    buf->element_stride = elem_stride;
                }
                if (safe_layout == BufferLayoutType::SOA || safe_layout == BufferLayoutType::AOS) {
                    ColumnMetadata col{};
                    col.id = 0u;
                    col.data_type = DataType::CUSTOM;
                    col.type_size = elem_stride;
                    col.alignment = 16u;
                    memory_manager_->configure_buffer_columns(buf_id, {col});
                }
            }
        }

        channel_buffer_ids_[ch_id] = buf_id;
        kernel_.set_channel_buffer_id(ch_id, buf_id);

        if (ch_id < channel_backends_.size() && channel_backends_[ch_id]) {
            async_pager_.attach_backend(ch_id, channel_backends_[ch_id]);
        }

        auto handler_it = handlers_by_type_.find(ch.channel_type_hash);
        if (handler_it != handlers_by_type_.end() && handler_it->second) {
            handler_it->second->on_channel_attached(kernel_.channels()[ch_id], *memory_manager_);
        }
    }

    return true;
}

void WorldStreamingDOD::attach_channel_backend(
    uint32_t p_channel_id,
    std::shared_ptr<IStreamingPagerBackend> p_backend
) {
    if (p_channel_id >= channel_backends_.size()) {
        channel_backends_.resize(static_cast<size_t>(p_channel_id) + 1u);
    }
    channel_backends_[p_channel_id] = p_backend;
    async_pager_.attach_backend(p_channel_id, std::move(p_backend));
}

void WorldStreamingDOD::register_channel_handler(IStreamingChannelHandler *p_handler) {
    if (!p_handler) return;
    const uint32_t type_hash = p_handler->get_channel_type_hash();
    handlers_by_type_[type_hash] = p_handler;

    if (memory_manager_) {
        for (const StreamingChannelDescPOD &ch : kernel_.channels()) {
            if (ch.channel_type_hash == type_hash) {
                p_handler->on_channel_attached(ch, *memory_manager_);
            }
        }
    }
}

void WorldStreamingDOD::unregister_channel_handler(uint32_t p_channel_type_hash) {
    auto it = handlers_by_type_.find(p_channel_type_hash);
    if (it == handlers_by_type_.end()) return;
    if (it->second) {
        for (const StreamingChannelDescPOD &ch : kernel_.channels()) {
            if (ch.channel_type_hash == p_channel_type_hash) {
                it->second->on_channel_detached(ch.channel_id);
            }
        }
    }
    handlers_by_type_.erase(it);
}

uint32_t WorldStreamingDOD::get_channel_buffer_id(uint32_t p_channel_id) const noexcept {
    if (p_channel_id < channel_buffer_ids_.size()) {
        return channel_buffer_ids_[p_channel_id];
    }
    return INVALID_ID;
}

uint32_t WorldStreamingDOD::find_first_channel_id_by_type(uint32_t p_type_hash) const noexcept {
    for (const StreamingChannelDescPOD &ch : kernel_.channels()) {
        if (ch.channel_type_hash == p_type_hash) {
            return ch.channel_id;
        }
    }
    return 0u;
}

bool WorldStreamingDOD::_ensure_channel_state_row_count(uint32_t p_cell_count, uint32_t p_channel_count) {
    if (!memory_manager_) return false;
    MemoryBufferPOD *state_buf = memory_manager_->get_buffer(get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD));
    if (!state_buf || !state_buf->master_block_ptr) return false;

    const size_t desired = static_cast<size_t>(p_cell_count) * static_cast<size_t>(std::max<uint32_t>(1u, p_channel_count));
    const size_t max_elems = static_cast<size_t>(std::max<int64_t>(0, state_buf->max_elements));
    const size_t clamped = std::min(desired, max_elems);
    auto *states = reinterpret_cast<StreamingCellChannelStatePOD *>(state_buf->master_block_ptr + state_buf->memory_offset);
    const auto cells = kernel_.cells();

    for (uint32_t cell_slot = 0u; cell_slot < p_cell_count; ++cell_slot) {
        const uint64_t cid = (cell_slot < cells.size()) ? cells[cell_slot].key.cell_id : 0ULL;
        for (uint32_t ch = 0u; ch < p_channel_count; ++ch) {
            const size_t idx = static_cast<size_t>(cell_slot) * p_channel_count + ch;
            if (idx >= clamped) break;
            if (states[idx].cell_id != cid) {
                states[idx] = StreamingCellChannelStatePOD{};
                states[idx].cell_id = cid;
            }
        }
    }
    state_buf->current_count = static_cast<int64_t>(clamped);
    return true;
}

bool WorldStreamingDOD::stage_all_to_dod() {
    if (!memory_manager_) return false;
    if (!manifest_.has(WorldStreamingBufferSlot::CELL_RECORD_POD)) {
        if (!initialize_dod_buffers(memory_manager_, capacities_)) return false;
    }

    const WorldStreamingKernelConfigPOD cfg = kernel_.config();
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD),
        std::span<const WorldStreamingKernelConfigPOD>(&cfg, 1u)
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD),
        kernel_.cells()
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::TARGET_POD),
        kernel_.targets()
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::CHANNEL_DESC_POD),
        kernel_.channels()
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::TIER_BAND_POD),
        kernel_.tier_bands()
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::GRAPH_ADJ_OFFSETS),
        kernel_.graph_adj_offsets()
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::GRAPH_ADJ_NEIGHBORS),
        kernel_.graph_adj_neighbors()
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::CUSTOM_RELEVANCE_FLOATS),
        kernel_.custom_relevance()
    );

    if (MemoryBufferPOD *hash_buf = memory_manager_->get_buffer(get_buffer_id(WorldStreamingBufferSlot::HASH_BUCKET_POD))) {
        hash_buf->current_count = hash_buf->max_elements;
    }

    const uint32_t n_cells = static_cast<uint32_t>(kernel_.cells().size());
    const uint32_t n_channels = std::max<uint32_t>(1u, static_cast<uint32_t>(kernel_.channels().size()));
    _ensure_channel_state_row_count(n_cells, n_channels);
    return true;
}

bool WorldStreamingDOD::stage_targets_to_dod() {
    if (!memory_manager_) return false;
    if (!manifest_.has(WorldStreamingBufferSlot::TARGET_POD)) {
        return stage_all_to_dod();
    }

    const WorldStreamingKernelConfigPOD cfg = kernel_.config();
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD),
        std::span<const WorldStreamingKernelConfigPOD>(&cfg, 1u)
    );
    copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::TARGET_POD),
        kernel_.targets()
    );
    return true;
}

bool WorldStreamingDOD::stage_custom_relevance_to_dod() {
    if (!memory_manager_) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_buffer_id(WorldStreamingBufferSlot::CUSTOM_RELEVANCE_FLOATS),
        kernel_.custom_relevance()
    );
}

bool WorldStreamingDOD::stage_frustum(const StreamingFrustumPOD &p_frustum) {
    if (!memory_manager_) return false;
    if (!has_render_buffers() && !initialize_render_buffers(render_capacities_)) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_render_buffer_id(WorldStreamingRenderBufferSlot::FRUSTUM_POD),
        std::span<const StreamingFrustumPOD>(&p_frustum, 1u)
    );
}

bool WorldStreamingDOD::stage_instance_pools(std::span<const InstancePoolPOD> p_pools) {
    if (!memory_manager_) return false;
    if (!has_render_buffers() && !initialize_render_buffers(render_capacities_)) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD),
        p_pools
    );
}

bool WorldStreamingDOD::stage_instances(std::span<const InstanceTransformPOD> p_instances) {
    if (!memory_manager_) return false;
    if (!has_render_buffers() && !initialize_render_buffers(render_capacities_)) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD),
        p_instances
    );
}

bool WorldStreamingDOD::stage_hlod_clusters(std::span<const HLODClusterPOD> p_clusters) {
    if (!memory_manager_) return false;
    if (!has_render_buffers() && !initialize_render_buffers(render_capacities_)) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_render_buffer_id(WorldStreamingRenderBufferSlot::HLOD_CLUSTER_POD),
        p_clusters
    );
}

bool WorldStreamingDOD::stage_particle_pools(std::span<const ParticlePoolPOD> p_pools) {
    if (!memory_manager_) return false;
    if (!has_render_buffers() && !initialize_render_buffers(render_capacities_)) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_render_buffer_id(WorldStreamingRenderBufferSlot::PARTICLE_POOL_POD),
        p_pools
    );
}

bool WorldStreamingDOD::stage_particle_emitters(std::span<const ParticleEmitterPOD> p_emitters) {
    if (!memory_manager_) return false;
    if (!has_render_buffers() && !initialize_render_buffers(render_capacities_)) return false;
    return copy_span_to_flat_buffer(
        memory_manager_,
        get_render_buffer_id(WorldStreamingRenderBufferSlot::PARTICLE_EMITTER_POD),
        p_emitters
    );
}

bool WorldStreamingDOD::execute_pipeline_direct(uint32_t p_stage_mask) {
    if (!memory_manager_) return false;
    if (!manifest_.has(WorldStreamingBufferSlot::CELL_RECORD_POD)) {
        if (!stage_all_to_dod()) return false;
    }

    kernel_.config_mut().frame_index++;
    if (MemoryBufferPOD *cfg_buf = memory_manager_->get_buffer(get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD))) {
        if (cfg_buf->master_block_ptr && cfg_buf->max_elements > 0) {
            auto *cfg_ptr = reinterpret_cast<WorldStreamingKernelConfigPOD *>(cfg_buf->master_block_ptr + cfg_buf->memory_offset);
            cfg_ptr->frame_index = kernel_.config().frame_index;
            cfg_ptr->active_target_count = kernel_.config().active_target_count;
            cfg_ptr->active_channel_count = kernel_.config().active_channel_count;
            cfg_ptr->key_space = kernel_.config().key_space;
            cfg_ptr->partition_dims = kernel_.config().partition_dims;
            cfg_ptr->prefetch_seconds = kernel_.config().prefetch_seconds;
        }
    }

    TaskContextPOD ctx{};
    ctx.manager = memory_manager_;
    MemoryBufferSelectionPOD dummy_selection{};
    SingleElementView<uint32_t, FlatStrategy> dummy_view{};

    if ((p_stage_mask & WS_STAGE_1_CELL_HASH_PARTITION) != 0u) {
        StreamingCellHashPartitionMetadataLogic<> ws1{};
        ws1.target_buffer_id   = get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD);
        ws1.metadata_buffer_id = get_buffer_id(WorldStreamingBufferSlot::HASH_BUCKET_POD);
        ws1.config_buffer_id   = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
        ws1.execute<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(dummy_selection, ctx, dummy_view);
    }

    if ((p_stage_mask & WS_STAGE_2_TARGET_RELEVANCE_SCORE) != 0u) {
        StreamingTargetRelevanceMetadataLogic<> ws2{};
        ws2.target_buffer_id           = get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD);
        ws2.metadata_buffer_id         = get_buffer_id(WorldStreamingBufferSlot::TARGET_POD);
        ws2.config_buffer_id           = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
        ws2.graph_offsets_buffer_id    = get_buffer_id(WorldStreamingBufferSlot::GRAPH_ADJ_OFFSETS);
        ws2.graph_neighbors_buffer_id  = get_buffer_id(WorldStreamingBufferSlot::GRAPH_ADJ_NEIGHBORS);
        ws2.custom_relevance_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CUSTOM_RELEVANCE_FLOATS);
        ws2.execute<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(dummy_selection, ctx, dummy_view);
    }

    if ((p_stage_mask & WS_STAGE_3_CHANNEL_RESIDENCY_EVAL) != 0u) {
        StreamingChannelResidencyTransformLogic<> ws3{};
        ws3.target_buffer_id       = get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);
        ws3.cell_record_buffer_id  = get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD);
        ws3.channel_desc_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CHANNEL_DESC_POD);
        ws3.tier_band_buffer_id    = get_buffer_id(WorldStreamingBufferSlot::TIER_BAND_POD);
        ws3.config_buffer_id       = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
        ws3.execute<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
    }

    if ((p_stage_mask & WS_STAGE_4_REQUEST_BUDGET_QUEUE) != 0u) {
        StreamingRequestBudgetQueryLogic<> ws4{};
        ws4.target_buffer_id       = get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);
        ws4.channel_desc_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CHANNEL_DESC_POD);
        ws4.config_buffer_id       = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
        ws4.request_ring_buffer_id = get_buffer_id(WorldStreamingBufferSlot::REQUEST_RING);
        ws4.execute<QueryOp::CULL, SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(dummy_selection, ctx, dummy_view);
    }

    if ((p_stage_mask & WS_STAGE_RENDER_PIPELINE_MASK) != 0u && has_render_buffers()) {
        const uint32_t inst_ch = find_first_channel_id_by_type(STREAMING_CHANNEL_TYPE_INSTANCING);
        const uint32_t part_ch = find_first_channel_id_by_type(STREAMING_CHANNEL_TYPE_PARTICLES);

        if ((p_stage_mask & WS_STAGE_5_HLOD_CLUSTER_AGGREGATE) != 0u) {
            HLODClusterAggregateTransformLogic<> ws5{};
            ws5.target_buffer_id             = get_render_buffer_id(WorldStreamingRenderBufferSlot::HLOD_CLUSTER_POD);
            ws5.cell_record_buffer_id        = get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD);
            ws5.cell_channel_state_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);
            ws5.config_buffer_id             = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
            ws5.instancing_channel_id        = inst_ch;
            ws5.execute<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
        }

        if ((p_stage_mask & WS_STAGE_6_INSTANCE_FRUSTUM_CULL) != 0u) {
            InstanceFrustumCullQueryLogic<> ws6{};
            ws6.target_buffer_id             = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD);
            ws6.frustum_buffer_id            = get_render_buffer_id(WorldStreamingRenderBufferSlot::FRUSTUM_POD);
            ws6.cell_channel_state_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);
            ws6.instance_pool_buffer_id      = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD);
            ws6.visible_indices_buffer_id    = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_VISIBLE_INDICES);
            ws6.config_buffer_id             = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
            ws6.instancing_channel_id        = inst_ch;
            ws6.execute<QueryOp::CULL, SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(dummy_selection, ctx, dummy_view);
        }

        if ((p_stage_mask & WS_STAGE_7_INSTANCE_BATCH_PACK) != 0u) {
            SingleElementView<float, FlatStrategy> float_view{};
            InstanceBatchPackTransformLogic<> ws7{};
            ws7.target_buffer_id             = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_BATCH_FLOATS);
            ws7.instance_transform_buffer_id = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD);
            ws7.visible_indices_buffer_id    = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_VISIBLE_INDICES);
            ws7.instance_pool_buffer_id      = get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD);
            ws7.cell_channel_state_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);
            ws7.config_buffer_id             = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
            ws7.instancing_channel_id        = inst_ch;
            ws7.execute<SingleElementView<float, FlatStrategy>, FlatStrategy>(ctx, float_view);
        }

        if ((p_stage_mask & WS_STAGE_8_PARTICLE_LOD_EVAL) != 0u) {
            ParticleLodEvalTransformLogic<> ws8{};
            ws8.target_buffer_id             = get_render_buffer_id(WorldStreamingRenderBufferSlot::PARTICLE_EMITTER_POD);
            ws8.particle_pool_buffer_id      = get_render_buffer_id(WorldStreamingRenderBufferSlot::PARTICLE_POOL_POD);
            ws8.cell_record_buffer_id        = get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD);
            ws8.cell_channel_state_buffer_id = get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);
            ws8.frustum_buffer_id            = get_render_buffer_id(WorldStreamingRenderBufferSlot::FRUSTUM_POD);
            ws8.config_buffer_id             = get_buffer_id(WorldStreamingBufferSlot::CONFIG_POD);
            ws8.particle_channel_id          = part_ch;
            ws8.execute<SingleElementView<uint32_t, FlatStrategy>, FlatStrategy>(ctx, dummy_view);
        }
    }

    return true;
}

void WorldStreamingDOD::dispatch_pending_requests(std::vector<StreamingRequestPOD> *r_unhandled) {
    if (r_unhandled) r_unhandled->clear();
    if (!memory_manager_) return;

    const uint32_t req_ring_id = get_buffer_id(WorldStreamingBufferSlot::REQUEST_RING);
    if (req_ring_id == INVALID_ID) return;

    const auto channels = kernel_.channels();
    std::unordered_map<uint32_t, std::vector<StreamingRequestPOD>> handler_batches;

    StreamingRequestPOD req{};
    while (memory_manager_->ring_pop(req_ring_id, &req, sizeof(StreamingRequestPOD))) {
        if (req.channel_id >= channels.size()) {
            if (r_unhandled) r_unhandled->push_back(req);
            continue;
        }

        const StreamingChannelDescPOD &ch = channels[req.channel_id];
        auto handler_it = handlers_by_type_.find(ch.channel_type_hash);
        if (handler_it != handlers_by_type_.end() && handler_it->second != nullptr) {
            handler_batches[req.channel_id].push_back(req);
            continue;
        }

        const uint32_t ch_buf_id = get_channel_buffer_id(req.channel_id);
        const bool uses_pager = ((ch.flags & STREAMING_CHANNEL_FLAG_ASYNC_PAGER) != 0u) &&
                                (ch.layout_type == static_cast<uint16_t>(BufferLayoutType::PAGED)) &&
                                (ch_buf_id != INVALID_ID);
        if (uses_pager) {
            const auto op = static_cast<StreamingOpKind>(req.op_kind);
            if (op == StreamingOpKind::LOAD) {
                if (!async_pager_.submit_load_job(req, ch.page_size_bytes)) {
                    StreamingCompletionPOD fail{};
                    fail.cell_id = req.cell_id;
                    fail.cell_slot = req.cell_slot;
                    fail.channel_id = req.channel_id;
                    fail.sequence = req.sequence;
                    fail.page_or_tile_index = req.page_or_tile_index;
                    fail.op_kind = req.op_kind;
                    fail.achieved_tier = STREAMING_INVALID_TIER;
                    fail.status_code = static_cast<uint8_t>(StreamingStatusCode::OUT_OF_BUDGET);
                    push_completion(fail);
                }
            } else if (op == StreamingOpKind::UNLOAD) {
                const bool dirty = memory_manager_->is_page_dirty(ch_buf_id, req.page_or_tile_index);
                const bool persist = (ch.flags & STREAMING_CHANNEL_FLAG_PERSISTENT_DIRTY) != 0u;
                if (dirty && persist) {
                    const uint8_t *page_ptr = memory_manager_->get_page_ptr(ch_buf_id, req.page_or_tile_index);
                    if (page_ptr && ch.page_size_bytes > 0u) {
                        std::span<const uint8_t> dirty_span(page_ptr, ch.page_size_bytes);
                        if (async_pager_.submit_save_job(req, dirty_span)) {
                            continue;
                        }
                    }
                }
                const bool evicted = memory_manager_->evict_page(ch_buf_id, req.page_or_tile_index, /*p_allow_dirty=*/true);
                StreamingCompletionPOD done{};
                done.cell_id = req.cell_id;
                done.cell_slot = req.cell_slot;
                done.channel_id = req.channel_id;
                done.sequence = req.sequence;
                done.page_or_tile_index = req.page_or_tile_index;
                done.op_kind = req.op_kind;
                done.achieved_tier = STREAMING_INVALID_TIER;
                done.status_code = static_cast<uint8_t>(evicted ? StreamingStatusCode::OK : StreamingStatusCode::PAGE_PINNED);
                push_completion(done);
            } else {
                StreamingCompletionPOD tier_done{};
                tier_done.cell_id = req.cell_id;
                tier_done.cell_slot = req.cell_slot;
                tier_done.channel_id = req.channel_id;
                tier_done.sequence = req.sequence;
                tier_done.page_or_tile_index = req.page_or_tile_index;
                tier_done.op_kind = req.op_kind;
                tier_done.achieved_tier = req.to_tier;
                tier_done.status_code = static_cast<uint8_t>(StreamingStatusCode::OK);
                push_completion(tier_done);
            }
            continue;
        }

        if (r_unhandled) {
            r_unhandled->push_back(req);
        }
    }

    for (const auto &batch : handler_batches) {
        const uint32_t ch_id = batch.first;
        const StreamingChannelDescPOD &ch = channels[ch_id];
        IStreamingChannelHandler *handler = handlers_by_type_[ch.channel_type_hash];
        if (!handler) continue;

        std::vector<StreamingCompletionPOD> completions;
        handler->process_requests(ch_id, batch.second, completions, *memory_manager_);
        for (const StreamingCompletionPOD &comp : completions) {
            push_completion(comp);
        }
    }
}

void WorldStreamingDOD::pump_async_pager(std::vector<StreamingCompletionPOD> *r_completions_out) {
    if (r_completions_out) r_completions_out->clear();
    if (!memory_manager_) return;

    std::vector<CompletedPagerJob> jobs;
    async_pager_.drain_completed_jobs(jobs);

    for (const CompletedPagerJob &job : jobs) {
        const uint32_t ch_id = job.request.channel_id;
        const uint32_t ch_buf_id = get_channel_buffer_id(ch_id);

        StreamingCompletionPOD comp{};
        comp.cell_id = job.request.cell_id;
        comp.cell_slot = job.request.cell_slot;
        comp.channel_id = ch_id;
        comp.sequence = job.request.sequence;
        comp.page_or_tile_index = job.request.page_or_tile_index;
        comp.bytes_transferred = job.bytes_transferred;
        comp.op_kind = job.request.op_kind;
        comp.achieved_tier = job.request.to_tier;
        comp.status_code = static_cast<uint8_t>(job.status);

        if (ch_buf_id != INVALID_ID) {
            if (job.kind == StreamingPagerJobKind::LOAD && job.status == StreamingStatusCode::OK) {
                uint8_t *dst = memory_manager_->commit_page(ch_buf_id, job.request.page_or_tile_index, /*p_zero_init=*/false);
                if (dst) {
                    const MemoryBufferPOD *buf = memory_manager_->get_buffer(ch_buf_id);
                    const size_t page_sz = buf ? buf->extra.paged.page_size_bytes : job.payload_bytes.size();
                    const size_t copy_len = std::min(page_sz, job.payload_bytes.size());
                    if (copy_len > 0u) {
                        std::memcpy(dst, job.payload_bytes.data(), copy_len);
                    }
                    if (copy_len < page_sz) {
                        std::memset(dst + copy_len, 0, page_sz - copy_len);
                    }
                    memory_manager_->mark_page_dirty(ch_buf_id, job.request.page_or_tile_index, false);
                } else {
                    comp.status_code = static_cast<uint8_t>(StreamingStatusCode::OUT_OF_BUDGET);
                }
            } else if (job.kind == StreamingPagerJobKind::SAVE) {
                const bool evicted = memory_manager_->evict_page(ch_buf_id, job.request.page_or_tile_index, /*p_allow_dirty=*/true);
                if (!evicted && comp.status_code == static_cast<uint8_t>(StreamingStatusCode::OK)) {
                    comp.status_code = static_cast<uint8_t>(StreamingStatusCode::PAGE_PINNED);
                }
            }
        }

        push_completion(comp);
    }

    const uint32_t comp_ring_id = get_buffer_id(WorldStreamingBufferSlot::COMPLETION_RING);
    if (comp_ring_id == INVALID_ID) return;

    MemoryBufferPOD *state_buf = memory_manager_->get_buffer(get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD));
    const uint32_t n_channels = std::max<uint32_t>(1u, static_cast<uint32_t>(kernel_.channels().size()));
    auto *states = (state_buf && state_buf->master_block_ptr)
        ? reinterpret_cast<StreamingCellChannelStatePOD *>(state_buf->master_block_ptr + state_buf->memory_offset)
        : nullptr;
    const size_t state_cap = state_buf ? static_cast<size_t>(std::max<int64_t>(0, state_buf->max_elements)) : 0u;

    StreamingCompletionPOD comp{};
    while (memory_manager_->ring_pop(comp_ring_id, &comp, sizeof(StreamingCompletionPOD))) {
        if (r_completions_out) {
            r_completions_out->push_back(comp);
        }
        if (!states || comp.cell_slot == INVALID_ID || comp.channel_id >= n_channels) continue;

        const size_t idx = static_cast<size_t>(comp.cell_slot) * n_channels + comp.channel_id;
        if (idx >= state_cap) continue;

        StreamingCellChannelStatePOD &st = states[idx];
        const auto op = static_cast<StreamingOpKind>(comp.op_kind);
        const auto status = static_cast<StreamingStatusCode>(comp.status_code);

        st.pending_sequence = 0u;
        if (status == StreamingStatusCode::OK) {
            if (op == StreamingOpKind::LOAD) {
                st.state = static_cast<uint8_t>(StreamingCellState::RESIDENT);
                st.current_tier = comp.achieved_tier;
                st.page_or_tile_slot = comp.page_or_tile_index;
                st.flags &= static_cast<uint8_t>(~WS_STATE_FLAG_DIRTY);
            } else if (op == StreamingOpKind::UNLOAD) {
                st.state = static_cast<uint8_t>(StreamingCellState::UNLOADED);
                st.current_tier = STREAMING_INVALID_TIER;
                st.page_or_tile_slot = INVALID_ID;
                st.flags &= static_cast<uint8_t>(~WS_STATE_FLAG_DIRTY);
            } else if (op == StreamingOpKind::TIER_UP || op == StreamingOpKind::TIER_DOWN) {
                st.current_tier = comp.achieved_tier;
            }
        } else {
            if (op == StreamingOpKind::LOAD) {
                st.state = static_cast<uint8_t>(StreamingCellState::UNLOADED);
                st.current_tier = STREAMING_INVALID_TIER;
            } else if (op == StreamingOpKind::UNLOAD) {
                st.state = static_cast<uint8_t>(StreamingCellState::RESIDENT);
            }
        }
    }
}

bool WorldStreamingDOD::push_completion(const StreamingCompletionPOD &p_completion) {
    if (!memory_manager_) return false;
    const uint32_t comp_ring_id = get_buffer_id(WorldStreamingBufferSlot::COMPLETION_RING);
    if (comp_ring_id == INVALID_ID) return false;
    return memory_manager_->ring_push(comp_ring_id, &p_completion, sizeof(StreamingCompletionPOD));
}

void WorldStreamingDOD::sync_channel_handlers() {
    if (!memory_manager_) return;
    for (const StreamingChannelDescPOD &ch : kernel_.channels()) {
        auto it = handlers_by_type_.find(ch.channel_type_hash);
        if (it != handlers_by_type_.end() && it->second) {
            it->second->on_frame_render_sync(ch.channel_id, *memory_manager_);
        }
    }
}

bool WorldStreamingDOD::read_channel_page(
    uint32_t p_channel_id,
    uint32_t p_page_index,
    std::vector<uint8_t> &r_out_bytes
) {
    r_out_bytes.clear();
    if (!memory_manager_) return false;

    const uint32_t buf_id = get_channel_buffer_id(p_channel_id);
    if (buf_id == INVALID_ID) return false;

    const MemoryBufferPOD *buf = memory_manager_->get_buffer(buf_id);
    if (!buf || buf->layout_type != BufferLayoutType::PAGED) return false;
    const uint32_t page_size = buf->extra.paged.page_size_bytes;
    if (page_size == 0u || p_page_index >= buf->extra.paged.page_count) return false;

    GrantPartPOD req{};
    req.buffer_id = buf_id;
    req.access_mode = BufferAccessMode::READ;
    req.element_stride = 1u;
    req.selection.target_buffer_id = buf_id;
    req.selection.mode = SelectionMode::RANGE;
    req.selection.start_index = 0;
    req.selection.element_count = static_cast<int64_t>(buf->max_elements);
    req.selection.capacity = buf->max_elements;

    MemoryGrantPOD grant{};
    if (!memory_manager_->bake_grant(grant, std::span<const GrantPartPOD>(&req, 1u), false)) {
        return false;
    }

    auto view = make_paged_view<const uint8_t, FlatStrategy>(grant, 0u, *memory_manager_);
    if (!view.is_valid() || !view.is_page_resident(p_page_index)) {
        memory_manager_->release_grant(grant);
        return false;
    }

    const uint8_t *page_ptr = view.get_page(p_page_index);
    if (!page_ptr) {
        memory_manager_->release_grant(grant);
        return false;
    }

    r_out_bytes.resize(page_size);
    std::memcpy(r_out_bytes.data(), page_ptr, page_size);
    memory_manager_->release_grant(grant);
    return true;
}

bool WorldStreamingDOD::write_channel_page(
    uint32_t p_channel_id,
    uint32_t p_page_index,
    std::span<const uint8_t> p_bytes,
    bool p_mark_dirty
) {
    if (!memory_manager_) return false;
    const uint32_t buf_id = get_channel_buffer_id(p_channel_id);
    if (buf_id == INVALID_ID) return false;

    if (!memory_manager_->is_page_resident(buf_id, p_page_index)) {
        if (!memory_manager_->commit_page(buf_id, p_page_index, /*p_zero_init=*/true)) {
            return false;
        }
    }

    const MemoryBufferPOD *buf = memory_manager_->get_buffer(buf_id);
    if (!buf || buf->layout_type != BufferLayoutType::PAGED) return false;
    const uint32_t page_size = buf->extra.paged.page_size_bytes;
    if (page_size == 0u || p_page_index >= buf->extra.paged.page_count) return false;

    GrantPartPOD req{};
    req.buffer_id = buf_id;
    req.access_mode = BufferAccessMode::READ_WRITE;
    req.element_stride = 1u;
    req.selection.target_buffer_id = buf_id;
    req.selection.mode = SelectionMode::RANGE;
    req.selection.start_index = 0;
    req.selection.element_count = static_cast<int64_t>(buf->max_elements);
    req.selection.capacity = buf->max_elements;

    MemoryGrantPOD grant{};
    if (!memory_manager_->bake_grant(grant, std::span<const GrantPartPOD>(&req, 1u), false)) {
        return false;
    }

    auto view = make_paged_view<uint8_t, FlatStrategy>(grant, 0u, *memory_manager_);
    if (!view.is_valid() || !view.is_page_resident(p_page_index)) {
        memory_manager_->release_grant(grant);
        return false;
    }

    uint8_t *page_ptr = view.get_page(p_page_index);
    const size_t copy_len = std::min<size_t>(page_size, p_bytes.size());
    if (page_ptr && copy_len > 0u) {
        std::memcpy(page_ptr, p_bytes.data(), copy_len);
    }
    memory_manager_->release_grant(grant);

    if (p_mark_dirty) {
        memory_manager_->mark_page_dirty(buf_id, p_page_index, true);
    }
    return true;
}

PagedBufferStats WorldStreamingDOD::get_channel_paged_stats(uint32_t p_channel_id) const {
    if (!memory_manager_) return PagedBufferStats{};
    const uint32_t buf_id = get_channel_buffer_id(p_channel_id);
    if (buf_id == INVALID_ID) return PagedBufferStats{};
    return memory_manager_->get_paged_stats(buf_id);
}

void WorldStreamingDOD::read_cell_records(std::vector<StreamingCellRecordPOD> &r_out) const {
    read_flat_buffer_to_vector(memory_manager_, get_buffer_id(WorldStreamingBufferSlot::CELL_RECORD_POD), r_out);
}

void WorldStreamingDOD::read_channel_states(uint32_t p_channel_id, std::vector<StreamingCellChannelStatePOD> &r_out) const {
    r_out.clear();
    if (!memory_manager_) return;
    std::vector<StreamingCellChannelStatePOD> all_states;
    read_flat_buffer_to_vector(memory_manager_, get_buffer_id(WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD), all_states);

    const uint32_t n_channels = std::max<uint32_t>(1u, static_cast<uint32_t>(kernel_.channels().size()));
    if (p_channel_id >= n_channels) return;

    const size_t n_cells = all_states.size() / n_channels;
    r_out.reserve(n_cells);
    for (size_t c = 0u; c < n_cells; ++c) {
        r_out.push_back(all_states[c * n_channels + p_channel_id]);
    }
}

void WorldStreamingDOD::read_instance_pools(std::vector<InstancePoolPOD> &r_out) const {
    read_flat_buffer_to_vector(memory_manager_, get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD), r_out);
}

void WorldStreamingDOD::read_instances(std::vector<InstanceTransformPOD> &r_out) const {
    read_flat_buffer_to_vector(memory_manager_, get_render_buffer_id(WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD), r_out);
}

void WorldStreamingDOD::read_hlod_clusters(std::vector<HLODClusterPOD> &r_out) const {
    read_flat_buffer_to_vector(memory_manager_, get_render_buffer_id(WorldStreamingRenderBufferSlot::HLOD_CLUSTER_POD), r_out);
}

void WorldStreamingDOD::read_particle_pools(std::vector<ParticlePoolPOD> &r_out) const {
    read_flat_buffer_to_vector(memory_manager_, get_render_buffer_id(WorldStreamingRenderBufferSlot::PARTICLE_POOL_POD), r_out);
}

void WorldStreamingDOD::read_particle_emitters(std::vector<ParticleEmitterPOD> &r_out) const {
    read_flat_buffer_to_vector(memory_manager_, get_render_buffer_id(WorldStreamingRenderBufferSlot::PARTICLE_EMITTER_POD), r_out);
}

void WorldStreamingDOD::pop_all_requests(std::vector<StreamingRequestPOD> &r_out) {
    r_out.clear();
    if (!memory_manager_) return;

    const uint32_t req_ring_id = get_buffer_id(WorldStreamingBufferSlot::REQUEST_RING);
    if (req_ring_id == INVALID_ID) return;

    // Inspect ring contents safely via RingView when available, then drain via ring_pop
    const MemoryBufferPOD *ring_buf = memory_manager_->get_buffer(req_ring_id);
    const size_t avail_count = memory_manager_->get_ring_available_read_bytes(req_ring_id) / sizeof(StreamingRequestPOD);
    if (ring_buf && avail_count > 0u) {
        GrantPartPOD req_part{};
        req_part.buffer_id = req_ring_id;
        req_part.access_mode = BufferAccessMode::READ;
        req_part.element_stride = sizeof(StreamingRequestPOD);
        req_part.selection.target_buffer_id = req_ring_id;
        req_part.selection.mode = SelectionMode::RANGE;
        req_part.selection.start_index = 0;
        req_part.selection.element_count = ring_buf->max_elements;
        req_part.selection.capacity = ring_buf->max_elements;

        MemoryGrantPOD grant{};
        if (memory_manager_->bake_grant(grant, std::span<const GrantPartPOD>(&req_part, 1u), false)) {
            uint32_t read_idx = static_cast<uint32_t>(ring_buf->extra.ring.tail_offset / sizeof(StreamingRequestPOD));
            uint32_t write_idx = static_cast<uint32_t>(ring_buf->extra.ring.head_offset / sizeof(StreamingRequestPOD));

            RingView<StreamingRequestPOD, FlatStrategy> ring_view{};
            ring_view.grant = &grant;
            ring_view.grant_part_index = 0u;
            ring_view.read_index_ptr = &read_idx;
            ring_view.write_index_ptr = &write_idx;
            ring_view.baked_buffer_version = grant.parts[0].buffer_version_at_issue;
            ring_view.baked_manager_version = static_cast<uint32_t>(grant.manager_version_at_issue);
            ring_view.bind(&grant.parts[0]);

            if (ring_view.is_valid() && ring_view.available() > 0u) {
                r_out.reserve(avail_count);
                for (size_t i = 0u; i < avail_count && i < ring_view.available(); ++i) {
                    r_out.push_back(ring_view[i]);
                }
            }
            memory_manager_->release_grant(grant);
        }
    }

    // Drain the physical RING buffer pointers cleanly
    StreamingRequestPOD item{};
    if (r_out.empty()) {
        while (memory_manager_->ring_pop(req_ring_id, &item, sizeof(StreamingRequestPOD))) {
            r_out.push_back(item);
        }
    } else {
        while (memory_manager_->ring_pop(req_ring_id, &item, sizeof(StreamingRequestPOD))) {
        }
    }
}

} // namespace ideam::core

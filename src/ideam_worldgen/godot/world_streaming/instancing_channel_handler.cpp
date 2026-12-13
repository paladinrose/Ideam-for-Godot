#include "godot/world_streaming/instancing_channel_handler.h"

#include "core/memory/memory_manager_dod.h"
#include "core/world_streaming/world_streaming_dod_common.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "godot/world_streaming/world_streaming_dod.h"

#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

InstancingChannelHandler::~InstancingChannelHandler() {
    _release_render_resources();
}

void InstancingChannelHandler::set_owner_node(godot::Node3D *p_owner) noexcept {
    owner_node_id_ = p_owner ? p_owner->get_instance_id() : 0u;
}

godot::Node3D *InstancingChannelHandler::_resolve_owner_node() const {
    if (owner_node_id_ == 0u) return nullptr;
    godot::Object *obj = godot::ObjectDB::get_instance(owner_node_id_);
    return godot::Object::cast_to<godot::Node3D>(obj);
}

void InstancingChannelHandler::set_pools(const std::vector<godot::Ref<InstancePoolResource>> &p_pools) {
    pools_ = p_pools;
    if (attached_) {
        _create_render_resources();
    }
}

void InstancingChannelHandler::set_editor_mirror_enabled(bool p_enabled) {
    if (editor_mirror_enabled_ == p_enabled) return;
    editor_mirror_enabled_ = p_enabled;
    if (attached_) {
        _create_render_resources();
    }
}

void InstancingChannelHandler::_release_render_resources() {
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();

    for (PoolRenderSlot &slot : render_slots_) {
        if (rs) {
            for (uint32_t lod = 0u; lod < core::WS_MAX_RENDER_LODS; ++lod) {
                if (slot.instance_rids[lod].is_valid()) {
                    rs->free_rid(slot.instance_rids[lod]);
                    slot.instance_rids[lod] = godot::RID();
                }
                if (slot.multimesh_rids[lod].is_valid()) {
                    rs->free_rid(slot.multimesh_rids[lod]);
                    slot.multimesh_rids[lod] = godot::RID();
                }
            }
            if (slot.hlod_instance_rid.is_valid()) {
                rs->free_rid(slot.hlod_instance_rid);
                slot.hlod_instance_rid = godot::RID();
            }
            if (slot.hlod_multimesh_rid.is_valid()) {
                rs->free_rid(slot.hlod_multimesh_rid);
                slot.hlod_multimesh_rid = godot::RID();
            }
        }

        for (uint32_t lod = 0u; lod < core::WS_MAX_RENDER_LODS; ++lod) {
            if (slot.mirror_node_ids[lod] != 0u) {
                if (auto *n = godot::Object::cast_to<godot::MultiMeshInstance3D>(
                        godot::ObjectDB::get_instance(slot.mirror_node_ids[lod]))) {
                    if (godot::Node *parent = n->get_parent()) {
                        parent->remove_child(n);
                    }
                    n->queue_free();
                }
                slot.mirror_node_ids[lod] = 0u;
            }
            slot.mirror_multimeshes[lod].unref();
        }
        if (slot.hlod_mirror_node_id != 0u) {
            if (auto *n = godot::Object::cast_to<godot::MultiMeshInstance3D>(
                    godot::ObjectDB::get_instance(slot.hlod_mirror_node_id))) {
                if (godot::Node *parent = n->get_parent()) {
                    parent->remove_child(n);
                }
                n->queue_free();
            }
            slot.hlod_mirror_node_id = 0u;
        }
        slot.hlod_mirror_multimesh.unref();
    }
    render_slots_.clear();
}

void InstancingChannelHandler::_create_render_resources() {
    _release_render_resources();

    if (pools_.empty()) {
        if (dod_) {
            std::vector<core::InstancePoolPOD> empty_pools;
            dod_->stage_instance_pools(empty_pools);
        }
        return;
    }

    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    godot::Node3D *owner       = _resolve_owner_node();
    godot::RID scenario;
    if (owner && owner->is_inside_tree() && owner->get_world_3d().is_valid()) {
        scenario = owner->get_world_3d()->get_scenario();
    }

    const size_t pool_count = std::min<size_t>(pools_.size(), core::WS_MAX_INSTANCE_POOLS);
    render_slots_.resize(pool_count);
    std::vector<core::InstancePoolPOD> pool_pods(pool_count);

    for (size_t p = 0u; p < pool_count; ++p) {
        const godot::Ref<InstancePoolResource> &res = pools_[p];
        if (res.is_null()) continue;

        pool_pods[p] = res->to_pool_pod(static_cast<uint16_t>(p));
        PoolRenderSlot &slot = render_slots_[p];
        slot.capacity = static_cast<uint32_t>(std::max(1, res->get_capacity()));

        const godot::TypedArray<godot::Mesh> lod_meshes = res->get_lod_meshes();
        const godot::Ref<godot::Material> mat_ovr       = res->get_material_override();
        const auto shadows = static_cast<godot::RenderingServer::ShadowCastingSetting>(res->get_cast_shadows());

        auto setup_slot_mesh = [&](const godot::Ref<godot::Mesh> &p_mesh,
                                   godot::RID &r_mm_rid,
                                   godot::RID &r_inst_rid,
                                   uint64_t &r_mirror_id,
                                   godot::Ref<godot::MultiMesh> &r_mirror_mm,
                                   const godot::String &p_name) {
            if (p_mesh.is_null()) return;

            if (rs) {
                r_mm_rid = rs->multimesh_create();
                rs->multimesh_allocate_data(
                    r_mm_rid,
                    static_cast<int32_t>(slot.capacity),
                    godot::RenderingServer::MULTIMESH_TRANSFORM_3D,
                    false,
                    false
                );
                rs->multimesh_set_mesh(r_mm_rid, p_mesh->get_rid());
                rs->multimesh_set_visible_instances(r_mm_rid, 0);

                r_inst_rid = rs->instance_create();
                rs->instance_set_base(r_inst_rid, r_mm_rid);
                if (scenario.is_valid()) {
                    rs->instance_set_scenario(r_inst_rid, scenario);
                }
                if (mat_ovr.is_valid()) {
                    rs->instance_geometry_set_material_override(r_inst_rid, mat_ovr->get_rid());
                }
                rs->instance_geometry_set_cast_shadows_setting(r_inst_rid, shadows);
                rs->instance_set_visible(r_inst_rid, false);
            }

            if (editor_mirror_enabled_ && owner) {
                godot::Ref<godot::MultiMesh> mm;
                mm.instantiate();
                mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
                mm->set_use_colors(false);
                mm->set_use_custom_data(false);
                mm->set_instance_count(static_cast<int32_t>(slot.capacity));
                mm->set_visible_instance_count(0);
                mm->set_mesh(p_mesh);

                auto *mmi = memnew(godot::MultiMeshInstance3D);
                mmi->set_name(p_name);
                mmi->set_multimesh(mm);
                if (mat_ovr.is_valid()) {
                    mmi->set_material_override(mat_ovr);
                }
                owner->add_child(mmi);
                r_mirror_id = mmi->get_instance_id();
                r_mirror_mm = mm;
            }
        };

        const uint32_t lod_cnt = std::min<uint32_t>(
            static_cast<uint32_t>(lod_meshes.size()),
            core::WS_MAX_RENDER_LODS
        );
        for (uint32_t lod = 0u; lod < lod_cnt; ++lod) {
            godot::Ref<godot::Mesh> m = lod_meshes[static_cast<int>(lod)];
            setup_slot_mesh(
                m,
                slot.multimesh_rids[lod],
                slot.instance_rids[lod],
                slot.mirror_node_ids[lod],
                slot.mirror_multimeshes[lod],
                "__IdeamMirror_Pool" + godot::String::num_int64(static_cast<int64_t>(p)) +
                    "_LOD" + godot::String::num_int64(static_cast<int64_t>(lod))
            );
        }

        if (res->get_hlod_proxy_mesh().is_valid()) {
            setup_slot_mesh(
                res->get_hlod_proxy_mesh(),
                slot.hlod_multimesh_rid,
                slot.hlod_instance_rid,
                slot.hlod_mirror_node_id,
                slot.hlod_mirror_multimesh,
                "__IdeamMirror_Pool" + godot::String::num_int64(static_cast<int64_t>(p)) + "_HLOD"
            );
        }
    }

    if (dod_) {
        dod_->stage_instance_pools(pool_pods);
    }
}

void InstancingChannelHandler::on_channel_attached(
    const core::StreamingChannelDescPOD &p_desc,
    core::MemoryManagerDOD &p_memory
) {
    (void)p_memory;
    attached_channel_id_ = p_desc.channel_id;
    attached_desc_       = p_desc;
    attached_            = true;
    if (dod_) {
        dod_->initialize_render_buffers();
    }
    _create_render_resources();
}

void InstancingChannelHandler::on_channel_detached(uint32_t p_channel_id) {
    if (p_channel_id == attached_channel_id_ || attached_channel_id_ == core::INVALID_ID) {
        attached_            = false;
        attached_channel_id_ = core::INVALID_ID;
        _release_render_resources();
    }
}

void InstancingChannelHandler::process_requests(
    uint32_t p_channel_id,
    std::span<const core::StreamingRequestPOD> p_requests,
    std::vector<core::StreamingCompletionPOD> &r_completions,
    core::MemoryManagerDOD &p_memory
) {
    const uint32_t ch_buf_id = attached_desc_.buffer_id;
    const bool uses_paged = (attached_desc_.layout_type == static_cast<uint16_t>(core::BufferLayoutType::PAGED)) &&
                            (ch_buf_id != core::INVALID_ID);

    for (const core::StreamingRequestPOD &req : p_requests) {
        core::StreamingCompletionPOD comp{};
        comp.cell_id            = req.cell_id;
        comp.cell_slot          = req.cell_slot;
        comp.channel_id         = p_channel_id;
        comp.sequence           = req.sequence;
        comp.page_or_tile_index = req.page_or_tile_index;
        comp.op_kind            = req.op_kind;
        comp.achieved_tier      = req.to_tier;
        comp.status_code        = static_cast<uint8_t>(core::StreamingStatusCode::OK);

        if (uses_paged) {
            const auto op = static_cast<core::StreamingOpKind>(req.op_kind);
            if (op == core::StreamingOpKind::LOAD) {
                if (!p_memory.is_page_resident(ch_buf_id, req.page_or_tile_index)) {
                    if (!p_memory.commit_page(ch_buf_id, req.page_or_tile_index, /*p_zero_init=*/true)) {
                        comp.status_code = static_cast<uint8_t>(core::StreamingStatusCode::OUT_OF_BUDGET);
                    }
                }
            } else if (op == core::StreamingOpKind::UNLOAD) {
                p_memory.evict_page(ch_buf_id, req.page_or_tile_index, /*p_allow_dirty=*/true);
                comp.achieved_tier = core::STREAMING_INVALID_TIER;
            }
        } else if (req.op_kind == static_cast<uint8_t>(core::StreamingOpKind::UNLOAD)) {
            comp.achieved_tier = core::STREAMING_INVALID_TIER;
        }

        r_completions.push_back(comp);
    }
}

void InstancingChannelHandler::on_frame_render_sync(uint32_t p_channel_id, core::MemoryManagerDOD &p_memory) {
    (void)p_channel_id;
    if (!dod_ || !dod_->has_render_buffers() || render_slots_.empty()) return;

    dod_->execute_pipeline_direct(
        core::WS_STAGE_5_HLOD_CLUSTER_AGGREGATE |
        core::WS_STAGE_6_INSTANCE_FRUSTUM_CULL |
        core::WS_STAGE_7_INSTANCE_BATCH_PACK
    );

    const uint32_t pool_buf_id  = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD);
    const uint32_t batch_buf_id = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::INSTANCE_BATCH_FLOATS);
    const uint32_t hlod_buf_id  = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::HLOD_CLUSTER_POD);
    const uint32_t fr_buf_id    = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::FRUSTUM_POD);

    const core::MemoryBufferPOD *pool_buf  = p_memory.get_buffer(pool_buf_id);
    const core::MemoryBufferPOD *batch_buf = p_memory.get_buffer(batch_buf_id);
    if (!pool_buf || !pool_buf->master_block_ptr || !batch_buf || !batch_buf->master_block_ptr) {
        return;
    }

    const auto *pools = reinterpret_cast<const core::InstancePoolPOD *>(pool_buf->master_block_ptr + pool_buf->memory_offset);
    const size_t n_pools = std::min<size_t>(
        render_slots_.size(),
        static_cast<size_t>(std::max<int64_t>(0, pool_buf->current_count))
    );
    const float *batch_floats = reinterpret_cast<const float *>(batch_buf->master_block_ptr + batch_buf->memory_offset);
    const size_t total_floats = static_cast<size_t>(std::max<int64_t>(0, batch_buf->current_count));

    // Also inspect aggregated HLOD clusters in case clusters are populated without explicit proxy instances
    const core::MemoryBufferPOD *hlod_buf = p_memory.get_buffer(hlod_buf_id);
    const core::HLODClusterPOD *clusters = (hlod_buf && hlod_buf->master_block_ptr && hlod_buf->current_count > 0)
        ? reinterpret_cast<const core::HLODClusterPOD *>(hlod_buf->master_block_ptr + hlod_buf->memory_offset)
        : nullptr;
    const size_t n_clusters = clusters ? static_cast<size_t>(hlod_buf->current_count) : 0u;

    core::StreamingFrustumPOD frustum{};
    if (const core::MemoryBufferPOD *fbuf = p_memory.get_buffer(fr_buf_id)) {
        if (fbuf->master_block_ptr && fbuf->current_count > 0) {
            frustum = *reinterpret_cast<const core::StreamingFrustumPOD *>(fbuf->master_block_ptr + fbuf->memory_offset);
        }
    }

    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();

    auto upload_slice = [&](const godot::RID &p_mm_rid,
                            const godot::RID &p_inst_rid,
                            const godot::Ref<godot::MultiMesh> &p_mirror_mm,
                            uint32_t p_slot_cap,
                            const float *p_src,
                            uint32_t p_count) {
        const uint32_t count = std::min(p_count, p_slot_cap);
        const int64_t buf_len = static_cast<int64_t>(p_slot_cap) * 12;

        if (count > 0u && p_src != nullptr) {
            if (staging_floats_.size() != buf_len) {
                staging_floats_.resize(buf_len);
            }
            const size_t copy_floats = static_cast<size_t>(count) * 12u;
            std::memcpy(staging_floats_.ptrw(), p_src, copy_floats * sizeof(float));
        }

        if (editor_mirror_enabled_) {
            if (rs && p_inst_rid.is_valid()) {
                rs->instance_set_visible(p_inst_rid, false);
            }
            if (p_mirror_mm.is_valid()) {
                if (count > 0u && p_src != nullptr && staging_floats_.size() == buf_len) {
                    p_mirror_mm->set_buffer(staging_floats_);
                }
                p_mirror_mm->set_visible_instance_count(static_cast<int32_t>(count));
            }
        } else {
            if (rs && p_mm_rid.is_valid() && p_inst_rid.is_valid()) {
                if (count > 0u && p_src != nullptr && staging_floats_.size() == buf_len) {
                    rs->multimesh_set_buffer(p_mm_rid, staging_floats_);
                }
                rs->multimesh_set_visible_instances(p_mm_rid, static_cast<int32_t>(count));
                rs->instance_set_visible(p_inst_rid, count > 0u);
            }
        }
    };

    std::vector<float> hlod_tmp;
    for (size_t p = 0u; p < n_pools; ++p) {
        const core::InstancePoolPOD &pool = pools[p];
        const PoolRenderSlot &slot        = render_slots_[p];

        for (uint32_t lod = 0u; lod < core::WS_MAX_RENDER_LODS; ++lod) {
            const uint32_t off = pool.batch_float_offset[lod];
            const uint32_t cnt = pool.visible_count[lod];
            const float *src   = (cnt > 0u && static_cast<size_t>(off) + static_cast<size_t>(cnt) * 12u <= total_floats)
                ? (batch_floats + off)
                : nullptr;
            upload_slice(
                slot.multimesh_rids[lod],
                slot.instance_rids[lod],
                slot.mirror_multimeshes[lod],
                slot.capacity,
                src,
                src ? cnt : 0u
            );
        }

        // Gather HLOD proxies (from WS7 proxy instances + active HLODClusterPOD centroids)
        if (slot.hlod_multimesh_rid.is_valid() || slot.hlod_mirror_multimesh.is_valid()) {
            hlod_tmp.clear();
            const uint32_t h_off = pool.hlod_float_offset;
            const uint32_t h_cnt = pool.hlod_visible_count;
            if (h_cnt > 0u && static_cast<size_t>(h_off) + static_cast<size_t>(h_cnt) * 12u <= total_floats) {
                hlod_tmp.insert(hlod_tmp.end(), batch_floats + h_off, batch_floats + h_off + static_cast<size_t>(h_cnt) * 12u);
            }
            for (size_t c = 0u; c < n_clusters; ++c) {
                const core::HLODClusterPOD &cl = clusters[c];
                if (cl.pool_id != p || cl.state != core::WS_HLOD_STATE_ACTIVE_PROXY) continue;
                if (!core::ws_frustum_test_aabb(frustum, cl.aabb_min, cl.aabb_max)) continue;
                const float cx = 0.5f * (cl.aabb_min[0] + cl.aabb_max[0]);
                const float cy = 0.5f * (cl.aabb_min[1] + cl.aabb_max[1]);
                const float cz = 0.5f * (cl.aabb_min[2] + cl.aabb_max[2]);
                const float xform12[12] = {
                    1.0f, 0.0f, 0.0f, cx,
                    0.0f, 1.0f, 0.0f, cy,
                    0.0f, 0.0f, 1.0f, cz
                };
                hlod_tmp.insert(hlod_tmp.end(), xform12, xform12 + 12u);
            }
            const uint32_t total_hlod = static_cast<uint32_t>(hlod_tmp.size() / 12u);
            upload_slice(
                slot.hlod_multimesh_rid,
                slot.hlod_instance_rid,
                slot.hlod_mirror_multimesh,
                slot.capacity,
                total_hlod > 0u ? hlod_tmp.data() : nullptr,
                total_hlod
            );
        }
    }
}

uint32_t InstancingChannelHandler::sync_editor_mirror_writeback() {
    if (!dod_ || !dod_->memory_manager() || !dod_->has_render_buffers()) {
        return 0u;
    }

    core::MemoryManagerDOD &mem = *dod_->memory_manager();
    const uint32_t inst_buf_id  = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::INSTANCE_TRANSFORM_POD);
    const uint32_t vis_buf_id   = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::INSTANCE_VISIBLE_INDICES);
    const uint32_t pool_buf_id  = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::INSTANCE_POOL_POD);
    const uint32_t st_buf_id    = dod_->get_buffer_id(core::WorldStreamingBufferSlot::CELL_CHANNEL_STATE_POD);

    core::MemoryBufferPOD *inst_buf = mem.get_buffer(inst_buf_id);
    const core::MemoryBufferPOD *vis_buf  = mem.get_buffer(vis_buf_id);
    const core::MemoryBufferPOD *pool_buf = mem.get_buffer(pool_buf_id);
    const core::MemoryBufferPOD *st_buf   = mem.get_buffer(st_buf_id);

    if (!inst_buf || !inst_buf->master_block_ptr || !vis_buf || !vis_buf->master_block_ptr || !pool_buf || !pool_buf->master_block_ptr) {
        return 0u;
    }

    auto *instances     = reinterpret_cast<core::InstanceTransformPOD *>(inst_buf->master_block_ptr + inst_buf->memory_offset);
    const auto *vis_idx = reinterpret_cast<const uint32_t *>(vis_buf->master_block_ptr + vis_buf->memory_offset);
    const auto *pools   = reinterpret_cast<const core::InstancePoolPOD *>(pool_buf->master_block_ptr + pool_buf->memory_offset);
    const auto *states  = (st_buf && st_buf->master_block_ptr)
        ? reinterpret_cast<const core::StreamingCellChannelStatePOD *>(st_buf->master_block_ptr + st_buf->memory_offset)
        : nullptr;

    const size_t inst_cap = static_cast<size_t>(std::max<int64_t>(0, inst_buf->current_count));
    const size_t vis_cnt  = static_cast<size_t>(std::max<int64_t>(0, vis_buf->current_count));
    const size_t pool_cnt = std::min<size_t>(render_slots_.size(), static_cast<size_t>(std::max<int64_t>(0, pool_buf->current_count)));
    const size_t st_cap   = st_buf ? static_cast<size_t>(std::max<int64_t>(0, st_buf->current_count)) : 0u;
    const uint32_t n_ch   = std::max<uint32_t>(1u, static_cast<uint32_t>(dod_->kernel().channels().size()));
    const uint32_t ch     = (attached_channel_id_ < n_ch) ? attached_channel_id_ : 0u;

    const uint32_t ch_buf_id = attached_desc_.buffer_id;
    const bool uses_paged    = (attached_desc_.layout_type == static_cast<uint16_t>(core::BufferLayoutType::PAGED)) &&
                               (ch_buf_id != core::INVALID_ID);

    std::vector<godot::PackedFloat32Array> mirror_buffers[core::WS_MAX_RENDER_LODS];
    std::vector<int32_t> mirror_visible[core::WS_MAX_RENDER_LODS];
    for (uint32_t lod = 0u; lod < core::WS_MAX_RENDER_LODS; ++lod) {
        mirror_buffers[lod].resize(pool_cnt);
        mirror_visible[lod].assign(pool_cnt, 0);
        for (size_t p = 0u; p < pool_cnt; ++p) {
            const godot::Ref<godot::MultiMesh> &mm = render_slots_[p].mirror_multimeshes[lod];
            if (mm.is_valid()) {
                mirror_buffers[lod][p] = mm->get_buffer();
                mirror_visible[lod][p] = mm->get_visible_instance_count();
            }
        }
    }

    uint32_t cursors[core::WS_MAX_INSTANCE_POOLS][core::WS_MAX_RENDER_LODS]{};
    uint32_t updated = 0u;

    for (size_t v = 0u; v < vis_cnt; ++v) {
        const uint32_t idx = vis_idx[v];
        if (idx >= inst_cap) continue;
        core::InstanceTransformPOD &inst = instances[idx];
        if ((inst.flags & core::WS_INSTANCE_FLAG_HLOD_PROXY) != 0u) continue;
        if (inst.pool_id >= pool_cnt || inst.pool_id >= core::WS_MAX_INSTANCE_POOLS) continue;

        uint8_t tier = 0u;
        if (states && inst.cell_slot != core::INVALID_ID) {
            const size_t st_idx = static_cast<size_t>(inst.cell_slot) * n_ch + ch;
            if (st_idx < st_cap && states[st_idx].current_tier != core::STREAMING_INVALID_TIER) {
                tier = states[st_idx].current_tier;
            }
        }
        const uint8_t max_lod = static_cast<uint8_t>(std::clamp<uint32_t>(pools[inst.pool_id].lod_count, 1u, core::WS_MAX_RENDER_LODS) - 1u);
        const uint8_t lod     = std::min<uint8_t>(tier, max_lod);

        const int32_t m_idx = static_cast<int32_t>(cursors[inst.pool_id][lod]++);
        if (m_idx >= mirror_visible[lod][inst.pool_id]) continue;

        const godot::PackedFloat32Array &mbuf = mirror_buffers[lod][inst.pool_id];
        const int64_t float_off = static_cast<int64_t>(m_idx) * 12;
        if (float_off + 12 <= mbuf.size()) {
            std::memcpy(inst.xform, mbuf.ptr() + float_off, 12u * sizeof(float));
            inst.flags |= core::WS_INSTANCE_FLAG_DIRTY;
            if (uses_paged && inst.cell_slot != core::INVALID_ID) {
                mem.mark_page_dirty(ch_buf_id, inst.cell_slot, true);
            }
            ++updated;
        }
    }

    if (updated > 0u) {
        on_frame_render_sync(attached_channel_id_, mem);
    }
    return updated;
}

} // namespace ideam::godot_ext

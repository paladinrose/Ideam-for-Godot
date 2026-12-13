#include "godot/world_streaming/particle_channel_handler.h"

#include "core/memory/memory_manager_dod.h"
#include "core/world_streaming/world_streaming_dod_common.h"
#include "godot/tools/tool_registry.h"
#include "godot/world_streaming/world_streaming_dod.h"

#include <godot_cpp/classes/gpu_particles3d.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <limits>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::Transform3D transform_from_xform12(const float p_x[12]) noexcept {
    godot::Basis b(
        p_x[0], p_x[1], p_x[2],
        p_x[4], p_x[5], p_x[6],
        p_x[8], p_x[9], p_x[10]
    );
    return godot::Transform3D(b, godot::Vector3(p_x[3], p_x[7], p_x[11]));
}

void xform12_from_transform(const godot::Transform3D &p_xf, float r_x[12]) noexcept {
    r_x[0] = p_xf.basis.rows[0].x; r_x[1] = p_xf.basis.rows[0].y; r_x[2]  = p_xf.basis.rows[0].z; r_x[3]  = p_xf.origin.x;
    r_x[4] = p_xf.basis.rows[1].x; r_x[5] = p_xf.basis.rows[1].y; r_x[6]  = p_xf.basis.rows[1].z; r_x[7]  = p_xf.origin.y;
    r_x[8] = p_xf.basis.rows[2].x; r_x[9] = p_xf.basis.rows[2].y; r_x[10] = p_xf.basis.rows[2].z; r_x[11] = p_xf.origin.z;
}

} // namespace

ParticleChannelHandler::~ParticleChannelHandler() {
    _release_render_resources();
}

void ParticleChannelHandler::set_owner_node(godot::Node3D *p_owner) noexcept {
    owner_node_id_ = p_owner ? p_owner->get_instance_id() : 0u;
}

godot::Node3D *ParticleChannelHandler::_resolve_owner_node() const {
    if (owner_node_id_ == 0u) return nullptr;
    return godot::Object::cast_to<godot::Node3D>(godot::ObjectDB::get_instance(owner_node_id_));
}

void ParticleChannelHandler::set_pools(const std::vector<godot::Ref<ParticleStreamPoolResource>> &p_pools) {
    pools_ = p_pools;
    if (attached_ && dod_) {
        std::vector<core::ParticlePoolPOD> pods;
        const size_t n = std::min<size_t>(pools_.size(), core::WS_MAX_PARTICLE_POOLS);
        pods.reserve(n);
        for (size_t i = 0u; i < n; ++i) {
            if (pools_[i].is_valid()) {
                pods.push_back(pools_[i]->to_pool_pod(static_cast<uint16_t>(i)));
            } else {
                pods.push_back(core::ParticlePoolPOD{});
            }
        }
        dod_->stage_particle_pools(pods);
    }
    _release_render_resources();
}

void ParticleChannelHandler::set_editor_mirror_enabled(bool p_enabled) {
    if (editor_mirror_enabled_ == p_enabled) return;
    editor_mirror_enabled_ = p_enabled;
    _release_render_resources();
}

void ParticleChannelHandler::_release_render_resources() {
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    for (EmitterRenderSlot &slot : emitter_slots_) {
        if (rs) {
            if (slot.instance_rid.is_valid()) {
                rs->free_rid(slot.instance_rid);
                slot.instance_rid = godot::RID();
            }
            if (slot.particles_rid.is_valid()) {
                rs->free_rid(slot.particles_rid);
                slot.particles_rid = godot::RID();
            }
        }
        if (slot.mirror_node_id != 0u) {
            if (auto *gp = godot::Object::cast_to<godot::GPUParticles3D>(
                    godot::ObjectDB::get_instance(slot.mirror_node_id))) {
                if (godot::Node *parent = gp->get_parent()) {
                    parent->remove_child(gp);
                }
                gp->queue_free();
            }
            slot.mirror_node_id = 0u;
        }
    }
    emitter_slots_.clear();
}

void ParticleChannelHandler::_configure_emitter_slot(size_t p_idx, uint16_t p_pool_id) {
    if (p_idx >= emitter_slots_.size() || p_pool_id >= pools_.size()) return;
    const godot::Ref<ParticleStreamPoolResource> &pool = pools_[p_pool_id];
    if (pool.is_null()) return;

    EmitterRenderSlot &slot    = emitter_slots_[p_idx];
    slot.pool_id               = p_pool_id;
    slot.applied_tier          = core::STREAMING_INVALID_TIER;
    slot.applied_emitting      = false;

    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    godot::Node3D *owner       = _resolve_owner_node();
    godot::RID scenario;
    if (owner && owner->is_inside_tree() && owner->get_world_3d().is_valid()) {
        scenario = owner->get_world_3d()->get_scenario();
    }

    const godot::Ref<godot::Material> proc_mat      = pool->get_process_material();
    const godot::TypedArray<godot::Mesh> lod_meshes = pool->get_lod_draw_pass_meshes();
    godot::Ref<godot::Mesh> pass0_mesh;
    if (!lod_meshes.is_empty()) {
        pass0_mesh = lod_meshes[0];
    }

    if (rs && !slot.particles_rid.is_valid()) {
        slot.particles_rid = rs->particles_create();
        rs->particles_set_mode(slot.particles_rid, godot::RenderingServer::PARTICLES_MODE_3D);
        rs->particles_set_amount(slot.particles_rid, pool->get_particle_amount());
        rs->particles_set_lifetime(slot.particles_rid, pool->get_lifetime());
        rs->particles_set_emitting(slot.particles_rid, false);
        if (proc_mat.is_valid()) {
            rs->particles_set_process_material(slot.particles_rid, proc_mat->get_rid());
        }
        rs->particles_set_draw_passes(slot.particles_rid, pass0_mesh.is_valid() ? 1 : 0);
        if (pass0_mesh.is_valid()) {
            rs->particles_set_draw_pass_mesh(slot.particles_rid, 0, pass0_mesh->get_rid());
        }

        slot.instance_rid = rs->instance_create();
        rs->instance_set_base(slot.instance_rid, slot.particles_rid);
        if (scenario.is_valid()) {
            rs->instance_set_scenario(slot.instance_rid, scenario);
        }
        rs->instance_set_visible(slot.instance_rid, false);
    }

    if (editor_mirror_enabled_ && owner && slot.mirror_node_id == 0u) {
        auto *gp = memnew(godot::GPUParticles3D);
        gp->set_name("__IdeamMirror_Particle_" + godot::String::num_int64(static_cast<int64_t>(p_idx)));
        gp->set_amount(pool->get_particle_amount());
        gp->set_lifetime(pool->get_lifetime());
        gp->set_emitting(false);
        if (proc_mat.is_valid()) {
            gp->set_process_material(proc_mat);
        }
        gp->set_draw_passes(pass0_mesh.is_valid() ? 1 : 0);
        if (pass0_mesh.is_valid()) {
            gp->set_draw_pass_mesh(0, pass0_mesh);
        }
        owner->add_child(gp);
        slot.mirror_node_id = gp->get_instance_id();
    }
}

void ParticleChannelHandler::_sync_emitter_slot_count(size_t p_count) {
    if (emitter_slots_.size() == p_count) return;
    if (p_count < emitter_slots_.size()) {
        godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
        for (size_t i = p_count; i < emitter_slots_.size(); ++i) {
            if (rs) {
                if (emitter_slots_[i].instance_rid.is_valid()) rs->free_rid(emitter_slots_[i].instance_rid);
                if (emitter_slots_[i].particles_rid.is_valid()) rs->free_rid(emitter_slots_[i].particles_rid);
            }
            if (emitter_slots_[i].mirror_node_id != 0u) {
                if (auto *gp = godot::Object::cast_to<godot::GPUParticles3D>(
                        godot::ObjectDB::get_instance(emitter_slots_[i].mirror_node_id))) {
                    if (godot::Node *parent = gp->get_parent()) parent->remove_child(gp);
                    gp->queue_free();
                }
            }
        }
    }
    emitter_slots_.resize(p_count);
}

void ParticleChannelHandler::on_channel_attached(
    const core::StreamingChannelDescPOD &p_desc,
    core::MemoryManagerDOD &p_memory
) {
    (void)p_memory;
    attached_channel_id_ = p_desc.channel_id;
    attached_desc_       = p_desc;
    attached_            = true;
    if (dod_) {
        dod_->initialize_render_buffers();
        std::vector<core::ParticlePoolPOD> pods;
        const size_t n = std::min<size_t>(pools_.size(), core::WS_MAX_PARTICLE_POOLS);
        pods.reserve(n);
        for (size_t i = 0u; i < n; ++i) {
            pods.push_back(pools_[i].is_valid() ? pools_[i]->to_pool_pod(static_cast<uint16_t>(i)) : core::ParticlePoolPOD{});
        }
        dod_->stage_particle_pools(pods);
    }
}

void ParticleChannelHandler::on_channel_detached(uint32_t p_channel_id) {
    if (p_channel_id == attached_channel_id_ || attached_channel_id_ == core::INVALID_ID) {
        attached_            = false;
        attached_channel_id_ = core::INVALID_ID;
        _release_render_resources();
    }
}

void ParticleChannelHandler::process_requests(
    uint32_t p_channel_id,
    std::span<const core::StreamingRequestPOD> p_requests,
    std::vector<core::StreamingCompletionPOD> &r_completions,
    core::MemoryManagerDOD &p_memory
) {
    const uint32_t ch_buf_id = attached_desc_.buffer_id;
    const bool uses_paged    = (attached_desc_.layout_type == static_cast<uint16_t>(core::BufferLayoutType::PAGED)) &&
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
            if (req.op_kind == static_cast<uint8_t>(core::StreamingOpKind::LOAD)) {
                if (!p_memory.is_page_resident(ch_buf_id, req.page_or_tile_index)) {
                    if (!p_memory.commit_page(ch_buf_id, req.page_or_tile_index, /*p_zero_init=*/true)) {
                        comp.status_code = static_cast<uint8_t>(core::StreamingStatusCode::OUT_OF_BUDGET);
                    }
                }
            } else if (req.op_kind == static_cast<uint8_t>(core::StreamingOpKind::UNLOAD)) {
                p_memory.evict_page(ch_buf_id, req.page_or_tile_index, /*p_allow_dirty=*/true);
                comp.achieved_tier = core::STREAMING_INVALID_TIER;
            }
        } else if (req.op_kind == static_cast<uint8_t>(core::StreamingOpKind::UNLOAD)) {
            comp.achieved_tier = core::STREAMING_INVALID_TIER;
        }

        r_completions.push_back(comp);
    }
}

void ParticleChannelHandler::on_frame_render_sync(uint32_t p_channel_id, core::MemoryManagerDOD &p_memory) {
    (void)p_channel_id;
    if (!dod_ || !dod_->has_render_buffers() || pools_.empty()) return;

    dod_->execute_pipeline_direct(core::WS_STAGE_8_PARTICLE_LOD_EVAL);

    const uint32_t em_buf_id = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::PARTICLE_EMITTER_POD);
    const core::MemoryBufferPOD *em_buf = p_memory.get_buffer(em_buf_id);
    if (!em_buf || !em_buf->master_block_ptr || em_buf->current_count <= 0) {
        return;
    }

    const auto *emitters = reinterpret_cast<const core::ParticleEmitterPOD *>(em_buf->master_block_ptr + em_buf->memory_offset);
    const size_t n_emitters = static_cast<size_t>(em_buf->current_count);
    _sync_emitter_slot_count(n_emitters);

    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    const std::vector<ToolServiceHook> ext_hooks = ToolRegistry::get_singleton().get_services(
        godot::StringName(core::STREAMING_VFX_PARTICLE_EXT_SERVICE_ID)
    );

    for (size_t i = 0u; i < n_emitters; ++i) {
        const core::ParticleEmitterPOD &em = emitters[i];
        if (em.pool_id >= pools_.size() || pools_[em.pool_id].is_null()) continue;

        EmitterRenderSlot &slot = emitter_slots_[i];
        if (!slot.particles_rid.is_valid() || slot.pool_id != em.pool_id) {
            _configure_emitter_slot(i, em.pool_id);
        }

        const godot::Ref<ParticleStreamPoolResource> &pool = pools_[em.pool_id];
        const godot::TypedArray<godot::Mesh> lod_meshes    = pool->get_lod_draw_pass_meshes();
        const godot::Transform3D xf                        = transform_from_xform12(em.xform);
        const bool emitting = (em.flags & core::WS_PARTICLE_FLAG_EMITTING) != 0u;

        if (editor_mirror_enabled_) {
            if (rs && slot.instance_rid.is_valid()) {
                rs->instance_set_visible(slot.instance_rid, false);
            }
            if (auto *gp = godot::Object::cast_to<godot::GPUParticles3D>(
                    godot::ObjectDB::get_instance(slot.mirror_node_id))) {
                gp->set_global_transform(xf);
                gp->set_visible(emitting);
                gp->set_emitting(emitting);
                gp->set_amount_ratio(em.amount_ratio);
                if (emitting && em.prewarm_seconds > 0.0f && !slot.applied_emitting) {
                    gp->set_pre_process_time(em.prewarm_seconds);
                }
                if (em.active_tier != slot.applied_tier && em.active_tier < lod_meshes.size()) {
                    godot::Ref<godot::Mesh> m = lod_meshes[static_cast<int>(em.active_tier)];
                    if (m.is_valid()) {
                        gp->set_draw_pass_mesh(0, m);
                    }
                }
            }
        } else if (rs && slot.particles_rid.is_valid() && slot.instance_rid.is_valid()) {
            rs->instance_set_transform(slot.instance_rid, xf);
            rs->instance_set_visible(slot.instance_rid, emitting);
            rs->particles_set_emitting(slot.particles_rid, emitting);
            rs->particles_set_amount_ratio(slot.particles_rid, em.amount_ratio);

            if (emitting && em.prewarm_seconds > 0.0f && !slot.applied_emitting) {
                rs->particles_set_pre_process_time(slot.particles_rid, em.prewarm_seconds);
            }
            if (em.active_tier != slot.applied_tier && em.active_tier < lod_meshes.size()) {
                godot::Ref<godot::Mesh> m = lod_meshes[static_cast<int>(em.active_tier)];
                if (m.is_valid()) {
                    rs->particles_set_draw_passes(slot.particles_rid, 1);
                    rs->particles_set_draw_pass_mesh(slot.particles_rid, 0, m->get_rid());
                }
            }
        }

        slot.applied_tier     = em.active_tier;
        slot.applied_emitting = emitting;

        for (const ToolServiceHook &hook : ext_hooks) {
            if (hook.service_ptr) {
                static_cast<IParticleStreamingExtension *>(hook.service_ptr)->on_particle_emitter_sync(
                    static_cast<uint32_t>(i),
                    em,
                    slot.particles_rid
                );
            }
        }
    }
}

uint32_t ParticleChannelHandler::sync_editor_mirror_writeback() {
    if (!dod_ || !dod_->memory_manager() || !dod_->has_render_buffers()) {
        return 0u;
    }

    core::MemoryManagerDOD &mem = *dod_->memory_manager();
    const uint32_t em_buf_id    = dod_->get_render_buffer_id(core::WorldStreamingRenderBufferSlot::PARTICLE_EMITTER_POD);
    core::MemoryBufferPOD *em_buf = mem.get_buffer(em_buf_id);
    if (!em_buf || !em_buf->master_block_ptr || em_buf->current_count <= 0) {
        return 0u;
    }

    auto *emitters = reinterpret_cast<core::ParticleEmitterPOD *>(em_buf->master_block_ptr + em_buf->memory_offset);
    const size_t n = std::min<size_t>(emitter_slots_.size(), static_cast<size_t>(em_buf->current_count));
    const uint32_t ch_buf_id = attached_desc_.buffer_id;
    const bool uses_paged    = (attached_desc_.layout_type == static_cast<uint16_t>(core::BufferLayoutType::PAGED)) &&
                               (ch_buf_id != core::INVALID_ID);

    uint32_t updated = 0u;
    for (size_t i = 0u; i < n; ++i) {
        if (emitter_slots_[i].mirror_node_id == 0u) continue;
        if (auto *gp = godot::Object::cast_to<godot::GPUParticles3D>(
                godot::ObjectDB::get_instance(emitter_slots_[i].mirror_node_id))) {
            xform12_from_transform(gp->get_global_transform(), emitters[i].xform);
            emitters[i].flags |= core::WS_PARTICLE_FLAG_DIRTY;
            if (uses_paged && emitters[i].cell_slot != core::INVALID_ID) {
                mem.mark_page_dirty(ch_buf_id, emitters[i].cell_slot, true);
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

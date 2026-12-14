#include "godot/vfx/vfx_particle_emitter_3d.h"

#include "core/vfx/vfx_ops.h"
#include "godot/vfx/data_oriented_vfx.h"
#include "godot/vfx/vfx_field_volume_3d.h"

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/gpu_particles3d.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void VfxParticleEmitter3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &VfxParticleEmitter3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &VfxParticleEmitter3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_emitting", "emitting"), &VfxParticleEmitter3D::set_emitting);
    ClassDB::bind_method(D_METHOD("is_emitting"), &VfxParticleEmitter3D::is_emitting);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "emitting"), "set_emitting", "is_emitting");

    ClassDB::bind_method(D_METHOD("set_auto_process", "auto_process"), &VfxParticleEmitter3D::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &VfxParticleEmitter3D::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_world_space", "world_space"), &VfxParticleEmitter3D::set_world_space);
    ClassDB::bind_method(D_METHOD("get_world_space"), &VfxParticleEmitter3D::get_world_space);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "world_space"), "set_world_space", "get_world_space");

    ClassDB::bind_method(D_METHOD("set_max_particles", "max_particles"), &VfxParticleEmitter3D::set_max_particles);
    ClassDB::bind_method(D_METHOD("get_max_particles"), &VfxParticleEmitter3D::get_max_particles);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_particles", PROPERTY_HINT_RANGE, "1,65536,1"), "set_max_particles", "get_max_particles");

    ClassDB::bind_method(D_METHOD("set_amount_ratio", "ratio"), &VfxParticleEmitter3D::set_amount_ratio);
    ClassDB::bind_method(D_METHOD("get_amount_ratio"), &VfxParticleEmitter3D::get_amount_ratio);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "amount_ratio", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_amount_ratio", "get_amount_ratio");

    ClassDB::bind_method(D_METHOD("set_prewarm_seconds", "seconds"), &VfxParticleEmitter3D::set_prewarm_seconds);
    ClassDB::bind_method(D_METHOD("get_prewarm_seconds"), &VfxParticleEmitter3D::get_prewarm_seconds);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "prewarm_seconds", PROPERTY_HINT_RANGE, "0.0,10.0,0.05,or_greater"), "set_prewarm_seconds", "get_prewarm_seconds");

    ClassDB::bind_method(D_METHOD("set_profile", "profile"), &VfxParticleEmitter3D::set_profile);
    ClassDB::bind_method(D_METHOD("get_profile"), &VfxParticleEmitter3D::get_profile);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "profile", PROPERTY_HINT_RESOURCE_TYPE, "VfxParticleProfileResource"), "set_profile", "get_profile");

    ClassDB::bind_method(D_METHOD("set_particle_mesh", "mesh"), &VfxParticleEmitter3D::set_particle_mesh);
    ClassDB::bind_method(D_METHOD("get_particle_mesh"), &VfxParticleEmitter3D::get_particle_mesh);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "particle_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_particle_mesh", "get_particle_mesh");

    ClassDB::bind_method(D_METHOD("set_particle_material", "material"), &VfxParticleEmitter3D::set_particle_material);
    ClassDB::bind_method(D_METHOD("get_particle_material"), &VfxParticleEmitter3D::get_particle_material);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "particle_material", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_particle_material", "get_particle_material");

    ClassDB::bind_method(D_METHOD("set_field_volume_path", "path"), &VfxParticleEmitter3D::set_field_volume_path);
    ClassDB::bind_method(D_METHOD("get_field_volume_path"), &VfxParticleEmitter3D::get_field_volume_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "field_volume_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "VfxFieldVolume3D"), "set_field_volume_path", "get_field_volume_path");

    ClassDB::bind_method(D_METHOD("set_gpu_sub_emitter_path", "path"), &VfxParticleEmitter3D::set_gpu_sub_emitter_path);
    ClassDB::bind_method(D_METHOD("get_gpu_sub_emitter_path"), &VfxParticleEmitter3D::get_gpu_sub_emitter_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "gpu_sub_emitter_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "GPUParticles3D"), "set_gpu_sub_emitter_path", "get_gpu_sub_emitter_path");

    ClassDB::bind_method(D_METHOD("step_simulation", "delta"), &VfxParticleEmitter3D::step_simulation);
    ClassDB::bind_method(D_METHOD("trigger_burst", "count"), &VfxParticleEmitter3D::trigger_burst, DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("clear_particles"), &VfxParticleEmitter3D::clear_particles);
    ClassDB::bind_method(D_METHOD("get_active_particle_count"), &VfxParticleEmitter3D::get_active_particle_count);
    ClassDB::bind_method(D_METHOD("get_particle_positions"), &VfxParticleEmitter3D::get_particle_positions);

    ADD_SIGNAL(MethodInfo("burst_triggered", PropertyInfo(Variant::INT, "spawned_count")));
}

void VfxParticleEmitter3D::_enter_tree() {
    if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
        coord->register_emitter(this);
    }
    _update_process_flag();
}

void VfxParticleEmitter3D::_exit_tree() {
    if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
        coord->unregister_emitter(this);
    }
    coordinator_managed_ = false;
}

void VfxParticleEmitter3D::_ready() {
    pool_.resize(static_cast<size_t>(max_particles_));
    _ensure_render_resources();
    if (prewarm_seconds_ > 0.0f && emitting_ && !prewarmed_once_) {
        prewarmed_once_ = true;
        const int steps = std::clamp<int>(static_cast<int>(std::ceil(prewarm_seconds_ / 0.0333f)), 1, 60);
        const float dt = prewarm_seconds_ / static_cast<float>(steps);
        for (int s = 0; s < steps; ++s) {
            (void)step_simulation(dt);
        }
    }
    _update_process_flag();
}

void VfxParticleEmitter3D::_process(double p_delta) {
    if (!enabled_ || !auto_process_ || coordinator_managed_) {
        return;
    }
    (void)step_simulation(static_cast<float>(p_delta));
}

void VfxParticleEmitter3D::_update_process_flag() {
    if (!is_inside_tree()) {
        return;
    }
    set_process(enabled_ && auto_process_ && !coordinator_managed_);
}

void VfxParticleEmitter3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _update_process_flag();
}

void VfxParticleEmitter3D::set_emitting(bool p_emitting) { emitting_ = p_emitting; }
void VfxParticleEmitter3D::set_auto_process(bool p_auto) {
    auto_process_ = p_auto;
    _update_process_flag();
}
void VfxParticleEmitter3D::set_world_space(bool p_world) { world_space_ = p_world; }

void VfxParticleEmitter3D::set_max_particles(int32_t p_max) {
    max_particles_ = std::clamp<int32_t>(p_max, 1, 65536);
    if (is_inside_tree()) {
        pool_.resize(static_cast<size_t>(max_particles_));
        if (multimesh_.is_valid()) {
            multimesh_->set_instance_count(max_particles_);
        }
    }
}

void VfxParticleEmitter3D::set_amount_ratio(float p_ratio) { amount_ratio_ = std::clamp(p_ratio, 0.0f, 1.0f); }
void VfxParticleEmitter3D::set_prewarm_seconds(float p_seconds) { prewarm_seconds_ = std::max(0.0f, p_seconds); }
void VfxParticleEmitter3D::set_profile(const godot::Ref<VfxParticleProfileResource> &p_profile) { profile_ = p_profile; }

void VfxParticleEmitter3D::set_particle_mesh(const godot::Ref<godot::Mesh> &p_mesh) {
    particle_mesh_ = p_mesh;
    if (multimesh_.is_valid() && particle_mesh_.is_valid()) {
        multimesh_->set_mesh(particle_mesh_);
    }
}

void VfxParticleEmitter3D::set_particle_material(const godot::Ref<godot::Material> &p_mat) {
    particle_material_ = p_mat;
    if (multimesh_node_id_.is_valid()) {
        if (auto *mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(godot::ObjectDB::get_instance(multimesh_node_id_))) {
            mmi->set_material_override(particle_material_);
        }
    }
}

void VfxParticleEmitter3D::set_field_volume_path(const godot::NodePath &p_path) { field_volume_path_ = p_path; }
void VfxParticleEmitter3D::set_gpu_sub_emitter_path(const godot::NodePath &p_path) { gpu_sub_emitter_path_ = p_path; }

void VfxParticleEmitter3D::set_coordinator_managed(bool p_managed) {
    coordinator_managed_ = p_managed;
    _update_process_flag();
}

void VfxParticleEmitter3D::_ensure_render_resources() {
    if (!is_inside_tree()) {
        return;
    }
    auto *mmi = multimesh_node_id_.is_valid()
        ? godot::Object::cast_to<godot::MultiMeshInstance3D>(godot::ObjectDB::get_instance(multimesh_node_id_))
        : nullptr;
    if (!mmi) {
        mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(get_node_or_null("VfxParticleMultiMesh"));
        if (!mmi) {
            mmi = memnew(godot::MultiMeshInstance3D);
            mmi->set_name("VfxParticleMultiMesh");
            add_child(mmi);
            mmi->set_owner(nullptr);
        }
        multimesh_node_id_ = godot::ObjectID(mmi->get_instance_id());
    }

    if (!multimesh_.is_valid()) {
        multimesh_.instantiate();
        multimesh_->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        multimesh_->set_use_colors(true);
        multimesh_->set_instance_count(max_particles_);
        multimesh_->set_visible_instance_count(0);
    }
    if (particle_mesh_.is_valid()) {
        multimesh_->set_mesh(particle_mesh_);
    } else if (!multimesh_->get_mesh().is_valid()) {
        godot::Ref<godot::BoxMesh> fallback;
        fallback.instantiate();
        fallback->set_size(godot::Vector3(0.2f, 0.2f, 0.2f));
        multimesh_->set_mesh(fallback);
    }

    mmi->set_multimesh(multimesh_);
    mmi->set_as_top_level(world_space_);
    if (world_space_) {
        mmi->set_global_transform(godot::Transform3D());
    } else {
        mmi->set_transform(godot::Transform3D());
    }
    if (particle_material_.is_valid()) {
        mmi->set_material_override(particle_material_);
    }
}

void VfxParticleEmitter3D::_upload_multimesh() {
    if (!multimesh_.is_valid()) {
        return;
    }
    if (multimesh_->get_instance_count() != max_particles_) {
        multimesh_->set_instance_count(max_particles_);
    }
    if (auto *mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(godot::ObjectDB::get_instance(multimesh_node_id_))) {
        mmi->set_as_top_level(world_space_);
        if (world_space_) {
            mmi->set_global_transform(godot::Transform3D());
        } else {
            mmi->set_transform(godot::Transform3D());
        }
    }

    int32_t vis_idx = 0;
    const size_t cap = pool_.alive_flags.size();
    for (size_t i = 0u; i < cap && vis_idx < max_particles_; ++i) {
        if (pool_.alive_flags[i] == 0u) {
            continue;
        }
        const float s = std::max(0.0001f, pool_.scale[i]);
        const godot::Transform3D xf(
            godot::Basis().scaled(godot::Vector3(s, s, s)),
            godot::Vector3(pool_.pos_xyz3[i * 3u + 0u], pool_.pos_xyz3[i * 3u + 1u], pool_.pos_xyz3[i * 3u + 2u])
        );
        const godot::Color col(
            pool_.color_rgba4[i * 4u + 0u],
            pool_.color_rgba4[i * 4u + 1u],
            pool_.color_rgba4[i * 4u + 2u],
            pool_.color_rgba4[i * 4u + 3u]
        );
        multimesh_->set_instance_transform(vis_idx, xf);
        multimesh_->set_instance_color(vis_idx, col);
        ++vis_idx;
    }
    multimesh_->set_visible_instance_count(vis_idx);
}

int32_t VfxParticleEmitter3D::step_simulation(float p_delta) {
    return step_simulation_with_dod(p_delta, nullptr);
}

int32_t VfxParticleEmitter3D::step_simulation_with_dod(float p_delta, VfxDOD *p_opt_dod) {
    if (!enabled_ || !is_inside_tree()) {
        return 0;
    }
    if (pool_.alive_flags.size() != static_cast<size_t>(max_particles_)) {
        pool_.resize(static_cast<size_t>(max_particles_));
    }
    _ensure_render_resources();

    const godot::Vector3 spawn_origin = world_space_ ? get_global_position() : godot::Vector3();
    uint32_t flags = core::vfx_emitter_flags::ENABLED;
    if (emitting_) flags |= core::vfx_emitter_flags::EMITTING;
    if (world_space_) flags |= core::vfx_emitter_flags::WORLD_SPACE;

    VfxFieldVolume3D *field_vol = (!field_volume_path_.is_empty())
        ? godot::Object::cast_to<VfxFieldVolume3D>(get_node_or_null(field_volume_path_))
        : nullptr;
    if (field_vol && field_vol->is_enabled() && !field_vol->get_velocity_grid_data().empty()) {
        flags |= core::vfx_emitter_flags::USE_CURL_FIELD;
    }

    core::VfxEmitterConfigPOD cfg{};
    if (profile_.is_valid()) {
        cfg = profile_->to_config_pod(spawn_origin, flags);
    } else {
        cfg.origin[0] = static_cast<float>(spawn_origin.x);
        cfg.origin[1] = static_cast<float>(spawn_origin.y);
        cfg.origin[2] = static_cast<float>(spawn_origin.z);
        cfg.flags     = flags;
    }

    uint32_t spawn_budget = 0u;
    if (emitting_ && amount_ratio_ > 0.0f && p_delta > 0.0f) {
        spawn_accumulator_ += cfg.spawn_rate * amount_ratio_ * p_delta;
        spawn_budget = static_cast<uint32_t>(std::floor(spawn_accumulator_));
        spawn_accumulator_ -= static_cast<float>(spawn_budget);
    }

    core::VfxFieldGridDescPOD field_desc{};
    const float *field_ptr = nullptr;
    const core::VfxFieldGridDescPOD *field_desc_ptr = nullptr;
    if ((flags & core::vfx_emitter_flags::USE_CURL_FIELD) != 0u && field_vol) {
        field_desc     = field_vol->build_grid_desc_pod();
        field_ptr      = field_vol->get_velocity_grid_data().data();
        field_desc_ptr = &field_desc;
    }

    uint32_t spawned = 0u;
    uint32_t expired = 0u;
    if (p_opt_dod) {
        p_opt_dod->step_particle_pool(pool_, cfg, p_delta, spawn_budget, field_ptr, field_desc_ptr, spawned, expired);
    } else {
        core::vfx::step_particle_pool_batch(
            cfg,
            p_delta,
            spawn_budget,
            pool_.spawn_cursor,
            pool_.alive_flags.size(),
            pool_.alive_flags.data(),
            pool_.pos_xyz3.data(),
            pool_.vel_xyz3.data(),
            pool_.age_life_xy2.data(),
            pool_.scale.data(),
            pool_.color_rgba4.data(),
            field_ptr,
            field_desc_ptr,
            pool_.active_count,
            spawned,
            expired
        );
    }
    last_spawned_count_ = spawned;
    last_expired_count_ = expired;
    last_gpu_sub_emits_ = 0u;

    // Optional RenderingServer GPUParticles3D sub-emission bridge on newly spawned particles
    if (spawned > 0u && !gpu_sub_emitter_path_.is_empty()) {
        if (auto *gp = godot::Object::cast_to<godot::GPUParticles3D>(get_node_or_null(gpu_sub_emitter_path_))) {
            if (godot::RenderingServer *rs = godot::RenderingServer::get_singleton()) {
                const godot::RID base_rid = gp->get_base();
                if (base_rid.is_valid()) {
                    const size_t cap = pool_.alive_flags.size();
                    for (size_t i = 0u; i < cap && last_gpu_sub_emits_ < spawned; ++i) {
                        if (pool_.alive_flags[i] != 0u && pool_.age_life_xy2[i * 2u] <= p_delta + 1e-4f) {
                            const godot::Transform3D xf(
                                godot::Basis(),
                                godot::Vector3(pool_.pos_xyz3[i * 3u + 0u], pool_.pos_xyz3[i * 3u + 1u], pool_.pos_xyz3[i * 3u + 2u])
                            );
                            const godot::Vector3 vel(pool_.vel_xyz3[i * 3u + 0u], pool_.vel_xyz3[i * 3u + 1u], pool_.vel_xyz3[i * 3u + 2u]);
                            const godot::Color col(pool_.color_rgba4[i * 4u + 0u], pool_.color_rgba4[i * 4u + 1u], pool_.color_rgba4[i * 4u + 2u], pool_.color_rgba4[i * 4u + 3u]);
                            rs->particles_emit(base_rid, xf, vel, col, godot::Color(), 1u | 4u | 8u);
                            ++last_gpu_sub_emits_;
                        }
                    }
                }
            }
        }
    }

    _upload_multimesh();
    return static_cast<int32_t>(pool_.active_count);
}

int32_t VfxParticleEmitter3D::trigger_burst(int32_t p_count) {
    if (!is_inside_tree()) {
        return 0;
    }
    if (pool_.alive_flags.size() != static_cast<size_t>(max_particles_)) {
        pool_.resize(static_cast<size_t>(max_particles_));
    }
    _ensure_render_resources();

    const uint32_t count = static_cast<uint32_t>(
        (p_count >= 0) ? p_count : (profile_.is_valid() ? profile_->get_burst_count() : 16)
    );
    const godot::Vector3 spawn_origin = world_space_ ? get_global_position() : godot::Vector3();
    uint32_t flags = core::vfx_emitter_flags::ENABLED | core::vfx_emitter_flags::EMITTING;
    if (world_space_) flags |= core::vfx_emitter_flags::WORLD_SPACE;

    core::VfxEmitterConfigPOD cfg = profile_.is_valid()
        ? profile_->to_config_pod(spawn_origin, flags)
        : core::VfxEmitterConfigPOD{};
    if (!profile_.is_valid()) {
        cfg.origin[0] = static_cast<float>(spawn_origin.x);
        cfg.origin[1] = static_cast<float>(spawn_origin.y);
        cfg.origin[2] = static_cast<float>(spawn_origin.z);
        cfg.flags     = flags;
    }

    uint32_t spawned = 0u;
    uint32_t expired = 0u;
    core::vfx::step_particle_pool_batch(
        cfg,
        0.0f,
        count,
        pool_.spawn_cursor,
        pool_.alive_flags.size(),
        pool_.alive_flags.data(),
        pool_.pos_xyz3.data(),
        pool_.vel_xyz3.data(),
        pool_.age_life_xy2.data(),
        pool_.scale.data(),
        pool_.color_rgba4.data(),
        nullptr,
        nullptr,
        pool_.active_count,
        spawned,
        expired
    );
    last_spawned_count_ = spawned;
    _upload_multimesh();
    emit_signal("burst_triggered", static_cast<int32_t>(spawned));
    return static_cast<int32_t>(spawned);
}

void VfxParticleEmitter3D::clear_particles() {
    pool_.clear();
    spawn_accumulator_ = 0.0f;
    if (multimesh_.is_valid()) {
        multimesh_->set_visible_instance_count(0);
    }
}

godot::PackedVector3Array VfxParticleEmitter3D::get_particle_positions() const {
    godot::PackedVector3Array out;
    const size_t cap = pool_.alive_flags.size();
    for (size_t i = 0u; i < cap; ++i) {
        if (pool_.alive_flags[i] != 0u) {
            out.append(godot::Vector3(
                pool_.pos_xyz3[i * 3u + 0u],
                pool_.pos_xyz3[i * 3u + 1u],
                pool_.pos_xyz3[i * 3u + 2u]
            ));
        }
    }
    return out;
}

} // namespace ideam::godot_ext

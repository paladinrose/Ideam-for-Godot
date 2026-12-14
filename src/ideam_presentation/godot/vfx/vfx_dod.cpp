#include "godot/vfx/vfx_dod.h"

#include "core/vfx/vfx_ops.h"

#include <algorithm>

namespace ideam::godot_ext {

void VfxParticlePoolDOD::resize(size_t p_capacity) {
    alive_flags.assign(p_capacity, 0u);
    pos_xyz3.assign(p_capacity * 3u, 0.0f);
    vel_xyz3.assign(p_capacity * 3u, 0.0f);
    age_life_xy2.assign(p_capacity * 2u, 0.0f);
    scale.assign(p_capacity, 0.0f);
    color_rgba4.assign(p_capacity * 4u, 1.0f);
    spawn_cursor = 0u;
    active_count = 0u;
}

void VfxParticlePoolDOD::clear() noexcept {
    std::fill(alive_flags.begin(), alive_flags.end(), 0u);
    std::fill(scale.begin(), scale.end(), 0.0f);
    active_count = 0u;
}

void VfxDOD::clear() noexcept {
    scratch_verts_xyz3_.clear();
    scratch_uvs_xy2_.clear();
    telemetry_ = core::VfxBatchTelemetryPOD{};
}

void VfxDOD::step_particle_pool(
    VfxParticlePoolDOD &r_pool,
    const core::VfxEmitterConfigPOD &p_cfg,
    float p_delta,
    uint32_t p_spawn_budget,
    const float *p_opt_field_xyz3,
    const core::VfxFieldGridDescPOD *p_opt_field_desc,
    uint32_t &r_out_spawned,
    uint32_t &r_out_expired
) noexcept {
    const size_t cap = r_pool.alive_flags.size();
    core::vfx::step_particle_pool_batch(
        p_cfg,
        p_delta,
        p_spawn_budget,
        r_pool.spawn_cursor,
        cap,
        r_pool.alive_flags.data(),
        r_pool.pos_xyz3.data(),
        r_pool.vel_xyz3.data(),
        r_pool.age_life_xy2.data(),
        r_pool.scale.data(),
        r_pool.color_rgba4.data(),
        p_opt_field_xyz3,
        p_opt_field_desc,
        r_pool.active_count,
        r_out_spawned,
        r_out_expired
    );
}

void VfxDOD::rebuild_field_grid(
    const core::VfxFieldGridDescPOD &p_desc,
    const float *p_opt_potential_xyz3,
    std::vector<float> &r_out_vel_xyz3
) const {
    const size_t voxels = static_cast<size_t>(p_desc.grid_x) * static_cast<size_t>(p_desc.grid_y) * static_cast<size_t>(p_desc.grid_z);
    r_out_vel_xyz3.resize(voxels * 3u);
    core::vfx::generate_curl_noise_field_batch(p_desc, p_opt_potential_xyz3, r_out_vel_xyz3.data());
}

uint32_t VfxDOD::build_trail_ribbon_scratch(
    const core::VfxRibbonConfigPOD &p_cfg,
    const float *p_history_xyz3,
    size_t p_history_point_count
) {
    if (p_cfg.history_steps < 2 || p_cfg.num_trails <= 0) {
        return 0u;
    }
    const size_t max_verts = static_cast<size_t>(p_cfg.num_trails) * static_cast<size_t>(p_cfg.history_steps - 1) * 6u;
    scratch_verts_xyz3_.resize(max_verts * 3u);
    scratch_uvs_xy2_.resize(max_verts * 2u);
    return core::vfx::generate_trail_ribbons_batch(
        p_cfg,
        p_history_xyz3,
        p_history_point_count,
        scratch_verts_xyz3_.data(),
        scratch_uvs_xy2_.data(),
        max_verts
    );
}

} // namespace ideam::godot_ext

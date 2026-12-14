#include "core/vfx/vfx_ops.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::core::vfx {

namespace {

inline void normalize3(float v[3], const float fallback[3]) noexcept {
    const float len_sq = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (len_sq > 1e-10f) {
        const float inv = 1.0f / std::sqrt(len_sq);
        v[0] *= inv;
        v[1] *= inv;
        v[2] *= inv;
    } else {
        v[0] = fallback[0];
        v[1] = fallback[1];
        v[2] = fallback[2];
    }
}

inline void cross3(const float a[3], const float b[3], float r_out[3]) noexcept {
    r_out[0] = a[1] * b[2] - a[2] * b[1];
    r_out[1] = a[2] * b[0] - a[0] * b[2];
    r_out[2] = a[0] * b[1] - a[1] * b[0];
}

inline void eval_advection_vel(
    const float p_pos[3],
    float p_dt,
    AdvectionIntegratorOrder p_order,
    const float *p_field_xyz3,
    const VfxFieldGridDescPOD &p_desc,
    float r_out[3]
) noexcept {
    if (p_order == AdvectionIntegratorOrder::EXPLICIT_EULER) {
        sample_vec3_grid_trilinear(p_field_xyz3, p_desc, p_pos, r_out);
        return;
    }
    float k1[3];
    sample_vec3_grid_trilinear(p_field_xyz3, p_desc, p_pos, k1);
    if (p_order == AdvectionIntegratorOrder::MIDPOINT_RK2) {
        const float mid[3] = {
            p_pos[0] + k1[0] * (0.5f * p_dt),
            p_pos[1] + k1[1] * (0.5f * p_dt),
            p_pos[2] + k1[2] * (0.5f * p_dt)
        };
        sample_vec3_grid_trilinear(p_field_xyz3, p_desc, mid, r_out);
        return;
    }
    const float p2[3] = {p_pos[0] + k1[0] * (0.5f * p_dt), p_pos[1] + k1[1] * (0.5f * p_dt), p_pos[2] + k1[2] * (0.5f * p_dt)};
    float k2[3];
    sample_vec3_grid_trilinear(p_field_xyz3, p_desc, p2, k2);
    const float p3[3] = {p_pos[0] + k2[0] * (0.5f * p_dt), p_pos[1] + k2[1] * (0.5f * p_dt), p_pos[2] + k2[2] * (0.5f * p_dt)};
    float k3[3];
    sample_vec3_grid_trilinear(p_field_xyz3, p_desc, p3, k3);
    const float p4[3] = {p_pos[0] + k3[0] * p_dt, p_pos[1] + k3[1] * p_dt, p_pos[2] + k3[2] * p_dt};
    float k4[3];
    sample_vec3_grid_trilinear(p_field_xyz3, p_desc, p4, k4);
    for (int c = 0; c < 3; ++c) {
        r_out[c] = (k1[c] + 2.0f * k2[c] + 2.0f * k3[c] + k4[c]) * (1.0f / 6.0f);
    }
}

} // namespace

void step_particle_pool_batch(
    const VfxEmitterConfigPOD &p_cfg,
    float p_delta,
    uint32_t p_spawn_budget,
    uint32_t &r_spawn_cursor,
    size_t p_capacity,
    uint8_t *r_alive_flags,
    float *r_pos_xyz3,
    float *r_vel_xyz3,
    float *r_age_life_xy2,
    float *r_scale,
    float *r_color_rgba4,
    const float *p_opt_field_xyz3,
    const VfxFieldGridDescPOD *p_opt_field_desc,
    uint32_t &r_out_active_count,
    uint32_t &r_out_spawned,
    uint32_t &r_out_expired
) noexcept {
    r_out_active_count = 0u;
    r_out_spawned      = 0u;
    r_out_expired      = 0u;

    if (p_capacity == 0u || !r_alive_flags || !r_pos_xyz3 || !r_vel_xyz3 || !r_age_life_xy2) {
        return;
    }

    const float dt = std::clamp(p_delta, 0.0f, 0.1f);
    const bool use_field =
        ((p_cfg.flags & vfx_emitter_flags::USE_CURL_FIELD) != 0u) &&
        p_opt_field_xyz3 != nullptr &&
        p_opt_field_desc != nullptr &&
        ((p_opt_field_desc->flags & vfx_field_flags::ENABLED) != 0u);

    const auto shape = static_cast<ParticleEmitterShape>(p_cfg.shape);
    const auto order = static_cast<AdvectionIntegratorOrder>(p_cfg.integrator_order);
    const float drag_factor = std::max(0.0f, 1.0f - p_cfg.drag * dt);

    uint32_t spawned = 0u;
    for (size_t i = 0u; i < p_capacity; ++i) {
        if (r_alive_flags[i] == 0u) {
            if (spawned < p_spawn_budget) {
                const uint64_t seed =
                    (static_cast<uint64_t>(p_cfg.seed_lo) << 32) ^
                    (static_cast<uint64_t>(r_spawn_cursor++) * 0x9E3779B97F4A7C15ULL) ^
                    static_cast<uint64_t>(i);
                SeedStreamPOD rng(seed);

                const float rx = rng.next_unit_float() * 2.0f - 1.0f;
                const float ry = rng.next_unit_float() * 2.0f - 1.0f;
                const float rz = rng.next_unit_float() * 2.0f - 1.0f;

                float px = p_cfg.origin[0];
                float py = p_cfg.origin[1];
                float pz = p_cfg.origin[2];

                if (shape == ParticleEmitterShape::BOX_EXTENTS) {
                    px += rx * p_cfg.extents[0];
                    py += ry * p_cfg.extents[1];
                    pz += rz * p_cfg.extents[2];
                } else {
                    float dir[3] = {rx, ry, rz};
                    constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};
                    normalize3(dir, kUp);
                    const float radial = std::cbrt(std::max(0.0001f, rng.next_unit_float()));
                    px += dir[0] * p_cfg.extents[0] * radial;
                    py += dir[1] * p_cfg.extents[1] * radial;
                    pz += dir[2] * p_cfg.extents[2] * radial;
                }

                r_pos_xyz3[i * 3u + 0u] = px;
                r_pos_xyz3[i * 3u + 1u] = py;
                r_pos_xyz3[i * 3u + 2u] = pz;

                const float jx = (rng.next_unit_float() * 2.0f - 1.0f) * p_cfg.velocity_spread;
                const float jy = (rng.next_unit_float() * 2.0f - 1.0f) * p_cfg.velocity_spread;
                const float jz = (rng.next_unit_float() * 2.0f - 1.0f) * p_cfg.velocity_spread;

                if (shape == ParticleEmitterShape::DIRECTIONAL_CONE) {
                    r_vel_xyz3[i * 3u + 0u] = p_cfg.initial_velocity[0] + jx;
                    r_vel_xyz3[i * 3u + 1u] = p_cfg.initial_velocity[1] + std::abs(jy);
                    r_vel_xyz3[i * 3u + 2u] = p_cfg.initial_velocity[2] + jz;
                } else {
                    r_vel_xyz3[i * 3u + 0u] = p_cfg.initial_velocity[0] + jx;
                    r_vel_xyz3[i * 3u + 1u] = p_cfg.initial_velocity[1] + jy;
                    r_vel_xyz3[i * 3u + 2u] = p_cfg.initial_velocity[2] + jz;
                }

                const float life_jit = (rng.next_unit_float() * 2.0f - 1.0f) * p_cfg.lifetime_randomness;
                const float life = std::max(0.01f, p_cfg.base_lifetime * (1.0f + life_jit));
                r_age_life_xy2[i * 2u + 0u] = 0.0f;
                r_age_life_xy2[i * 2u + 1u] = life;

                r_alive_flags[i] = 1u;
                ++spawned;
                ++r_out_spawned;
            } else {
                continue;
            }
        }

        // Advance active particle
        float age = r_age_life_xy2[i * 2u + 0u] + dt;
        const float life = std::max(0.01f, r_age_life_xy2[i * 2u + 1u]);
        if (age >= life) {
            r_alive_flags[i] = 0u;
            if (r_scale) r_scale[i] = 0.0f;
            ++r_out_expired;
            continue;
        }
        r_age_life_xy2[i * 2u + 0u] = age;

        float *pos = r_pos_xyz3 + i * 3u;
        float *vel = r_vel_xyz3 + i * 3u;

        vel[0] = (vel[0] + p_cfg.gravity[0] * dt) * drag_factor;
        vel[1] = (vel[1] + p_cfg.gravity[1] * dt) * drag_factor;
        vel[2] = (vel[2] + p_cfg.gravity[2] * dt) * drag_factor;

        if (use_field && dt > 0.0f) {
            float field_v[3];
            eval_advection_vel(pos, dt, order, p_opt_field_xyz3, *p_opt_field_desc, field_v);
            const float blend = std::clamp(p_cfg.drag * 4.0f * dt + 0.15f * dt * 60.0f, 0.0f, 1.0f);
            vel[0] += (field_v[0] - vel[0]) * blend;
            vel[1] += (field_v[1] - vel[1]) * blend;
            vel[2] += (field_v[2] - vel[2]) * blend;
        }

        pos[0] += vel[0] * dt;
        pos[1] += vel[1] * dt;
        pos[2] += vel[2] * dt;

        const float t = std::clamp(age / life, 0.0f, 1.0f);
        if (r_scale) {
            r_scale[i] = eval_particle_scale_ramp(t, p_cfg.scale_birth, p_cfg.scale_peak, p_cfg.scale_death, p_cfg.peak_time);
        }
        if (r_color_rgba4) {
            float *c = r_color_rgba4 + i * 4u;
            for (int k = 0; k < 4; ++k) {
                c[k] = p_cfg.color_birth[k] + (p_cfg.color_death[k] - p_cfg.color_birth[k]) * t;
            }
        }
        ++r_out_active_count;
    }
}

void generate_curl_noise_field_batch(
    const VfxFieldGridDescPOD &p_desc,
    const float *p_opt_potential_xyz3,
    float *r_out_vel_xyz3
) noexcept {
    if (!r_out_vel_xyz3 || p_desc.grid_x < 2u || p_desc.grid_y < 2u || p_desc.grid_z < 2u) {
        return;
    }
    const int32_t nx = static_cast<int32_t>(p_desc.grid_x);
    const int32_t ny = static_cast<int32_t>(p_desc.grid_y);
    const int32_t nz = static_cast<int32_t>(p_desc.grid_z);
    const auto kind  = static_cast<VfxFieldKind>(p_desc.field_kind);
    const float scale = p_desc.curl_amplitude / (2.0f * std::max(1e-4f, p_desc.cell_size));

    const float center[3] = {
        p_desc.origin[0] + static_cast<float>(nx - 1) * p_desc.voxel_size[0] * 0.5f,
        p_desc.origin[1] + static_cast<float>(ny - 1) * p_desc.voxel_size[1] * 0.5f,
        p_desc.origin[2] + static_cast<float>(nz - 1) * p_desc.voxel_size[2] * 0.5f
    };

    auto sample_psi = [&](int32_t x, int32_t y, int32_t z, float r_psi[3]) noexcept {
        const int32_t cx = std::clamp(x, 0, nx - 1);
        const int32_t cy = std::clamp(y, 0, ny - 1);
        const int32_t cz = std::clamp(z, 0, nz - 1);
        if (p_opt_potential_xyz3) {
            const size_t idx = (static_cast<size_t>(cz) * static_cast<size_t>(ny) + static_cast<size_t>(cy)) * static_cast<size_t>(nx) + static_cast<size_t>(cx);
            r_psi[0] = p_opt_potential_xyz3[idx * 3u + 0u];
            r_psi[1] = p_opt_potential_xyz3[idx * 3u + 1u];
            r_psi[2] = p_opt_potential_xyz3[idx * 3u + 2u];
        } else {
            eval_procedural_curl_potential(
                p_desc.origin[0] + static_cast<float>(cx) * p_desc.voxel_size[0],
                p_desc.origin[1] + static_cast<float>(cy) * p_desc.voxel_size[1],
                p_desc.origin[2] + static_cast<float>(cz) * p_desc.voxel_size[2],
                p_desc.noise_frequency,
                p_desc.time_offset,
                r_psi
            );
        }
    };

    for (int32_t z = 0; z < nz; ++z) {
        for (int32_t y = 0; y < ny; ++y) {
            for (int32_t x = 0; x < nx; ++x) {
                const size_t idx = ((static_cast<size_t>(z) * static_cast<size_t>(ny) + static_cast<size_t>(y)) * static_cast<size_t>(nx) + static_cast<size_t>(x)) * 3u;
                if (kind == VfxFieldKind::CURL_NOISE) {
                    float px1[3], px0[3], py1[3], py0[3], pz1[3], pz0[3];
                    sample_psi(x + 1, y, z, px1);
                    sample_psi(x - 1, y, z, px0);
                    sample_psi(x, y + 1, z, py1);
                    sample_psi(x, y - 1, z, py0);
                    sample_psi(x, y, z + 1, pz1);
                    sample_psi(x, y, z - 1, pz0);
                    r_out_vel_xyz3[idx + 0u] = ((py1[2] - py0[2]) - (pz1[1] - pz0[1])) * scale;
                    r_out_vel_xyz3[idx + 1u] = ((pz1[0] - pz0[0]) - (px1[2] - px0[2])) * scale;
                    r_out_vel_xyz3[idx + 2u] = ((px1[1] - px0[1]) - (py1[0] - py0[0])) * scale;
                } else if (kind == VfxFieldKind::VORTEX_SWIRL) {
                    const float wx = (p_desc.origin[0] + static_cast<float>(x) * p_desc.voxel_size[0]) - center[0];
                    const float wz = (p_desc.origin[2] + static_cast<float>(z) * p_desc.voxel_size[2]) - center[2];
                    const float r2 = std::max(0.25f, wx * wx + wz * wz);
                    const float inv_r = p_desc.curl_amplitude / std::sqrt(r2);
                    r_out_vel_xyz3[idx + 0u] = -wz * inv_r;
                    r_out_vel_xyz3[idx + 1u] = p_desc.curl_amplitude * 0.2f;
                    r_out_vel_xyz3[idx + 2u] = wx * inv_r;
                } else if (kind == VfxFieldKind::RADIAL_ATTRACTOR) {
                    const float dx = center[0] - (p_desc.origin[0] + static_cast<float>(x) * p_desc.voxel_size[0]);
                    const float dy = center[1] - (p_desc.origin[1] + static_cast<float>(y) * p_desc.voxel_size[1]);
                    const float dz = center[2] - (p_desc.origin[2] + static_cast<float>(z) * p_desc.voxel_size[2]);
                    float d[3] = {dx, dy, dz};
                    constexpr float kZero[3] = {0.0f, 0.0f, 0.0f};
                    normalize3(d, kZero);
                    r_out_vel_xyz3[idx + 0u] = d[0] * p_desc.curl_amplitude;
                    r_out_vel_xyz3[idx + 1u] = d[1] * p_desc.curl_amplitude;
                    r_out_vel_xyz3[idx + 2u] = d[2] * p_desc.curl_amplitude;
                } else {
                    r_out_vel_xyz3[idx + 0u] = p_desc.curl_amplitude;
                    r_out_vel_xyz3[idx + 1u] = 0.0f;
                    r_out_vel_xyz3[idx + 2u] = 0.0f;
                }
            }
        }
    }
}

void splat_particles_to_density_grid_batch(
    const VfxFieldGridDescPOD &p_desc,
    const float *p_positions_xyz3,
    const float *p_opt_weights,
    size_t p_particle_count,
    float p_splat_weight,
    float *r_density_grid
) noexcept {
    if (!r_density_grid || p_desc.grid_x < 2u || p_desc.grid_y < 2u || p_desc.grid_z < 2u) {
        return;
    }
    const int32_t nx = static_cast<int32_t>(p_desc.grid_x);
    const int32_t ny = static_cast<int32_t>(p_desc.grid_y);
    const int32_t nz = static_cast<int32_t>(p_desc.grid_z);
    const size_t total = static_cast<size_t>(nx) * static_cast<size_t>(ny) * static_cast<size_t>(nz);

    const float decay = std::clamp(p_desc.grid_decay, 0.0f, 1.0f);
    for (size_t i = 0u; i < total; ++i) {
        r_density_grid[i] *= decay;
    }
    if (!p_positions_xyz3 || p_particle_count == 0u) {
        return;
    }

    const float inv_vx = 1.0f / std::max(1e-5f, p_desc.voxel_size[0]);
    const float inv_vy = 1.0f / std::max(1e-5f, p_desc.voxel_size[1]);
    const float inv_vz = 1.0f / std::max(1e-5f, p_desc.voxel_size[2]);

    for (size_t i = 0u; i < p_particle_count; ++i) {
        const float gx = (p_positions_xyz3[i * 3u + 0u] - p_desc.origin[0]) * inv_vx;
        const float gy = (p_positions_xyz3[i * 3u + 1u] - p_desc.origin[1]) * inv_vy;
        const float gz = (p_positions_xyz3[i * 3u + 2u] - p_desc.origin[2]) * inv_vz;

        if (gx < 0.0f || gx >= static_cast<float>(nx - 1) ||
            gy < 0.0f || gy >= static_cast<float>(ny - 1) ||
            gz < 0.0f || gz >= static_cast<float>(nz - 1)) {
            continue;
        }
        const int32_t x0 = static_cast<int32_t>(std::floor(gx));
        const int32_t y0 = static_cast<int32_t>(std::floor(gy));
        const int32_t z0 = static_cast<int32_t>(std::floor(gz));
        const float tx = gx - static_cast<float>(x0), ox = 1.0f - tx;
        const float ty = gy - static_cast<float>(y0), oy = 1.0f - ty;
        const float tz = gz - static_cast<float>(z0), oz = 1.0f - tz;
        const float w  = (p_opt_weights ? p_opt_weights[i] : 1.0f) * p_splat_weight;

        auto add_v = [&](int32_t ix, int32_t iy, int32_t iz, float val) noexcept {
            r_density_grid[(static_cast<size_t>(iz) * static_cast<size_t>(ny) + static_cast<size_t>(iy)) * static_cast<size_t>(nx) + static_cast<size_t>(ix)] += val;
        };
        add_v(x0,     y0,     z0,     w * ox * oy * oz);
        add_v(x0 + 1, y0,     z0,     w * tx * oy * oz);
        add_v(x0,     y0 + 1, z0,     w * ox * ty * oz);
        add_v(x0 + 1, y0 + 1, z0,     w * tx * ty * oz);
        add_v(x0,     y0,     z0 + 1, w * ox * oy * tz);
        add_v(x0 + 1, y0,     z0 + 1, w * tx * oy * tz);
        add_v(x0,     y0 + 1, z0 + 1, w * ox * ty * tz);
        add_v(x0 + 1, y0 + 1, z0 + 1, w * tx * ty * tz);
    }
}

uint32_t generate_trail_ribbons_batch(
    const VfxRibbonConfigPOD &p_cfg,
    const float *p_history_xyz3,
    size_t p_history_point_count,
    float *r_out_verts_xyz3,
    float *r_out_uvs_xy2,
    size_t p_max_vertices
) noexcept {
    if (!p_history_xyz3 || !r_out_verts_xyz3 || p_cfg.history_steps < 2 || p_cfg.num_trails <= 0) {
        return 0u;
    }
    const int32_t steps = p_cfg.history_steps;
    const int32_t avail_trails = static_cast<int32_t>(p_history_point_count / static_cast<size_t>(steps));
    const int32_t trails = std::min(p_cfg.num_trails, avail_trails);
    if (trails <= 0) {
        return 0u;
    }

    const auto align = static_cast<VfxTrailAlignmentMode>(p_cfg.alignment_mode);
    size_t emitted = 0u;

    for (int32_t tr = 0; tr < trails; ++tr) {
        const float *chain = p_history_xyz3 + static_cast<size_t>(tr) * static_cast<size_t>(steps) * 3u;
        for (int32_t s = 0; s < steps - 1; ++s) {
            if (emitted + 6u > p_max_vertices) {
                return static_cast<uint32_t>(emitted);
            }
            const float *p0 = chain + static_cast<size_t>(s) * 3u;
            const float *p1 = chain + static_cast<size_t>(s + 1) * 3u;
            const float u0 = static_cast<float>(s) / static_cast<float>(steps - 1);
            const float u1 = static_cast<float>(s + 1) / static_cast<float>(steps - 1);

            const float w0 = p_cfg.head_half_width + (p_cfg.tail_half_width - p_cfg.head_half_width) * u0;
            const float w1 = p_cfg.head_half_width + (p_cfg.tail_half_width - p_cfg.head_half_width) * u1;

            float tang[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
            constexpr float kFwd[3] = {0.0f, 0.0f, 1.0f};
            normalize3(tang, kFwd);

            float view_dir[3] = {0.0f, 1.0f, 0.0f};
            if (align == VfxTrailAlignmentMode::CAMERA_BILLBOARD) {
                view_dir[0] = p_cfg.camera_origin[0] - p0[0];
                view_dir[1] = p_cfg.camera_origin[1] - p0[1];
                view_dir[2] = p_cfg.camera_origin[2] - p0[2];
                normalize3(view_dir, kFwd);
            } else if (std::abs(tang[1]) >= 0.99f) {
                view_dir[0] = 1.0f;
                view_dir[1] = 0.0f;
                view_dir[2] = 0.0f;
            }

            float side[3];
            cross3(tang, view_dir, side);
            constexpr float kRight[3] = {1.0f, 0.0f, 0.0f};
            normalize3(side, kRight);

            const float v0l[3] = {p0[0] - side[0] * w0, p0[1] - side[1] * w0, p0[2] - side[2] * w0};
            const float v0r[3] = {p0[0] + side[0] * w0, p0[1] + side[1] * w0, p0[2] + side[2] * w0};
            const float v1l[3] = {p1[0] - side[0] * w1, p1[1] - side[1] * w1, p1[2] - side[2] * w1};
            const float v1r[3] = {p1[0] + side[0] * w1, p1[1] + side[1] * w1, p1[2] + side[2] * w1};

            const float *verts[6] = {v0l, v0r, v1r, v0l, v1r, v1l};
            for (int k = 0; k < 6; ++k) {
                const size_t dst = (emitted + static_cast<size_t>(k)) * 3u;
                r_out_verts_xyz3[dst + 0u] = verts[k][0];
                r_out_verts_xyz3[dst + 1u] = verts[k][1];
                r_out_verts_xyz3[dst + 2u] = verts[k][2];
            }
            if (r_out_uvs_xy2) {
                const float uv_v0 = u0 * p_cfg.uv_tile_v;
                const float uv_v1 = u1 * p_cfg.uv_tile_v;
                const float uvs[6][2] = {
                    {0.0f, uv_v0}, {1.0f, uv_v0}, {1.0f, uv_v1},
                    {0.0f, uv_v0}, {1.0f, uv_v1}, {0.0f, uv_v1}
                };
                for (int k = 0; k < 6; ++k) {
                    const size_t dst = (emitted + static_cast<size_t>(k)) * 2u;
                    r_out_uvs_xy2[dst + 0u] = uvs[k][0];
                    r_out_uvs_xy2[dst + 1u] = uvs[k][1];
                }
            }
            emitted += 6u;
        }
    }
    return static_cast<uint32_t>(emitted);
}

void step_surface_wave_pde_batch(
    size_t p_vert_count,
    const int32_t *p_indices,
    size_t p_index_count,
    float p_delta,
    float p_wave_speed,
    float p_wave_damping,
    float p_displacement_scale,
    float *r_verts_xyz3,
    const float *p_normals_xyz3,
    float *r_height_vel_xy2,
    float *p_scratch_lap_deg_2n
) noexcept {
    if (p_vert_count == 0u || !r_verts_xyz3 || !p_normals_xyz3 || !r_height_vel_xy2 || !p_scratch_lap_deg_2n) {
        return;
    }
    float *lap_u = p_scratch_lap_deg_2n;
    float *deg_u = lap_u + p_vert_count;
    std::memset(lap_u, 0, sizeof(float) * p_vert_count * 2u);

    if (p_indices && p_index_count >= 3u) {
        const size_t n_tris = p_index_count / 3u;
        for (size_t t = 0u; t < n_tris; ++t) {
            const int32_t i0 = p_indices[t * 3u + 0u];
            const int32_t i1 = p_indices[t * 3u + 1u];
            const int32_t i2 = p_indices[t * 3u + 2u];
            if (i0 < 0 || i1 < 0 || i2 < 0 ||
                static_cast<size_t>(i0) >= p_vert_count ||
                static_cast<size_t>(i1) >= p_vert_count ||
                static_cast<size_t>(i2) >= p_vert_count) {
                continue;
            }
            const float u0 = r_height_vel_xy2[i0 * 2];
            const float u1 = r_height_vel_xy2[i1 * 2];
            const float u2 = r_height_vel_xy2[i2 * 2];
            lap_u[i0] += (u1 - u0) + (u2 - u0); deg_u[i0] += 2.0f;
            lap_u[i1] += (u0 - u1) + (u2 - u1); deg_u[i1] += 2.0f;
            lap_u[i2] += (u0 - u2) + (u1 - u2); deg_u[i2] += 2.0f;
        }
    }

    const float dt = std::clamp(p_delta, 0.0f, 0.05f);
    const float c2 = p_wave_speed * p_wave_speed;
    for (size_t i = 0u; i < p_vert_count; ++i) {
        const float old_h = r_height_vel_xy2[i * 2u + 0u];
        float v = r_height_vel_xy2[i * 2u + 1u];
        const float avg_lap = (deg_u[i] > 0.0f) ? (lap_u[i] / deg_u[i]) : 0.0f;
        const float accel = c2 * avg_lap - p_wave_damping * v;
        v += accel * dt;
        const float new_h = old_h + v * dt;
        r_height_vel_xy2[i * 2u + 0u] = new_h;
        r_height_vel_xy2[i * 2u + 1u] = v;

        const float disp = (new_h - old_h) * p_displacement_scale;
        r_verts_xyz3[i * 3u + 0u] += p_normals_xyz3[i * 3u + 0u] * disp;
        r_verts_xyz3[i * 3u + 1u] += p_normals_xyz3[i * 3u + 1u] * disp;
        r_verts_xyz3[i * 3u + 2u] += p_normals_xyz3[i * 3u + 2u] * disp;
    }
}

void step_surface_heat_ablation_batch(
    size_t p_vert_count,
    const int32_t *p_indices,
    size_t p_index_count,
    float p_delta,
    float p_thermal_diffusivity,
    float p_ambient_temp,
    float p_cooling_rate,
    float p_melting_temp,
    float p_ablation_rate,
    float p_viscous_sag_rate,
    float *r_verts_xyz3,
    const float *p_normals_xyz3,
    float *r_temperature,
    float *p_scratch_lap_deg_2n
) noexcept {
    if (p_vert_count == 0u || !r_verts_xyz3 || !p_normals_xyz3 || !r_temperature || !p_scratch_lap_deg_2n) {
        return;
    }
    float *lap_t = p_scratch_lap_deg_2n;
    float *deg_t = lap_t + p_vert_count;
    std::memset(lap_t, 0, sizeof(float) * p_vert_count * 2u);

    if (p_indices && p_index_count >= 3u) {
        const size_t n_tris = p_index_count / 3u;
        for (size_t t = 0u; t < n_tris; ++t) {
            const int32_t i0 = p_indices[t * 3u + 0u];
            const int32_t i1 = p_indices[t * 3u + 1u];
            const int32_t i2 = p_indices[t * 3u + 2u];
            if (i0 < 0 || i1 < 0 || i2 < 0 ||
                static_cast<size_t>(i0) >= p_vert_count ||
                static_cast<size_t>(i1) >= p_vert_count ||
                static_cast<size_t>(i2) >= p_vert_count) {
                continue;
            }
            const float t0 = r_temperature[i0];
            const float t1 = r_temperature[i1];
            const float t2 = r_temperature[i2];
            lap_t[i0] += (t1 - t0) + (t2 - t0); deg_t[i0] += 2.0f;
            lap_t[i1] += (t0 - t1) + (t2 - t1); deg_t[i1] += 2.0f;
            lap_t[i2] += (t0 - t2) + (t1 - t2); deg_t[i2] += 2.0f;
        }
    }

    const float dt = std::clamp(p_delta, 0.0f, 0.05f);
    const float inv_melt = 1.0f / std::max(1.0f, p_melting_temp);
    for (size_t i = 0u; i < p_vert_count; ++i) {
        const float avg_lap = (deg_t[i] > 0.0f) ? (lap_t[i] / deg_t[i]) : 0.0f;
        float cur = r_temperature[i];
        cur += (p_thermal_diffusivity * avg_lap - p_cooling_rate * (cur - p_ambient_temp)) * dt;
        r_temperature[i] = cur;

        if (cur > p_melting_temp) {
            const float overheat = (cur - p_melting_temp) * inv_melt;
            r_verts_xyz3[i * 3u + 0u] -= p_normals_xyz3[i * 3u + 0u] * (p_ablation_rate * overheat * dt);
            r_verts_xyz3[i * 3u + 1u] -= (p_normals_xyz3[i * 3u + 1u] * p_ablation_rate + p_viscous_sag_rate) * overheat * dt;
            r_verts_xyz3[i * 3u + 2u] -= p_normals_xyz3[i * 3u + 2u] * (p_ablation_rate * overheat * dt);
        }
    }
}

} // namespace ideam::core::vfx

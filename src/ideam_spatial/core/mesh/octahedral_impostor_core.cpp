#include "core/mesh/octahedral_impostor_core.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ideam::core {

namespace {

constexpr std::array<glm::vec3, 4> kDefaultStylePalette = {{
    {0.82f, 0.78f, 0.72f},
    {0.45f, 0.56f, 0.64f},
    {0.70f, 0.42f, 0.34f},
    {0.32f, 0.62f, 0.48f}
}};

} // namespace

void bake_sdf_impostor_atlas(
    const SDFBytecodeStream &p_sdf,
    const ImpostorAtlasConfigPOD &p_cfg,
    std::vector<float> &r_albedo_rgba32f,
    std::vector<float> &r_normal_depth_rgba32f
) {
    const uint32_t grid = std::max(1u, p_cfg.grid_dim);
    const uint32_t tile = std::max(2u, p_cfg.tile_size_px);
    const uint32_t atlas_dim = grid * tile;
    const size_t total_floats = static_cast<size_t>(atlas_dim) * atlas_dim * 4u;

    r_albedo_rgba32f.assign(total_floats, 0.0f);
    r_normal_depth_rgba32f.assign(total_floats, 0.0f);

    const glm::vec3 center(p_cfg.aabb_center[0], p_cfg.aabb_center[1], p_cfg.aabb_center[2]);
    const float rad = std::max(0.05f, p_cfg.bounding_radius);
    const float max_span = std::max(0.2f, p_cfg.aabb_extent * 2.4f);
    const bool hemi = (p_cfg.hemisphere_only != 0u);
    const float eps = std::max(0.002f, rad * 0.006f);
    const float denom = static_cast<float>(std::max(1u, grid - 1u));

    for (uint32_t cy = 0u; cy < grid; ++cy) {
        const float cell_v = (grid > 1u) ? (static_cast<float>(cy) / denom) : 0.5f;
        for (uint32_t cx = 0u; cx < grid; ++cx) {
            const float cell_u = (grid > 1u) ? (static_cast<float>(cx) / denom) : 0.5f;
            const glm::vec3 view_dir = hemi
                ? oct_decode_hemi(glm::vec2(cell_u, cell_v))
                : oct_decode_full(glm::vec2(cell_u, cell_v));

            const glm::vec3 up_ref = (std::abs(view_dir.y) > 0.92f)
                ? glm::vec3(0.0f, 0.0f, 1.0f)
                : glm::vec3(0.0f, 1.0f, 0.0f);
            const glm::vec3 right = glm::normalize(glm::cross(up_ref, view_dir));
            const glm::vec3 up    = glm::normalize(glm::cross(view_dir, right));

            for (uint32_t py = 0u; py < tile; ++py) {
                const float ty = ((static_cast<float>(py) + 0.5f) / static_cast<float>(tile)) * 2.0f - 1.0f;
                const uint32_t ay = cy * tile + py;
                for (uint32_t px = 0u; px < tile; ++px) {
                    const float tx = ((static_cast<float>(px) + 0.5f) / static_cast<float>(tile)) * 2.0f - 1.0f;
                    const uint32_t ax = cx * tile + px;
                    const size_t idx = (static_cast<size_t>(ay) * atlas_dim + ax) * 4u;

                    const glm::vec3 ro = center + right * (tx * rad) + up * (ty * rad) + view_dir * (max_span * 0.5f);
                    const glm::vec3 rd = -view_dir;

                    float t = 0.0f;
                    bool hit = false;
                    SDFSamplePOD sample{};
                    for (int step = 0; step < 48; ++step) {
                        if (t > max_span) {
                            break;
                        }
                        sample = p_sdf.evaluate_sample_3d(ro + rd * t);
                        if (sample.distance < eps) {
                            hit = true;
                            break;
                        }
                        t += std::max(sample.distance, eps * 0.5f);
                    }

                    if (!hit) {
                        r_normal_depth_rgba32f[idx + 0u] = 0.5f;
                        r_normal_depth_rgba32f[idx + 1u] = 1.0f;
                        r_normal_depth_rgba32f[idx + 2u] = 0.5f;
                        r_normal_depth_rgba32f[idx + 3u] = 1.0f;
                        continue;
                    }

                    const glm::vec3 hit_pos = ro + rd * t;
                    const glm::vec3 n = p_sdf.evaluate_gradient_3d(hit_pos, eps);
                    const glm::vec3 col_a = kDefaultStylePalette[sample.style_a & 3u];
                    const glm::vec3 col_b = kDefaultStylePalette[sample.style_b & 3u];
                    const glm::vec3 albedo = glm::mix(col_a, col_b, std::clamp(sample.blend, 0.0f, 1.0f));

                    r_albedo_rgba32f[idx + 0u] = albedo.r;
                    r_albedo_rgba32f[idx + 1u] = albedo.g;
                    r_albedo_rgba32f[idx + 2u] = albedo.b;
                    r_albedo_rgba32f[idx + 3u] = 1.0f;

                    r_normal_depth_rgba32f[idx + 0u] = n.x * 0.5f + 0.5f;
                    r_normal_depth_rgba32f[idx + 1u] = n.y * 0.5f + 0.5f;
                    r_normal_depth_rgba32f[idx + 2u] = n.z * 0.5f + 0.5f;
                    r_normal_depth_rgba32f[idx + 3u] = std::clamp(t / max_span, 0.0f, 1.0f);
                }
            }
        }
    }
}

} // namespace ideam::core

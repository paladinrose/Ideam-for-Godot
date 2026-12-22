#include "core/geometry/paged_vector_tile_cache.h"

#include "core/images/image_ops.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::core {

void rasterize_vector_tile_pbr(
    const VectorGraphicCore &p_graphic,
    const VectorTileDescriptorPOD &p_desc,
    uint32_t p_tile_px,
    const LatticeBasis2DPOD<float> *p_wallpaper_basis,
    float *p_out_albedo_rgba32f,
    float *p_out_normal_rgba32f,
    float *p_out_roughness_r32f,
    float *p_scratch_height_r32f
) noexcept {
    if (!p_out_albedo_rgba32f || p_tile_px < 2u) {
        return;
    }

    const float u0 = p_desc.uv_min[0];
    const float v0 = p_desc.uv_min[1];
    const float du = (p_desc.uv_max[0] - u0) / static_cast<float>(p_tile_px);
    const float dv = (p_desc.uv_max[1] - v0) / static_cast<float>(p_tile_px);
    const float aa = std::max(1.0e-5f, 0.75f * std::max(std::abs(du), std::abs(dv)));

    const bool use_fold = (p_wallpaper_basis != nullptr) && ((p_desc.flags & TILE_FLAG_WALLPAPER_FOLD) != 0u);
    const bool write_h  = (p_scratch_height_r32f != nullptr) && (p_out_normal_rgba32f != nullptr);

    for (uint32_t y = 0u; y < p_tile_px; ++y) {
        const float v = v0 + (static_cast<float>(y) + 0.5f) * dv;
        for (uint32_t x = 0u; x < p_tile_px; ++x) {
            const float u = u0 + (static_cast<float>(x) + 0.5f) * du;
            glm::vec2 sample_pt(u, v);
            if (use_fold) {
                glm::ivec2 cell_ij(0);
                glm::vec2 frac_uv(0.0f);
                SymmetryMath2D<float>::world_to_cell_coord(*p_wallpaper_basis, sample_pt, cell_ij, frac_uv);
                sample_pt = frac_uv;
            }

            const glm::vec4 rgba = p_graphic.evaluate_rgba(sample_pt, aa);
            const size_t px_idx  = static_cast<size_t>(y) * p_tile_px + x;
            const size_t c_idx   = px_idx * 4u;
            p_out_albedo_rgba32f[c_idx + 0u] = rgba.r;
            p_out_albedo_rgba32f[c_idx + 1u] = rgba.g;
            p_out_albedo_rgba32f[c_idx + 2u] = rgba.b;
            p_out_albedo_rgba32f[c_idx + 3u] = rgba.a;

            if (write_h || p_out_roughness_r32f != nullptr) {
                const float d = p_graphic.evaluate_sdf_2d(sample_pt);
                const float bevel = std::clamp(0.5f - d * 6.0f, 0.0f, 1.0f);
                const float luma  = 0.2126f * rgba.r + 0.7152f * rgba.g + 0.0722f * rgba.b;
                const float h_val = std::clamp(0.65f * bevel + 0.35f * luma * rgba.a, 0.0f, 1.0f);
                if (write_h) {
                    p_scratch_height_r32f[px_idx] = h_val;
                }
                if (p_out_roughness_r32f != nullptr) {
                    const float crevice = std::clamp(1.0f - bevel, 0.0f, 1.0f);
                    p_out_roughness_r32f[px_idx] = std::clamp(p_desc.base_roughness + 0.25f * crevice - 0.12f * rgba.a, 0.05f, 1.0f);
                }
            }
        }
    }

    if (p_out_normal_rgba32f != nullptr && p_scratch_height_r32f != nullptr) {
        images::compute_normal_from_heightmap_rgba32f(
            reinterpret_cast<const uint8_t *>(p_scratch_height_r32f),
            static_cast<uint32_t>(sizeof(float)),
            reinterpret_cast<uint8_t *>(p_out_normal_rgba32f),
            static_cast<uint32_t>(sizeof(float) * 4u),
            static_cast<int32_t>(p_tile_px),
            static_cast<int32_t>(p_tile_px),
            std::max(0.0f, p_desc.bump_strength),
            HeightmapGradientKernel::SOBEL_3X3,
            use_fold,
            false
        );
    }
}

} // namespace ideam::core

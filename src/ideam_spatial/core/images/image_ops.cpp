#include "core/images/image_ops.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace ideam::core::images {

namespace {

inline float read_rgba_channel(const float *p_rgba, size_t p_pixel_idx, size_t p_ch) noexcept {
    return p_rgba[p_pixel_idx * 4u + p_ch];
}

inline void write_rgba_pixel(float *p_rgba, size_t p_pixel_idx, float p_r, float p_g, float p_b, float p_a) noexcept {
    const size_t base = p_pixel_idx * 4u;
    p_rgba[base + 0u] = p_r;
    p_rgba[base + 1u] = p_g;
    p_rgba[base + 2u] = p_b;
    p_rgba[base + 3u] = p_a;
}

inline void copy_rgba_pixels(float *p_dst, const float *p_src, size_t p_pixel_count) noexcept {
    if (p_dst && p_src && p_dst != p_src && p_pixel_count > 0u) {
        std::memcpy(p_dst, p_src, p_pixel_count * 4u * sizeof(float));
    }
}

inline void copy_r32f_pixels(float *p_dst, const float *p_src, size_t p_pixel_count) noexcept {
    if (p_dst && p_src && p_dst != p_src && p_pixel_count > 0u) {
        std::memcpy(p_dst, p_src, p_pixel_count * sizeof(float));
    }
}

inline void compute_normal_sample(
    const uint8_t *p_height_bytes,
    uint32_t p_height_stride,
    int32_t p_w,
    int32_t p_h,
    int32_t p_x,
    int32_t p_y,
    float p_bump_strength,
    float p_w_corner,
    float p_w_center,
    float p_norm_div,
    float p_y_sign,
    ImageBorderMode p_border,
    float &r_nx,
    float &r_ny,
    float &r_nz,
    float &r_h_center
) noexcept {
    auto sample_h = [&](int32_t sx, int32_t sy) noexcept -> float {
        const int32_t cx = sample_coord_1d(sx, p_w, p_border);
        const int32_t cy = sample_coord_1d(sy, p_h, p_border);
        const size_t idx = static_cast<size_t>(cy) * static_cast<size_t>(p_w) + static_cast<size_t>(cx);
        return *reinterpret_cast<const float *>(p_height_bytes + idx * p_height_stride);
    };

    const float h00 = sample_h(p_x - 1, p_y - 1);
    const float h10 = sample_h(p_x,     p_y - 1);
    const float h20 = sample_h(p_x + 1, p_y - 1);
    const float h01 = sample_h(p_x - 1, p_y);
    const float h11 = sample_h(p_x,     p_y);
    const float h21 = sample_h(p_x + 1, p_y);
    const float h02 = sample_h(p_x - 1, p_y + 1);
    const float h12 = sample_h(p_x,     p_y + 1);
    const float h22 = sample_h(p_x + 1, p_y + 1);

    const float gx = ((p_w_corner * h20 + p_w_center * h21 + p_w_corner * h22) -
                      (p_w_corner * h00 + p_w_center * h01 + p_w_corner * h02)) / p_norm_div;
    const float gy = ((p_w_corner * h02 + p_w_center * h12 + p_w_corner * h22) -
                      (p_w_corner * h00 + p_w_center * h10 + p_w_corner * h20)) / p_norm_div;

    const float vx = -gx * p_bump_strength;
    const float vy = -gy * p_bump_strength * p_y_sign;
    const float vz = 1.0f;
    const float inv_len = 1.0f / std::sqrt(vx * vx + vy * vy + vz * vz);

    r_nx       = (vx * inv_len) * 0.5f + 0.5f;
    r_ny       = (vy * inv_len) * 0.5f + 0.5f;
    r_nz       = (vz * inv_len) * 0.5f + 0.5f;
    r_h_center = std::clamp(h11, 0.0f, 1.0f);
}

void morph_pass_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    int32_t p_w,
    int32_t p_h,
    int32_t p_radius,
    ImageStructuringShape p_shape,
    bool p_is_dilate
) noexcept {
    for (int32_t y = 0; y < p_h; ++y) {
        for (int32_t x = 0; x < p_w; ++x) {
            const size_t center_idx = static_cast<size_t>(y) * static_cast<size_t>(p_w) + static_cast<size_t>(x);
            float br = read_rgba_channel(p_src_rgba, center_idx, 0u);
            float bg = read_rgba_channel(p_src_rgba, center_idx, 1u);
            float bb = read_rgba_channel(p_src_rgba, center_idx, 2u);
            const float ba = read_rgba_channel(p_src_rgba, center_idx, 3u);

            for (int32_t dy = -p_radius; dy <= p_radius; ++dy) {
                const int32_t ny = std::clamp(y + dy, 0, p_h - 1);
                for (int32_t dx = -p_radius; dx <= p_radius; ++dx) {
                    if (!in_structuring_element(dx, dy, p_radius, p_shape)) {
                        continue;
                    }
                    const int32_t nx = std::clamp(x + dx, 0, p_w - 1);
                    const size_t n_idx = static_cast<size_t>(ny) * static_cast<size_t>(p_w) + static_cast<size_t>(nx);
                    const float r = read_rgba_channel(p_src_rgba, n_idx, 0u);
                    const float g = read_rgba_channel(p_src_rgba, n_idx, 1u);
                    const float b = read_rgba_channel(p_src_rgba, n_idx, 2u);
                    if (p_is_dilate) {
                        br = std::max(br, r);
                        bg = std::max(bg, g);
                        bb = std::max(bb, b);
                    } else {
                        br = std::min(br, r);
                        bg = std::min(bg, g);
                        bb = std::min(bb, b);
                    }
                }
            }
            write_rgba_pixel(p_dst_rgba, center_idx, br, bg, bb, ba);
        }
    }
}

void morph_pass_r32f(
    const float *p_src,
    float *p_dst,
    int32_t p_w,
    int32_t p_h,
    int32_t p_radius,
    ImageStructuringShape p_shape,
    bool p_is_dilate
) noexcept {
    for (int32_t y = 0; y < p_h; ++y) {
        for (int32_t x = 0; x < p_w; ++x) {
            float best = p_is_dilate ? -1e30f : 1e30f;
            for (int32_t dy = -p_radius; dy <= p_radius; ++dy) {
                const int32_t ny = std::clamp(y + dy, 0, p_h - 1);
                for (int32_t dx = -p_radius; dx <= p_radius; ++dx) {
                    if (!in_structuring_element(dx, dy, p_radius, p_shape)) {
                        continue;
                    }
                    const int32_t nx = std::clamp(x + dx, 0, p_w - 1);
                    const float v = p_src[static_cast<size_t>(ny) * static_cast<size_t>(p_w) + static_cast<size_t>(nx)];
                    best = p_is_dilate ? std::max(best, v) : std::min(best, v);
                }
            }
            p_dst[static_cast<size_t>(y) * static_cast<size_t>(p_w) + static_cast<size_t>(x)] = best;
        }
    }
}

} // namespace

void compute_normal_from_heightmap_rgba32f(
    const uint8_t *p_height_bytes,
    uint32_t p_height_stride,
    uint8_t *p_out_normals_bytes,
    uint32_t p_out_stride,
    int32_t p_width,
    int32_t p_height,
    float p_bump_strength,
    HeightmapGradientKernel p_kernel,
    bool p_wrap_seamless,
    bool p_invert_green_y
) noexcept {
    if (!p_height_bytes || !p_out_normals_bytes || p_width < 2 || p_height < 2) {
        return;
    }

    const uint32_t h_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(float)), p_height_stride);
    const uint32_t o_stride = std::max<uint32_t>(16u, p_out_stride);
    const float w_corner    = (p_kernel == HeightmapGradientKernel::SCHARR_3X3) ? 3.0f : 1.0f;
    const float w_center    = (p_kernel == HeightmapGradientKernel::SCHARR_3X3) ? 10.0f : 2.0f;
    const float norm_div    = 2.0f * (2.0f * w_corner + w_center);
    const float y_sign      = p_invert_green_y ? -1.0f : 1.0f;
    const float strength    = std::max(0.0f, p_bump_strength);
    const ImageBorderMode border = p_wrap_seamless ? ImageBorderMode::WRAP : ImageBorderMode::CLAMP;

    for (int32_t y = 0; y < p_height; ++y) {
        for (int32_t x = 0; x < p_width; ++x) {
            float nx = 0.5f, ny = 0.5f, nz = 1.0f, a = 0.0f;
            compute_normal_sample(
                p_height_bytes, h_stride, p_width, p_height, x, y,
                strength, w_corner, w_center, norm_div, y_sign, border,
                nx, ny, nz, a
            );
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x);
            float *out_px = reinterpret_cast<float *>(p_out_normals_bytes + idx * o_stride);
            out_px[0] = nx;
            out_px[1] = ny;
            out_px[2] = nz;
            out_px[3] = a;
        }
    }
}

void compute_normal_from_heightmap_r32f(
    const uint8_t *p_height_bytes,
    uint32_t p_height_stride,
    uint8_t *p_out_nz_bytes,
    uint32_t p_out_stride,
    int32_t p_width,
    int32_t p_height,
    float p_bump_strength,
    HeightmapGradientKernel p_kernel,
    bool p_wrap_seamless,
    bool p_invert_green_y
) noexcept {
    if (!p_height_bytes || !p_out_nz_bytes || p_width < 2 || p_height < 2) {
        return;
    }

    const uint32_t h_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(float)), p_height_stride);
    const uint32_t o_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(float)), p_out_stride);
    const float w_corner    = (p_kernel == HeightmapGradientKernel::SCHARR_3X3) ? 3.0f : 1.0f;
    const float w_center    = (p_kernel == HeightmapGradientKernel::SCHARR_3X3) ? 10.0f : 2.0f;
    const float norm_div    = 2.0f * (2.0f * w_corner + w_center);
    const float y_sign      = p_invert_green_y ? -1.0f : 1.0f;
    const float strength    = std::max(0.0f, p_bump_strength);
    const ImageBorderMode border = p_wrap_seamless ? ImageBorderMode::WRAP : ImageBorderMode::CLAMP;

    for (int32_t y = 0; y < p_height; ++y) {
        for (int32_t x = 0; x < p_width; ++x) {
            float nx = 0.5f, ny = 0.5f, nz = 1.0f, a = 0.0f;
            compute_normal_sample(
                p_height_bytes, h_stride, p_width, p_height, x, y,
                strength, w_corner, w_center, norm_div, y_sign, border,
                nx, ny, nz, a
            );
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x);
            *reinterpret_cast<float *>(p_out_nz_bytes + idx * o_stride) = nz;
        }
    }
}

void bilateral_denoise_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    float *p_scratch_rgba,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    float p_sigma_spatial,
    float p_sigma_range
) noexcept {
    if (!p_src_rgba || !p_dst_rgba || p_width <= 0 || p_height <= 0) {
        return;
    }

    const size_t total = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);
    float *target = (p_src_rgba == p_dst_rgba && p_scratch_rgba) ? p_scratch_rgba : p_dst_rgba;
    if (p_src_rgba == p_dst_rgba && !p_scratch_rgba) {
        return;
    }

    const int32_t rad       = std::clamp<int32_t>(p_radius, 1, 8);
    const float ss          = std::max(1e-4f, p_sigma_spatial);
    const float sr          = std::max(1e-4f, p_sigma_range);
    const float inv_2sigma_s2 = -1.0f / (2.0f * ss * ss);
    const float inv_2sigma_r2 = -1.0f / (2.0f * sr * sr);

    for (int32_t y = 0; y < p_height; ++y) {
        for (int32_t x = 0; x < p_width; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x);
            const float cr = read_rgba_channel(p_src_rgba, idx, 0u);
            const float cg = read_rgba_channel(p_src_rgba, idx, 1u);
            const float cb = read_rgba_channel(p_src_rgba, idx, 2u);
            const float ca = read_rgba_channel(p_src_rgba, idx, 3u);

            float ar = 0.0f, ag = 0.0f, ab = 0.0f, w_sum = 0.0f;
            for (int32_t dy = -rad; dy <= rad; ++dy) {
                const int32_t ny = std::clamp(y + dy, 0, p_height - 1);
                for (int32_t dx = -rad; dx <= rad; ++dx) {
                    const int32_t nx = std::clamp(x + dx, 0, p_width - 1);
                    const size_t n_idx = static_cast<size_t>(ny) * static_cast<size_t>(p_width) + static_cast<size_t>(nx);
                    const float sr_v = read_rgba_channel(p_src_rgba, n_idx, 0u);
                    const float sg_v = read_rgba_channel(p_src_rgba, n_idx, 1u);
                    const float sb_v = read_rgba_channel(p_src_rgba, n_idx, 2u);

                    const float d_spatial2 = static_cast<float>(dx * dx + dy * dy);
                    const float dr = sr_v - cr;
                    const float dg = sg_v - cg;
                    const float db = sb_v - cb;
                    const float d_range2 = dr * dr + dg * dg + db * db;
                    const float w = std::exp(d_spatial2 * inv_2sigma_s2 + d_range2 * inv_2sigma_r2);
                    ar += sr_v * w;
                    ag += sg_v * w;
                    ab += sb_v * w;
                    w_sum += w;
                }
            }

            if (w_sum > 1e-7f) {
                const float inv_w = 1.0f / w_sum;
                write_rgba_pixel(target, idx, ar * inv_w, ag * inv_w, ab * inv_w, ca);
            } else {
                write_rgba_pixel(target, idx, cr, cg, cb, ca);
            }
        }
    }

    if (target != p_dst_rgba) {
        copy_rgba_pixels(p_dst_rgba, target, total);
    }
}

void bilateral_denoise_r32f(
    const float *p_src,
    float *p_dst,
    float *p_scratch,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    float p_sigma_spatial,
    float p_sigma_range
) noexcept {
    if (!p_src || !p_dst || p_width <= 0 || p_height <= 0) {
        return;
    }

    const size_t total = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);
    float *target = (p_src == p_dst && p_scratch) ? p_scratch : p_dst;
    if (p_src == p_dst && !p_scratch) {
        return;
    }

    const int32_t rad         = std::clamp<int32_t>(p_radius, 1, 8);
    const float ss            = std::max(1e-4f, p_sigma_spatial);
    const float sr            = std::max(1e-4f, p_sigma_range);
    const float inv_2sigma_s2 = -1.0f / (2.0f * ss * ss);
    const float inv_2sigma_r2 = -1.0f / (2.0f * sr * sr);

    for (int32_t y = 0; y < p_height; ++y) {
        for (int32_t x = 0; x < p_width; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x);
            const float center = p_src[idx];
            float accum = 0.0f;
            float w_sum = 0.0f;

            for (int32_t dy = -rad; dy <= rad; ++dy) {
                const int32_t ny = std::clamp(y + dy, 0, p_height - 1);
                for (int32_t dx = -rad; dx <= rad; ++dx) {
                    const int32_t nx = std::clamp(x + dx, 0, p_width - 1);
                    const float sample = p_src[static_cast<size_t>(ny) * static_cast<size_t>(p_width) + static_cast<size_t>(nx)];
                    const float d_s2   = static_cast<float>(dx * dx + dy * dy);
                    const float d_r2   = (sample - center) * (sample - center);
                    const float w      = std::exp(d_s2 * inv_2sigma_s2 + d_r2 * inv_2sigma_r2);
                    accum += sample * w;
                    w_sum += w;
                }
            }
            target[idx] = (w_sum > 1e-7f) ? (accum / w_sum) : center;
        }
    }

    if (target != p_dst) {
        copy_r32f_pixels(p_dst, target, total);
    }
}

void morphological_filter_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    float *p_scratch_a_rgba,
    float *p_scratch_b_rgba,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    ImageMorphologicalOp p_op,
    ImageStructuringShape p_shape
) noexcept {
    if (!p_src_rgba || !p_dst_rgba || !p_scratch_a_rgba || p_width <= 0 || p_height <= 0) {
        return;
    }
    const int32_t rad  = std::clamp<int32_t>(p_radius, 1, 16);
    const size_t total = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);

    if (p_op == ImageMorphologicalOp::ERODE) {
        morph_pass_rgba32f(p_src_rgba, p_scratch_a_rgba, p_width, p_height, rad, p_shape, false);
        copy_rgba_pixels(p_dst_rgba, p_scratch_a_rgba, total);
    } else if (p_op == ImageMorphologicalOp::DILATE) {
        morph_pass_rgba32f(p_src_rgba, p_scratch_a_rgba, p_width, p_height, rad, p_shape, true);
        copy_rgba_pixels(p_dst_rgba, p_scratch_a_rgba, total);
    } else if (p_op == ImageMorphologicalOp::OPEN) {
        morph_pass_rgba32f(p_src_rgba, p_scratch_a_rgba, p_width, p_height, rad, p_shape, false);
        morph_pass_rgba32f(p_scratch_a_rgba, p_dst_rgba, p_width, p_height, rad, p_shape, true);
    } else if (p_op == ImageMorphologicalOp::CLOSE) {
        morph_pass_rgba32f(p_src_rgba, p_scratch_a_rgba, p_width, p_height, rad, p_shape, true);
        morph_pass_rgba32f(p_scratch_a_rgba, p_dst_rgba, p_width, p_height, rad, p_shape, false);
    } else {
        if (!p_scratch_b_rgba) {
            return;
        }
        morph_pass_rgba32f(p_src_rgba, p_scratch_a_rgba, p_width, p_height, rad, p_shape, true);
        morph_pass_rgba32f(p_src_rgba, p_scratch_b_rgba, p_width, p_height, rad, p_shape, false);
        for (size_t i = 0; i < total; ++i) {
            write_rgba_pixel(
                p_dst_rgba, i,
                read_rgba_channel(p_scratch_a_rgba, i, 0u) - read_rgba_channel(p_scratch_b_rgba, i, 0u),
                read_rgba_channel(p_scratch_a_rgba, i, 1u) - read_rgba_channel(p_scratch_b_rgba, i, 1u),
                read_rgba_channel(p_scratch_a_rgba, i, 2u) - read_rgba_channel(p_scratch_b_rgba, i, 2u),
                read_rgba_channel(p_src_rgba, i, 3u)
            );
        }
    }
}

void morphological_filter_r32f(
    const float *p_src,
    float *p_dst,
    float *p_scratch_a,
    float *p_scratch_b,
    int32_t p_width,
    int32_t p_height,
    int32_t p_radius,
    ImageMorphologicalOp p_op,
    ImageStructuringShape p_shape
) noexcept {
    if (!p_src || !p_dst || !p_scratch_a || p_width <= 0 || p_height <= 0) {
        return;
    }
    const int32_t rad  = std::clamp<int32_t>(p_radius, 1, 16);
    const size_t total = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);

    if (p_op == ImageMorphologicalOp::ERODE) {
        morph_pass_r32f(p_src, p_scratch_a, p_width, p_height, rad, p_shape, false);
        copy_r32f_pixels(p_dst, p_scratch_a, total);
    } else if (p_op == ImageMorphologicalOp::DILATE) {
        morph_pass_r32f(p_src, p_scratch_a, p_width, p_height, rad, p_shape, true);
        copy_r32f_pixels(p_dst, p_scratch_a, total);
    } else if (p_op == ImageMorphologicalOp::OPEN) {
        morph_pass_r32f(p_src, p_scratch_a, p_width, p_height, rad, p_shape, false);
        morph_pass_r32f(p_scratch_a, p_dst, p_width, p_height, rad, p_shape, true);
    } else if (p_op == ImageMorphologicalOp::CLOSE) {
        morph_pass_r32f(p_src, p_scratch_a, p_width, p_height, rad, p_shape, true);
        morph_pass_r32f(p_scratch_a, p_dst, p_width, p_height, rad, p_shape, false);
    } else {
        if (!p_scratch_b) {
            return;
        }
        morph_pass_r32f(p_src, p_scratch_a, p_width, p_height, rad, p_shape, true);
        morph_pass_r32f(p_src, p_scratch_b, p_width, p_height, rad, p_shape, false);
        for (size_t i = 0; i < total; ++i) {
            p_dst[i] = p_scratch_a[i] - p_scratch_b[i];
        }
    }
}

void build_histogram_cdf_lut(
    uint32_t *p_bins_256,
    float *p_cdf_lut_256,
    uint64_t p_pixel_count,
    float p_clahe_clip_limit
) noexcept {
    if (!p_bins_256 || !p_cdf_lut_256 || p_pixel_count == 0u) {
        return;
    }

    if (p_clahe_clip_limit > 0.0f) {
        const uint32_t limit = std::max<uint32_t>(
            1u,
            static_cast<uint32_t>((static_cast<float>(p_pixel_count) / 256.0f) * p_clahe_clip_limit)
        );
        uint64_t excess = 0;
        for (int i = 0; i < 256; ++i) {
            if (p_bins_256[i] > limit) {
                excess += (p_bins_256[i] - limit);
                p_bins_256[i] = limit;
            }
        }
        const uint32_t redist = static_cast<uint32_t>(excess / 256u);
        for (int i = 0; i < 256; ++i) {
            p_bins_256[i] += redist;
        }
    }

    uint64_t running = 0;
    uint64_t cdf_min = 0;
    for (int i = 0; i < 256; ++i) {
        running += p_bins_256[i];
        if (cdf_min == 0 && running > 0) {
            cdf_min = running;
        }
        p_cdf_lut_256[i] = static_cast<float>(running);
    }

    const float denom = std::max(1.0f, static_cast<float>(running - cdf_min));
    for (int i = 0; i < 256; ++i) {
        p_cdf_lut_256[i] = std::clamp((p_cdf_lut_256[i] - static_cast<float>(cdf_min)) / denom, 0.0f, 1.0f);
    }
}

void equalize_histogram_rgba32f(
    uint8_t *p_pixels_bytes,
    uint32_t p_stride,
    int64_t p_pixel_count,
    float p_blend_factor,
    float p_clahe_clip_limit,
    uint32_t *p_bins_256,
    float *p_cdf_lut_256
) noexcept {
    if (!p_pixels_bytes || !p_bins_256 || !p_cdf_lut_256 || p_pixel_count <= 0) {
        return;
    }

    const uint32_t stride = std::max<uint32_t>(16u, p_stride);
    const float blend     = std::clamp(p_blend_factor, 0.0f, 1.0f);

    for (int i = 0; i < 256; ++i) {
        p_bins_256[i]    = 0u;
        p_cdf_lut_256[i] = 0.0f;
    }

    for (int64_t i = 0; i < p_pixel_count; ++i) {
        const float *px = reinterpret_cast<const float *>(p_pixels_bytes + static_cast<size_t>(i) * stride);
        const float lum = rec709_luma(px[0], px[1], px[2]);
        const int32_t b = std::clamp<int32_t>(static_cast<int32_t>(lum * 255.0f + 0.5f), 0, 255);
        p_bins_256[b]++;
    }

    build_histogram_cdf_lut(p_bins_256, p_cdf_lut_256, static_cast<uint64_t>(p_pixel_count), p_clahe_clip_limit);

    for (int64_t i = 0; i < p_pixel_count; ++i) {
        float *px          = reinterpret_cast<float *>(p_pixels_bytes + static_cast<size_t>(i) * stride);
        const float old_lum = rec709_luma(px[0], px[1], px[2]);
        const int32_t b     = std::clamp<int32_t>(static_cast<int32_t>(old_lum * 255.0f + 0.5f), 0, 255);
        const float eq_lum  = p_cdf_lut_256[b];
        const float new_lum = old_lum + (eq_lum - old_lum) * blend;
        if (old_lum > 1e-5f) {
            const float scale = new_lum / old_lum;
            px[0] = std::clamp(px[0] * scale, 0.0f, 1.0f);
            px[1] = std::clamp(px[1] * scale, 0.0f, 1.0f);
            px[2] = std::clamp(px[2] * scale, 0.0f, 1.0f);
        } else {
            px[0] = px[1] = px[2] = new_lum;
        }
    }
}

void equalize_histogram_r32f(
    uint8_t *p_pixels_bytes,
    uint32_t p_stride,
    int64_t p_pixel_count,
    float p_blend_factor,
    float p_clahe_clip_limit,
    uint32_t *p_bins_256,
    float *p_cdf_lut_256
) noexcept {
    if (!p_pixels_bytes || !p_bins_256 || !p_cdf_lut_256 || p_pixel_count <= 0) {
        return;
    }

    const uint32_t stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(float)), p_stride);
    const float blend     = std::clamp(p_blend_factor, 0.0f, 1.0f);

    for (int i = 0; i < 256; ++i) {
        p_bins_256[i]    = 0u;
        p_cdf_lut_256[i] = 0.0f;
    }

    for (int64_t i = 0; i < p_pixel_count; ++i) {
        const float lum = std::clamp(*reinterpret_cast<const float *>(p_pixels_bytes + static_cast<size_t>(i) * stride), 0.0f, 1.0f);
        const int32_t b = std::clamp<int32_t>(static_cast<int32_t>(lum * 255.0f + 0.5f), 0, 255);
        p_bins_256[b]++;
    }

    build_histogram_cdf_lut(p_bins_256, p_cdf_lut_256, static_cast<uint64_t>(p_pixel_count), p_clahe_clip_limit);

    for (int64_t i = 0; i < p_pixel_count; ++i) {
        float &v          = *reinterpret_cast<float *>(p_pixels_bytes + static_cast<size_t>(i) * stride);
        const float clamp_v = std::clamp(v, 0.0f, 1.0f);
        const int32_t b   = std::clamp<int32_t>(static_cast<int32_t>(clamp_v * 255.0f + 0.5f), 0, 255);
        v                 = clamp_v + (p_cdf_lut_256[b] - clamp_v) * blend;
    }
}

ImageHistogramStatsPOD compute_histogram_stats_rgba32f(
    const float *p_pixels_rgba,
    int64_t p_pixel_count,
    uint32_t *p_out_bins_256
) noexcept {
    ImageHistogramStatsPOD stats{};
    if (!p_pixels_rgba || p_pixel_count <= 0) {
        return stats;
    }

    std::array<uint32_t, 256> local_bins{};
    uint32_t *bins = p_out_bins_256 ? p_out_bins_256 : local_bins.data();
    for (int i = 0; i < 256; ++i) {
        bins[i] = 0u;
    }

    float min_l = 1.0f;
    float max_l = 0.0f;
    double sum  = 0.0;
    double sum2 = 0.0;

    for (int64_t i = 0; i < p_pixel_count; ++i) {
        const size_t idx = static_cast<size_t>(i);
        const float lum  = rec709_luma(
            read_rgba_channel(p_pixels_rgba, idx, 0u),
            read_rgba_channel(p_pixels_rgba, idx, 1u),
            read_rgba_channel(p_pixels_rgba, idx, 2u)
        );
        min_l = std::min(min_l, lum);
        max_l = std::max(max_l, lum);
        sum += static_cast<double>(lum);
        sum2 += static_cast<double>(lum) * static_cast<double>(lum);
        const int32_t b = std::clamp<int32_t>(static_cast<int32_t>(lum * 255.0f + 0.5f), 0, 255);
        bins[b]++;
    }

    const double inv_n = 1.0 / static_cast<double>(p_pixel_count);
    const double mean  = sum * inv_n;
    const double var   = std::max(0.0, (sum2 * inv_n) - (mean * mean));

    stats.min_luma     = min_l;
    stats.max_luma     = max_l;
    stats.mean_luma    = static_cast<float>(mean);
    stats.std_dev_luma = static_cast<float>(std::sqrt(var));
    stats.pixel_count  = static_cast<uint64_t>(p_pixel_count);

    const uint64_t target_p05 = std::max<uint64_t>(1u, static_cast<uint64_t>(std::ceil(static_cast<double>(p_pixel_count) * 0.05)));
    const uint64_t target_p50 = std::max<uint64_t>(1u, static_cast<uint64_t>(std::ceil(static_cast<double>(p_pixel_count) * 0.50)));
    const uint64_t target_p95 = std::max<uint64_t>(1u, static_cast<uint64_t>(std::ceil(static_cast<double>(p_pixel_count) * 0.95)));

    uint64_t running = 0u;
    bool got_p05 = false, got_p50 = false, got_p95 = false;
    for (uint32_t b = 0; b < 256u; ++b) {
        const uint32_t cnt = bins[b];
        if (cnt > 0u) {
            stats.non_zero_bins++;
            if (cnt > stats.peak_bin_count) {
                stats.peak_bin_count = cnt;
                stats.peak_bin       = b;
            }
        }
        running += cnt;
        const float bin_luma = static_cast<float>(b) / 255.0f;
        if (!got_p05 && running >= target_p05) {
            stats.p05_luma = bin_luma;
            got_p05        = true;
        }
        if (!got_p50 && running >= target_p50) {
            stats.p50_luma = bin_luma;
            got_p50        = true;
        }
        if (!got_p95 && running >= target_p95) {
            stats.p95_luma = bin_luma;
            got_p95        = true;
        }
    }

    return stats;
}

void seamless_tile_blend_rgba32f(
    float *p_pixels_rgba,
    float *p_scratch_rgba,
    int32_t p_width,
    int32_t p_height,
    float p_margin_ratio,
    bool p_variance_preserving
) noexcept {
    if (!p_pixels_rgba || !p_scratch_rgba || p_width < 2 || p_height < 2) {
        return;
    }

    const size_t total = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);
    copy_rgba_pixels(p_scratch_rgba, p_pixels_rgba, total);

    const float margin = std::clamp(p_margin_ratio, 0.01f, 0.5f);

    float mean_r = 0.0f, mean_g = 0.0f, mean_b = 0.0f;
    if (p_variance_preserving) {
        double sr = 0.0, sg = 0.0, sb = 0.0;
        for (size_t i = 0; i < total; ++i) {
            sr += read_rgba_channel(p_scratch_rgba, i, 0u);
            sg += read_rgba_channel(p_scratch_rgba, i, 1u);
            sb += read_rgba_channel(p_scratch_rgba, i, 2u);
        }
        const double inv_n = 1.0 / static_cast<double>(total);
        mean_r = static_cast<float>(sr * inv_n);
        mean_g = static_cast<float>(sg * inv_n);
        mean_b = static_cast<float>(sb * inv_n);
    }

    for (int32_t y = 0; y < p_height; ++y) {
        const float wy   = smooth_edge_weight(y, p_height, margin);
        const int32_t sy = (y + p_height / 2) % p_height;
        for (int32_t x = 0; x < p_width; ++x) {
            const float wx   = smooth_edge_weight(x, p_width, margin);
            const int32_t sx = (x + p_width / 2) % p_width;
            const float alpha = wx * wy;

            const size_t i0 = static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x);
            const size_t i1 = static_cast<size_t>(sy) * static_cast<size_t>(p_width) + static_cast<size_t>(sx);

            const float r0 = read_rgba_channel(p_scratch_rgba, i0, 0u);
            const float g0 = read_rgba_channel(p_scratch_rgba, i0, 1u);
            const float b0 = read_rgba_channel(p_scratch_rgba, i0, 2u);
            const float a0 = read_rgba_channel(p_scratch_rgba, i0, 3u);

            const float r1 = read_rgba_channel(p_scratch_rgba, i1, 0u);
            const float g1 = read_rgba_channel(p_scratch_rgba, i1, 1u);
            const float b1 = read_rgba_channel(p_scratch_rgba, i1, 2u);
            const float a1 = read_rgba_channel(p_scratch_rgba, i1, 3u);

            float out_r = r1 + (r0 - r1) * alpha;
            float out_g = g1 + (g0 - g1) * alpha;
            float out_b = b1 + (b0 - b1) * alpha;
            const float out_a = a1 + (a0 - a1) * alpha;

            if (p_variance_preserving) {
                const float inv_alpha = 1.0f - alpha;
                const float var_norm  = 1.0f / std::sqrt(std::max(1e-4f, alpha * alpha + inv_alpha * inv_alpha));
                out_r = std::clamp(mean_r + (out_r - mean_r) * var_norm, 0.0f, 1.0f);
                out_g = std::clamp(mean_g + (out_g - mean_g) * var_norm, 0.0f, 1.0f);
                out_b = std::clamp(mean_b + (out_b - mean_b) * var_norm, 0.0f, 1.0f);
            }

            write_rgba_pixel(p_pixels_rgba, i0, out_r, out_g, out_b, out_a);
        }
    }
}

void seamless_tile_blend_r32f(
    float *p_pixels,
    float *p_scratch,
    int32_t p_width,
    int32_t p_height,
    float p_margin_ratio,
    bool p_variance_preserving
) noexcept {
    if (!p_pixels || !p_scratch || p_width < 2 || p_height < 2) {
        return;
    }

    const size_t total = static_cast<size_t>(p_width) * static_cast<size_t>(p_height);
    copy_r32f_pixels(p_scratch, p_pixels, total);

    const float margin = std::clamp(p_margin_ratio, 0.01f, 0.5f);

    float mean_v = 0.0f;
    if (p_variance_preserving) {
        double sv = 0.0;
        for (size_t i = 0; i < total; ++i) {
            sv += p_scratch[i];
        }
        mean_v = static_cast<float>(sv / static_cast<double>(total));
    }

    for (int32_t y = 0; y < p_height; ++y) {
        const float wy   = smooth_edge_weight(y, p_height, margin);
        const int32_t sy = (y + p_height / 2) % p_height;
        for (int32_t x = 0; x < p_width; ++x) {
            const float wx   = smooth_edge_weight(x, p_width, margin);
            const int32_t sx = (x + p_width / 2) % p_width;
            const float alpha = wx * wy;

            const size_t i0 = static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x);
            const size_t i1 = static_cast<size_t>(sy) * static_cast<size_t>(p_width) + static_cast<size_t>(sx);

            float out_v = p_scratch[i1] + (p_scratch[i0] - p_scratch[i1]) * alpha;
            if (p_variance_preserving) {
                const float inv_alpha = 1.0f - alpha;
                const float var_norm  = 1.0f / std::sqrt(std::max(1e-4f, alpha * alpha + inv_alpha * inv_alpha));
                out_v = std::clamp(mean_v + (out_v - mean_v) * var_norm, 0.0f, 1.0f);
            }
            p_pixels[i0] = out_v;
        }
    }
}

void mipmap_downsample_rgba32f(
    const float *p_src_rgba,
    float *p_dst_rgba,
    int32_t p_src_width,
    int32_t p_src_height,
    MipmapFilterMode p_filter_mode
) noexcept {
    if (!p_src_rgba || !p_dst_rgba || p_src_width < 2 || p_src_height < 2) {
        return;
    }

    const int32_t dw = std::max<int32_t>(1, p_src_width / 2);
    const int32_t dh = std::max<int32_t>(1, p_src_height / 2);

    for (int32_t y = 0; y < dh; ++y) {
        for (int32_t x = 0; x < dw; ++x) {
            const int32_t sx   = x * 2;
            const int32_t sy   = y * 2;
            const int32_t sx1  = std::min(p_src_width - 1, sx + 1);
            const int32_t sy1  = std::min(p_src_height - 1, sy + 1);
            const size_t i00   = static_cast<size_t>(sy) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx);
            const size_t i10   = static_cast<size_t>(sy) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx1);
            const size_t i01   = static_cast<size_t>(sy1) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx);
            const size_t i11   = static_cast<size_t>(sy1) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx1);
            const size_t d_idx = static_cast<size_t>(y) * static_cast<size_t>(dw) + static_cast<size_t>(x);

            if (p_filter_mode == MipmapFilterMode::BOX_2X2) {
                for (size_t c = 0; c < 4u; ++c) {
                    p_dst_rgba[d_idx * 4u + c] = 0.25f * (
                        read_rgba_channel(p_src_rgba, i00, c) +
                        read_rgba_channel(p_src_rgba, i10, c) +
                        read_rgba_channel(p_src_rgba, i01, c) +
                        read_rgba_channel(p_src_rgba, i11, c)
                    );
                }
            } else if (p_filter_mode == MipmapFilterMode::MAX_POOLING) {
                for (size_t c = 0; c < 4u; ++c) {
                    p_dst_rgba[d_idx * 4u + c] = std::max({
                        read_rgba_channel(p_src_rgba, i00, c),
                        read_rgba_channel(p_src_rgba, i10, c),
                        read_rgba_channel(p_src_rgba, i01, c),
                        read_rgba_channel(p_src_rgba, i11, c)
                    });
                }
            } else if (p_filter_mode == MipmapFilterMode::MIN_POOLING) {
                for (size_t c = 0; c < 4u; ++c) {
                    p_dst_rgba[d_idx * 4u + c] = std::min({
                        read_rgba_channel(p_src_rgba, i00, c),
                        read_rgba_channel(p_src_rgba, i10, c),
                        read_rgba_channel(p_src_rgba, i01, c),
                        read_rgba_channel(p_src_rgba, i11, c)
                    });
                }
            } else {
                float ar = 0.0f, ag = 0.0f, ab = 0.0f, aa = 0.0f, w_sum = 0.0f;
                const float cx = static_cast<float>(sx) + 0.5f;
                const float cy = static_cast<float>(sy) + 0.5f;
                for (int32_t ky = -1; ky <= 2; ++ky) {
                    const int32_t ny = std::clamp(sy + ky, 0, p_src_height - 1);
                    const float wy   = lanczos2_weight((static_cast<float>(ny) - cy) * 0.5f);
                    for (int32_t kx = -1; kx <= 2; ++kx) {
                        const int32_t nx = std::clamp(sx + kx, 0, p_src_width - 1);
                        const float wx   = lanczos2_weight((static_cast<float>(nx) - cx) * 0.5f);
                        const float w    = wx * wy;
                        const size_t n_idx = static_cast<size_t>(ny) * static_cast<size_t>(p_src_width) + static_cast<size_t>(nx);
                        ar += read_rgba_channel(p_src_rgba, n_idx, 0u) * w;
                        ag += read_rgba_channel(p_src_rgba, n_idx, 1u) * w;
                        ab += read_rgba_channel(p_src_rgba, n_idx, 2u) * w;
                        aa += read_rgba_channel(p_src_rgba, n_idx, 3u) * w;
                        w_sum += w;
                    }
                }
                if (w_sum > 1e-6f) {
                    const float inv_w = 1.0f / w_sum;
                    write_rgba_pixel(p_dst_rgba, d_idx, ar * inv_w, ag * inv_w, ab * inv_w, aa * inv_w);
                } else {
                    write_rgba_pixel(
                        p_dst_rgba, d_idx,
                        read_rgba_channel(p_src_rgba, i00, 0u),
                        read_rgba_channel(p_src_rgba, i00, 1u),
                        read_rgba_channel(p_src_rgba, i00, 2u),
                        read_rgba_channel(p_src_rgba, i00, 3u)
                    );
                }
            }
        }
    }
}

void mipmap_downsample_r32f(
    const float *p_src,
    float *p_dst,
    int32_t p_src_width,
    int32_t p_src_height,
    MipmapFilterMode p_filter_mode
) noexcept {
    if (!p_src || !p_dst || p_src_width < 2 || p_src_height < 2) {
        return;
    }

    const int32_t dw = std::max<int32_t>(1, p_src_width / 2);
    const int32_t dh = std::max<int32_t>(1, p_src_height / 2);

    for (int32_t y = 0; y < dh; ++y) {
        for (int32_t x = 0; x < dw; ++x) {
            const int32_t sx  = x * 2;
            const int32_t sy  = y * 2;
            const int32_t sx1 = std::min(p_src_width - 1, sx + 1);
            const int32_t sy1 = std::min(p_src_height - 1, sy + 1);

            const float v00 = p_src[static_cast<size_t>(sy) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx)];
            const float v10 = p_src[static_cast<size_t>(sy) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx1)];
            const float v01 = p_src[static_cast<size_t>(sy1) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx)];
            const float v11 = p_src[static_cast<size_t>(sy1) * static_cast<size_t>(p_src_width) + static_cast<size_t>(sx1)];
            const size_t d_idx = static_cast<size_t>(y) * static_cast<size_t>(dw) + static_cast<size_t>(x);

            if (p_filter_mode == MipmapFilterMode::MAX_POOLING) {
                p_dst[d_idx] = std::max({v00, v10, v01, v11});
            } else if (p_filter_mode == MipmapFilterMode::MIN_POOLING) {
                p_dst[d_idx] = std::min({v00, v10, v01, v11});
            } else if (p_filter_mode == MipmapFilterMode::LANCZOS_2) {
                float accum = 0.0f;
                float w_sum = 0.0f;
                const float cx = static_cast<float>(sx) + 0.5f;
                const float cy = static_cast<float>(sy) + 0.5f;
                for (int32_t ky = -1; ky <= 2; ++ky) {
                    const int32_t ny = std::clamp(sy + ky, 0, p_src_height - 1);
                    const float wy   = lanczos2_weight((static_cast<float>(ny) - cy) * 0.5f);
                    for (int32_t kx = -1; kx <= 2; ++kx) {
                        const int32_t nx = std::clamp(sx + kx, 0, p_src_width - 1);
                        const float wx   = lanczos2_weight((static_cast<float>(nx) - cx) * 0.5f);
                        const float w    = wx * wy;
                        accum += p_src[static_cast<size_t>(ny) * static_cast<size_t>(p_src_width) + static_cast<size_t>(nx)] * w;
                        w_sum += w;
                    }
                }
                p_dst[d_idx] = (w_sum > 1e-6f) ? (accum / w_sum) : v00;
            } else {
                p_dst[d_idx] = (v00 + v10 + v01 + v11) * 0.25f;
            }
        }
    }
}

void compute_sobel_gradient_magnitude_r32f(
    const uint8_t *p_src_bytes,
    uint32_t p_src_stride,
    bool p_is_rgba32f,
    float *p_out_mag,
    int32_t p_width,
    int32_t p_height
) noexcept {
    if (!p_src_bytes || !p_out_mag || p_width < 2 || p_height < 2) {
        return;
    }

    const uint32_t stride = std::max<uint32_t>(p_is_rgba32f ? 16u : static_cast<uint32_t>(sizeof(float)), p_src_stride);
    auto sample_lum = [&](int32_t x, int32_t y) noexcept -> float {
        const int32_t cx = std::clamp(x, 0, p_width - 1);
        const int32_t cy = std::clamp(y, 0, p_height - 1);
        const uint8_t *ptr = p_src_bytes + (static_cast<size_t>(cy) * static_cast<size_t>(p_width) + static_cast<size_t>(cx)) * stride;
        if (p_is_rgba32f) {
            const float *c = reinterpret_cast<const float *>(ptr);
            return rec709_luma(c[0], c[1], c[2]);
        }
        return *reinterpret_cast<const float *>(ptr);
    };

    for (int32_t y = 0; y < p_height; ++y) {
        for (int32_t x = 0; x < p_width; ++x) {
            const float i00 = sample_lum(x - 1, y - 1);
            const float i10 = sample_lum(x,     y - 1);
            const float i20 = sample_lum(x + 1, y - 1);
            const float i01 = sample_lum(x - 1, y);
            const float i21 = sample_lum(x + 1, y);
            const float i02 = sample_lum(x - 1, y + 1);
            const float i12 = sample_lum(x,     y + 1);
            const float i22 = sample_lum(x + 1, y + 1);

            const float gx = ((i20 + 2.0f * i21 + i22) - (i00 + 2.0f * i01 + i02)) * 0.125f;
            const float gy = ((i02 + 2.0f * i12 + i22) - (i00 + 2.0f * i10 + i20)) * 0.125f;
            p_out_mag[static_cast<size_t>(y) * static_cast<size_t>(p_width) + static_cast<size_t>(x)] = std::sqrt(gx * gx + gy * gy);
        }
    }
}

} // namespace ideam::core::images

#pragma once

/**
 * @file rect_atlas_packer.h
 * @brief Pure C++26 MaxRects (Best-Short-Side-Fit) 2D Rectangle Bin Packer.
 *
 * Replaces legacy GDScript rectangle packing with a sub-millisecond, allocation-light
 * C++26 packer for UI atlas subviewports (`UIAtlasSubViewport`). Supports inter-rect
 * padding to prevent bilinear texture bleeding on 3D UI meshes.
 *
 * @note Layer isolation: Pure C++26 STL with zero `godot_cpp` dependencies.
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <type_traits>
#include <vector>

namespace ideam::core {

/**
 * @brief 16-byte aligned input rectangle descriptor for MaxRects atlas packing.
 */
struct alignas(16) AtlasRectInput {
    int32_t id = 0;       ///< Caller-defined identifier preserved in output.
    int32_t width = 0;    ///< Requested rectangle width in pixels.
    int32_t height = 0;   ///< Requested rectangle height in pixels.
    int32_t reserved = 0; ///< Explicit padding for 16-byte alignment.
};

static_assert(std::is_trivially_copyable_v<AtlasRectInput>, "AtlasRectInput must be trivially copyable.");
static_assert(sizeof(AtlasRectInput) == 16, "AtlasRectInput must be 16 bytes.");

/**
 * @brief 16-byte aligned packed rectangle placement and normalized UV coordinates.
 */
struct alignas(16) AtlasRectResult {
    int32_t id = 0;           ///< Caller-defined identifier matching input.
    int32_t x = 0;            ///< Packed X origin in pixels.
    int32_t y = 0;            ///< Packed Y origin in pixels.
    int32_t width = 0;        ///< Clamped packed width in pixels.
    int32_t height = 0;       ///< Clamped packed height in pixels.
    float u0 = 0.0f;          ///< Normalized left UV coordinate.
    float v0 = 0.0f;          ///< Normalized top UV coordinate.
    float du = 0.0f;          ///< Normalized horizontal UV span.
    float dv = 0.0f;          ///< Normalized vertical UV span.
    bool packed = false;      ///< True if the rectangle fit inside the atlas.
    uint8_t reserved[11] = {}; ///< Explicit padding for 16-byte alignment (48 bytes total).
};

static_assert(std::is_trivially_copyable_v<AtlasRectResult>, "AtlasRectResult must be trivially copyable.");
static_assert(sizeof(AtlasRectResult) == 48, "AtlasRectResult must be 48 bytes.");

/**
 * @brief Stateless MaxRects-BSSF (Best-Short-Side-Fit) 2D bin packer.
 */
class RectAtlasPacker {
private:
    struct FreeRect {
        int32_t x = 0;
        int32_t y = 0;
        int32_t w = 0;
        int32_t h = 0;
    };

    static inline bool _intersects(const FreeRect &a, const FreeRect &b) noexcept {
        return !(a.x >= b.x + b.w || a.x + a.w <= b.x || a.y >= b.y + b.h || a.y + a.h <= b.y);
    }

    static inline bool _is_contained_in(const FreeRect &a, const FreeRect &b) noexcept {
        return a.x >= b.x && a.y >= b.y && (a.x + a.w) <= (b.x + b.w) && (a.y + a.h) <= (b.y + b.h);
    }

    static void _split_free_node(std::vector<FreeRect> &r_free, const FreeRect &p_used) {
        std::vector<FreeRect> added;
        for (size_t i = 0; i < r_free.size();) {
            if (!_intersects(r_free[i], p_used)) {
                ++i;
                continue;
            }
            const FreeRect cur = r_free[i];
            r_free.erase(r_free.begin() + static_cast<ptrdiff_t>(i));

            if (p_used.x > cur.x && p_used.x < cur.x + cur.w) {
                added.push_back(FreeRect{ cur.x, cur.y, p_used.x - cur.x, cur.h });
            }
            if (p_used.x + p_used.w < cur.x + cur.w) {
                added.push_back(FreeRect{ p_used.x + p_used.w, cur.y, (cur.x + cur.w) - (p_used.x + p_used.w), cur.h });
            }
            if (p_used.y > cur.y && p_used.y < cur.y + cur.h) {
                added.push_back(FreeRect{ cur.x, cur.y, cur.w, p_used.y - cur.y });
            }
            if (p_used.y + p_used.h < cur.y + cur.h) {
                added.push_back(FreeRect{ cur.x, p_used.y + p_used.h, cur.w, (cur.y + cur.h) - (p_used.y + p_used.h) });
            }
        }

        r_free.insert(r_free.end(), added.begin(), added.end());

        // Prune redundant free rectangles contained within larger ones
        for (size_t i = 0; i < r_free.size(); ++i) {
            for (size_t j = i + 1; j < r_free.size();) {
                if (_is_contained_in(r_free[i], r_free[j])) {
                    r_free.erase(r_free.begin() + static_cast<ptrdiff_t>(i));
                    --i;
                    break;
                }
                if (_is_contained_in(r_free[j], r_free[i])) {
                    r_free.erase(r_free.begin() + static_cast<ptrdiff_t>(j));
                } else {
                    ++j;
                }
            }
        }
    }

public:
    /**
     * @brief Packs input rectangles into `[0, p_atlas_w) x [0, p_atlas_h)` using MaxRects-BSSF.
     * @param p_inputs Span of requested rectangles to pack.
     * @param p_atlas_w Target atlas width in pixels.
     * @param p_atlas_h Target atlas height in pixels.
     * @param p_padding_px Inter-rectangle padding in pixels (clamped to `>= 0`).
     * @param r_results Output placement vector matching `p_inputs` indices.
     * @return `true` if every input rectangle fit; partial placements remain marked via `packed`.
     */
    [[nodiscard]] static bool pack(
            std::span<const AtlasRectInput> p_inputs,
            int32_t p_atlas_w,
            int32_t p_atlas_h,
            int32_t p_padding_px,
            std::vector<AtlasRectResult> &r_results) {
        r_results.clear();
        r_results.resize(p_inputs.size());
        if (p_inputs.empty() || p_atlas_w <= 0 || p_atlas_h <= 0) {
            return p_inputs.empty();
        }

        const int32_t pad = std::max<int32_t>(0, p_padding_px);

        // Sort indices by descending area (and longer side tie-breaker) for high packing density
        std::vector<size_t> order(p_inputs.size());
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            const int64_t area_a = static_cast<int64_t>(p_inputs[a].width) * p_inputs[a].height;
            const int64_t area_b = static_cast<int64_t>(p_inputs[b].width) * p_inputs[b].height;
            if (area_a != area_b) {
                return area_a > area_b;
            }
            return std::max(p_inputs[a].width, p_inputs[a].height) > std::max(p_inputs[b].width, p_inputs[b].height);
        });

        std::vector<FreeRect> free_rects;
        free_rects.reserve(p_inputs.size() * 4 + 8);
        free_rects.push_back(FreeRect{ 0, 0, p_atlas_w, p_atlas_h });

        const float inv_w = 1.0f / static_cast<float>(p_atlas_w);
        const float inv_h = 1.0f / static_cast<float>(p_atlas_h);
        bool all_packed = true;

        for (size_t idx : order) {
            const AtlasRectInput &in = p_inputs[idx];
            AtlasRectResult &out = r_results[idx];
            out.id = in.id;
            out.width = std::max<int32_t>(1, in.width);
            out.height = std::max<int32_t>(1, in.height);

            const int32_t req_w = out.width + pad;
            const int32_t req_h = out.height + pad;

            int32_t best_short = std::numeric_limits<int32_t>::max();
            int32_t best_long = std::numeric_limits<int32_t>::max();
            size_t best_idx = free_rects.size();

            for (size_t f = 0; f < free_rects.size(); ++f) {
                const FreeRect &fr = free_rects[f];
                if (fr.w >= req_w && fr.h >= req_h) {
                    const int32_t left_h = fr.w - req_w;
                    const int32_t left_v = fr.h - req_h;
                    const int32_t short_side = std::min(left_h, left_v);
                    const int32_t long_side = std::max(left_h, left_v);
                    if (short_side < best_short || (short_side == best_short && long_side < best_long)) {
                        best_short = short_side;
                        best_long = long_side;
                        best_idx = f;
                    }
                }
            }

            if (best_idx == free_rects.size()) {
                out.packed = false;
                all_packed = false;
                continue;
            }

            const FreeRect chosen = free_rects[best_idx];
            out.x = chosen.x;
            out.y = chosen.y;
            out.u0 = static_cast<float>(out.x) * inv_w;
            out.v0 = static_cast<float>(out.y) * inv_h;
            out.du = static_cast<float>(out.width) * inv_w;
            out.dv = static_cast<float>(out.height) * inv_h;
            out.packed = true;

            _split_free_node(free_rects, FreeRect{ chosen.x, chosen.y, req_w, req_h });
        }

        return all_packed;
    }
};

} // namespace ideam::core

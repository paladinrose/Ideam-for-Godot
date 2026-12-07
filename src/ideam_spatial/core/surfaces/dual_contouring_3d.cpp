#include "core/surfaces/dual_contouring_3d.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ideam::core {

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> DualContouring3D<T>::polygonize_csg_tree(
    const CSGSplineTree3D<T> &p_tree,
    uint32_t p_base_resolution,
    uint8_t p_lod_level,
    uint32_t p_patch_id
) {
    SurfaceQuadMesh3D<T> mesh;
    if (!p_tree.is_valid() || !p_tree.has_bounds()) {
        return mesh;
    }

    const uint32_t max_res = std::clamp<uint32_t>(
        resolve_surface_lod_divs(std::clamp<uint32_t>(p_base_resolution, 8u, 56u), p_lod_level),
        6u,
        56u
    );

    const Vec3 raw_min = p_tree.get_bounds_min();
    const Vec3 raw_max = p_tree.get_bounds_max();
    const Vec3 raw_ext = raw_max - raw_min;
    const T longest    = std::max({raw_ext.x, raw_ext.y, raw_ext.z, static_cast<T>(1e-3)});
    const T cell_size  = longest / static_cast<T>(max_res);

    // Pad by 2 voxels on every side so closed surfaces never clip the grid boundary.
    const Vec3 pad(cell_size * static_cast<T>(2));
    const Vec3 bmin = raw_min - pad;
    const Vec3 bmax = raw_max + pad;
    const Vec3 ext  = bmax - bmin;

    const uint32_t nx = std::clamp<uint32_t>(static_cast<uint32_t>(std::ceil(ext.x / cell_size)), 4u, 60u);
    const uint32_t ny = std::clamp<uint32_t>(static_cast<uint32_t>(std::ceil(ext.y / cell_size)), 4u, 60u);
    const uint32_t nz = std::clamp<uint32_t>(static_cast<uint32_t>(std::ceil(ext.z / cell_size)), 4u, 60u);

    const uint32_t gx = nx + 1u;
    const uint32_t gy = ny + 1u;
    const uint32_t gz = nz + 1u;

    auto grid_idx = [&](uint32_t x, uint32_t y, uint32_t z) -> size_t {
        return (static_cast<size_t>(z) * gy + y) * gx + x;
    };
    auto cell_idx = [&](uint32_t x, uint32_t y, uint32_t z) -> size_t {
        return (static_cast<size_t>(z) * ny + y) * nx + x;
    };
    auto grid_pos = [&](uint32_t x, uint32_t y, uint32_t z) -> Vec3 {
        return bmin + Vec3(static_cast<T>(x), static_cast<T>(y), static_cast<T>(z)) * cell_size;
    };

    // 1. Sample SDF on grid corners.
    std::vector<T> sdf(static_cast<size_t>(gx) * gy * gz, static_cast<T>(1e6));
    for (uint32_t z = 0u; z < gz; ++z) {
        for (uint32_t y = 0u; y < gy; ++y) {
            for (uint32_t x = 0u; x < gx; ++x) {
                sdf[grid_idx(x, y, z)] = p_tree.evaluate_sdf(grid_pos(x, y, z));
            }
        }
    }

    // 2. Place one dual vertex per sign-change voxel.
    static constexpr uint32_t kEdges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7},
        {0, 2}, {1, 3}, {4, 6}, {5, 7},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    static constexpr uint32_t kCornerOff[8][3] = {
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
        {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}
    };

    std::vector<int32_t> cell_vert(static_cast<size_t>(nx) * ny * nz, -1);

    for (uint32_t z = 0u; z < nz; ++z) {
        for (uint32_t y = 0u; y < ny; ++y) {
            for (uint32_t x = 0u; x < nx; ++x) {
                T vals[8];
                Vec3 pts[8];
                uint8_t mask = 0u;
                for (int c = 0; c < 8; ++c) {
                    const uint32_t cx = x + kCornerOff[c][0];
                    const uint32_t cy = y + kCornerOff[c][1];
                    const uint32_t cz = z + kCornerOff[c][2];
                    vals[c] = sdf[grid_idx(cx, cy, cz)];
                    pts[c]  = grid_pos(cx, cy, cz);
                    if (vals[c] <= static_cast<T>(0)) mask |= static_cast<uint8_t>(1u << c);
                }
                if (mask == 0u || mask == 255u) continue;

                Vec3 accum(static_cast<T>(0));
                int crossings = 0;
                for (int e = 0; e < 12; ++e) {
                    const uint32_t c0 = kEdges[e][0];
                    const uint32_t c1 = kEdges[e][1];
                    const bool in0 = (vals[c0] <= static_cast<T>(0));
                    const bool in1 = (vals[c1] <= static_cast<T>(0));
                    if (in0 == in1) continue;

                    const T denom = vals[c0] - vals[c1];
                    const T t = (std::abs(denom) > static_cast<T>(1e-8))
                        ? std::clamp(vals[c0] / denom, static_cast<T>(0), static_cast<T>(1))
                        : static_cast<T>(0.5);
                    accum += glm::mix(pts[c0], pts[c1], t);
                    ++crossings;
                }
                if (crossings == 0) continue;

                Vec3 vpos = accum / static_cast<T>(crossings);
                // Refine dual vertex onto exact zero-level surface via 2 Newton steps clamped to cell.
                const Vec3 cmin = pts[0];
                const Vec3 cmax = pts[7];
                for (int iter = 0; iter < 2; ++iter) {
                    const T d = p_tree.evaluate_sdf(vpos);
                    const Vec3 g = p_tree.evaluate_gradient(vpos, cell_size * static_cast<T>(0.15));
                    vpos = glm::clamp(vpos - g * d, cmin, cmax);
                }

                const Vec3 n = p_tree.evaluate_gradient(vpos, cell_size * static_cast<T>(0.2));
                const Vec3 abs_n = glm::abs(n);
                glm::vec<2, T> uv;
                if (abs_n.y >= abs_n.x && abs_n.y >= abs_n.z) {
                    uv = glm::vec<2, T>(vpos.x, vpos.z);
                } else if (abs_n.x >= abs_n.z) {
                    uv = glm::vec<2, T>(vpos.z, vpos.y);
                } else {
                    uv = glm::vec<2, T>(vpos.x, vpos.y);
                }

                const int32_t vid = static_cast<int32_t>(mesh.positions.size());
                cell_vert[cell_idx(x, y, z)] = vid;
                mesh.positions.push_back(vpos);
                mesh.normals.push_back(n);
                mesh.tangents.emplace_back(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0), static_cast<T>(1));
                mesh.uvs.push_back(uv);
                mesh.vertex_patch_ids.push_back(p_patch_id);
                mesh.vertex_ring_indices.push_back(0u);
                mesh.vertex_min_lod_levels.push_back(p_lod_level);
            }
        }
    }

    auto emit_quad = [&](int32_t a, int32_t b, int32_t c, int32_t d, bool flip) {
        if (a < 0 || b < 0 || c < 0 || d < 0) return;
        if (flip) {
            mesh.quads.emplace_back(static_cast<uint32_t>(a), static_cast<uint32_t>(d), static_cast<uint32_t>(c), static_cast<uint32_t>(b));
        } else {
            mesh.quads.emplace_back(static_cast<uint32_t>(a), static_cast<uint32_t>(b), static_cast<uint32_t>(c), static_cast<uint32_t>(d));
        }
        mesh.quad_patch_ids.push_back(p_patch_id);
    };

    // 3. Emit dual quads across every interior sign-change grid edge (X, Y, Z axes).
    for (uint32_t z = 1u; z < nz; ++z) {
        for (uint32_t y = 1u; y < ny; ++y) {
            for (uint32_t x = 1u; x < nx; ++x) {
                const bool s0 = sdf[grid_idx(x, y, z)] <= static_cast<T>(0);

                // Edge along +X -> quad in YZ plane
                if (x + 1u < gx) {
                    const bool sx = sdf[grid_idx(x + 1u, y, z)] <= static_cast<T>(0);
                    if (s0 != sx) {
                        emit_quad(
                            cell_vert[cell_idx(x, y - 1u, z - 1u)],
                            cell_vert[cell_idx(x, y,      z - 1u)],
                            cell_vert[cell_idx(x, y,      z)],
                            cell_vert[cell_idx(x, y - 1u, z)],
                            !s0
                        );
                    }
                }
                // Edge along +Y -> quad in XZ plane
                if (y + 1u < gy) {
                    const bool sy = sdf[grid_idx(x, y + 1u, z)] <= static_cast<T>(0);
                    if (s0 != sy) {
                        emit_quad(
                            cell_vert[cell_idx(x - 1u, y, z - 1u)],
                            cell_vert[cell_idx(x - 1u, y, z)],
                            cell_vert[cell_idx(x,      y, z)],
                            cell_vert[cell_idx(x,      y, z - 1u)],
                            !s0
                        );
                    }
                }
                // Edge along +Z -> quad in XY plane
                if (z + 1u < gz) {
                    const bool sz = sdf[grid_idx(x, y, z + 1u)] <= static_cast<T>(0);
                    if (s0 != sz) {
                        emit_quad(
                            cell_vert[cell_idx(x - 1u, y - 1u, z)],
                            cell_vert[cell_idx(x,      y - 1u, z)],
                            cell_vert[cell_idx(x,      y,      z)],
                            cell_vert[cell_idx(x - 1u, y,      z)],
                            !s0
                        );
                    }
                }
            }
        }
    }

    return mesh;
}

template class DualContouring3D<float>;
template class DualContouring3D<double>;

} // namespace ideam::core

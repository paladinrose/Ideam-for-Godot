#include "core/geometry/sdf_mesh_baker.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ideam::core {

namespace {

constexpr std::array<std::array<int32_t, 3>, 8> kCornerOffsets = {{
    {0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
    {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}
}};

constexpr std::array<std::array<uint8_t, 4>, 6> kTetrahedra = {{
    {0, 5, 1, 6},
    {0, 1, 2, 6},
    {0, 2, 3, 6},
    {0, 3, 7, 6},
    {0, 7, 4, 6},
    {0, 4, 5, 6}
}};

[[nodiscard]] inline glm::vec3 interp_iso(
    const glm::vec3 &p_a,
    const glm::vec3 &p_b,
    float p_va,
    float p_vb,
    float p_iso
) noexcept {
    const float dv = p_vb - p_va;
    if (std::abs(dv) < 1.0e-7f) {
        return (p_a + p_b) * 0.5f;
    }
    const float t = std::clamp((p_iso - p_va) / dv, 0.0f, 1.0f);
    return p_a + (p_b - p_a) * t;
}

[[nodiscard]] inline glm::vec2 box_project_uv(
    const glm::vec3 &p_pos,
    const glm::vec3 &p_norm,
    const glm::vec3 &p_bmin,
    const glm::vec3 &p_inv_size
) noexcept {
    const glm::vec3 uvw = (p_pos - p_bmin) * p_inv_size;
    const glm::vec3 an  = glm::abs(p_norm);
    if (an.x >= an.y && an.x >= an.z) {
        return glm::vec2(uvw.z, uvw.y);
    }
    if (an.y >= an.x && an.y >= an.z) {
        return glm::vec2(uvw.x, uvw.z);
    }
    return glm::vec2(uvw.x, uvw.y);
}

} // namespace

SDFBakedMeshData extract_sdf_surface_mesh(
    const SDFBytecodeStream &p_stream,
    const glm::vec3 &p_bounds_min,
    const glm::vec3 &p_bounds_max,
    int32_t p_resolution,
    float p_iso_level
) {
    SDFBakedMeshData out;
    if (p_stream.total_op_count() == 0u) {
        return out;
    }

    const int32_t n = std::clamp(p_resolution, 4, 64);
    const glm::vec3 bmin = glm::min(p_bounds_min, p_bounds_max);
    const glm::vec3 bmax = glm::max(p_bounds_min, p_bounds_max);
    const glm::vec3 size = glm::max(bmax - bmin, glm::vec3(1.0e-3f));
    const glm::vec3 step = size / static_cast<float>(n - 1);
    const glm::vec3 inv_size = 1.0f / size;
    const float grad_eps = std::max(1.0e-3f, 0.25f * std::min({step.x, step.y, step.z}));

    const std::vector<float> field = p_stream.bake_grid_3d(
        static_cast<uint32_t>(n),
        static_cast<uint32_t>(n),
        static_cast<uint32_t>(n),
        bmin,
        bmax
    );
    auto sample = [&](int32_t x, int32_t y, int32_t z) noexcept -> float {
        return field[(static_cast<size_t>(z) * static_cast<size_t>(n) + static_cast<size_t>(y)) *
                     static_cast<size_t>(n) + static_cast<size_t>(x)];
    };

    const size_t reserve_verts = static_cast<size_t>(n) * static_cast<size_t>(n) * 6u;
    out.positions.reserve(reserve_verts);
    out.normals.reserve(reserve_verts);
    out.uvs.reserve(reserve_verts);
    out.indices.reserve(reserve_verts);

    auto emit_tri = [&](const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2) {
        const glm::vec3 n0 = p_stream.evaluate_gradient_3d(p0, grad_eps);
        const glm::vec3 n1 = p_stream.evaluate_gradient_3d(p1, grad_eps);
        const glm::vec3 n2 = p_stream.evaluate_gradient_3d(p2, grad_eps);
        const glm::vec3 avg_n = n0 + n1 + n2;
        const glm::vec3 face_n = glm::cross(p1 - p0, p2 - p0);
        const int32_t base = static_cast<int32_t>(out.positions.size());

        // Godot Front Face is CW? Wait: Godot uses CW in screen space / CCW?
        // In Godot 3D right-handed coordinates, standard outward front-face winding is CW from outside
        // (`ArrayMesh` uses `cross(p2-p0, p1-p0)` outward for front-face culling).
        // Flip winding if `dot(face_n, avg_n) > 0` so `cross(p2-p0, p1-p0)` points along `avg_n`.
        if (glm::dot(face_n, avg_n) > 0.0f) {
            out.positions.push_back(p0);
            out.positions.push_back(p2);
            out.positions.push_back(p1);
            out.normals.push_back(n0);
            out.normals.push_back(n2);
            out.normals.push_back(n1);
            out.uvs.push_back(box_project_uv(p0, n0, bmin, inv_size));
            out.uvs.push_back(box_project_uv(p2, n2, bmin, inv_size));
            out.uvs.push_back(box_project_uv(p1, n1, bmin, inv_size));
        } else {
            out.positions.push_back(p0);
            out.positions.push_back(p1);
            out.positions.push_back(p2);
            out.normals.push_back(n0);
            out.normals.push_back(n1);
            out.normals.push_back(n2);
            out.uvs.push_back(box_project_uv(p0, n0, bmin, inv_size));
            out.uvs.push_back(box_project_uv(p1, n1, bmin, inv_size));
            out.uvs.push_back(box_project_uv(p2, n2, bmin, inv_size));
        }
        out.indices.push_back(base + 0);
        out.indices.push_back(base + 1);
        out.indices.push_back(base + 2);
    };

    for (int32_t z = 0; z < n - 1; ++z) {
        for (int32_t y = 0; y < n - 1; ++y) {
            for (int32_t x = 0; x < n - 1; ++x) {
                float c_val[8];
                uint8_t c_mask = 0u;
                for (int c = 0; c < 8; ++c) {
                    const float v = sample(x + kCornerOffsets[c][0], y + kCornerOffsets[c][1], z + kCornerOffsets[c][2]);
                    c_val[c] = v;
                    if (v < p_iso_level) {
                        c_mask |= static_cast<uint8_t>(1u << c);
                    }
                }
                if (c_mask == 0u || c_mask == 0xFFu) {
                    continue;
                }

                glm::vec3 c_pos[8];
                for (int c = 0; c < 8; ++c) {
                    c_pos[c] = bmin + glm::vec3(
                        static_cast<float>(x + kCornerOffsets[c][0]) * step.x,
                        static_cast<float>(y + kCornerOffsets[c][1]) * step.y,
                        static_cast<float>(z + kCornerOffsets[c][2]) * step.z
                    );
                }

                for (const auto &tet : kTetrahedra) {
                    int inside[4];
                    int outside[4];
                    int n_in = 0;
                    int n_out = 0;
                    for (int k = 0; k < 4; ++k) {
                        const int ci = tet[k];
                        if (c_val[ci] < p_iso_level) {
                            inside[n_in++] = ci;
                        } else {
                            outside[n_out++] = ci;
                        }
                    }

                    if (n_in == 0 || n_in == 4) {
                        continue;
                    }
                    if (n_in == 1) {
                        const int i0 = inside[0];
                        const glm::vec3 p0 = interp_iso(c_pos[i0], c_pos[outside[0]], c_val[i0], c_val[outside[0]], p_iso_level);
                        const glm::vec3 p1 = interp_iso(c_pos[i0], c_pos[outside[1]], c_val[i0], c_val[outside[1]], p_iso_level);
                        const glm::vec3 p2 = interp_iso(c_pos[i0], c_pos[outside[2]], c_val[i0], c_val[outside[2]], p_iso_level);
                        emit_tri(p0, p1, p2);
                    } else if (n_in == 3) {
                        const int o0 = outside[0];
                        const glm::vec3 p0 = interp_iso(c_pos[o0], c_pos[inside[0]], c_val[o0], c_val[inside[0]], p_iso_level);
                        const glm::vec3 p1 = interp_iso(c_pos[o0], c_pos[inside[1]], c_val[o0], c_val[inside[1]], p_iso_level);
                        const glm::vec3 p2 = interp_iso(c_pos[o0], c_pos[inside[2]], c_val[o0], c_val[inside[2]], p_iso_level);
                        emit_tri(p0, p1, p2);
                    } else {
                        // n_in == 2, n_out == 2 -> quad split into 2 triangles
                        const int i0 = inside[0];
                        const int i1 = inside[1];
                        const int o0 = outside[0];
                        const int o1 = outside[1];
                        const glm::vec3 p00 = interp_iso(c_pos[i0], c_pos[o0], c_val[i0], c_val[o0], p_iso_level);
                        const glm::vec3 p01 = interp_iso(c_pos[i0], c_pos[o1], c_val[i0], c_val[o1], p_iso_level);
                        const glm::vec3 p10 = interp_iso(c_pos[i1], c_pos[o0], c_val[i1], c_val[o0], p_iso_level);
                        const glm::vec3 p11 = interp_iso(c_pos[i1], c_pos[o1], c_val[i1], c_val[o1], p_iso_level);
                        emit_tri(p00, p01, p11);
                        emit_tri(p00, p11, p10);
                    }
                }
            }
        }
    }

    return out;
}

} // namespace ideam::core

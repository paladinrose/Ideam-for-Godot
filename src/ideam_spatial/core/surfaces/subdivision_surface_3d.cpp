#include "core/surfaces/subdivision_surface_3d.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ideam::core {

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> SubdivisionSurface3D<T>::_subdivide_once(
    const SurfaceQuadMesh3D<T> &p_in,
    const std::unordered_map<uint64_t, T> *p_crease_weights
) {
    const size_t v_count = p_in.positions.size();
    const size_t f_count = p_in.quads.size();
    if (v_count == 0u || f_count == 0u) {
        return p_in;
    }

    // 1. Face points: centroid of each quad.
    std::vector<Vec3> face_pts(f_count, Vec3(static_cast<T>(0)));
    std::vector<Vec2> face_uvs(f_count, Vec2(static_cast<T>(0)));
    for (size_t f = 0u; f < f_count; ++f) {
        const auto &q = p_in.quads[f];
        face_pts[f] = (p_in.positions[q[0]] + p_in.positions[q[1]] + p_in.positions[q[2]] + p_in.positions[q[3]]) * static_cast<T>(0.25);
        if (p_in.uvs.size() == v_count) {
            face_uvs[f] = (p_in.uvs[q[0]] + p_in.uvs[q[1]] + p_in.uvs[q[2]] + p_in.uvs[q[3]]) * static_cast<T>(0.25);
        }
    }

    // 2. Build edge incidence map.
    struct EdgeInfo {
        uint32_t v0 = 0u;
        uint32_t v1 = 0u;
        uint32_t f0 = 0xFFFFFFFFu;
        uint32_t f1 = 0xFFFFFFFFu;
        uint32_t face_count = 0u;
        uint32_t new_vert_idx = 0u;
        Vec3 midpoint{static_cast<T>(0)};
        Vec2 mid_uv{static_cast<T>(0)};
        Vec3 edge_point{static_cast<T>(0)};
        T crease = static_cast<T>(0);
    };

    std::unordered_map<uint64_t, size_t> edge_lookup;
    std::vector<EdgeInfo> edges;
    edges.reserve(f_count * 2u);

    std::vector<std::vector<uint32_t>> vert_faces(v_count);
    std::vector<std::vector<size_t>> vert_edges(v_count);

    for (size_t f = 0u; f < f_count; ++f) {
        const auto &q = p_in.quads[f];
        for (int e = 0; e < 4; ++e) {
            const uint32_t a = q[static_cast<size_t>(e)];
            const uint32_t b = q[static_cast<size_t>((e + 1) & 3)];
            vert_faces[a].push_back(static_cast<uint32_t>(f));

            const uint64_t key = make_edge_key(a, b);
            auto it = edge_lookup.find(key);
            if (it == edge_lookup.end()) {
                EdgeInfo info{};
                info.v0 = std::min(a, b);
                info.v1 = std::max(a, b);
                info.f0 = static_cast<uint32_t>(f);
                info.face_count = 1u;
                info.midpoint = (p_in.positions[a] + p_in.positions[b]) * static_cast<T>(0.5);
                if (p_in.uvs.size() == v_count) {
                    info.mid_uv = (p_in.uvs[a] + p_in.uvs[b]) * static_cast<T>(0.5);
                }
                if (p_crease_weights) {
                    if (auto cw = p_crease_weights->find(key); cw != p_crease_weights->end()) {
                        info.crease = std::clamp(cw->second, static_cast<T>(0), static_cast<T>(1));
                    }
                }
                const size_t e_idx = edges.size();
                edges.push_back(info);
                edge_lookup[key] = e_idx;
                vert_edges[info.v0].push_back(e_idx);
                vert_edges[info.v1].push_back(e_idx);
            } else {
                EdgeInfo &info = edges[it->second];
                if (info.face_count == 1u) info.f1 = static_cast<uint32_t>(f);
                info.face_count += 1u;
            }
        }
    }

    // 3. Compute edge points (smooth Catmull-Clark blended with sharp crease / boundary rule).
    for (auto &ed : edges) {
        if (ed.face_count != 2u) {
            ed.edge_point = ed.midpoint;
        } else {
            const Vec3 smooth_ep = (p_in.positions[ed.v0] + p_in.positions[ed.v1] + face_pts[ed.f0] + face_pts[ed.f1]) * static_cast<T>(0.25);
            ed.edge_point = glm::mix(smooth_ep, ed.midpoint, ed.crease);
        }
    }

    // 4. Compute updated original vertex positions.
    SurfaceQuadMesh3D<T> out;
    const size_t total_verts = v_count + f_count + edges.size();
    out.positions.resize(total_verts);
    out.uvs.resize(total_verts, Vec2(static_cast<T>(0)));
    out.vertex_patch_ids.resize(total_verts, 0u);
    out.vertex_ring_indices.resize(total_verts, 0u);
    out.vertex_min_lod_levels.resize(total_verts, 0u);

    for (size_t v = 0u; v < v_count; ++v) {
        const auto &inc_edges = vert_edges[v];
        const auto &inc_faces = vert_faces[v];

        std::vector<size_t> sharp_edges;
        for (size_t e_idx : inc_edges) {
            if (edges[e_idx].face_count != 2u || edges[e_idx].crease >= static_cast<T>(0.5)) {
                sharp_edges.push_back(e_idx);
            }
        }

        if (sharp_edges.size() == 2u) {
            // Crease / boundary smooth curve rule: (e0 + 6*P + e1) / 8.
            const Vec3 m0 = edges[sharp_edges[0]].midpoint;
            const Vec3 m1 = edges[sharp_edges[1]].midpoint;
            out.positions[v] = (m0 + m1 + static_cast<T>(6) * p_in.positions[v]) * static_cast<T>(0.125);
        } else if (sharp_edges.size() >= 3u || inc_faces.empty() || inc_edges.empty()) {
            // Corner dart: pin original position.
            out.positions[v] = p_in.positions[v];
        } else {
            const T n = static_cast<T>(inc_faces.size());
            Vec3 F(static_cast<T>(0));
            for (uint32_t fi : inc_faces) F += face_pts[fi];
            F /= n;

            Vec3 R(static_cast<T>(0));
            for (size_t ei : inc_edges) R += edges[ei].midpoint;
            R /= static_cast<T>(inc_edges.size());

            out.positions[v] = (F + static_cast<T>(2) * R + (n - static_cast<T>(3)) * p_in.positions[v]) / n;
        }

        if (p_in.uvs.size() == v_count) out.uvs[v] = p_in.uvs[v];
        if (p_in.vertex_patch_ids.size() == v_count) out.vertex_patch_ids[v] = p_in.vertex_patch_ids[v];
    }

    // 5. Append face points & edge points.
    for (size_t f = 0u; f < f_count; ++f) {
        const size_t dst = v_count + f;
        out.positions[dst] = face_pts[f];
        out.uvs[dst]       = face_uvs[f];
        if (f < p_in.quad_patch_ids.size()) out.vertex_patch_ids[dst] = p_in.quad_patch_ids[f];
    }
    for (size_t e = 0u; e < edges.size(); ++e) {
        const uint32_t dst = static_cast<uint32_t>(v_count + f_count + e);
        edges[e].new_vert_idx = dst;
        out.positions[dst]    = edges[e].edge_point;
        out.uvs[dst]          = edges[e].mid_uv;
        if (edges[e].f0 < p_in.quad_patch_ids.size()) out.vertex_patch_ids[dst] = p_in.quad_patch_ids[edges[e].f0];
    }

    // 6. Emit 4 subdivided child quads per parent quad.
    out.quads.reserve(f_count * 4u);
    out.quad_patch_ids.reserve(f_count * 4u);
    for (size_t f = 0u; f < f_count; ++f) {
        const auto &q = p_in.quads[f];
        const uint32_t fp = static_cast<uint32_t>(v_count + f);
        const uint32_t pid = (f < p_in.quad_patch_ids.size()) ? p_in.quad_patch_ids[f] : 0u;

        const uint32_t ep0 = edges[edge_lookup[make_edge_key(q[0], q[1])]].new_vert_idx;
        const uint32_t ep1 = edges[edge_lookup[make_edge_key(q[1], q[2])]].new_vert_idx;
        const uint32_t ep2 = edges[edge_lookup[make_edge_key(q[2], q[3])]].new_vert_idx;
        const uint32_t ep3 = edges[edge_lookup[make_edge_key(q[3], q[0])]].new_vert_idx;

        out.quads.emplace_back(q[0], ep0, fp, ep3);
        out.quads.emplace_back(ep0, q[1], ep1, fp);
        out.quads.emplace_back(fp, ep1, q[2], ep2);
        out.quads.emplace_back(ep3, fp, ep2, q[3]);
        for (int k = 0; k < 4; ++k) out.quad_patch_ids.push_back(pid);
    }

    return out;
}

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> SubdivisionSurface3D<T>::subdivide_catmull_clark(
    const SurfaceQuadMesh3D<T> &p_input,
    uint32_t p_iterations,
    bool p_recompute_normals,
    const std::unordered_map<uint64_t, T> *p_crease_weights
) {
    SurfaceQuadMesh3D<T> cur = p_input;
    const uint32_t iters = std::min<uint32_t>(p_iterations, 3u);
    for (uint32_t i = 0u; i < iters; ++i) {
        cur = _subdivide_once(cur, (i == 0u) ? p_crease_weights : nullptr);
    }

    if (p_recompute_normals && !cur.positions.empty()) {
        cur.recompute_smooth_normals();
        cur.tangents.assign(
            cur.positions.size(),
            glm::vec<4, T>(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0), static_cast<T>(1))
        );
    }

    return cur;
}

template class SubdivisionSurface3D<float>;
template class SubdivisionSurface3D<double>;

} // namespace ideam::core

#pragma once

/**
 * @file surface_common.h
 * @brief Pure C++26 DOD PODs, curvilinear surface frames, quad-mesh buffers, and
 *        manifold/welding utilities for `ideam_spatial/core/mesh/`.
 *
 * Hoisted into Tier 1 `mesh/` to break the legacy `splines <-> surfaces` and
 * `design <-> surfaces` cycles. Zero `godot_cpp` or `geometry_common.h`
 * dependencies so `geometry`, `splines`, `surfaces`, `design`, `characters`,
 * and Tier 2 packs can consume surface frames and LOD-scalable quad meshes
 * strictly downward.
 *
 * @note Memory & ABI:
 *       - Hot POD types enforce `alignas(16)` or `alignas(64)` and are verified
 *         with `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof`.
 *       - All hot helpers are header-only inline; no cross-DLL heap ownership.
 */

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ideam::core {

/**
 * @brief C++26 concept constraining scalar math templates to IEEE floating-point types.
 */
template <typename T>
concept FloatingPointScalar = std::floating_point<T>;

/**
 * @brief Boundary edge selector for a parametric surface patch `(u, v) in [0, 1]^2`.
 */
enum class SurfaceBoundaryEdge : uint8_t {
    NORTH_V0 = 0, ///< `v = 0`, `u in [0, 1]`
    SOUTH_V1 = 1, ///< `v = 1`, `u in [0, 1]`
    WEST_U0  = 2, ///< `u = 0`, `v in [0, 1]`
    EAST_U1  = 3  ///< `u = 1`, `v in [0, 1]`
};

/**
 * @brief Orthonormal local surface frame at `(patch_id, u, v)`.
 *
 * Layout:
 *   - `position`: 3D point on the surface `S(u, v)`
 *   - `tangent_u`: Unit tangent along increasing `u` (normalized `dS/du`)
 *   - `tangent_v`: Orthonormalized bitangent along increasing `v`
 *   - `normal`: Unit outward surface normal `normalize(cross(tangent_u, tangent_v))`
 *
 * @note Alignment & Size: `alignas(64)` (`64` bytes for `float`, `128` bytes for `double`),
 *       trivially copyable for contiguous DOD storage and SIMD/GPU staging.
 */
template <FloatingPointScalar T = float>
struct alignas(64) SurfaceFrame3DPOD {
    using Vec3 = glm::vec<3, T>;

    Vec3 position{static_cast<T>(0)};
    T u = static_cast<T>(0);

    Vec3 tangent_u{static_cast<T>(1), static_cast<T>(0), static_cast<T>(0)};
    T v = static_cast<T>(0);

    Vec3 tangent_v{static_cast<T>(0), static_cast<T>(0), static_cast<T>(1)};
    uint32_t patch_id = 0u;

    Vec3 normal{static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)};
    T area_scale = static_cast<T>(1);

    /**
     * @brief Displaces from the surface anchor along local `(d_normal, d_tangent_u, d_tangent_v)`.
     * @param p_d_normal Offset along outward surface normal.
     * @param p_d_tangent_u Offset along `tangent_u`.
     * @param p_d_tangent_v Offset along `tangent_v`.
     * @return Displaced 3D world/local point.
     */
    [[nodiscard]] constexpr Vec3 offset_point(
        T p_d_normal,
        T p_d_tangent_u = static_cast<T>(0),
        T p_d_tangent_v = static_cast<T>(0)
    ) const noexcept {
        return position + (normal * p_d_normal) + (tangent_u * p_d_tangent_u) + (tangent_v * p_d_tangent_v);
    }
};

static_assert(std::is_trivially_copyable_v<SurfaceFrame3DPOD<float>>, "SurfaceFrame3DPOD<float> must be trivially copyable.");
static_assert(std::is_trivially_copyable_v<SurfaceFrame3DPOD<double>>, "SurfaceFrame3DPOD<double> must be trivially copyable.");
static_assert(sizeof(SurfaceFrame3DPOD<float>) == 64, "SurfaceFrame3DPOD<float> must be 64 bytes.");
static_assert(sizeof(SurfaceFrame3DPOD<double>) == 128, "SurfaceFrame3DPOD<double> must be 128 bytes.");

/**
 * @brief Counter-clockwise quad face indices `(v00, v10, v11, v01)`.
 * @note Alignment & Size: `alignas(16)`, `16` bytes, trivially copyable.
 */
struct alignas(16) SurfaceQuadFacePod {
    std::array<uint32_t, 4> indices = {0u, 0u, 0u, 0u};

    constexpr SurfaceQuadFacePod() = default;

    /**
     * @brief Constructs a quad face from four counter-clockwise vertex indices.
     */
    constexpr SurfaceQuadFacePod(uint32_t p_i0, uint32_t p_i1, uint32_t p_i2, uint32_t p_i3) noexcept
        : indices{p_i0, p_i1, p_i2, p_i3} {}

    [[nodiscard]] constexpr uint32_t &operator[](size_t p_idx) noexcept { return indices[p_idx]; }
    [[nodiscard]] constexpr const uint32_t &operator[](size_t p_idx) const noexcept { return indices[p_idx]; }
};

static_assert(std::is_trivially_copyable_v<SurfaceQuadFacePod>, "SurfaceQuadFacePod must be trivially copyable.");
static_assert(sizeof(SurfaceQuadFacePod) == 16, "SurfaceQuadFacePod must be 16 bytes.");

/**
 * @brief Edge-valence diagnostics for verifying watertightness of a stitched quad mesh.
 * @note Alignment & Size: `alignas(16)`, `32` bytes, trivially copyable.
 */
struct alignas(16) SurfaceManifoldStats {
    uint32_t vertex_count       = 0u;
    uint32_t quad_count         = 0u;
    uint32_t triangle_count     = 0u;
    uint32_t boundary_edges     = 0u; ///< Edges shared by exactly 1 quad
    uint32_t manifold_edges     = 0u; ///< Edges shared by exactly 2 quads
    uint32_t non_manifold_edges = 0u; ///< Edges shared by > 2 quads
    uint32_t reserved[2]        = {0u, 0u};

    /**
     * @brief Returns `true` when no edge is shared by more than 2 quads.
     */
    [[nodiscard]] constexpr bool is_manifold() const noexcept {
        return non_manifold_edges == 0u;
    }

    /**
     * @brief Returns `true` when the mesh has faces, zero boundary edges, and zero non-manifold edges.
     */
    [[nodiscard]] constexpr bool is_watertight() const noexcept {
        return quad_count > 0u && boundary_edges == 0u && non_manifold_edges == 0u;
    }
};

static_assert(std::is_trivially_copyable_v<SurfaceManifoldStats>, "SurfaceManifoldStats must be trivially copyable.");
static_assert(sizeof(SurfaceManifoldStats) == 32, "SurfaceManifoldStats must be 32 bytes.");

/**
 * @brief Axis-aligned bounding box POD computed from `SurfaceQuadMesh3D` positions.
 * @note Alignment & Size: `alignas(16)` (`32` bytes for `float`, `64` bytes for `double`), trivially copyable.
 */
template <FloatingPointScalar T = float>
struct alignas(16) SurfaceMeshBoundsPOD {
    using Vec3 = glm::vec<3, T>;

    Vec3 min_bounds{static_cast<T>(0)};
    uint32_t valid = 0u;

    Vec3 max_bounds{static_cast<T>(0)};
    uint32_t reserved = 0u;

    /**
     * @brief Returns `true` if bounds were computed from at least one vertex.
     */
    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return valid != 0u && min_bounds.x <= max_bounds.x && min_bounds.y <= max_bounds.y && min_bounds.z <= max_bounds.z;
    }

    /**
     * @brief Returns the bounding box center (or zero if invalid).
     */
    [[nodiscard]] constexpr Vec3 center() const noexcept {
        return is_valid() ? ((min_bounds + max_bounds) * static_cast<T>(0.5)) : Vec3(static_cast<T>(0));
    }

    /**
     * @brief Returns the bounding box extent `(max - min)` (or zero if invalid).
     */
    [[nodiscard]] constexpr Vec3 size() const noexcept {
        return is_valid() ? (max_bounds - min_bounds) : Vec3(static_cast<T>(0));
    }
};

static_assert(std::is_trivially_copyable_v<SurfaceMeshBoundsPOD<float>>, "SurfaceMeshBoundsPOD<float> must be trivially copyable.");
static_assert(std::is_trivially_copyable_v<SurfaceMeshBoundsPOD<double>>, "SurfaceMeshBoundsPOD<double> must be trivially copyable.");
static_assert(sizeof(SurfaceMeshBoundsPOD<float>) == 32, "SurfaceMeshBoundsPOD<float> must be 32 bytes.");
static_assert(sizeof(SurfaceMeshBoundsPOD<double>) == 64, "SurfaceMeshBoundsPOD<double> must be 64 bytes.");

/**
 * @brief Connects one boundary edge of `patch_a` to one boundary edge of `patch_b` with a
 *        smooth all-quad bridge strip of `bridge_rings` intermediate quad rows.
 * @note Alignment & Size: `alignas(16)`, `32` bytes, trivially copyable.
 */
struct alignas(16) QuadBridgeSpec {
    uint32_t patch_a            = 0u;
    SurfaceBoundaryEdge edge_a  = SurfaceBoundaryEdge::EAST_U1;
    uint32_t patch_b            = 0u;
    SurfaceBoundaryEdge edge_b  = SurfaceBoundaryEdge::WEST_U0;
    bool reverse_b              = false;
    uint32_t bridge_rings       = 2u;    ///< Number of quad rings spanning the bridge (>= 1)
    float tangent_strength      = 0.35f; ///< Hermite tangent weighting along the bridge
};

static_assert(std::is_trivially_copyable_v<QuadBridgeSpec>, "QuadBridgeSpec must be trivially copyable.");
static_assert(sizeof(QuadBridgeSpec) == 32, "QuadBridgeSpec must be 32 bytes.");

/**
 * @brief References one boundary edge participating in an N-sided star/pole stitch connector.
 */
struct PoleEdgeRef {
    uint32_t patch_id         = 0u;
    SurfaceBoundaryEdge edge  = SurfaceBoundaryEdge::NORTH_V0;
    bool reverse              = false;
};

static_assert(std::is_trivially_copyable_v<PoleEdgeRef>, "PoleEdgeRef must be trivially copyable.");
static_assert(sizeof(PoleEdgeRef) == 8, "PoleEdgeRef must be 8 bytes.");

/**
 * @brief N-sided all-quad star/pole connector for 3, 5, or N patch boundaries meeting at a
 *        shared organic junction (e.g., shoulder/armpit, clavicle, or dome cap).
 */
struct PoleStitchSpec {
    std::vector<PoleEdgeRef> edges;
    float center_normal_bias = 0.0f; ///< Optional outward/inward crown offset at the pole center
};

/**
 * @brief Packs two vertex indices into a canonical undirected edge key (`min(a, b) << 32 | max(a, b)`).
 */
[[nodiscard]] constexpr uint64_t pack_undirected_surface_edge(uint32_t p_a, uint32_t p_b) noexcept {
    const uint32_t lo = (p_a < p_b) ? p_a : p_b;
    const uint32_t hi = (p_a < p_b) ? p_b : p_a;
    return (static_cast<uint64_t>(lo) << 32u) | static_cast<uint64_t>(hi);
}

/**
 * @brief Resolves LOD-scaled subdivision count while guaranteeing even edge counts >= 2
 *        so adjacent patches and quad bridges weld cleanly at every LOD level (`0..3`).
 *
 * - LOD 0 (highest detail): 100% of base subdivisions
 * - LOD 1: 50%
 * - LOD 2: 25%
 * - LOD 3 (coarsest cage): 12.5% (clamped to >= 2)
 */
[[nodiscard]] inline uint32_t resolve_surface_lod_divs(uint32_t p_base_divs, uint8_t p_lod_level) noexcept {
    const uint32_t clamped_base = std::max<uint32_t>(2u, p_base_divs);
    const uint8_t shift = static_cast<uint8_t>(std::min<uint8_t>(p_lod_level, 3u));
    uint32_t scaled = clamped_base >> shift;
    if (scaled < 2u) {
        scaled = 2u;
    }
    // Keep even for clean quad-loop subdivision compatibility when base is even.
    if ((clamped_base & 1u) == 0u && (scaled & 1u) != 0u && scaled > 2u) {
        scaled += 1u;
    }
    return scaled;
}

/**
 * @brief Builds an orthonormal `SurfaceFrame3DPOD` from raw position and partial derivatives `(du, dv)`.
 *
 * Handles degenerate poles (e.g., collapsed north/south caps) cleanly using a branchless
 * reference-axis fallback.
 */
template <FloatingPointScalar T = float>
[[nodiscard]] inline SurfaceFrame3DPOD<T> make_surface_frame_from_partials(
    const glm::vec<3, T> &p_pos,
    const glm::vec<3, T> &p_du,
    const glm::vec<3, T> &p_dv,
    T p_u,
    T p_v,
    uint32_t p_patch_id = 0u
) noexcept {
    using Vec3 = glm::vec<3, T>;
    constexpr T kEps = static_cast<T>(1e-6);

    SurfaceFrame3DPOD<T> frame{};
    frame.position = p_pos;
    frame.u = p_u;
    frame.v = p_v;
    frame.patch_id = p_patch_id;

    const Vec3 raw_n = glm::cross(p_du, p_dv);
    const T raw_n_len = glm::length(raw_n);
    frame.area_scale = raw_n_len;

    const T du_len = glm::length(p_du);
    const T dv_len = glm::length(p_dv);

    if (raw_n_len > kEps) {
        frame.normal = raw_n / raw_n_len;
        frame.tangent_u = (du_len > kEps) ? (p_du / du_len) : Vec3(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0));
        // Re-orthogonalize tangent_v so (tangent_u, normal, tangent_v) is strictly orthonormal.
        Vec3 tv = glm::cross(frame.normal, frame.tangent_u);
        const T tv_len = glm::length(tv);
        frame.tangent_v = (tv_len > kEps) ? (tv / tv_len) : Vec3(static_cast<T>(0), static_cast<T>(0), static_cast<T>(1));
        if (glm::dot(frame.tangent_v, p_dv) < static_cast<T>(0)) {
            frame.tangent_v = -frame.tangent_v;
        }
    } else if (du_len > kEps) {
        frame.tangent_u = p_du / du_len;
        const Vec3 ref_up = (std::abs(frame.tangent_u.y) < static_cast<T>(0.9))
            ? Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0))
            : Vec3(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0));
        frame.tangent_v = glm::normalize(glm::cross(ref_up, frame.tangent_u));
        frame.normal = glm::normalize(glm::cross(frame.tangent_u, frame.tangent_v));
    } else if (dv_len > kEps) {
        frame.tangent_v = p_dv / dv_len;
        const Vec3 ref_up = (std::abs(frame.tangent_v.y) < static_cast<T>(0.9))
            ? Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0))
            : Vec3(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0));
        frame.tangent_u = glm::normalize(glm::cross(frame.tangent_v, ref_up));
        frame.normal = glm::normalize(glm::cross(frame.tangent_u, frame.tangent_v));
    } else {
        frame.tangent_u = Vec3(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0));
        frame.normal    = Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
        frame.tangent_v = Vec3(static_cast<T>(0), static_cast<T>(0), static_cast<T>(1));
    }

    return frame;
}

/**
 * @brief Structure-of-Arrays (SoA) quad-mesh container shared across geometry, splines,
 *        surfaces, design scaffolds, characters, and `SurfaceMeshUpload`.
 *
 * @note Required per-vertex stream is `positions`; `normals`, `tangents`, `uvs`, `colors`,
 *       `vertex_patch_ids`, `vertex_ring_indices`, `vertex_min_lod_levels`, and
 *       `vertex_crease_sharpness` are optional SoA attributes kept aligned by index when populated.
 */
template <FloatingPointScalar T = float>
struct SurfaceQuadMesh3D {
    using Vec2 = glm::vec<2, T>;
    using Vec3 = glm::vec<3, T>;
    using Vec4 = glm::vec<4, T>;

    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec4> tangents; ///< `(tx, ty, tz, handedness_sign)`
    std::vector<Vec2> uvs;
    std::vector<Vec4> colors;   ///< Optional per-vertex RGBA color `(r, g, b, a)`
    std::vector<uint32_t> vertex_patch_ids;
    std::vector<uint32_t> vertex_ring_indices;
    std::vector<uint8_t>  vertex_min_lod_levels;
    std::vector<T>        vertex_crease_sharpness;

    std::vector<SurfaceQuadFacePod> quads;
    std::vector<uint32_t> quad_patch_ids;

    /**
     * @brief Clears all vertex and quad buffers while preserving allocated capacity.
     */
    void clear() noexcept {
        positions.clear();
        normals.clear();
        tangents.clear();
        uvs.clear();
        colors.clear();
        vertex_patch_ids.clear();
        vertex_ring_indices.clear();
        vertex_min_lod_levels.clear();
        vertex_crease_sharpness.clear();
        quads.clear();
        quad_patch_ids.clear();
    }

    /**
     * @brief Pre-allocates capacity for `p_count` vertices across core geometric channels.
     */
    void reserve_vertices(size_t p_count) {
        positions.reserve(p_count);
        normals.reserve(p_count);
        tangents.reserve(p_count);
        uvs.reserve(p_count);
    }

    /**
     * @brief Pre-allocates capacity for `p_count` quad faces.
     */
    void reserve_quads(size_t p_count) {
        quads.reserve(p_count);
    }

    [[nodiscard]] bool empty() const noexcept {
        return positions.empty() || quads.empty();
    }

    [[nodiscard]] size_t vertex_count() const noexcept {
        return positions.size();
    }

    [[nodiscard]] size_t quad_count() const noexcept {
        return quads.size();
    }

    /**
     * @brief Appends another quad mesh into this buffer, offsetting all quad vertex indices.
     *        Safely pads optional per-vertex channels when only one operand provides them.
     */
    void append(const SurfaceQuadMesh3D<T> &p_other) {
        const size_t base_sz = positions.size();
        const size_t other_sz = p_other.positions.size();
        const uint32_t base_v = static_cast<uint32_t>(base_sz);

        positions.insert(positions.end(), p_other.positions.begin(), p_other.positions.end());

        append_channel_(normals, p_other.normals, base_sz, other_sz, Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)));
        append_channel_(tangents, p_other.tangents, base_sz, other_sz, Vec4(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0), static_cast<T>(1)));
        append_channel_(uvs, p_other.uvs, base_sz, other_sz, Vec2(static_cast<T>(0)));
        append_channel_(colors, p_other.colors, base_sz, other_sz, Vec4(static_cast<T>(1)));
        append_channel_(vertex_patch_ids, p_other.vertex_patch_ids, base_sz, other_sz, 0u);
        append_channel_(vertex_ring_indices, p_other.vertex_ring_indices, base_sz, other_sz, 0u);
        append_channel_(vertex_min_lod_levels, p_other.vertex_min_lod_levels, base_sz, other_sz, uint8_t{0});
        append_channel_(vertex_crease_sharpness, p_other.vertex_crease_sharpness, base_sz, other_sz, static_cast<T>(0));

        const size_t base_q = quads.size();
        const size_t other_q = p_other.quads.size();
        quads.reserve(base_q + other_q);
        for (const auto &q : p_other.quads) {
            quads.emplace_back(q[0] + base_v, q[1] + base_v, q[2] + base_v, q[3] + base_v);
        }
        append_channel_(quad_patch_ids, p_other.quad_patch_ids, base_q, other_q, 0u);
    }

    /**
     * @brief Triangulates every quad face `(v0, v1, v2, v3)` into two CCW triangles `(v0, v1, v2)`
     *        and `(v0, v2, v3)`, skipping degenerate triangles.
     */
    [[nodiscard]] std::vector<uint32_t> build_triangle_indices() const {
        std::vector<uint32_t> tris;
        tris.reserve(quads.size() * 6u);
        for (const auto &q : quads) {
            const uint32_t i0 = q[0];
            const uint32_t i1 = q[1];
            const uint32_t i2 = q[2];
            const uint32_t i3 = q[3];
            if (i0 != i1 && i1 != i2 && i2 != i0) {
                tris.push_back(i0);
                tris.push_back(i1);
                tris.push_back(i2);
            }
            if (i0 != i2 && i2 != i3 && i3 != i0) {
                tris.push_back(i0);
                tris.push_back(i2);
                tris.push_back(i3);
            }
        }
        return tris;
    }

    /**
     * @brief Recomputes smooth area-weighted vertex normals across all quad faces.
     */
    void recompute_smooth_normals() {
        const size_t vcount = positions.size();
        normals.assign(vcount, Vec3(static_cast<T>(0)));

        for (const auto &q : quads) {
            const uint32_t i0 = q[0];
            const uint32_t i1 = q[1];
            const uint32_t i2 = q[2];
            const uint32_t i3 = q[3];
            if (i0 >= vcount || i1 >= vcount || i2 >= vcount || i3 >= vcount) {
                continue;
            }
            const Vec3 n0 = glm::cross(positions[i1] - positions[i0], positions[i2] - positions[i0]);
            const Vec3 n1 = glm::cross(positions[i2] - positions[i0], positions[i3] - positions[i0]);
            const Vec3 face_n = n0 + n1;
            normals[i0] += face_n;
            normals[i1] += face_n;
            normals[i2] += face_n;
            normals[i3] += face_n;
        }

        for (size_t i = 0; i < vcount; ++i) {
            const T len = glm::length(normals[i]);
            if (len > static_cast<T>(1e-6)) {
                normals[i] /= len;
            } else {
                normals[i] = Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
            }
        }
    }

    /**
     * @brief Recomputes normals while splitting vertices across creases exceeding `p_crease_angle_deg`
     *        (or weighted by `vertex_crease_sharpness`).
     */
    void recompute_normals_with_creases(T p_crease_angle_deg = static_cast<T>(42.0)) {
        const size_t vcount = positions.size();
        if (vcount == 0u || quads.empty()) {
            return;
        }
        const T cos_thresh = static_cast<T>(std::cos(static_cast<double>(p_crease_angle_deg) * std::numbers::pi_v<double> / 180.0));

        std::vector<Vec3> face_normals(quads.size(), Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)));
        std::vector<std::vector<size_t>> vert_faces(vcount);
        for (size_t qi = 0; qi < quads.size(); ++qi) {
            const auto &q = quads[qi];
            if (q[0] >= vcount || q[1] >= vcount || q[2] >= vcount || q[3] >= vcount) {
                continue;
            }
            const Vec3 n0 = glm::cross(positions[q[1]] - positions[q[0]], positions[q[2]] - positions[q[0]]);
            const Vec3 n1 = glm::cross(positions[q[2]] - positions[q[0]], positions[q[3]] - positions[q[0]]);
            const Vec3 fn = n0 + n1;
            const T flen  = glm::length(fn);
            face_normals[qi] = (flen > static_cast<T>(1e-6)) ? (fn / flen) : Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
            for (int c = 0; c < 4; ++c) {
                vert_faces[q[c]].push_back(qi);
            }
        }

        normals.assign(vcount, Vec3(static_cast<T>(0)));
        const bool has_crease_weights = (vertex_crease_sharpness.size() == vcount);

        for (size_t qi = 0; qi < quads.size(); ++qi) {
            auto &q = quads[qi];
            if (q[0] >= vcount || q[1] >= vcount || q[2] >= vcount || q[3] >= vcount) {
                continue;
            }
            const Vec3 &fn = face_normals[qi];

            for (int c = 0; c < 4; ++c) {
                const uint32_t vi = q[c];
                const T sharp = has_crease_weights ? vertex_crease_sharpness[vi] : static_cast<T>(0);
                const T eff_cos = cos_thresh + (static_cast<T>(0.995) - cos_thresh) * std::clamp(sharp, static_cast<T>(0), static_cast<T>(1));

                Vec3 accum = fn;
                bool any_divergent = false;
                for (size_t oq : vert_faces[vi]) {
                    if (oq == qi) {
                        continue;
                    }
                    const T d = glm::dot(fn, face_normals[oq]);
                    if (d >= eff_cos) {
                        accum += face_normals[oq];
                    } else {
                        any_divergent = true;
                    }
                }
                const T alen = glm::length(accum);
                const Vec3 resolved_n = (alen > static_cast<T>(1e-6)) ? (accum / alen) : fn;

                if (any_divergent) {
                    const uint32_t new_vi = static_cast<uint32_t>(positions.size());
                    positions.push_back(positions[vi]);
                    normals.push_back(resolved_n);
                    if (vi < tangents.size()) tangents.push_back(tangents[vi]);
                    if (vi < uvs.size()) uvs.push_back(uvs[vi]);
                    if (vi < colors.size()) colors.push_back(colors[vi]);
                    if (vi < vertex_patch_ids.size()) vertex_patch_ids.push_back(vertex_patch_ids[vi]);
                    if (vi < vertex_ring_indices.size()) vertex_ring_indices.push_back(vertex_ring_indices[vi]);
                    if (vi < vertex_min_lod_levels.size()) vertex_min_lod_levels.push_back(vertex_min_lod_levels[vi]);
                    if (has_crease_weights) vertex_crease_sharpness.push_back(sharp);
                    q[c] = new_vi;
                } else {
                    normals[vi] = resolved_n;
                }
            }
        }

        for (size_t i = 0; i < normals.size(); ++i) {
            const T len = glm::length(normals[i]);
            if (len > static_cast<T>(1e-6)) {
                normals[i] /= len;
            } else {
                normals[i] = Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
            }
        }
    }

    /**
     * @brief Spatial-hash welds vertices coinciding within `p_epsilon`, averaging normals across
     *        welded seams and dropping completely collapsed quads.
     * @param p_epsilon Spatial quantization tolerance in mesh units (must be > 0).
     */
    void weld_vertices(T p_epsilon = static_cast<T>(1e-4)) {
        const size_t n = positions.size();
        if (n == 0u || p_epsilon <= static_cast<T>(0)) {
            return;
        }

        struct QuantizedPosKey {
            int64_t x = 0;
            int64_t y = 0;
            int64_t z = 0;

            bool operator==(const QuantizedPosKey &p_other) const noexcept = default;
        };

        struct QuantizedPosKeyHash {
            [[nodiscard]] size_t operator()(const QuantizedPosKey &p_k) const noexcept {
                uint64_t h = static_cast<uint64_t>(p_k.x) * 0x9e3779b97f4a7c15ULL;
                h ^= static_cast<uint64_t>(p_k.y) * 0xbf58476d1ce4e5b9ULL;
                h ^= static_cast<uint64_t>(p_k.z) * 0x94d049bb133111ebULL;
                h ^= (h >> 30u);
                return static_cast<size_t>(h);
            }
        };

        const T inv_eps = static_cast<T>(1) / p_epsilon;
        std::unordered_map<QuantizedPosKey, uint32_t, QuantizedPosKeyHash> grid;
        grid.reserve(n);

        const bool has_normals   = !normals.empty();
        const bool has_tangents  = !tangents.empty();
        const bool has_uvs       = !uvs.empty();
        const bool has_colors    = !colors.empty();
        const bool has_patch_ids = !vertex_patch_ids.empty();
        const bool has_rings     = !vertex_ring_indices.empty();
        const bool has_min_lod   = !vertex_min_lod_levels.empty();
        const bool has_crease    = !vertex_crease_sharpness.empty();

        std::vector<uint32_t> remap(n, 0u);
        SurfaceQuadMesh3D<T> welded;
        welded.positions.reserve(n);
        if (has_normals)   welded.normals.reserve(n);
        if (has_tangents)  welded.tangents.reserve(n);
        if (has_uvs)       welded.uvs.reserve(n);
        if (has_colors)    welded.colors.reserve(n);
        if (has_patch_ids) welded.vertex_patch_ids.reserve(n);
        if (has_rings)     welded.vertex_ring_indices.reserve(n);
        if (has_min_lod)   welded.vertex_min_lod_levels.reserve(n);
        if (has_crease)    welded.vertex_crease_sharpness.reserve(n);

        for (size_t i = 0; i < n; ++i) {
            const Vec3 &p = positions[i];
            const QuantizedPosKey key{
                static_cast<int64_t>(std::llround(static_cast<double>(p.x * inv_eps))),
                static_cast<int64_t>(std::llround(static_cast<double>(p.y * inv_eps))),
                static_cast<int64_t>(std::llround(static_cast<double>(p.z * inv_eps)))
            };

            auto it = grid.find(key);
            if (it != grid.end()) {
                const uint32_t existing = it->second;
                remap[i] = existing;
                if (has_normals && i < normals.size()) {
                    welded.normals[existing] += normals[i];
                }
                if (has_min_lod && i < vertex_min_lod_levels.size()) {
                    welded.vertex_min_lod_levels[existing] = std::min(
                        welded.vertex_min_lod_levels[existing],
                        vertex_min_lod_levels[i]
                    );
                }
                if (has_crease && i < vertex_crease_sharpness.size()) {
                    welded.vertex_crease_sharpness[existing] = std::max(
                        welded.vertex_crease_sharpness[existing],
                        vertex_crease_sharpness[i]
                    );
                }
            } else {
                const uint32_t new_idx = static_cast<uint32_t>(welded.positions.size());
                grid.emplace(key, new_idx);
                remap[i] = new_idx;
                welded.positions.push_back(p);
                if (has_normals) {
                    welded.normals.push_back(i < normals.size() ? normals[i] : Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0)));
                }
                if (has_tangents) {
                    welded.tangents.push_back(i < tangents.size() ? tangents[i] : Vec4(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0), static_cast<T>(1)));
                }
                if (has_uvs) {
                    welded.uvs.push_back(i < uvs.size() ? uvs[i] : Vec2(static_cast<T>(0)));
                }
                if (has_colors) {
                    welded.colors.push_back(i < colors.size() ? colors[i] : Vec4(static_cast<T>(1)));
                }
                if (has_patch_ids) {
                    welded.vertex_patch_ids.push_back(i < vertex_patch_ids.size() ? vertex_patch_ids[i] : 0u);
                }
                if (has_rings) {
                    welded.vertex_ring_indices.push_back(i < vertex_ring_indices.size() ? vertex_ring_indices[i] : 0u);
                }
                if (has_min_lod) {
                    welded.vertex_min_lod_levels.push_back(i < vertex_min_lod_levels.size() ? vertex_min_lod_levels[i] : uint8_t{0});
                }
                if (has_crease) {
                    welded.vertex_crease_sharpness.push_back(i < vertex_crease_sharpness.size() ? vertex_crease_sharpness[i] : static_cast<T>(0));
                }
            }
        }

        for (auto &nrm : welded.normals) {
            const T len = glm::length(nrm);
            if (len > static_cast<T>(1e-6)) {
                nrm /= len;
            } else {
                nrm = Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
            }
        }

        welded.quads.reserve(quads.size());
        welded.quad_patch_ids.reserve(quad_patch_ids.size());
        for (size_t qi = 0; qi < quads.size(); ++qi) {
            const auto &q = quads[qi];
            if (q[0] >= n || q[1] >= n || q[2] >= n || q[3] >= n) {
                continue;
            }
            const uint32_t i0 = remap[q[0]];
            const uint32_t i1 = remap[q[1]];
            const uint32_t i2 = remap[q[2]];
            const uint32_t i3 = remap[q[3]];
            // Drop completely collapsed quads.
            if ((i0 == i1 && i2 == i3) || (i0 == i3 && i1 == i2)) {
                continue;
            }
            welded.quads.emplace_back(i0, i1, i2, i3);
            if (qi < quad_patch_ids.size()) {
                welded.quad_patch_ids.push_back(quad_patch_ids[qi]);
            }
        }

        *this = std::move(welded);
    }

    /**
     * @brief Computes edge-valence manifold and watertightness diagnostics across all quad faces.
     */
    [[nodiscard]] SurfaceManifoldStats compute_manifold_stats() const {
        SurfaceManifoldStats stats{};
        stats.vertex_count = static_cast<uint32_t>(positions.size());
        stats.quad_count   = static_cast<uint32_t>(quads.size());

        std::unordered_map<uint64_t, uint32_t> edge_counts;
        edge_counts.reserve(quads.size() * 4u);

        for (const auto &q : quads) {
            const uint32_t idx[4] = {q[0], q[1], q[2], q[3]};
            if (idx[0] != idx[1] && idx[1] != idx[2] && idx[2] != idx[0]) stats.triangle_count += 1u;
            if (idx[0] != idx[2] && idx[2] != idx[3] && idx[3] != idx[0]) stats.triangle_count += 1u;
            for (int e = 0; e < 4; ++e) {
                const uint32_t a = idx[e];
                const uint32_t b = idx[(e + 1) % 4];
                if (a == b) {
                    continue;
                }
                edge_counts[pack_undirected_surface_edge(a, b)] += 1u;
            }
        }

        for (const auto &kv : edge_counts) {
            if (kv.second == 1u) {
                stats.boundary_edges += 1u;
            } else if (kv.second == 2u) {
                stats.manifold_edges += 1u;
            } else {
                stats.non_manifold_edges += 1u;
            }
        }
        return stats;
    }

    /**
     * @brief Computes the axis-aligned bounding box across all vertex positions.
     */
    [[nodiscard]] SurfaceMeshBoundsPOD<T> compute_bounds() const noexcept {
        SurfaceMeshBoundsPOD<T> bounds{};
        if (positions.empty()) {
            return bounds;
        }
        Vec3 min_b(std::numeric_limits<T>::max());
        Vec3 max_b(std::numeric_limits<T>::lowest());
        for (const Vec3 &p : positions) {
            min_b = glm::min(min_b, p);
            max_b = glm::max(max_b, p);
        }
        bounds.min_bounds = min_b;
        bounds.max_bounds = max_b;
        bounds.valid = 1u;
        return bounds;
    }

    /**
     * @brief Averages boundary vertex normals across two separable part meshes wherever vertices
     *        coincide within `p_epsilon`, guaranteeing zero shading seam while keeping meshes separable.
     * @return Count of synchronized seam vertex pairs.
     */
    static uint32_t synchronize_seam_boundary_normals(
        SurfaceQuadMesh3D<T> &r_mesh_a,
        SurfaceQuadMesh3D<T> &r_mesh_b,
        T p_epsilon = static_cast<T>(2e-3)
    ) {
        const T eps2 = p_epsilon * p_epsilon;
        uint32_t synced = 0u;
        const size_t na = std::min(r_mesh_a.positions.size(), r_mesh_a.normals.size());
        const size_t nb = std::min(r_mesh_b.positions.size(), r_mesh_b.normals.size());
        for (size_t ia = 0; ia < na; ++ia) {
            const Vec3 &pa = r_mesh_a.positions[ia];
            for (size_t ib = 0; ib < nb; ++ib) {
                const Vec3 d = pa - r_mesh_b.positions[ib];
                if (glm::dot(d, d) <= eps2) {
                    const Vec3 avg = r_mesh_a.normals[ia] + r_mesh_b.normals[ib];
                    const T len = glm::length(avg);
                    if (len > static_cast<T>(1e-6)) {
                        const Vec3 n = avg / len;
                        r_mesh_a.normals[ia] = n;
                        r_mesh_b.normals[ib] = n;
                        ++synced;
                    }
                }
            }
        }
        return synced;
    }

private:
    template <typename ElemT>
    static void append_channel_(
        std::vector<ElemT> &r_dst,
        const std::vector<ElemT> &p_src,
        size_t p_base_sz,
        size_t p_other_sz,
        const ElemT &p_default_val
    ) {
        if (!p_src.empty()) {
            if (r_dst.size() < p_base_sz) {
                r_dst.resize(p_base_sz, p_default_val);
            }
            const size_t copy_count = std::min(p_src.size(), p_other_sz);
            r_dst.insert(r_dst.end(), p_src.begin(), p_src.begin() + static_cast<ptrdiff_t>(copy_count));
            if (r_dst.size() < p_base_sz + p_other_sz) {
                r_dst.resize(p_base_sz + p_other_sz, p_default_val);
            }
        } else if (!r_dst.empty()) {
            r_dst.resize(p_base_sz + p_other_sz, p_default_val);
        }
    }
};

} // namespace ideam::core

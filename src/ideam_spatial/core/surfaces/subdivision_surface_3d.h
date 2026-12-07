#pragma once

/**
 * @file subdivision_surface_3d.h
 * @brief Pure C++26 Catmull-Clark quad subdivision engine (`SubdivisionSurface3D<T>`) with
 *        semi-sharp edge crease weights.
 *
 * Operates directly on any `SurfaceQuadMesh3D<T>` emitted by `SplineCageVolume3D`,
 * `SurfaceNetwork3D`, `LoftSurface3D`, `RevolveSurface3D`, `BirailSweepSurface3D`,
 * or `DualContouring3D`.
 *
 * @note Thread-safety: Static methods are pure value transforms and safe on worker threads.
 */

#include "export.h"
#include "core/mesh/surface_common.h"

#include <cstdint>
#include <unordered_map>

namespace ideam::core {

/**
 * @brief Catmull-Clark subdivision engine for quad-dominant/all-quad `SurfaceQuadMesh3D<T>`.
 */
template <FloatingPointScalar T = float>
class IDEAM_SPATIAL_API SubdivisionSurface3D {
public:
    using Vec2 = glm::vec<2, T>;
    using Vec3 = glm::vec<3, T>;

    /**
     * @brief Performs `p_iterations` (`0..3`) of Catmull-Clark quad subdivision on `p_input`.
     * @param p_input Source coarse quad mesh.
     * @param p_iterations Number of subdivision levels (clamped to `[0, 3]`).
     * @param p_recompute_normals Whether to recompute smooth vertex normals and default tangents.
     * @param p_crease_weights Optional edge sharpness map keyed by `make_edge_key(a, b)` with weights in `[0, 1]`.
     * @return Subdivided `SurfaceQuadMesh3D<T>`.
     */
    [[nodiscard]] static SurfaceQuadMesh3D<T> subdivide_catmull_clark(
        const SurfaceQuadMesh3D<T> &p_input,
        uint32_t p_iterations = 1u,
        bool p_recompute_normals = true,
        const std::unordered_map<uint64_t, T> *p_crease_weights = nullptr
    );

    /**
     * @brief Packs two vertex indices into an undirected edge key compatible with `p_crease_weights`.
     */
    [[nodiscard]] static constexpr uint64_t make_edge_key(uint32_t p_a, uint32_t p_b) noexcept {
        return pack_undirected_surface_edge(p_a, p_b);
    }

private:
    [[nodiscard]] static SurfaceQuadMesh3D<T> _subdivide_once(
        const SurfaceQuadMesh3D<T> &p_in,
        const std::unordered_map<uint64_t, T> *p_crease_weights
    );
};

} // namespace ideam::core

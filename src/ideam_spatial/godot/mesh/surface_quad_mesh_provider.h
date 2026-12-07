#pragma once

/**
 * @file surface_quad_mesh_provider.h
 * @brief Neutral cross-domain provider interface for exporting `core::SurfaceQuadMesh3D<real_t>` proxies.
 *
 * Allows downstream domains in `ideam_spatial` (such as `CSGSplineNode3D` in `godot/splines/`)
 * to consume surface networks or sculptural quad-mesh resources without introducing circular
 * compile-time `#include` dependencies on `godot/surfaces/`.
 *
 * @note Thread-safety: Implementations should allow concurrent `const` reads when the underlying
 *       resource is not being mutated on the main thread.
 */

#include "export.h"
#include "core/mesh/surface_common.h"

#include <godot_cpp/core/defs.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Abstract mixin implemented by Godot resources capable of exporting a `SurfaceQuadMesh3D` proxy.
 */
class IDEAM_SPATIAL_API ISurfaceQuadMeshProvider {
public:
    virtual ~ISurfaceQuadMeshProvider() = default;

    /**
     * @brief Returns `true` when the provider currently holds valid surface data to tessellate.
     */
    [[nodiscard]] virtual bool has_surface_quad_mesh() const = 0;

    /**
     * @brief Builds a watertight `SurfaceQuadMesh3D<real_t>` proxy at the requested LOD subdivision factor.
     * @param p_lod Subdivision multiplier passed to the underlying surface network builder.
     * @return Tessellated quad mesh in the provider's local coordinate space.
     */
    [[nodiscard]] virtual core::SurfaceQuadMesh3D<real_t> build_surface_quad_mesh(uint32_t p_lod = 1u) const = 0;
};

} // namespace ideam::godot_ext

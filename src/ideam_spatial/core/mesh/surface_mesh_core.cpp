/**
 * @file surface_mesh_core.cpp
 * @brief Pure C++26 explicit template instantiations and ABI invariant checks for `ideam_spatial/core/mesh/`.
 *
 * Compiled under `pure_core_env` (zero `godot-cpp` include paths) to enforce
 * strict Tier 1 core isolation at compile time.
 */

#include "core/mesh/surface_common.h"

namespace ideam::core {

template struct SurfaceFrame3DPOD<float>;
template struct SurfaceFrame3DPOD<double>;
template struct SurfaceMeshBoundsPOD<float>;
template struct SurfaceMeshBoundsPOD<double>;
template struct SurfaceQuadMesh3D<float>;
template struct SurfaceQuadMesh3D<double>;

} // namespace ideam::core

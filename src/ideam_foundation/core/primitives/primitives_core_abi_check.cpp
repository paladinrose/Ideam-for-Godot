/**
 * @file primitives_core_abi_check.cpp
 * @brief Pure C++26 ABI and `static_assert` compilation gate for `ideam_foundation/core/primitives/`.
 *
 * Compiled under `pure_core_env` (zero `godot-cpp` include paths) to guarantee core headers
 * remain completely engine-agnostic and trivially copyable.
 */

#include "core/primitives/budget_distribution_core.h"
#include "core/primitives/constraint_matrix_core.h"
#include "core/primitives/elastic_cycle_core.h"
#include "core/primitives/palette_budget_core.h"
#include "core/primitives/parametric_modifier_core.h"
#include "core/primitives/perturbation_profile_core.h"
#include "core/primitives/response_catalog_core.h"
#include "core/primitives/spatial_stratification_core.h"
#include "core/primitives/spatial_zone_core.h"
#include "core/primitives/staged_cluster_core.h"
#include "core/primitives/surface_accumulation_core.h"

namespace ideam::core::primitives {

static_assert(sizeof(BudgetCategoryPOD) == 32);
static_assert(sizeof(ParameterEnvelopePOD) == 16);
static_assert(sizeof(ConstraintCellPOD) == 64);
static_assert(sizeof(ModifierFieldPOD) == 32);
static_assert(sizeof(LinearColorPOD) == 16);
static_assert(sizeof(HsvColorPOD) == 16);
static_assert(sizeof(PaletteTierClampPOD) == 32);
static_assert(sizeof(PaletteSwatchPOD) == 32);
static_assert(sizeof(ElasticCycleConfigPOD) == 32);
static_assert(sizeof(ElasticCycleStatePOD) == 32);
static_assert(sizeof(ResponseEntryPOD) == 64);
static_assert(sizeof(SpatialZonePOD) == 64);
static_assert(sizeof(StratificationBandPOD) == 32);
static_assert(sizeof(PerturbationProfilePOD) == 64);
static_assert(sizeof(PerturbationSamplePOD) == 64);
static_assert(sizeof(SurfaceAccumulationLayerPOD) == 64);
static_assert(sizeof(StagedPhasePOD) == 32);

} // namespace ideam::core::primitives

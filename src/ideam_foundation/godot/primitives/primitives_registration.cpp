#include "godot/primitives/primitives_registration.h"

#include "godot/primitives/budget_distribution_resource.h"
#include "godot/primitives/constraint_matrix_resource.h"
#include "godot/primitives/elastic_cycle_resource.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/primitives/parametric_modifier_schema.h"
#include "godot/primitives/perturbation_profile_resource.h"
#include "godot/primitives/primitives_project_contribution.h"
#include "godot/primitives/primitives_task_registration.h"
#include "godot/primitives/render_tier_classifier.h"
#include "godot/primitives/response_catalog_resource.h"
#include "godot/primitives/smart_tools/budget_quota_sampler_smart_tool.h"
#include "godot/primitives/smart_tools/palette_cohesion_smart_tool.h"
#include "godot/primitives/smart_tools/spatial_placement_smart_tool.h"
#include "godot/primitives/smart_tools/staged_cluster_director_smart_tool.h"
#include "godot/primitives/spatial_interference_solver.h"
#include "godot/primitives/spatial_stratification_resource.h"
#include "godot/primitives/spatial_zone.h"
#include "godot/primitives/staged_cluster_resource.h"
#include "godot/primitives/surface_accumulation_profile.h"
#include "godot/primitives/ui/palette_budget_editor_control.h"
#include "godot/primitives/ui/palette_budget_widgets.h"
#include "godot/primitives/ui/primitive_budget_inspector_control.h"
#include "godot/primitives/ui/primitive_constraint_inspector_control.h"
#include "godot/primitives/ui/primitive_staging_inspector_control.h"

#ifdef TOOLS_ENABLED
#include "godot/primitives/editor/palette_budget_resource_inspector.h"
#endif

namespace ideam::godot_ext {

void register_primitives_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // Tier 0 foundational resources & solvers (M1.1–M1.3)
        GDREGISTER_CLASS(BudgetDistributionResource);
        GDREGISTER_CLASS(ConstraintMatrixResource);
        GDREGISTER_CLASS(ParametricModifierSchema);
        GDREGISTER_CLASS(PaletteBudgetResource);
        GDREGISTER_CLASS(ElasticCycleResource);
        GDREGISTER_CLASS(ResponseCatalogResource);
        GDREGISTER_CLASS(SpatialZone);
        GDREGISTER_CLASS(SpatialInterferenceSolver);
        GDREGISTER_CLASS(SpatialStratificationResource);
        GDREGISTER_CLASS(PerturbationProfileResource);
        GDREGISTER_CLASS(SurfaceAccumulationProfile);
        GDREGISTER_CLASS(StagedClusterResource);
        GDREGISTER_CLASS(RenderTierClassifier);

        // Lean Tier 1 Domain Tool controls (M1.4 & M2.5.2)
        GDREGISTER_CLASS(PaletteProportionBar);
        GDREGISTER_CLASS(DualRangeGradientSlider);
        GDREGISTER_CLASS(PaletteClampPreviewStrip);
        GDREGISTER_CLASS(PaletteBudgetEditorControl);
        GDREGISTER_CLASS(PrimitiveBudgetInspectorControl);
        GDREGISTER_CLASS(PrimitiveConstraintInspectorControl);
        GDREGISTER_CLASS(PrimitiveStagingInspectorControl);

        // Fluid Tier 3 Smart Tool controllers (M1.4)
        GDREGISTER_CLASS(BudgetQuotaSamplerSmartTool);
        GDREGISTER_CLASS(PaletteCohesionSmartTool);
        GDREGISTER_CLASS(SpatialPlacementSmartTool);
        GDREGISTER_CLASS(StagedClusterDirectorSmartTool);

        // Core Tier 0 TaskGraphDOD domain & fluid Tier 2 ProjectTools contribution
        register_primitives_task_domain();
        register_primitives_project_contribution();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(PaletteBudgetResourceInspector);
    }
#endif
}

void unregister_primitives_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_primitives_project_contribution();
        unregister_primitives_task_domain();
    }
}

} // namespace ideam::godot_ext

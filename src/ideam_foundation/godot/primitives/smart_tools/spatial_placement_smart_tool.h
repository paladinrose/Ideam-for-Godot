#pragma once

/**
 * @file spatial_placement_smart_tool.h
 * @brief Fluid Tier 3 `SmartToolBase` controller combining `SpatialInterferenceSolver`,
 *        optional `SpatialStratificationResource`, and optional `PerturbationProfileResource`.
 */

#include "export.h"
#include "godot/primitives/perturbation_profile_resource.h"
#include "godot/primitives/spatial_interference_solver.h"
#include "godot/primitives/spatial_stratification_resource.h"
#include "godot/tools/smart/smart_tool_base.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Profile-driven spatial reservation, quiet-zone, stratification, and perturbation evaluator.
 */
class IDEAM_FOUNDATION_API SpatialPlacementSmartTool : public SmartToolBase {
    GDCLASS(SpatialPlacementSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    SpatialPlacementSmartTool();
    ~SpatialPlacementSmartTool() override = default;

    [[nodiscard]] godot::Dictionary evaluate_placement(
            const godot::Vector3 &p_point,
            const godot::Ref<SpatialInterferenceSolver> &p_solver,
            const godot::Ref<SpatialStratificationResource> &p_stratification = godot::Ref<SpatialStratificationResource>(),
            const godot::Ref<PerturbationProfileResource> &p_perturbation = godot::Ref<PerturbationProfileResource>(),
            int64_t p_seed = 0,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;
};

} // namespace ideam::godot_ext

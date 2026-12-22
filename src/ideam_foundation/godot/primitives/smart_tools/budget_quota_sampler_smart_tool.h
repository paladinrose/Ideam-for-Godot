#pragma once

/**
 * @file budget_quota_sampler_smart_tool.h
 * @brief Fluid Tier 3 `SmartToolBase` controller wrapping `BudgetDistributionResource` and
 *        optional `ConstraintMatrixResource` filtering via layered `SmartToolProfile` preferences.
 *
 * @note Intentionally lean and fluid; expected to evolve during M3–M6 dogfooding.
 */

#include "export.h"
#include "godot/primitives/budget_distribution_resource.h"
#include "godot/primitives/constraint_matrix_resource.h"
#include "godot/tools/smart/smart_tool_base.h"

#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Profile-driven stratified quota and weighted sampling controller.
 */
class IDEAM_FOUNDATION_API BudgetQuotaSamplerSmartTool : public SmartToolBase {
    GDCLASS(BudgetQuotaSamplerSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    BudgetQuotaSamplerSmartTool();
    ~BudgetQuotaSamplerSmartTool() override = default;

    /** @brief Samples `p_count` category indices using effective profile (`stratified`, `shuffle`, `default_seed`). */
    [[nodiscard]] godot::PackedInt32Array sample_batch(
            const godot::Ref<BudgetDistributionResource> &p_budget,
            int p_count,
            int64_t p_seed = -1,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;

    /** @brief Samples category names, optionally filtering candidates through `p_matrix`. */
    [[nodiscard]] godot::PackedStringArray filter_and_sample_names(
            const godot::Ref<BudgetDistributionResource> &p_budget,
            const godot::Ref<ConstraintMatrixResource> &p_matrix,
            const godot::PackedStringArray &p_matrix_coords,
            int p_count,
            int64_t p_seed = -1,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;
};

} // namespace ideam::godot_ext

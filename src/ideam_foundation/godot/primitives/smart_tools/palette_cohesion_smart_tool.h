#pragma once

/**
 * @file palette_cohesion_smart_tool.h
 * @brief Fluid Tier 3 `SmartToolBase` controller wrapping `PaletteBudgetResource` clamping
 *        and cohesive sampling with layered `SmartToolProfile` preferences.
 */

#include "export.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/tools/smart/smart_tool_base.h"

#include <godot_cpp/variant/packed_color_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Profile-driven chroma/contrast clamping and palette sampling controller.
 */
class IDEAM_FOUNDATION_API PaletteCohesionSmartTool : public SmartToolBase {
    GDCLASS(PaletteCohesionSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    PaletteCohesionSmartTool();
    ~PaletteCohesionSmartTool() override = default;

    [[nodiscard]] godot::PackedColorArray clamp_palette_batch(
            const godot::Ref<PaletteBudgetResource> &p_palette,
            const godot::PackedColorArray &p_colors,
            int p_focus_tier = -1,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;

    [[nodiscard]] godot::PackedColorArray sample_cohesive_colors(
            const godot::Ref<PaletteBudgetResource> &p_palette,
            int p_count,
            int64_t p_seed,
            int p_focus_tier = -1,
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file wfc_rule_tensor_inspector.h
 * @brief EditorInspectorPlugin for `WFCRuleTensorResource` and `WFCSolverNode`.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/procedural_generation/editor/procedural_generator_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Editor-only inspector extending `ProceduralGeneratorInspectorBase` for WFC assets and nodes.
 */
class IDEAM_WORLDGEN_API WFCRuleTensorInspector : public ProceduralGeneratorInspectorBase {
    GDCLASS(WFCRuleTensorInspector, ProceduralGeneratorInspectorBase)

protected:
    static void _bind_methods();

public:
    WFCRuleTensorInspector()           = default;
    ~WFCRuleTensorInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

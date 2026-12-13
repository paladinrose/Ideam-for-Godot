#pragma once

/**
 * @file quantum_darwinism_inspector.h
 * @brief EditorInspectorPlugin for all `IdeamQuantumDarwinism` resources and nodes
 *        (`src/ideam_worldgen/godot/quantum_darwinism/editor/`).
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/procedural_generation/editor/procedural_generator_inspector_base.h"

namespace ideam::godot_ext {

/**
 * @brief Editor-only inspector plugin injecting `IdeamUndoRedo` and `ProceduralComposer` launch headers
 *        for `QuantumDarwinism*` resources and nodes.
 */
class IDEAM_WORLDGEN_API QuantumDarwinismInspector : public ProceduralGeneratorInspectorBase {
    GDCLASS(QuantumDarwinismInspector, ProceduralGeneratorInspectorBase)

protected:
    static void _bind_methods();

public:
    QuantumDarwinismInspector()           = default;
    ~QuantumDarwinismInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

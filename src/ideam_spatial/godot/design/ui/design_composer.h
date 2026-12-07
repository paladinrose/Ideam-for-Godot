#pragma once

/**
 * design_composer.h
 * Tier 2 Orchestration Workspace (`ToolWorkspace`) for the IdeamDesign domain
 * (`src/ideam_spatial/godot/design/ui/`).
 *
 * Sidebar Tabs:
 *   - `Blueprints`: `BlueprintResource` (hosts `BlueprintEditorControl`)
 *   - `Scaffolds & Rulers`: `FormScaffoldResource`, `ProportionRulerGraphResource`
 *   - `Recipes`: `ParametricAssemblyRecipeResource`
 *   - `Themes & Styles`: `Theme3DResource`, `Style3DResource`, `DesignStyle3DResource`
 */

#include "export.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/resource.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Context-aware ToolWorkspace hosting IdeamDesign authoring controls and resources.
 */
class IDEAM_SPATIAL_API DesignComposer : public ToolWorkspace {
    GDCLASS(DesignComposer, ToolWorkspace)

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

protected:
    static void _bind_methods();

public:
    static constexpr const char *WORKSPACE_ID = "DesignComposer";

    DesignComposer();
    ~DesignComposer() override;

    void _ready() override;

    static DesignComposer *get_or_create_shared_composer(godot::Control *p_owner = nullptr);
    static void open_design_resource(
        const godot::Ref<godot::Resource> &p_resource,
        godot::Control *p_owner = nullptr
    );
};

} // namespace ideam::godot_ext

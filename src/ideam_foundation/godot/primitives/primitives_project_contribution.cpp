#include "godot/primitives/primitives_project_contribution.h"

#include "godot/project_tools/ideam_project_contribution_registry.h"
#include "godot/project_tools/project_blueprint_resource.h"

namespace ideam::godot_ext {

namespace {

constexpr const char *kPrimitivesPluginId = "IdeamPrimitives";

godot::Ref<ProjectResourceSpec> _make_res_spec(
        const char *p_folder,
        const char *p_name,
        const char *p_class,
        const godot::Dictionary &p_props = godot::Dictionary()) {
    godot::Ref<ProjectResourceSpec> spec;
    spec.instantiate();
    spec->set_target_folder(p_folder);
    spec->set_resource_name(p_name);
    spec->set_resource_class(p_class);
    spec->set_properties(p_props);
    return spec;
}

godot::Ref<ProjectModuleManifest> _build_primitives_manifest() {
    godot::Ref<ProjectModuleManifest> manifest;
    manifest.instantiate();
    manifest->set_module_id(kPrimitivesPluginId);
    manifest->set_display_name("Foundational Constraint Primitives");
    manifest->set_plugin_domain("Primitives");
    manifest->set_description("Starter folders, @ref:-wired constraint resources, and elastic cycle template skeleton (no hardcoded game content).");

    manifest->add_folder("constraints/palettes");
    manifest->add_folder("constraints/distributions");
    manifest->add_folder("constraints/matrices");
    manifest->add_folder("constraints/modifiers");
    manifest->add_folder("constraints/staging");
    manifest->add_folder("scripts/cycles");

    manifest->add_resource_spec(_make_res_spec("constraints/distributions", "MasterBudget", "BudgetDistributionResource"));

    godot::Dictionary palette_props;
    palette_props["swatch_distribution"] = "@ref:MasterBudget";
    manifest->add_resource_spec(_make_res_spec("constraints/palettes", "MasterPalette", "PaletteBudgetResource", palette_props));

    manifest->add_resource_spec(_make_res_spec("constraints/modifiers", "GlobalModifiers", "ParametricModifierSchema"));
    manifest->add_resource_spec(_make_res_spec("constraints/matrices", "DemographicMatrix", "ConstraintMatrixResource"));

    godot::Dictionary response_props;
    response_props["constraint_matrix"] = "@ref:DemographicMatrix";
    response_props["category_distribution"] = "@ref:MasterBudget";
    response_props["modifier_schema"] = "@ref:GlobalModifiers";
    manifest->add_resource_spec(_make_res_spec("constraints/staging", "DefaultResponses", "ResponseCatalogResource", response_props));

    manifest->add_resource_spec(_make_res_spec("constraints/palettes", "GravityWeathering", "SurfaceAccumulationProfile"));
    manifest->add_resource_spec(_make_res_spec("constraints/staging", "StarterCluster", "StagedClusterResource"));

    godot::Ref<ProjectScriptSpec> script_spec;
    script_spec.instantiate();
    script_spec->set_target_folder("scripts/cycles");
    script_spec->set_script_name("starter_elastic_cycle");
    script_spec->set_base_class("ElasticCycleResource");
    script_spec->set_template_name("default");
    manifest->add_script_spec(script_spec);

    return manifest;
}

} // namespace

void register_primitives_project_contribution() {
    auto &reg = IdeamProjectContributionRegistry::get_singleton();

    ProjectManifestContribution contrib;
    contrib.plugin_id = godot::StringName(kPrimitivesPluginId);
    contrib.display_tab = "Primitives";
    contrib.sort_order = 15;
    contrib.build_manifest = &_build_primitives_manifest;
    reg.register_manifest_contribution(contrib);

    ProjectScriptTemplateEntry tmpl;
    tmpl.plugin_id = godot::StringName(kPrimitivesPluginId);
    tmpl.base_class = godot::StringName("ElasticCycleResource");
    tmpl.template_name = "default";
    tmpl.inline_content =
            "extends ElasticCycleResource\n"
            "\n"
            "## Starter interruptible elastic cycle skeleton.\n"
            "\n"
            "func enter_ambient_loop() -> void:\n"
            "\treset_state()\n"
            "\n"
            "func on_player_hook(intensity: float, tag: StringName = &\"hook\") -> bool:\n"
            "\treturn try_interrupt(intensity, tag)\n"
            "\n"
            "func trigger_elastic_beat(delta: float, context: Dictionary = {}) -> int:\n"
            "\treturn step(delta, context)\n"
            "\n"
            "func recover_to_loop(reason: StringName = &\"manual_recover\") -> bool:\n"
            "\treturn trigger_escape_hatch(reason)\n";
    reg.register_script_template(tmpl);
}

void unregister_primitives_project_contribution() {
    IdeamProjectContributionRegistry::get_singleton().unregister_plugin(godot::StringName(kPrimitivesPluginId));
}

} // namespace ideam::godot_ext

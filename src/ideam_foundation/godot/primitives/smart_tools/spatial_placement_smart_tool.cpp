#include "godot/primitives/smart_tools/spatial_placement_smart_tool.h"

namespace ideam::godot_ext {

SpatialPlacementSmartTool::SpatialPlacementSmartTool() {
    set_tool_id(godot::StringName("SpatialPlacementSmartTool"));
    godot::Ref<SmartToolProfile> def;
    def.instantiate();
    def->set_tool_id(get_tool_id());
    def->set_profile_name("Default Spatial Placement");
    def->set_preference("channel_mask", static_cast<int>(SpatialZone::CHANNEL_EXCLUSION));
    def->set_preference("priority", 0);
    def->set_preference("apply_perturbation", true);
    set_default_profile(def);
}

void SpatialPlacementSmartTool::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;

    ClassDB::bind_method(
            D_METHOD("evaluate_placement", "point", "solver", "stratification", "perturbation", "seed", "context"),
            &SpatialPlacementSmartTool::evaluate_placement,
            DEFVAL(godot::Ref<SpatialStratificationResource>()),
            DEFVAL(godot::Ref<PerturbationProfileResource>()),
            DEFVAL(int64_t(0)),
            DEFVAL(godot::Ref<ToolContext>()));
}

godot::Dictionary SpatialPlacementSmartTool::evaluate_placement(
        const godot::Vector3 &p_point,
        const godot::Ref<SpatialInterferenceSolver> &p_solver,
        const godot::Ref<SpatialStratificationResource> &p_stratification,
        const godot::Ref<PerturbationProfileResource> &p_perturbation,
        int64_t p_seed,
        const godot::Ref<ToolContext> &p_context) const {
    const godot::Ref<SmartToolProfile> eff = resolve_effective_profile(p_context);
    const int mask = eff.is_valid()
        ? static_cast<int>(eff->get_preference("channel_mask", static_cast<int>(SpatialZone::CHANNEL_EXCLUSION)))
        : static_cast<int>(SpatialZone::CHANNEL_EXCLUSION);
    const int prio = eff.is_valid() ? static_cast<int>(eff->get_preference("priority", 0)) : 0;
    const bool apply_pert = eff.is_valid() ? static_cast<bool>(eff->get_preference("apply_perturbation", true)) : true;

    godot::Dictionary out;
    godot::Vector3 final_pos = p_point;
    bool accepted = true;

    if (apply_pert && p_perturbation.is_valid()) {
        const godot::Dictionary sample = p_perturbation->sample_perturbation(p_point, p_seed, p_solver);
        accepted = static_cast<bool>(sample.get("accepted", true));
        final_pos += godot::Vector3(sample.get("delta_position", godot::Vector3()));
    }

    const bool reserved = p_solver.is_valid() ? p_solver->is_point_reserved(final_pos, mask, prio, 0) : false;
    const godot::Vector2 quiet = p_solver.is_valid()
        ? p_solver->evaluate_quiet_zone_multipliers(final_pos)
        : godot::Vector2(1.0f, 1.0f);

    out["reserved"] = reserved;
    out["density_multiplier"] = quiet.x;
    out["contrast_multiplier"] = quiet.y;
    out["band_role"] = p_stratification.is_valid() ? p_stratification->evaluate_band_role(final_pos) : godot::StringName();
    out["scale_factor"] = p_stratification.is_valid() ? p_stratification->evaluate_scale_factor(final_pos) : 1.0f;
    out["perturbed_position"] = final_pos;
    out["accepted"] = accepted && !reserved;
    return out;
}

} // namespace ideam::godot_ext

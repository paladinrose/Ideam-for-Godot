#include "godot/primitives/smart_tools/staged_cluster_director_smart_tool.h"

namespace ideam::godot_ext {

StagedClusterDirectorSmartTool::StagedClusterDirectorSmartTool() {
    set_tool_id(godot::StringName("StagedClusterDirectorSmartTool"));
    godot::Ref<SmartToolProfile> def;
    def.instantiate();
    def->set_tool_id(get_tool_id());
    def->set_profile_name("Default Cluster Director");
    def->set_preference("required_ack_mode", -1);
    def->set_preference("min_register", -1);
    def->set_preference("max_register", -1);
    set_default_profile(def);
}

void StagedClusterDirectorSmartTool::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;

    ClassDB::bind_method(
            D_METHOD(
                    "tick_and_respond",
                    "cycle",
                    "catalog",
                    "delta",
                    "stimulus_intensity",
                    "stimulus_category",
                    "archetype",
                    "dial_overrides",
                    "seed",
                    "context_dict",
                    "tool_context"),
            &StagedClusterDirectorSmartTool::tick_and_respond,
            DEFVAL(0.0f),
            DEFVAL(godot::StringName()),
            DEFVAL(godot::StringName()),
            DEFVAL(godot::Dictionary()),
            DEFVAL(int64_t(0)),
            DEFVAL(godot::Dictionary()),
            DEFVAL(godot::Ref<ToolContext>()));
}

godot::Dictionary StagedClusterDirectorSmartTool::tick_and_respond(
        const godot::Ref<ElasticCycleResource> &p_cycle,
        const godot::Ref<ResponseCatalogResource> &p_catalog,
        float p_delta,
        float p_stimulus_intensity,
        const godot::StringName &p_stimulus_category,
        const godot::StringName &p_archetype,
        const godot::Dictionary &p_dial_overrides,
        int64_t p_seed,
        const godot::Dictionary &p_context_dict,
        const godot::Ref<ToolContext> &p_tool_context) const {
    const godot::Ref<SmartToolProfile> eff = resolve_effective_profile(p_tool_context);
    const int req_ack = eff.is_valid() ? static_cast<int>(eff->get_preference("required_ack_mode", -1)) : -1;
    const int min_reg = eff.is_valid() ? static_cast<int>(eff->get_preference("min_register", -1)) : -1;
    const int max_reg = eff.is_valid() ? static_cast<int>(eff->get_preference("max_register", -1)) : -1;

    bool interrupted = false;
    int phase = ElasticCycleResource::PHASE_AMBIENT;
    if (p_cycle.is_valid()) {
        if (p_stimulus_intensity > 0.0f) {
            interrupted = p_cycle->try_interrupt(p_stimulus_intensity, p_stimulus_category, false);
        }
        phase = p_cycle->step(p_delta, p_context_dict);
    }

    godot::Dictionary chosen;
    if (interrupted && p_catalog.is_valid()) {
        chosen = p_catalog->select_response(
                p_stimulus_category,
                p_archetype,
                p_dial_overrides,
                p_seed,
                godot::PackedStringArray(),
                req_ack,
                min_reg,
                max_reg);
    }

    godot::Dictionary out;
    out["phase"] = phase;
    out["interrupted"] = interrupted;
    out["response"] = chosen;
    return out;
}

} // namespace ideam::godot_ext

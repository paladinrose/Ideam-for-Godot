#include "godot/primitives/smart_tools/palette_cohesion_smart_tool.h"

namespace ideam::godot_ext {

PaletteCohesionSmartTool::PaletteCohesionSmartTool() {
    set_tool_id(godot::StringName("PaletteCohesionSmartTool"));
    godot::Ref<SmartToolProfile> def;
    def.instantiate();
    def->set_tool_id(get_tool_id());
    def->set_profile_name("Default Palette Cohesion");
    def->set_preference("default_focus_tier", 0);
    def->set_preference("force_bypass", false);
    def->set_preference("stratified", true);
    set_default_profile(def);
}

void PaletteCohesionSmartTool::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;

    ClassDB::bind_method(
            D_METHOD("clamp_palette_batch", "palette", "colors", "focus_tier", "context"),
            &PaletteCohesionSmartTool::clamp_palette_batch,
            DEFVAL(-1),
            DEFVAL(godot::Ref<ToolContext>()));
    ClassDB::bind_method(
            D_METHOD("sample_cohesive_colors", "palette", "count", "seed", "focus_tier", "context"),
            &PaletteCohesionSmartTool::sample_cohesive_colors,
            DEFVAL(-1),
            DEFVAL(godot::Ref<ToolContext>()));
}

godot::PackedColorArray PaletteCohesionSmartTool::clamp_palette_batch(
        const godot::Ref<PaletteBudgetResource> &p_palette,
        const godot::PackedColorArray &p_colors,
        int p_focus_tier,
        const godot::Ref<ToolContext> &p_context) const {
    if (p_palette.is_null()) {
        return p_colors;
    }
    const godot::Ref<SmartToolProfile> eff = resolve_effective_profile(p_context);
    const int tier = (p_focus_tier >= 0)
        ? p_focus_tier
        : (eff.is_valid() ? static_cast<int>(eff->get_preference("default_focus_tier", 0)) : 0);
    const bool bypass = eff.is_valid() ? static_cast<bool>(eff->get_preference("force_bypass", false)) : false;
    return p_palette->clamp_colors(p_colors, tier, bypass);
}

godot::PackedColorArray PaletteCohesionSmartTool::sample_cohesive_colors(
        const godot::Ref<PaletteBudgetResource> &p_palette,
        int p_count,
        int64_t p_seed,
        int p_focus_tier,
        const godot::Ref<ToolContext> &p_context) const {
    if (p_palette.is_null() || p_count <= 0) {
        return godot::PackedColorArray();
    }
    const godot::Ref<SmartToolProfile> eff = resolve_effective_profile(p_context);
    const int tier = (p_focus_tier >= 0)
        ? p_focus_tier
        : (eff.is_valid() ? static_cast<int>(eff->get_preference("default_focus_tier", 0)) : 0);
    const bool bypass = eff.is_valid() ? static_cast<bool>(eff->get_preference("force_bypass", false)) : false;
    const bool stratified = eff.is_valid() ? static_cast<bool>(eff->get_preference("stratified", true)) : true;
    return p_palette->sample_color_batch(p_count, p_seed, tier, stratified, bypass);
}

} // namespace ideam::godot_ext

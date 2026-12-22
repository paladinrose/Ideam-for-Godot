#include "godot/primitives/smart_tools/budget_quota_sampler_smart_tool.h"

#include "core/utilities/seed_stream.h"

#include <vector>

namespace ideam::godot_ext {

BudgetQuotaSamplerSmartTool::BudgetQuotaSamplerSmartTool() {
    set_tool_id(godot::StringName("BudgetQuotaSamplerSmartTool"));
    godot::Ref<SmartToolProfile> def;
    def.instantiate();
    def->set_tool_id(get_tool_id());
    def->set_profile_name("Default Budget Sampler");
    def->set_preference("stratified", true);
    def->set_preference("shuffle", true);
    def->set_preference("default_seed", int64_t(42));
    set_default_profile(def);
}

void BudgetQuotaSamplerSmartTool::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;

    ClassDB::bind_method(
            D_METHOD("sample_batch", "budget", "count", "seed", "context"),
            &BudgetQuotaSamplerSmartTool::sample_batch,
            DEFVAL(int64_t(-1)),
            DEFVAL(godot::Ref<ToolContext>()));
    ClassDB::bind_method(
            D_METHOD("filter_and_sample_names", "budget", "matrix", "matrix_coords", "count", "seed", "context"),
            &BudgetQuotaSamplerSmartTool::filter_and_sample_names,
            DEFVAL(int64_t(-1)),
            DEFVAL(godot::Ref<ToolContext>()));
}

godot::PackedInt32Array BudgetQuotaSamplerSmartTool::sample_batch(
        const godot::Ref<BudgetDistributionResource> &p_budget,
        int p_count,
        int64_t p_seed,
        const godot::Ref<ToolContext> &p_context) const {
    if (p_budget.is_null() || p_count <= 0) {
        return godot::PackedInt32Array();
    }
    const godot::Ref<SmartToolProfile> eff = resolve_effective_profile(p_context);
    const bool stratified = eff.is_valid() ? static_cast<bool>(eff->get_preference("stratified", true)) : true;
    const bool shuffle = eff.is_valid() ? static_cast<bool>(eff->get_preference("shuffle", true)) : true;
    const int64_t seed = (p_seed >= 0)
        ? p_seed
        : (eff.is_valid() ? static_cast<int64_t>(eff->get_preference("default_seed", int64_t(42))) : int64_t(42));

    if (stratified) {
        return p_budget->generate_stratified_batch(p_count, seed, shuffle);
    }

    godot::PackedInt32Array out;
    out.resize(p_count);
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(seed));
    for (int i = 0; i < p_count; ++i) {
        out.set(i, p_budget->sample_index(static_cast<int64_t>(rng.next_u64())));
    }
    return out;
}

godot::PackedStringArray BudgetQuotaSamplerSmartTool::filter_and_sample_names(
        const godot::Ref<BudgetDistributionResource> &p_budget,
        const godot::Ref<ConstraintMatrixResource> &p_matrix,
        const godot::PackedStringArray &p_matrix_coords,
        int p_count,
        int64_t p_seed,
        const godot::Ref<ToolContext> &p_context) const {
    if (p_budget.is_null() || p_count <= 0) {
        return godot::PackedStringArray();
    }
    if (p_matrix.is_null() || p_matrix_coords.is_empty()) {
        const auto indices = sample_batch(p_budget, p_count, p_seed, p_context);
        const auto names = p_budget->get_category_names();
        godot::PackedStringArray out;
        out.resize(indices.size());
        for (int64_t i = 0; i < indices.size(); ++i) {
            const int32_t idx = indices[i];
            out.set(i, (idx >= 0 && idx < names.size()) ? names[idx] : godot::String());
        }
        return out;
    }

    godot::Ref<BudgetDistributionResource> filtered;
    filtered.instantiate();
    const godot::Array raw_cats = p_budget->get_categories();
    for (int i = 0; i < raw_cats.size(); ++i) {
        if (raw_cats[i].get_type() != godot::Variant::DICTIONARY) continue;
        const godot::Dictionary d = raw_cats[i];
        const godot::PackedStringArray tags = d.get("tags", godot::PackedStringArray());
        if (p_matrix->evaluate_tags(p_matrix_coords, tags)) {
            filtered->add_category(
                    godot::StringName(d.get("name", godot::StringName())),
                    static_cast<float>(static_cast<double>(d.get("weight", 1.0))),
                    static_cast<int>(d.get("focus_tier", 0)),
                    tags,
                    static_cast<int>(d.get("min_quota", 0)),
                    static_cast<int>(d.get("max_quota", -1)));
        }
    }
    if (filtered->get_category_count() == 0) {
        return godot::PackedStringArray();
    }
    const auto indices = sample_batch(filtered, p_count, p_seed, p_context);
    const auto names = filtered->get_category_names();
    godot::PackedStringArray out;
    out.resize(indices.size());
    for (int64_t i = 0; i < indices.size(); ++i) {
        const int32_t idx = indices[i];
        out.set(i, (idx >= 0 && idx < names.size()) ? names[idx] : godot::String());
    }
    return out;
}

} // namespace ideam::godot_ext

#include "godot/primitives/palette_budget_resource.h"

#include "core/utilities/hash_and_serialization.h"

#include <algorithm>
#include <string>

namespace ideam::godot_ext {

namespace {

std::string _role_to_std(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

godot::Dictionary _make_clamp_dict(
        float p_min_sat,
        float p_max_sat,
        float p_min_val,
        float p_max_val,
        float p_hue_shift_limit,
        float p_contrast_scale,
        bool p_bypass_clamp) {
    godot::Dictionary d;
    d["min_saturation"] = std::clamp(std::min(p_min_sat, p_max_sat), 0.0f, 1.0f);
    d["max_saturation"] = std::clamp(std::max(p_min_sat, p_max_sat), 0.0f, 1.0f);
    d["min_value"] = std::max(0.0f, std::min(p_min_val, p_max_val));
    d["max_value"] = std::max(0.0f, std::max(p_min_val, p_max_val));
    d["hue_shift_limit"] = std::clamp(p_hue_shift_limit, 0.0f, 0.5f);
    d["contrast_scale"] = std::max(0.0f, p_contrast_scale);
    d["bypass_clamp"] = p_bypass_clamp;
    return d;
}

ideam::core::primitives::LinearColorPOD _to_pod(const godot::Color &p_c) noexcept {
    return {p_c.r, p_c.g, p_c.b, p_c.a};
}

godot::Color _from_pod(const ideam::core::primitives::LinearColorPOD &p_c) noexcept {
    return godot::Color(p_c.r, p_c.g, p_c.b, p_c.a);
}

} // namespace

PaletteBudgetResource::PaletteBudgetResource() {
    swatch_distribution_.instantiate();
    swatch_distribution_->set_distribution_name("Palette Swatch Weights");

    // Default "Squint Test" envelopes: tighter backdrop, wider focal, hero bypass enabled.
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)] =
            _make_clamp_dict(0.0f, 0.45f, 0.20f, 0.72f, 0.04f, 0.90f, false);
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_SECONDARY)] =
            _make_clamp_dict(0.0f, 0.65f, 0.15f, 0.85f, 0.06f, 1.00f, false);
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_FOCAL)] =
            _make_clamp_dict(0.05f, 0.90f, 0.12f, 0.95f, 0.08f, 1.08f, false);
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_HERO_OUTLIER)] =
            _make_clamp_dict(0.0f, 1.0f, 0.0f, 1.0f, 0.5f, 1.00f, true);
}

void PaletteBudgetResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_palette_name", "name"), &PaletteBudgetResource::set_palette_name);
    ClassDB::bind_method(D_METHOD("get_palette_name"), &PaletteBudgetResource::get_palette_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "palette_name"), "set_palette_name", "get_palette_name");

    ClassDB::bind_method(D_METHOD("set_swatch_distribution", "distribution"), &PaletteBudgetResource::set_swatch_distribution);
    ClassDB::bind_method(D_METHOD("get_swatch_distribution"), &PaletteBudgetResource::get_swatch_distribution);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "swatch_distribution", godot::PROPERTY_HINT_RESOURCE_TYPE, "BudgetDistributionResource"),
            "set_swatch_distribution",
            "get_swatch_distribution");

    ClassDB::bind_method(D_METHOD("set_swatches", "swatches"), &PaletteBudgetResource::set_swatches);
    ClassDB::bind_method(D_METHOD("get_swatches"), &PaletteBudgetResource::get_swatches);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "swatches"), "set_swatches", "get_swatches");

    ClassDB::bind_method(D_METHOD("set_tier_clamps", "clamps"), &PaletteBudgetResource::set_tier_clamps);
    ClassDB::bind_method(D_METHOD("get_tier_clamps"), &PaletteBudgetResource::get_tier_clamps);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "tier_clamps"), "set_tier_clamps", "get_tier_clamps");

    ClassDB::bind_method(
            D_METHOD("add_swatch", "role", "color", "weight", "focus_tier", "is_accent", "hue_jitter", "val_jitter"),
            &PaletteBudgetResource::add_swatch,
            DEFVAL(1.0f),
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false),
            DEFVAL(0.02f),
            DEFVAL(0.05f));
    ClassDB::bind_method(D_METHOD("remove_swatch", "role"), &PaletteBudgetResource::remove_swatch);
    ClassDB::bind_method(D_METHOD("clear_swatches"), &PaletteBudgetResource::clear_swatches);
    ClassDB::bind_method(D_METHOD("get_swatch_count"), &PaletteBudgetResource::get_swatch_count);
    ClassDB::bind_method(D_METHOD("get_swatch_colors"), &PaletteBudgetResource::get_swatch_colors);

    ClassDB::bind_method(
            D_METHOD("set_tier_clamp", "focus_tier", "min_sat", "max_sat", "min_val", "max_val", "bypass_clamp", "contrast_scale", "hue_shift_limit"),
            &PaletteBudgetResource::set_tier_clamp,
            DEFVAL(false),
            DEFVAL(1.0f),
            DEFVAL(0.08f));
    ClassDB::bind_method(D_METHOD("get_tier_clamp", "focus_tier"), &PaletteBudgetResource::get_tier_clamp);

    ClassDB::bind_method(
            D_METHOD("clamp_color", "color", "focus_tier", "force_bypass"),
            &PaletteBudgetResource::clamp_color,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("clamp_colors", "colors", "focus_tier", "force_bypass"),
            &PaletteBudgetResource::clamp_colors,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false));

    ClassDB::bind_method(
            D_METHOD("sample_color", "seed", "focus_tier", "force_bypass"),
            &PaletteBudgetResource::sample_color,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("sample_color_batch", "count", "seed", "focus_tier", "stratified", "force_bypass"),
            &PaletteBudgetResource::sample_color_batch,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(true),
            DEFVAL(false));
}

void PaletteBudgetResource::set_palette_name(const godot::String &p_name) {
    palette_name_ = p_name;
    emit_changed();
}

void PaletteBudgetResource::set_swatch_distribution(const godot::Ref<BudgetDistributionResource> &p_dist) {
    swatch_distribution_ = p_dist;
    emit_changed();
}

void PaletteBudgetResource::set_swatches(const godot::Array &p_swatches) {
    swatches_ = p_swatches;
    emit_changed();
}

void PaletteBudgetResource::set_tier_clamps(const godot::Dictionary &p_clamps) {
    tier_clamps_ = p_clamps;
    emit_changed();
}

void PaletteBudgetResource::add_swatch(
        const godot::StringName &p_role,
        const godot::Color &p_color,
        float p_weight,
        int p_focus_tier,
        bool p_is_accent,
        float p_hue_jitter,
        float p_val_jitter) {
    const int clamped_tier = std::clamp(p_focus_tier, 0, 3);
    godot::Dictionary entry;
    entry["role"] = p_role;
    entry["color"] = p_color;
    entry["focus_tier"] = clamped_tier;
    entry["is_accent"] = p_is_accent;
    entry["hue_jitter"] = std::max(0.0f, p_hue_jitter);
    entry["val_jitter"] = std::max(0.0f, p_val_jitter);

    bool updated = false;
    for (int i = 0; i < swatches_.size(); ++i) {
        if (swatches_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = swatches_[i];
        if (godot::StringName(existing.get("role", godot::StringName())) == p_role) {
            swatches_[i] = entry;
            updated = true;
            break;
        }
    }
    if (!updated) {
        swatches_.push_back(entry);
    }

    if (swatch_distribution_.is_null()) {
        swatch_distribution_.instantiate();
    }
    godot::PackedStringArray tags;
    if (p_is_accent) {
        tags.push_back("accent");
    }
    swatch_distribution_->add_category(p_role, std::max(0.0f, p_weight), clamped_tier, tags);
    emit_changed();
}

bool PaletteBudgetResource::remove_swatch(const godot::StringName &p_role) {
    for (int i = 0; i < swatches_.size(); ++i) {
        if (swatches_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = swatches_[i];
        if (godot::StringName(existing.get("role", godot::StringName())) == p_role) {
            swatches_.remove_at(i);
            if (swatch_distribution_.is_valid()) {
                swatch_distribution_->remove_category(p_role);
            }
            emit_changed();
            return true;
        }
    }
    return false;
}

void PaletteBudgetResource::clear_swatches() {
    swatches_.clear();
    if (swatch_distribution_.is_valid()) {
        swatch_distribution_->clear_categories();
    }
    emit_changed();
}

int PaletteBudgetResource::get_swatch_count() const {
    return static_cast<int>(swatches_.size());
}

godot::PackedColorArray PaletteBudgetResource::get_swatch_colors() const {
    godot::PackedColorArray out;
    out.resize(swatches_.size());
    for (int i = 0; i < swatches_.size(); ++i) {
        if (swatches_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = swatches_[i];
            out.set(i, godot::Color(d.get("color", godot::Color(0.5f, 0.5f, 0.5f, 1.0f))));
        }
    }
    return out;
}

void PaletteBudgetResource::set_tier_clamp(
        int p_focus_tier,
        float p_min_sat,
        float p_max_sat,
        float p_min_val,
        float p_max_val,
        bool p_bypass_clamp,
        float p_contrast_scale,
        float p_hue_shift_limit) {
    const int tier = std::clamp(p_focus_tier, 0, 3);
    tier_clamps_[tier] = _make_clamp_dict(
            p_min_sat, p_max_sat, p_min_val, p_max_val, p_hue_shift_limit, p_contrast_scale, p_bypass_clamp);
    emit_changed();
}

godot::Dictionary PaletteBudgetResource::get_tier_clamp(int p_focus_tier) const {
    const int tier = std::clamp(p_focus_tier, 0, 3);
    if (tier_clamps_.has(tier)) {
        const godot::Dictionary d = tier_clamps_[tier];
        return d.duplicate(true);
    }
    return _make_clamp_dict(0.0f, 1.0f, 0.0f, 1.0f, 0.08f, 1.0f, tier == BudgetDistributionResource::FOCUS_HERO_OUTLIER);
}

ideam::core::primitives::PaletteTierClampPOD PaletteBudgetResource::get_tier_clamp_pod(uint8_t p_tier) const {
    using namespace ideam::core::primitives;
    PaletteTierClampPOD pod;
    const int clamped_tier = std::clamp<int>(p_tier, 0, 3);
    pod.focus_tier = static_cast<uint8_t>(clamped_tier);

    if (tier_clamps_.has(clamped_tier)) {
        const godot::Dictionary d = tier_clamps_[clamped_tier];
        pod.min_saturation = static_cast<float>(static_cast<double>(d.get("min_saturation", 0.0)));
        pod.max_saturation = static_cast<float>(static_cast<double>(d.get("max_saturation", 1.0)));
        pod.min_value = static_cast<float>(static_cast<double>(d.get("min_value", 0.0)));
        pod.max_value = static_cast<float>(static_cast<double>(d.get("max_value", 1.0)));
        pod.hue_shift_limit = static_cast<float>(static_cast<double>(d.get("hue_shift_limit", 0.08)));
        pod.contrast_scale = static_cast<float>(static_cast<double>(d.get("contrast_scale", 1.0)));
        pod.bypass_clamp = static_cast<bool>(d.get("bypass_clamp", false)) ? 1u : 0u;
    } else if (clamped_tier == BudgetDistributionResource::FOCUS_HERO_OUTLIER) {
        pod.bypass_clamp = 1u;
    }
    return pod;
}

std::vector<ideam::core::primitives::PaletteSwatchPOD> PaletteBudgetResource::compile_swatch_pods() const {
    using namespace ideam::core::primitives;
    std::vector<PaletteSwatchPOD> pods;
    pods.reserve(static_cast<size_t>(swatches_.size()));
    for (int i = 0; i < swatches_.size(); ++i) {
        PaletteSwatchPOD pod;
        if (swatches_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = swatches_[i];
            const godot::StringName role = d.get("role", godot::StringName());
            pod.role_hash = ideam::core::hash_fnv1a_32(_role_to_std(role));
            pod.color = _to_pod(godot::Color(d.get("color", godot::Color(0.5f, 0.5f, 0.5f, 1.0f))));
            pod.focus_tier = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(d.get("focus_tier", 0)), 0, 3));
            pod.is_accent = static_cast<bool>(d.get("is_accent", false)) ? 1u : 0u;
            pod.hue_jitter = static_cast<float>(static_cast<double>(d.get("hue_jitter", 0.02)));
            pod.val_jitter = static_cast<float>(static_cast<double>(d.get("val_jitter", 0.05)));
        }
        pods.push_back(pod);
    }
    return pods;
}

godot::Color PaletteBudgetResource::clamp_color(
        const godot::Color &p_color,
        int p_focus_tier,
        bool p_force_bypass) const {
    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    return _from_pod(ideam::core::primitives::clamp_color(_to_pod(p_color), clamp_pod, p_force_bypass));
}

godot::PackedColorArray PaletteBudgetResource::clamp_colors(
        const godot::PackedColorArray &p_colors,
        int p_focus_tier,
        bool p_force_bypass) const {
    const int64_t count = p_colors.size();
    godot::PackedColorArray out;
    out.resize(count);
    if (count == 0) {
        return out;
    }

    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    std::vector<ideam::core::primitives::LinearColorPOD> buf(static_cast<size_t>(count));
    for (int64_t i = 0; i < count; ++i) {
        buf[static_cast<size_t>(i)] = _to_pod(p_colors[i]);
    }
    ideam::core::primitives::clamp_color_batch(buf, clamp_pod, p_force_bypass);
    for (int64_t i = 0; i < count; ++i) {
        out.set(i, _from_pod(buf[static_cast<size_t>(i)]));
    }
    return out;
}

godot::Color PaletteBudgetResource::sample_color(
        int64_t p_seed,
        int p_focus_tier,
        bool p_force_bypass) const {
    const auto swatch_pods = compile_swatch_pods();
    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    if (swatch_pods.empty()) {
        return godot::Color(0.5f, 0.5f, 0.5f, 1.0f);
    }

    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    int32_t idx = -1;
    if (swatch_distribution_.is_valid() && swatch_distribution_->get_category_count() == static_cast<int>(swatch_pods.size())) {
        const auto dist_pods = swatch_distribution_->compile_pods();
        idx = ideam::core::primitives::sample_weighted_index(dist_pods, rng);
    }
    if (idx < 0 || static_cast<size_t>(idx) >= swatch_pods.size()) {
        idx = static_cast<int32_t>(rng.next_range_u32(static_cast<uint32_t>(swatch_pods.size())));
    }

    return _from_pod(ideam::core::primitives::sample_swatch_color(swatch_pods[static_cast<size_t>(idx)], clamp_pod, rng, p_force_bypass));
}

godot::PackedColorArray PaletteBudgetResource::sample_color_batch(
        int p_count,
        int64_t p_seed,
        int p_focus_tier,
        bool p_stratified,
        bool p_force_bypass) const {
    godot::PackedColorArray out;
    if (p_count <= 0) {
        return out;
    }

    const auto swatch_pods = compile_swatch_pods();
    if (swatch_pods.empty()) {
        return out;
    }

    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    out.resize(p_count);

    std::vector<int32_t> indices(static_cast<size_t>(p_count), 0);
    if (p_stratified && swatch_distribution_.is_valid() &&
        swatch_distribution_->get_category_count() == static_cast<int>(swatch_pods.size())) {
        const auto dist_pods = swatch_distribution_->compile_pods();
        std::vector<uint32_t> scratch(dist_pods.size(), 0u);
        ideam::core::primitives::fill_stratified_batch(dist_pods, scratch, indices, static_cast<uint64_t>(p_seed), true);
    } else if (swatch_distribution_.is_valid() &&
               swatch_distribution_->get_category_count() == static_cast<int>(swatch_pods.size())) {
        const auto dist_pods = swatch_distribution_->compile_pods();
        for (int i = 0; i < p_count; ++i) {
            const int32_t picked = ideam::core::primitives::sample_weighted_index(dist_pods, rng);
            indices[static_cast<size_t>(i)] = (picked >= 0) ? picked : 0;
        }
    } else {
        for (int i = 0; i < p_count; ++i) {
            indices[static_cast<size_t>(i)] = static_cast<int32_t>(rng.next_range_u32(static_cast<uint32_t>(swatch_pods.size())));
        }
    }

    for (int i = 0; i < p_count; ++i) {
        const int32_t idx = std::clamp<int32_t>(indices[static_cast<size_t>(i)], 0, static_cast<int32_t>(swatch_pods.size()) - 1);
        out.set(i, _from_pod(ideam::core::primitives::sample_swatch_color(swatch_pods[static_cast<size_t>(idx)], clamp_pod, rng, p_force_bypass)));
    }
    return out;
}

} // namespace ideam::godot_ext

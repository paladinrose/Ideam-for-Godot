#include "godot/primitives/budget_distribution_resource.h"

#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <limits>
#include <string>

namespace ideam::godot_ext {

namespace {

std::string _string_name_to_std(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

godot::Dictionary _make_category_dict(
        const godot::StringName &p_name,
        float p_weight,
        int p_focus_tier,
        const godot::PackedStringArray &p_tags,
        int p_min_quota,
        int p_max_quota,
        bool p_enabled = true) {
    godot::Dictionary d;
    d["name"] = p_name;
    d["weight"] = std::max(0.0f, p_weight);
    d["focus_tier"] = std::clamp(p_focus_tier, 0, 3);
    d["tags"] = p_tags;
    d["min_quota"] = std::max(0, p_min_quota);
    d["max_quota"] = (p_max_quota < 0) ? -1 : std::max(0, p_max_quota);
    d["enabled"] = p_enabled;
    return d;
}

} // namespace

void BudgetDistributionResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(FOCUS_BACKGROUND);
    BIND_ENUM_CONSTANT(FOCUS_SECONDARY);
    BIND_ENUM_CONSTANT(FOCUS_FOCAL);
    BIND_ENUM_CONSTANT(FOCUS_HERO_OUTLIER);

    ClassDB::bind_method(D_METHOD("set_distribution_name", "name"), &BudgetDistributionResource::set_distribution_name);
    ClassDB::bind_method(D_METHOD("get_distribution_name"), &BudgetDistributionResource::get_distribution_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "distribution_name"), "set_distribution_name", "get_distribution_name");

    ClassDB::bind_method(D_METHOD("set_categories", "categories"), &BudgetDistributionResource::set_categories);
    ClassDB::bind_method(D_METHOD("get_categories"), &BudgetDistributionResource::get_categories);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "categories"), "set_categories", "get_categories");

    ClassDB::bind_method(
            D_METHOD("add_category", "name", "weight", "focus_tier", "tags", "min_quota", "max_quota"),
            &BudgetDistributionResource::add_category,
            DEFVAL(static_cast<int>(FOCUS_BACKGROUND)),
            DEFVAL(godot::PackedStringArray()),
            DEFVAL(0),
            DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("remove_category", "name"), &BudgetDistributionResource::remove_category);
    ClassDB::bind_method(D_METHOD("set_category_weight", "name", "weight"), &BudgetDistributionResource::set_category_weight);
    ClassDB::bind_method(D_METHOD("clear_categories"), &BudgetDistributionResource::clear_categories);

    ClassDB::bind_method(D_METHOD("get_category_count"), &BudgetDistributionResource::get_category_count);
    ClassDB::bind_method(D_METHOD("get_category_names"), &BudgetDistributionResource::get_category_names);
    ClassDB::bind_method(D_METHOD("get_normalized_weights"), &BudgetDistributionResource::get_normalized_weights);
    ClassDB::bind_method(D_METHOD("get_normalized_percentages"), &BudgetDistributionResource::get_normalized_percentages);
    ClassDB::bind_method(D_METHOD("get_category_tags", "name"), &BudgetDistributionResource::get_category_tags);
    ClassDB::bind_method(D_METHOD("get_category_focus_tier", "name"), &BudgetDistributionResource::get_category_focus_tier);

    ClassDB::bind_method(D_METHOD("sample_index", "seed"), &BudgetDistributionResource::sample_index);
    ClassDB::bind_method(D_METHOD("sample_category", "seed"), &BudgetDistributionResource::sample_category);

    ClassDB::bind_method(
            D_METHOD("compute_stratified_quotas", "total_count", "seed"),
            &BudgetDistributionResource::compute_stratified_quotas,
            DEFVAL(int64_t(0)));
    ClassDB::bind_method(
            D_METHOD("generate_stratified_batch", "total_count", "seed", "shuffle"),
            &BudgetDistributionResource::generate_stratified_batch,
            DEFVAL(int64_t(0)),
            DEFVAL(true));
    ClassDB::bind_method(
            D_METHOD("generate_stratified_names", "total_count", "seed", "shuffle"),
            &BudgetDistributionResource::generate_stratified_names,
            DEFVAL(int64_t(0)),
            DEFVAL(true));

    ClassDB::bind_static_method(
            "BudgetDistributionResource",
            D_METHOD("create_70_20_10_preset"),
            &BudgetDistributionResource::create_70_20_10_preset);
}

void BudgetDistributionResource::set_distribution_name(const godot::String &p_name) {
    distribution_name_ = p_name;
    emit_changed();
}

void BudgetDistributionResource::set_categories(const godot::Array &p_categories) {
    categories_ = p_categories;
    emit_changed();
}

void BudgetDistributionResource::add_category(
        const godot::StringName &p_name,
        float p_weight,
        int p_focus_tier,
        const godot::PackedStringArray &p_tags,
        int p_min_quota,
        int p_max_quota) {
    const godot::Dictionary entry = _make_category_dict(p_name, p_weight, p_focus_tier, p_tags, p_min_quota, p_max_quota, true);
    for (int i = 0; i < categories_.size(); ++i) {
        const godot::Variant item = categories_[i];
        if (item.get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = item;
        if (godot::StringName(existing.get("name", godot::StringName())) == p_name) {
            categories_[i] = entry;
            emit_changed();
            return;
        }
    }
    categories_.push_back(entry);
    emit_changed();
}

bool BudgetDistributionResource::remove_category(const godot::StringName &p_name) {
    for (int i = 0; i < categories_.size(); ++i) {
        const godot::Variant item = categories_[i];
        if (item.get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = item;
        if (godot::StringName(existing.get("name", godot::StringName())) == p_name) {
            categories_.remove_at(i);
            emit_changed();
            return true;
        }
    }
    return false;
}

bool BudgetDistributionResource::set_category_weight(const godot::StringName &p_name, float p_weight) {
    for (int i = 0; i < categories_.size(); ++i) {
        const godot::Variant item = categories_[i];
        if (item.get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        godot::Dictionary existing = item;
        if (godot::StringName(existing.get("name", godot::StringName())) == p_name) {
            existing["weight"] = std::max(0.0f, p_weight);
            categories_[i] = existing;
            emit_changed();
            return true;
        }
    }
    return false;
}

void BudgetDistributionResource::clear_categories() {
    categories_.clear();
    emit_changed();
}

int BudgetDistributionResource::get_category_count() const {
    return static_cast<int>(categories_.size());
}

godot::PackedStringArray BudgetDistributionResource::get_category_names() const {
    godot::PackedStringArray out;
    out.resize(categories_.size());
    for (int i = 0; i < categories_.size(); ++i) {
        if (categories_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = categories_[i];
            out.set(i, godot::String(d.get("name", "")));
        }
    }
    return out;
}

std::vector<ideam::core::primitives::BudgetCategoryPOD> BudgetDistributionResource::compile_pods() const {
    using namespace ideam::core::primitives;
    std::vector<BudgetCategoryPOD> pods;
    pods.reserve(static_cast<size_t>(categories_.size()));

    for (int i = 0; i < categories_.size(); ++i) {
        BudgetCategoryPOD pod;
        if (categories_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = categories_[i];
            const godot::StringName name = d.get("name", godot::StringName());
            const std::string name_std = _string_name_to_std(name);
            pod.category_hash = ideam::core::hash_fnv1a_32(name_std);
            pod.raw_weight = static_cast<float>(static_cast<double>(d.get("weight", 0.0)));
            pod.focus_tier = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(d.get("focus_tier", 0)), 0, 3));
            const int64_t min_q = static_cast<int64_t>(d.get("min_quota", 0));
            const int64_t max_q = static_cast<int64_t>(d.get("max_quota", -1));
            pod.min_quota = static_cast<uint16_t>(std::clamp<int64_t>(min_q, 0, 0xFFFF));
            pod.max_quota = (max_q < 0) ? 0xFFFFu : static_cast<uint16_t>(std::clamp<int64_t>(max_q, 0, 0xFFFF));
            const bool enabled = static_cast<bool>(d.get("enabled", true));
            pod.flags = enabled ? kBudgetCategoryFlagActive : 0u;
        } else {
            pod.flags = 0u;
        }
        pods.push_back(pod);
    }

    normalize_budget_categories(pods);
    return pods;
}

godot::PackedFloat32Array BudgetDistributionResource::get_normalized_weights() const {
    const auto pods = compile_pods();
    godot::PackedFloat32Array out;
    out.resize(static_cast<int64_t>(pods.size()));
    for (size_t i = 0; i < pods.size(); ++i) {
        out.set(static_cast<int64_t>(i), pods[i].normalized_pct);
    }
    return out;
}

godot::PackedFloat32Array BudgetDistributionResource::get_normalized_percentages() const {
    const auto pods = compile_pods();
    godot::PackedFloat32Array out;
    out.resize(static_cast<int64_t>(pods.size()));
    for (size_t i = 0; i < pods.size(); ++i) {
        out.set(static_cast<int64_t>(i), pods[i].normalized_pct * 100.0f);
    }
    return out;
}

godot::PackedStringArray BudgetDistributionResource::get_category_tags(const godot::StringName &p_name) const {
    for (int i = 0; i < categories_.size(); ++i) {
        if (categories_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = categories_[i];
        if (godot::StringName(d.get("name", godot::StringName())) == p_name) {
            return godot::PackedStringArray(d.get("tags", godot::PackedStringArray()));
        }
    }
    return godot::PackedStringArray();
}

int BudgetDistributionResource::get_category_focus_tier(const godot::StringName &p_name) const {
    for (int i = 0; i < categories_.size(); ++i) {
        if (categories_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = categories_[i];
        if (godot::StringName(d.get("name", godot::StringName())) == p_name) {
            return static_cast<int>(std::clamp<int64_t>(static_cast<int64_t>(d.get("focus_tier", 0)), 0, 3));
        }
    }
    return FOCUS_BACKGROUND;
}

int BudgetDistributionResource::sample_index(int64_t p_seed) const {
    const auto pods = compile_pods();
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    return static_cast<int>(ideam::core::primitives::sample_weighted_index(pods, rng));
}

godot::StringName BudgetDistributionResource::sample_category(int64_t p_seed) const {
    const int idx = sample_index(p_seed);
    if (idx < 0 || idx >= categories_.size() || categories_[idx].get_type() != godot::Variant::DICTIONARY) {
        return godot::StringName();
    }
    const godot::Dictionary d = categories_[idx];
    return godot::StringName(d.get("name", godot::StringName()));
}

godot::PackedInt32Array BudgetDistributionResource::compute_stratified_quotas(int p_total_count, int64_t p_seed) const {
    const auto pods = compile_pods();
    godot::PackedInt32Array out;
    out.resize(static_cast<int64_t>(pods.size()));
    if (pods.empty() || p_total_count <= 0) {
        for (int64_t i = 0; i < out.size(); ++i) {
            out.set(i, 0);
        }
        return out;
    }

    std::vector<uint32_t> counts(pods.size(), 0u);
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    ideam::core::primitives::compute_stratified_quotas(pods, static_cast<uint32_t>(p_total_count), counts, &rng);
    for (size_t i = 0; i < counts.size(); ++i) {
        out.set(static_cast<int64_t>(i), static_cast<int32_t>(counts[i]));
    }
    return out;
}

godot::PackedInt32Array BudgetDistributionResource::generate_stratified_batch(
        int p_total_count,
        int64_t p_seed,
        bool p_shuffle) const {
    const auto pods = compile_pods();
    godot::PackedInt32Array out;
    if (pods.empty() || p_total_count <= 0) {
        return out;
    }

    std::vector<uint32_t> scratch(pods.size(), 0u);
    std::vector<int32_t> indices(static_cast<size_t>(p_total_count), -1);
    const uint32_t written = ideam::core::primitives::fill_stratified_batch(
            pods, scratch, indices, static_cast<uint64_t>(p_seed), p_shuffle);

    out.resize(static_cast<int64_t>(written));
    for (uint32_t i = 0; i < written; ++i) {
        out.set(static_cast<int64_t>(i), indices[i]);
    }
    return out;
}

godot::PackedStringArray BudgetDistributionResource::generate_stratified_names(
        int p_total_count,
        int64_t p_seed,
        bool p_shuffle) const {
    const godot::PackedInt32Array batch = generate_stratified_batch(p_total_count, p_seed, p_shuffle);
    const godot::PackedStringArray names = get_category_names();
    godot::PackedStringArray out;
    out.resize(batch.size());
    for (int64_t i = 0; i < batch.size(); ++i) {
        const int32_t idx = batch[i];
        out.set(i, (idx >= 0 && idx < names.size()) ? names[idx] : godot::String());
    }
    return out;
}

godot::Ref<BudgetDistributionResource> BudgetDistributionResource::create_70_20_10_preset() {
    godot::Ref<BudgetDistributionResource> res;
    res.instantiate();
    res->distribution_name_ = "70 / 20 / 10 Cohesion Split";

    godot::PackedStringArray baseline_tags;
    baseline_tags.push_back("baseline");
    baseline_tags.push_back("uniform");
    res->categories_.push_back(_make_category_dict("Baseline", 70.0f, FOCUS_BACKGROUND, baseline_tags, 0, -1, true));

    godot::PackedStringArray variance_tags;
    variance_tags.push_back("variance");
    variance_tags.push_back("local");
    res->categories_.push_back(_make_category_dict("Variance", 20.0f, FOCUS_SECONDARY, variance_tags, 0, -1, true));

    godot::PackedStringArray outlier_tags;
    outlier_tags.push_back("outlier");
    outlier_tags.push_back("focal");
    res->categories_.push_back(_make_category_dict("Outlier", 10.0f, FOCUS_HERO_OUTLIER, outlier_tags, 0, -1, true));

    return res;
}

} // namespace ideam::godot_ext

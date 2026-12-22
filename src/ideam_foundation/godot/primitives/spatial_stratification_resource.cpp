#include "godot/primitives/spatial_stratification_resource.h"

#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>

#include <algorithm>
#include <string>

namespace ideam::godot_ext {

namespace {

std::string _role_key(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

} // namespace

SpatialStratificationResource::SpatialStratificationResource() {
    detail_distribution_.instantiate();
    detail_distribution_->set_distribution_name("Stratification Detail Shares");
}

void SpatialStratificationResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(AXIS_X);
    BIND_ENUM_CONSTANT(AXIS_Y);
    BIND_ENUM_CONSTANT(AXIS_Z);
    BIND_ENUM_CONSTANT(AXIS_RADIAL);
    BIND_ENUM_CONSTANT(AXIS_PATH_T);

    ClassDB::bind_method(D_METHOD("set_stratification_name", "name"), &SpatialStratificationResource::set_stratification_name);
    ClassDB::bind_method(D_METHOD("get_stratification_name"), &SpatialStratificationResource::get_stratification_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "stratification_name"), "set_stratification_name", "get_stratification_name");

    ClassDB::bind_method(D_METHOD("set_axis", "axis"), &SpatialStratificationResource::set_axis);
    ClassDB::bind_method(D_METHOD("get_axis"), &SpatialStratificationResource::get_axis);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "axis", godot::PROPERTY_HINT_ENUM, "X:0,Y:1,Z:2,Radial:3,PathT:4"),
            "set_axis",
            "get_axis");

    ClassDB::bind_method(D_METHOD("set_origin", "origin"), &SpatialStratificationResource::set_origin);
    ClassDB::bind_method(D_METHOD("get_origin"), &SpatialStratificationResource::get_origin);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "origin"), "set_origin", "get_origin");

    ClassDB::bind_method(D_METHOD("set_detail_distribution", "distribution"), &SpatialStratificationResource::set_detail_distribution);
    ClassDB::bind_method(D_METHOD("get_detail_distribution"), &SpatialStratificationResource::get_detail_distribution);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "detail_distribution", godot::PROPERTY_HINT_RESOURCE_TYPE, "BudgetDistributionResource"),
            "set_detail_distribution",
            "get_detail_distribution");

    ClassDB::bind_method(D_METHOD("set_bands", "bands"), &SpatialStratificationResource::set_bands);
    ClassDB::bind_method(D_METHOD("get_bands"), &SpatialStratificationResource::get_bands);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "bands"), "set_bands", "get_bands");

    ClassDB::bind_method(
            D_METHOD("add_band", "role", "range_min", "range_max", "scale_start", "scale_end", "focus_tier", "tags", "detail_weight"),
            &SpatialStratificationResource::add_band,
            DEFVAL(1.0f),
            DEFVAL(1.0f),
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(godot::PackedStringArray()),
            DEFVAL(1.0f));
    ClassDB::bind_method(D_METHOD("remove_band", "role"), &SpatialStratificationResource::remove_band);
    ClassDB::bind_method(D_METHOD("clear_bands"), &SpatialStratificationResource::clear_bands);
    ClassDB::bind_method(D_METHOD("get_band_count"), &SpatialStratificationResource::get_band_count);

    ClassDB::bind_method(D_METHOD("evaluate_band_index", "position", "path_t"), &SpatialStratificationResource::evaluate_band_index, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("evaluate_band_role", "position", "path_t"), &SpatialStratificationResource::evaluate_band_role, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("evaluate_band_tags", "position", "path_t"), &SpatialStratificationResource::evaluate_band_tags, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("evaluate_scale_factor", "position", "path_t"), &SpatialStratificationResource::evaluate_scale_factor, DEFVAL(0.0f));
}

void SpatialStratificationResource::set_stratification_name(const godot::String &p_name) { stratification_name_ = p_name; emit_changed(); }
void SpatialStratificationResource::set_axis(int p_axis) { axis_ = std::clamp(p_axis, 0, 4); emit_changed(); }
void SpatialStratificationResource::set_origin(const godot::Vector3 &p_origin) { origin_ = p_origin; emit_changed(); }
void SpatialStratificationResource::set_detail_distribution(const godot::Ref<BudgetDistributionResource> &p_dist) { detail_distribution_ = p_dist; emit_changed(); }
void SpatialStratificationResource::set_bands(const godot::Array &p_bands) { bands_ = p_bands; emit_changed(); }

void SpatialStratificationResource::add_band(
        const godot::StringName &p_role,
        float p_range_min,
        float p_range_max,
        float p_scale_start,
        float p_scale_end,
        int p_focus_tier,
        const godot::PackedStringArray &p_tags,
        float p_detail_weight) {
    const int clamped_tier = std::clamp(p_focus_tier, 0, 3);
    godot::Dictionary entry;
    entry["role"] = p_role;
    entry["range_min"] = std::min(p_range_min, p_range_max);
    entry["range_max"] = std::max(p_range_min, p_range_max);
    entry["scale_start"] = std::max(0.01f, p_scale_start);
    entry["scale_end"] = std::max(0.01f, p_scale_end);
    entry["focus_tier"] = clamped_tier;
    entry["tags"] = p_tags;
    entry["enabled"] = true;

    bool updated = false;
    for (int i = 0; i < bands_.size(); ++i) {
        if (bands_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = bands_[i];
        if (godot::StringName(existing.get("role", godot::StringName())) == p_role) {
            bands_[i] = entry;
            updated = true;
            break;
        }
    }
    if (!updated) {
        bands_.push_back(entry);
    }

    if (detail_distribution_.is_null()) {
        detail_distribution_.instantiate();
    }
    detail_distribution_->add_category(p_role, std::max(0.0f, p_detail_weight), clamped_tier, p_tags);
    emit_changed();
}

bool SpatialStratificationResource::remove_band(const godot::StringName &p_role) {
    for (int i = 0; i < bands_.size(); ++i) {
        if (bands_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = bands_[i];
        if (godot::StringName(existing.get("role", godot::StringName())) == p_role) {
            bands_.remove_at(i);
            if (detail_distribution_.is_valid()) {
                detail_distribution_->remove_category(p_role);
            }
            emit_changed();
            return true;
        }
    }
    return false;
}

void SpatialStratificationResource::clear_bands() {
    bands_.clear();
    if (detail_distribution_.is_valid()) {
        detail_distribution_->clear_categories();
    }
    emit_changed();
}

int SpatialStratificationResource::get_band_count() const {
    return static_cast<int>(bands_.size());
}

std::vector<ideam::core::primitives::StratificationBandPOD> SpatialStratificationResource::compile_pods() const {
    using namespace ideam::core::primitives;
    godot::PackedFloat32Array shares;
    if (detail_distribution_.is_valid()) {
        shares = detail_distribution_->get_normalized_weights();
    }

    std::vector<StratificationBandPOD> pods;
    pods.reserve(static_cast<size_t>(bands_.size()));
    for (int i = 0; i < bands_.size(); ++i) {
        StratificationBandPOD pod;
        if (bands_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = bands_[i];
            const godot::StringName role = d.get("role", godot::StringName());
            pod.role_hash = ideam::core::hash_fnv1a_32(_role_key(role));
            pod.range_min = static_cast<float>(static_cast<double>(d.get("range_min", 0.0)));
            pod.range_max = static_cast<float>(static_cast<double>(d.get("range_max", 1.0)));
            pod.scale_start = static_cast<float>(static_cast<double>(d.get("scale_start", 1.0)));
            pod.scale_end = static_cast<float>(static_cast<double>(d.get("scale_end", 1.0)));
            pod.focus_tier = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(d.get("focus_tier", 0)), 0, 3));
            pod.detail_share = (i < shares.size()) ? shares[i] : 0.0f;
            pod.flags = static_cast<bool>(d.get("enabled", true)) ? kStratificationBandFlagActive : 0u;
        } else {
            pod.flags = 0u;
        }
        pods.push_back(pod);
    }
    return pods;
}

int SpatialStratificationResource::evaluate_band_index(const godot::Vector3 &p_position, float p_path_t) const {
    using namespace ideam::core::primitives;
    const auto pods = compile_pods();
    const float pos[3] = {p_position.x, p_position.y, p_position.z};
    const float org[3] = {origin_.x, origin_.y, origin_.z};
    const float coord = extract_stratification_coord(static_cast<ideam::core::primitives::StratificationAxis>(axis_), pos, org, p_path_t);
    return static_cast<int>(find_stratification_band_index(pods, coord));
}

godot::StringName SpatialStratificationResource::evaluate_band_role(const godot::Vector3 &p_position, float p_path_t) const {
    const int idx = evaluate_band_index(p_position, p_path_t);
    if (idx < 0 || idx >= bands_.size() || bands_[idx].get_type() != godot::Variant::DICTIONARY) {
        return godot::StringName();
    }
    const godot::Dictionary d = bands_[idx];
    return godot::StringName(d.get("role", godot::StringName()));
}

godot::PackedStringArray SpatialStratificationResource::evaluate_band_tags(const godot::Vector3 &p_position, float p_path_t) const {
    const int idx = evaluate_band_index(p_position, p_path_t);
    if (idx < 0 || idx >= bands_.size() || bands_[idx].get_type() != godot::Variant::DICTIONARY) {
        return godot::PackedStringArray();
    }
    const godot::Dictionary d = bands_[idx];
    return godot::PackedStringArray(d.get("tags", godot::PackedStringArray()));
}

float SpatialStratificationResource::evaluate_scale_factor(const godot::Vector3 &p_position, float p_path_t) const {
    using namespace ideam::core::primitives;
    const auto pods = compile_pods();
    const float pos[3] = {p_position.x, p_position.y, p_position.z};
    const float org[3] = {origin_.x, origin_.y, origin_.z};
    const float coord = extract_stratification_coord(static_cast<ideam::core::primitives::StratificationAxis>(axis_), pos, org, p_path_t);
    return evaluate_stratification_scale(pods, coord);
}

} // namespace ideam::godot_ext

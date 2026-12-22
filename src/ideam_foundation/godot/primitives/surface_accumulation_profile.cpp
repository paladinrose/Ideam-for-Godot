#include "godot/primitives/surface_accumulation_profile.h"

#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <string>

namespace ideam::godot_ext {

namespace {

std::string _layer_key(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

godot::Dictionary _make_layer_dict(
        const godot::StringName &p_name,
        const godot::Vector3 &p_direction,
        float p_directional_power,
        float p_contact_height_max,
        float p_contact_height_falloff,
        float p_crevice_bias,
        float p_edge_wear_bias,
        float p_intensity,
        float p_min_threshold,
        float p_max_mask,
        int p_blend_mode,
        const godot::Color &p_tint) {
    godot::Dictionary d;
    d["name"] = p_name;
    d["direction"] = (p_direction.length_squared() > 1e-8f) ? p_direction.normalized() : godot::Vector3(0.0f, -1.0f, 0.0f);
    d["directional_power"] = std::max(0.0f, p_directional_power);
    d["contact_height_max"] = std::max(0.0f, p_contact_height_max);
    d["contact_height_falloff"] = std::max(0.05f, p_contact_height_falloff);
    d["crevice_bias"] = std::clamp(p_crevice_bias, 0.0f, 1.0f);
    d["edge_wear_bias"] = std::clamp(p_edge_wear_bias, 0.0f, 1.0f);
    d["intensity"] = std::max(0.0f, p_intensity);
    d["min_threshold"] = std::clamp(p_min_threshold, 0.0f, 1.0f);
    d["max_mask"] = std::clamp(p_max_mask, 0.0f, 1.0f);
    d["blend_mode"] = std::clamp(p_blend_mode, 0, 3);
    d["tint"] = p_tint;
    d["enabled"] = true;
    return d;
}

} // namespace

void SurfaceAccumulationProfile::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(BLEND_OVERLAY);
    BIND_ENUM_CONSTANT(BLEND_MULTIPLY);
    BIND_ENUM_CONSTANT(BLEND_ADD);
    BIND_ENUM_CONSTANT(BLEND_MAX_MASK);

    ClassDB::bind_method(D_METHOD("set_profile_name", "name"), &SurfaceAccumulationProfile::set_profile_name);
    ClassDB::bind_method(D_METHOD("get_profile_name"), &SurfaceAccumulationProfile::get_profile_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "profile_name"), "set_profile_name", "get_profile_name");

    ClassDB::bind_method(D_METHOD("set_layers", "layers"), &SurfaceAccumulationProfile::set_layers);
    ClassDB::bind_method(D_METHOD("get_layers"), &SurfaceAccumulationProfile::get_layers);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "layers"), "set_layers", "get_layers");

    ClassDB::bind_method(
            D_METHOD(
                    "add_layer",
                    "name",
                    "direction",
                    "directional_power",
                    "contact_height_max",
                    "contact_height_falloff",
                    "crevice_bias",
                    "edge_wear_bias",
                    "intensity",
                    "min_threshold",
                    "max_mask",
                    "blend_mode",
                    "tint"),
            &SurfaceAccumulationProfile::add_layer,
            DEFVAL(godot::Vector3(0.0f, -1.0f, 0.0f)),
            DEFVAL(1.0f),
            DEFVAL(0.0f),
            DEFVAL(1.0f),
            DEFVAL(0.0f),
            DEFVAL(0.0f),
            DEFVAL(1.0f),
            DEFVAL(0.0f),
            DEFVAL(1.0f),
            DEFVAL(static_cast<int>(BLEND_MAX_MASK)),
            DEFVAL(godot::Color(0.2f, 0.18f, 0.15f, 1.0f)));

    ClassDB::bind_method(D_METHOD("remove_layer", "name"), &SurfaceAccumulationProfile::remove_layer);
    ClassDB::bind_method(D_METHOD("clear_layers"), &SurfaceAccumulationProfile::clear_layers);
    ClassDB::bind_method(D_METHOD("get_layer_count"), &SurfaceAccumulationProfile::get_layer_count);

    ClassDB::bind_method(
            D_METHOD("evaluate_layer_mask", "layer_index", "normal", "contact_height", "crevice_ao", "edge_curvature"),
            &SurfaceAccumulationProfile::evaluate_layer_mask,
            DEFVAL(0.0f),
            DEFVAL(0.0f));
    ClassDB::bind_method(
            D_METHOD("evaluate_combined_mask", "normal", "contact_height", "crevice_ao", "edge_curvature"),
            &SurfaceAccumulationProfile::evaluate_combined_mask,
            DEFVAL(0.0f),
            DEFVAL(0.0f));

    ClassDB::bind_static_method(
            "SurfaceAccumulationProfile",
            D_METHOD("create_gravity_weathering_preset"),
            &SurfaceAccumulationProfile::create_gravity_weathering_preset);
}

void SurfaceAccumulationProfile::set_profile_name(const godot::String &p_name) { profile_name_ = p_name; emit_changed(); }
void SurfaceAccumulationProfile::set_layers(const godot::Array &p_layers) { layers_ = p_layers; emit_changed(); }

void SurfaceAccumulationProfile::add_layer(
        const godot::StringName &p_name,
        const godot::Vector3 &p_direction,
        float p_directional_power,
        float p_contact_height_max,
        float p_contact_height_falloff,
        float p_crevice_bias,
        float p_edge_wear_bias,
        float p_intensity,
        float p_min_threshold,
        float p_max_mask,
        int p_blend_mode,
        const godot::Color &p_tint) {
    const godot::Dictionary entry = _make_layer_dict(
            p_name, p_direction, p_directional_power, p_contact_height_max, p_contact_height_falloff,
            p_crevice_bias, p_edge_wear_bias, p_intensity, p_min_threshold, p_max_mask, p_blend_mode, p_tint);
    for (int i = 0; i < layers_.size(); ++i) {
        if (layers_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = layers_[i];
        if (godot::StringName(existing.get("name", godot::StringName())) == p_name) {
            layers_[i] = entry;
            emit_changed();
            return;
        }
    }
    layers_.push_back(entry);
    emit_changed();
}

bool SurfaceAccumulationProfile::remove_layer(const godot::StringName &p_name) {
    for (int i = 0; i < layers_.size(); ++i) {
        if (layers_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = layers_[i];
        if (godot::StringName(existing.get("name", godot::StringName())) == p_name) {
            layers_.remove_at(i);
            emit_changed();
            return true;
        }
    }
    return false;
}

void SurfaceAccumulationProfile::clear_layers() {
    layers_.clear();
    emit_changed();
}

int SurfaceAccumulationProfile::get_layer_count() const {
    return static_cast<int>(layers_.size());
}

std::vector<ideam::core::primitives::SurfaceAccumulationLayerPOD> SurfaceAccumulationProfile::compile_pods() const {
    using namespace ideam::core::primitives;
    std::vector<SurfaceAccumulationLayerPOD> pods;
    pods.reserve(static_cast<size_t>(layers_.size()));
    for (int i = 0; i < layers_.size(); ++i) {
        SurfaceAccumulationLayerPOD pod;
        if (layers_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = layers_[i];
            const godot::StringName name = d.get("name", godot::StringName());
            const godot::Vector3 dir = d.get("direction", godot::Vector3(0.0f, -1.0f, 0.0f));
            pod.direction[0] = dir.x;
            pod.direction[1] = dir.y;
            pod.direction[2] = dir.z;
            pod.directional_power = static_cast<float>(static_cast<double>(d.get("directional_power", 1.0)));
            pod.contact_height_max = static_cast<float>(static_cast<double>(d.get("contact_height_max", 0.0)));
            pod.contact_height_falloff = static_cast<float>(static_cast<double>(d.get("contact_height_falloff", 1.0)));
            pod.crevice_bias = static_cast<float>(static_cast<double>(d.get("crevice_bias", 0.0)));
            pod.edge_wear_bias = static_cast<float>(static_cast<double>(d.get("edge_wear_bias", 0.0)));
            pod.intensity = static_cast<float>(static_cast<double>(d.get("intensity", 1.0)));
            pod.min_threshold = static_cast<float>(static_cast<double>(d.get("min_threshold", 0.0)));
            pod.max_mask = static_cast<float>(static_cast<double>(d.get("max_mask", 1.0)));
            pod.layer_hash = ideam::core::hash_fnv1a_32(_layer_key(name));
            pod.blend_mode = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(d.get("blend_mode", BLEND_MAX_MASK)), 0, 3));
            pod.flags = static_cast<bool>(d.get("enabled", true)) ? kAccumulationFlagActive : 0u;
        } else {
            pod.flags = 0u;
        }
        pods.push_back(pod);
    }
    return pods;
}

float SurfaceAccumulationProfile::evaluate_layer_mask(
        int p_layer_index,
        const godot::Vector3 &p_normal,
        float p_contact_height,
        float p_crevice_ao,
        float p_edge_curvature) const {
    const auto pods = compile_pods();
    if (p_layer_index < 0 || static_cast<size_t>(p_layer_index) >= pods.size()) {
        return 0.0f;
    }
    const float n[3] = {p_normal.x, p_normal.y, p_normal.z};
    return ideam::core::primitives::evaluate_accumulation_mask(
            pods[static_cast<size_t>(p_layer_index)], n, p_contact_height, p_crevice_ao, p_edge_curvature);
}

float SurfaceAccumulationProfile::evaluate_combined_mask(
        const godot::Vector3 &p_normal,
        float p_contact_height,
        float p_crevice_ao,
        float p_edge_curvature) const {
    const auto pods = compile_pods();
    const float n[3] = {p_normal.x, p_normal.y, p_normal.z};
    return ideam::core::primitives::combine_accumulation_layers(
            pods, n, p_contact_height, p_crevice_ao, p_edge_curvature);
}

godot::Ref<SurfaceAccumulationProfile> SurfaceAccumulationProfile::create_gravity_weathering_preset() {
    godot::Ref<SurfaceAccumulationProfile> res;
    res.instantiate();
    res->profile_name_ = "Gravity Weathering";
    res->layers_.push_back(_make_layer_dict(
            "TopDownRain",
            godot::Vector3(0.0f, 1.0f, 0.0f),
            1.5f, 0.0f, 1.0f, 0.35f, 0.0f, 0.85f, 0.05f, 1.0f, BLEND_MAX_MASK,
            godot::Color(0.18f, 0.20f, 0.16f, 1.0f)));
    res->layers_.push_back(_make_layer_dict(
            "BottomUpGrime",
            godot::Vector3(0.0f, -1.0f, 0.0f),
            0.0f, 0.8f, 1.5f, 0.25f, 0.0f, 0.90f, 0.0f, 1.0f, BLEND_MAX_MASK,
            godot::Color(0.22f, 0.17f, 0.12f, 1.0f)));
    return res;
}

} // namespace ideam::godot_ext

#include "godot/primitives/perturbation_profile_resource.h"

#include <godot_cpp/variant/basis.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

namespace {
constexpr float kDegToRadF = 0.01745329251994329577f;
} // namespace

void PerturbationProfileResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_profile_name", "name"), &PerturbationProfileResource::set_profile_name);
    ClassDB::bind_method(D_METHOD("get_profile_name"), &PerturbationProfileResource::get_profile_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "profile_name"), "set_profile_name", "get_profile_name");

    ClassDB::bind_method(D_METHOD("set_position_jitter", "jitter"), &PerturbationProfileResource::set_position_jitter);
    ClassDB::bind_method(D_METHOD("get_position_jitter"), &PerturbationProfileResource::get_position_jitter);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "position_jitter"), "set_position_jitter", "get_position_jitter");

    ClassDB::bind_method(D_METHOD("set_rotation_jitter_deg", "jitter"), &PerturbationProfileResource::set_rotation_jitter_deg);
    ClassDB::bind_method(D_METHOD("get_rotation_jitter_deg"), &PerturbationProfileResource::get_rotation_jitter_deg);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "rotation_jitter_deg"), "set_rotation_jitter_deg", "get_rotation_jitter_deg");

    ClassDB::bind_method(D_METHOD("set_scale_jitter", "jitter"), &PerturbationProfileResource::set_scale_jitter);
    ClassDB::bind_method(D_METHOD("get_scale_jitter"), &PerturbationProfileResource::get_scale_jitter);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scale_jitter"), "set_scale_jitter", "get_scale_jitter");

    ClassDB::bind_method(D_METHOD("set_uniform_scale_jitter", "jitter"), &PerturbationProfileResource::set_uniform_scale_jitter);
    ClassDB::bind_method(D_METHOD("get_uniform_scale_jitter"), &PerturbationProfileResource::get_uniform_scale_jitter);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "uniform_scale_jitter"), "set_uniform_scale_jitter", "get_uniform_scale_jitter");

    ClassDB::bind_method(D_METHOD("set_uniform_scale_only", "uniform"), &PerturbationProfileResource::set_uniform_scale_only);
    ClassDB::bind_method(D_METHOD("is_uniform_scale_only"), &PerturbationProfileResource::is_uniform_scale_only);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "uniform_scale_only"), "set_uniform_scale_only", "is_uniform_scale_only");

    ClassDB::bind_method(D_METHOD("set_intensity", "intensity"), &PerturbationProfileResource::set_intensity);
    ClassDB::bind_method(D_METHOD("get_intensity"), &PerturbationProfileResource::get_intensity);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "intensity"), "set_intensity", "get_intensity");

    ClassDB::bind_method(D_METHOD("set_clearance_margin", "margin"), &PerturbationProfileResource::set_clearance_margin);
    ClassDB::bind_method(D_METHOD("get_clearance_margin"), &PerturbationProfileResource::get_clearance_margin);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "clearance_margin"), "set_clearance_margin", "get_clearance_margin");

    ClassDB::bind_method(D_METHOD("set_exclusion_channel_mask", "mask"), &PerturbationProfileResource::set_exclusion_channel_mask);
    ClassDB::bind_method(D_METHOD("get_exclusion_channel_mask"), &PerturbationProfileResource::get_exclusion_channel_mask);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "exclusion_channel_mask", godot::PROPERTY_HINT_FLAGS, "Acoustic,Visual,Traffic,Exclusion,QuietZone"),
            "set_exclusion_channel_mask",
            "get_exclusion_channel_mask");

    ClassDB::bind_method(D_METHOD("set_priority", "priority"), &PerturbationProfileResource::set_priority);
    ClassDB::bind_method(D_METHOD("get_priority"), &PerturbationProfileResource::get_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");

    ClassDB::bind_method(D_METHOD("set_max_attempts", "attempts"), &PerturbationProfileResource::set_max_attempts);
    ClassDB::bind_method(D_METHOD("get_max_attempts"), &PerturbationProfileResource::get_max_attempts);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_attempts"), "set_max_attempts", "get_max_attempts");

    ClassDB::bind_method(
            D_METHOD("sample_perturbation", "base_position", "seed", "solver"),
            &PerturbationProfileResource::sample_perturbation,
            DEFVAL(godot::Ref<SpatialInterferenceSolver>()));

    ClassDB::bind_method(
            D_METHOD("apply_to_transform", "base_transform", "seed", "solver"),
            &PerturbationProfileResource::apply_to_transform,
            DEFVAL(godot::Ref<SpatialInterferenceSolver>()));
}

void PerturbationProfileResource::set_profile_name(const godot::String &p_name) { profile_name_ = p_name; emit_changed(); }
void PerturbationProfileResource::set_position_jitter(const godot::Vector3 &p_jitter) { position_jitter_ = p_jitter.abs(); emit_changed(); }
void PerturbationProfileResource::set_rotation_jitter_deg(const godot::Vector3 &p_jitter) { rotation_jitter_deg_ = p_jitter.abs(); emit_changed(); }
void PerturbationProfileResource::set_scale_jitter(const godot::Vector3 &p_jitter) { scale_jitter_ = p_jitter.abs(); emit_changed(); }
void PerturbationProfileResource::set_uniform_scale_jitter(float p_jitter) { uniform_scale_jitter_ = std::max(0.0f, p_jitter); emit_changed(); }
void PerturbationProfileResource::set_uniform_scale_only(bool p_uniform) { uniform_scale_only_ = p_uniform; emit_changed(); }
void PerturbationProfileResource::set_intensity(float p_intensity) { intensity_ = std::max(0.0f, p_intensity); emit_changed(); }
void PerturbationProfileResource::set_clearance_margin(float p_margin) { clearance_margin_ = std::max(0.0f, p_margin); emit_changed(); }
void PerturbationProfileResource::set_exclusion_channel_mask(int p_mask) { exclusion_channel_mask_ = p_mask; emit_changed(); }
void PerturbationProfileResource::set_priority(int p_priority) { priority_ = p_priority; emit_changed(); }
void PerturbationProfileResource::set_max_attempts(int p_attempts) { max_attempts_ = std::clamp(p_attempts, 1, 255); emit_changed(); }

ideam::core::primitives::PerturbationProfilePOD PerturbationProfileResource::to_pod() const {
    using namespace ideam::core::primitives;
    PerturbationProfilePOD pod;
    pod.pos_jitter[0] = std::max(0.0f, position_jitter_.x);
    pod.pos_jitter[1] = std::max(0.0f, position_jitter_.y);
    pod.pos_jitter[2] = std::max(0.0f, position_jitter_.z);
    pod.clearance_margin = std::max(0.0f, clearance_margin_);
    pod.rot_jitter_deg[0] = std::max(0.0f, rotation_jitter_deg_.x);
    pod.rot_jitter_deg[1] = std::max(0.0f, rotation_jitter_deg_.y);
    pod.rot_jitter_deg[2] = std::max(0.0f, rotation_jitter_deg_.z);
    pod.uniform_scale_jitter = std::max(0.0f, uniform_scale_jitter_);
    pod.scale_jitter[0] = std::max(0.0f, scale_jitter_.x);
    pod.scale_jitter[1] = std::max(0.0f, scale_jitter_.y);
    pod.scale_jitter[2] = std::max(0.0f, scale_jitter_.z);
    pod.exclusion_channel_mask = static_cast<uint32_t>(exclusion_channel_mask_);
    pod.intensity = std::max(0.0f, intensity_);
    pod.priority = static_cast<int32_t>(priority_);
    pod.max_attempts = static_cast<uint8_t>(std::clamp(max_attempts_, 1, 255));
    pod.uniform_scale_only = uniform_scale_only_ ? 1u : 0u;
    pod.flags = kPerturbationFlagActive;
    return pod;
}

godot::Dictionary PerturbationProfileResource::sample_perturbation(
        const godot::Vector3 &p_base_position,
        int64_t p_seed,
        const godot::Ref<SpatialInterferenceSolver> &p_solver) const {
    std::vector<ideam::core::primitives::SpatialZonePOD> zone_pods;
    if (p_solver.is_valid()) {
        zone_pods = p_solver->compile_pods();
    }
    const float base[3] = {p_base_position.x, p_base_position.y, p_base_position.z};
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    const auto sample = ideam::core::primitives::evaluate_perturbation(to_pod(), base, rng, zone_pods);

    godot::Dictionary out;
    out["delta_position"] = godot::Vector3(sample.delta_position[0], sample.delta_position[1], sample.delta_position[2]);
    out["delta_rotation_deg"] = godot::Vector3(sample.delta_rotation_deg[0], sample.delta_rotation_deg[1], sample.delta_rotation_deg[2]);
    out["scale_multiplier"] = godot::Vector3(sample.scale_multiplier[0], sample.scale_multiplier[1], sample.scale_multiplier[2]);
    out["accepted"] = sample.accepted >= 0.5f;
    out["attempts_used"] = static_cast<int>(sample.attempts_used);
    return out;
}

godot::Transform3D PerturbationProfileResource::apply_to_transform(
        const godot::Transform3D &p_base_transform,
        int64_t p_seed,
        const godot::Ref<SpatialInterferenceSolver> &p_solver) const {
    const godot::Dictionary sample = sample_perturbation(p_base_transform.origin, p_seed, p_solver);
    const godot::Vector3 dpos = sample["delta_position"];
    const godot::Vector3 drot_deg = sample["delta_rotation_deg"];
    const godot::Vector3 smul = sample["scale_multiplier"];

    godot::Basis rot_delta = godot::Basis::from_euler(drot_deg * kDegToRadF);
    godot::Basis new_basis = (p_base_transform.basis * rot_delta).scaled(smul);
    return godot::Transform3D(new_basis, p_base_transform.origin + dpos);
}

} // namespace ideam::godot_ext

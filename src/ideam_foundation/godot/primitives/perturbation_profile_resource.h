#pragma once

/**
 * @file perturbation_profile_resource.h
 * @brief Tier 0 Godot `Resource` applying seeded bounded position, rotation, and scale
 *        irregularity while respecting `SpatialInterferenceSolver` exclusion zones.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate on the Godot main thread; `to_pod()` produces a value POD.
 */

#include "export.h"
#include "core/primitives/perturbation_profile_core.h"
#include "godot/primitives/spatial_interference_solver.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable seeded bounded perturbation operator breaking rigid grid regularity.
 */
class IDEAM_FOUNDATION_API PerturbationProfileResource : public godot::Resource {
    GDCLASS(PerturbationProfileResource, godot::Resource)

private:
    godot::String profile_name_ = "Default Perturbation";
    godot::Vector3 position_jitter_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Vector3 rotation_jitter_deg_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Vector3 scale_jitter_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    float uniform_scale_jitter_ = 0.0f;
    bool uniform_scale_only_ = true;
    float intensity_ = 1.0f;
    float clearance_margin_ = 0.0f;
    int exclusion_channel_mask_ = SpatialZone::CHANNEL_EXCLUSION;
    int priority_ = 0;
    int max_attempts_ = 4;

protected:
    static void _bind_methods();

public:
    PerturbationProfileResource() = default;
    ~PerturbationProfileResource() override = default;

    void set_profile_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_profile_name() const { return profile_name_; }

    void set_position_jitter(const godot::Vector3 &p_jitter);
    [[nodiscard]] godot::Vector3 get_position_jitter() const { return position_jitter_; }

    void set_rotation_jitter_deg(const godot::Vector3 &p_jitter);
    [[nodiscard]] godot::Vector3 get_rotation_jitter_deg() const { return rotation_jitter_deg_; }

    void set_scale_jitter(const godot::Vector3 &p_jitter);
    [[nodiscard]] godot::Vector3 get_scale_jitter() const { return scale_jitter_; }

    void set_uniform_scale_jitter(float p_jitter);
    [[nodiscard]] float get_uniform_scale_jitter() const { return uniform_scale_jitter_; }

    void set_uniform_scale_only(bool p_uniform);
    [[nodiscard]] bool is_uniform_scale_only() const { return uniform_scale_only_; }

    void set_intensity(float p_intensity);
    [[nodiscard]] float get_intensity() const { return intensity_; }

    void set_clearance_margin(float p_margin);
    [[nodiscard]] float get_clearance_margin() const { return clearance_margin_; }

    void set_exclusion_channel_mask(int p_mask);
    [[nodiscard]] int get_exclusion_channel_mask() const { return exclusion_channel_mask_; }

    void set_priority(int p_priority);
    [[nodiscard]] int get_priority() const { return priority_; }

    void set_max_attempts(int p_attempts);
    [[nodiscard]] int get_max_attempts() const { return max_attempts_; }

    /** @brief Samples deterministic position/rotation/scale deltas avoiding exclusion zones in `p_solver`. */
    [[nodiscard]] godot::Dictionary sample_perturbation(
            const godot::Vector3 &p_base_position,
            int64_t p_seed,
            const godot::Ref<SpatialInterferenceSolver> &p_solver = godot::Ref<SpatialInterferenceSolver>()) const;

    /** @brief Applies sampled perturbation directly to `p_base_transform`. */
    [[nodiscard]] godot::Transform3D apply_to_transform(
            const godot::Transform3D &p_base_transform,
            int64_t p_seed,
            const godot::Ref<SpatialInterferenceSolver> &p_solver = godot::Ref<SpatialInterferenceSolver>()) const;

    /** @brief Converts this profile into a 64-byte `PerturbationProfilePOD`. */
    [[nodiscard]] ideam::core::primitives::PerturbationProfilePOD to_pod() const;
};

} // namespace ideam::godot_ext

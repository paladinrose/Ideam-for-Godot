#pragma once

/**
 * @file bio_containers_3d.h
 * @brief Biological & Procedural Layout Containers (`ChainContainer3D`, `BranchingContainer3D`)
 *        in `src/ideam_spatial/godot/design/`.
 *
 * Both inherit `Container3D` and implement `export_layout_params()` /
 * `apply_mirrored_layout_params()` so they participate seamlessly in
 * `SymmetricalContainer3D` lockstep.
 *
 * @note Thread-safety: SceneTree operations must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/design/container_3d.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Distributes child `Node3D`s along a live `Spline3DResource` using Rotation-Minimizing Bishop Frames.
 */
class IDEAM_SPATIAL_API ChainContainer3D : public Container3D {
    GDCLASS(ChainContainer3D, Container3D)

private:
    godot::Ref<Spline3DResource> spine_spline_;
    real_t taper_scale_start_ = static_cast<real_t>(1.0);
    real_t taper_scale_end_   = static_cast<real_t>(0.55);
    bool align_to_tangent_    = true;
    godot::Vector3 up_vector_ = godot::Vector3(0.0f, 1.0f, 0.0f);

    void _on_spline_changed();

protected:
    static void _bind_methods();

public:
    ChainContainer3D() = default;
    ~ChainContainer3D() override;

    /** @brief Binds the `Spline3DResource` path driving vertebra/tendril transforms. */
    void set_spine_spline(const godot::Ref<Spline3DResource> &p_spline);
    /** @brief Returns the bound `Spline3DResource`. */
    [[nodiscard]] godot::Ref<Spline3DResource> get_spine_spline() const { return spine_spline_; }

    /** @brief Sets uniform scale multiplier at the start (`t=0`) of the chain. */
    void set_taper_scale_start(real_t p_scale);
    /** @brief Returns uniform scale multiplier at the start of the chain. */
    [[nodiscard]] real_t get_taper_scale_start() const noexcept { return taper_scale_start_; }

    /** @brief Sets uniform scale multiplier at the end (`t=1`) of the chain. */
    void set_taper_scale_end(real_t p_scale);
    /** @brief Returns uniform scale multiplier at the end of the chain. */
    [[nodiscard]] real_t get_taper_scale_end() const noexcept { return taper_scale_end_; }

    /** @brief Enables or disables aligning child bases to Bishop frames along the spline. */
    void set_align_to_tangent(bool p_align);
    /** @brief Returns `true` if children align to Bishop frames. */
    [[nodiscard]] bool get_align_to_tangent() const noexcept { return align_to_tangent_; }

    /** @brief Sets the initial up-vector reference for Bishop frame transport. */
    void set_up_vector(const godot::Vector3 &p_up);
    /** @brief Returns the initial up-vector reference. */
    [[nodiscard]] godot::Vector3 get_up_vector() const noexcept { return up_vector_; }

    void refit_children_3d() override;
    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

/**
 * @brief Recursive bifurcation / golden-angle phyllotaxis layout container for antlers, wings, and tendrils.
 */
class IDEAM_SPATIAL_API BranchingContainer3D : public Container3D {
    GDCLASS(BranchingContainer3D, Container3D)

private:
    int branch_factor_       = 2;
    real_t spread_angle_deg_ = static_cast<real_t>(32.0);
    real_t length_step_      = static_cast<real_t>(0.35);
    real_t length_decay_     = static_cast<real_t>(0.78);
    real_t twist_angle_deg_  = static_cast<real_t>(137.5);
    bool mirror_twist_sign_  = false;

protected:
    static void _bind_methods();

public:
    BranchingContainer3D() = default;
    ~BranchingContainer3D() override = default;

    /** @brief Sets branching factor per generation (`2..6`). */
    void set_branch_factor(int p_factor);
    /** @brief Returns branching factor per generation. */
    [[nodiscard]] int get_branch_factor() const noexcept { return branch_factor_; }

    /** @brief Sets child spread tilt angle in degrees (`5..120`). */
    void set_spread_angle_deg(real_t p_deg);
    /** @brief Returns child spread tilt angle in degrees. */
    [[nodiscard]] real_t get_spread_angle_deg() const noexcept { return spread_angle_deg_; }

    /** @brief Sets root segment length step in meters. */
    void set_length_step(real_t p_step);
    /** @brief Returns root segment length step in meters. */
    [[nodiscard]] real_t get_length_step() const noexcept { return length_step_; }

    /** @brief Sets recursive length/scale decay multiplier per generation (`0.25..1.25`). */
    void set_length_decay(real_t p_decay);
    /** @brief Returns recursive length/scale decay multiplier. */
    [[nodiscard]] real_t get_length_decay() const noexcept { return length_decay_; }

    /** @brief Sets azimuthal twist angle increment per branch in degrees. */
    void set_twist_angle_deg(real_t p_deg);
    /** @brief Returns azimuthal twist angle increment in degrees. */
    [[nodiscard]] real_t get_twist_angle_deg() const noexcept { return twist_angle_deg_; }

    /** @brief Reverses azimuthal twist direction for bilateral mirroring. */
    void set_mirror_twist_sign(bool p_mirror);
    /** @brief Returns `true` if azimuthal twist direction is negated. */
    [[nodiscard]] bool get_mirror_twist_sign() const noexcept { return mirror_twist_sign_; }

    void refit_children_3d() override;
    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

} // namespace ideam::godot_ext

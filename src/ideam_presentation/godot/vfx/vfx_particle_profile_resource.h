#pragma once

/**
 * @file vfx_particle_profile_resource.h
 * @brief Reusable particle emitter & lifetime curve profile (`VfxParticleProfileResource`)
 *        for `VfxParticleEmitter3D` and streamed VFX pools.
 *
 * @note Thread-safety: Resource property mutations must run on the Godot main thread.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Shareable `Resource` defining particle spawn volume, initial dynamics, lifetime curves, and presets.
 */
class IDEAM_PRESENTATION_API VfxParticleProfileResource : public godot::Resource {
    GDCLASS(VfxParticleProfileResource, godot::Resource)

public:
    enum EmitterShape : int32_t {
        SHAPE_SPHERE_VOLUME    = static_cast<int32_t>(core::ParticleEmitterShape::SPHERE_VOLUME),
        SHAPE_BOX_EXTENTS      = static_cast<int32_t>(core::ParticleEmitterShape::BOX_EXTENTS),
        SHAPE_DIRECTIONAL_CONE = static_cast<int32_t>(core::ParticleEmitterShape::DIRECTIONAL_CONE)
    };

    enum IntegratorOrder : int32_t {
        INTEGRATOR_EULER = static_cast<int32_t>(core::AdvectionIntegratorOrder::EXPLICIT_EULER),
        INTEGRATOR_RK2   = static_cast<int32_t>(core::AdvectionIntegratorOrder::MIDPOINT_RK2),
        INTEGRATOR_RK4   = static_cast<int32_t>(core::AdvectionIntegratorOrder::CLASSICAL_RK4)
    };

private:
    int32_t emitter_shape_          = SHAPE_SPHERE_VOLUME;
    int32_t integrator_order_       = INTEGRATOR_RK2;
    godot::Vector3 emitter_extents_ = godot::Vector3(0.5f, 0.5f, 0.5f);
    godot::Vector3 initial_velocity_ = godot::Vector3(0.0f, 4.0f, 0.0f);
    float velocity_spread_          = 1.0f;
    godot::Vector3 gravity_         = godot::Vector3(0.0f, -9.8f, 0.0f);
    float drag_                     = 0.05f;
    float base_lifetime_            = 2.0f;
    float lifetime_randomness_      = 0.25f;
    float spawn_rate_               = 32.0f;
    int32_t burst_count_            = 16;

    float scale_birth_              = 0.25f;
    float scale_peak_               = 1.0f;
    float scale_death_              = 0.0f;
    float peak_normalized_time_     = 0.25f;
    godot::Color color_birth_       = godot::Color(1.0f, 0.9f, 0.5f, 1.0f);
    godot::Color color_death_       = godot::Color(0.8f, 0.2f, 0.05f, 0.0f);
    uint32_t seed_offset_           = 1337u;

protected:
    static void _bind_methods();

public:
    VfxParticleProfileResource() = default;
    ~VfxParticleProfileResource() override = default;

    void set_emitter_shape(int32_t p_shape);
    [[nodiscard]] int32_t get_emitter_shape() const noexcept { return emitter_shape_; }

    void set_integrator_order(int32_t p_order);
    [[nodiscard]] int32_t get_integrator_order() const noexcept { return integrator_order_; }

    void set_emitter_extents(const godot::Vector3 &p_extents);
    [[nodiscard]] godot::Vector3 get_emitter_extents() const noexcept { return emitter_extents_; }

    void set_initial_velocity(const godot::Vector3 &p_vel);
    [[nodiscard]] godot::Vector3 get_initial_velocity() const noexcept { return initial_velocity_; }

    void set_velocity_spread(float p_spread);
    [[nodiscard]] float get_velocity_spread() const noexcept { return velocity_spread_; }

    void set_gravity(const godot::Vector3 &p_gravity);
    [[nodiscard]] godot::Vector3 get_gravity() const noexcept { return gravity_; }

    void set_drag(float p_drag);
    [[nodiscard]] float get_drag() const noexcept { return drag_; }

    void set_base_lifetime(float p_life);
    [[nodiscard]] float get_base_lifetime() const noexcept { return base_lifetime_; }

    void set_lifetime_randomness(float p_rand);
    [[nodiscard]] float get_lifetime_randomness() const noexcept { return lifetime_randomness_; }

    void set_spawn_rate(float p_rate);
    [[nodiscard]] float get_spawn_rate() const noexcept { return spawn_rate_; }

    void set_burst_count(int32_t p_count);
    [[nodiscard]] int32_t get_burst_count() const noexcept { return burst_count_; }

    void set_scale_birth(float p_scale);
    [[nodiscard]] float get_scale_birth() const noexcept { return scale_birth_; }

    void set_scale_peak(float p_scale);
    [[nodiscard]] float get_scale_peak() const noexcept { return scale_peak_; }

    void set_scale_death(float p_scale);
    [[nodiscard]] float get_scale_death() const noexcept { return scale_death_; }

    void set_peak_normalized_time(float p_time);
    [[nodiscard]] float get_peak_normalized_time() const noexcept { return peak_normalized_time_; }

    void set_color_birth(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_color_birth() const noexcept { return color_birth_; }

    void set_color_death(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_color_death() const noexcept { return color_death_; }

    void set_seed_offset(uint32_t p_seed);
    [[nodiscard]] uint32_t get_seed_offset() const noexcept { return seed_offset_; }

    /** @brief Packs this profile into a pure-core `VfxEmitterConfigPOD`. */
    [[nodiscard]] core::VfxEmitterConfigPOD to_config_pod(const godot::Vector3 &p_origin, uint32_t p_flags) const noexcept;

    /** @brief Creates a high-velocity glowing fire-sparks preset. */
    [[nodiscard]] static godot::Ref<VfxParticleProfileResource> create_fire_sparks_preset();
    /** @brief Creates a buoyant rising smoke-plume preset. */
    [[nodiscard]] static godot::Ref<VfxParticleProfileResource> create_smoke_plume_preset();
    /** @brief Creates a swirling arcane/magic vortex preset. */
    [[nodiscard]] static godot::Ref<VfxParticleProfileResource> create_magic_vortex_preset();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::VfxParticleProfileResource::EmitterShape);
VARIANT_ENUM_CAST(ideam::godot_ext::VfxParticleProfileResource::IntegratorOrder);

#pragma once

/**
 * @file particle_stream_pool_resource.h
 * @brief Configurable GPU particle LOD & emitter-budget `Resource` for `IdeamWorldStreaming` (`ideam_worldgen`).
 */

#include "export.h"
#include "core/world_streaming/world_streaming_render_common.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Defines process material, up to 4 draw-pass LOD meshes, per-tier emission ratios,
 *        distance thresholds, prewarm duration, and active emitter cap for streamed GPU particles.
 */
class IDEAM_WORLDGEN_API ParticleStreamPoolResource : public godot::Resource {
    GDCLASS(ParticleStreamPoolResource, godot::Resource)

private:
    godot::String pool_name_ = "DefaultParticlePool";
    godot::Ref<godot::Material> process_material_;
    godot::TypedArray<godot::Mesh> lod_draw_pass_meshes_;
    godot::PackedFloat32Array tier_amount_ratios_;
    godot::PackedFloat32Array tier_max_distances_;
    float prewarm_time_      = 0.0f;
    int max_active_emitters_ = 64;
    int particle_amount_     = 128;
    float lifetime_          = 2.0f;

    void _ensure_default_arrays();

protected:
    static void _bind_methods();

public:
    ParticleStreamPoolResource();
    ~ParticleStreamPoolResource() override = default;

    void set_pool_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_pool_name() const { return pool_name_; }

    void set_process_material(const godot::Ref<godot::Material> &p_material);
    [[nodiscard]] godot::Ref<godot::Material> get_process_material() const { return process_material_; }

    void set_lod_draw_pass_meshes(const godot::TypedArray<godot::Mesh> &p_meshes);
    [[nodiscard]] godot::TypedArray<godot::Mesh> get_lod_draw_pass_meshes() const { return lod_draw_pass_meshes_; }

    void set_tier_amount_ratios(const godot::PackedFloat32Array &p_ratios);
    [[nodiscard]] godot::PackedFloat32Array get_tier_amount_ratios() const { return tier_amount_ratios_; }

    void set_tier_max_distances(const godot::PackedFloat32Array &p_distances);
    [[nodiscard]] godot::PackedFloat32Array get_tier_max_distances() const { return tier_max_distances_; }

    void set_prewarm_time(float p_seconds);
    [[nodiscard]] float get_prewarm_time() const noexcept { return prewarm_time_; }

    void set_max_active_emitters(int p_count);
    [[nodiscard]] int get_max_active_emitters() const noexcept { return max_active_emitters_; }

    void set_particle_amount(int p_amount);
    [[nodiscard]] int get_particle_amount() const noexcept { return particle_amount_; }

    void set_lifetime(float p_seconds);
    [[nodiscard]] float get_lifetime() const noexcept { return lifetime_; }

    /** @brief Converts inspector settings into a 64-byte `ParticlePoolPOD`. */
    [[nodiscard]] core::ParticlePoolPOD to_pool_pod(uint16_t p_pool_id) const noexcept;
};

} // namespace ideam::godot_ext

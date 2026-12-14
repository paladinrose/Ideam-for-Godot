#pragma once

/**
 * @file vfx_particle_emitter_3d.h
 * @brief Data-oriented CPU/GPU particle emitter (`VfxParticleEmitter3D`) backed by
 *        contiguous `VfxParticlePoolDOD`, managed `MultiMeshInstance3D` rendering,
 *        optional `VfxFieldVolume3D` curl/vortex advection, and optional `GPUParticles3D`
 *        sub-emission via `RenderingServer::particles_emit`.
 *
 * @note Thread-safety: Scene-tree Node managing `MultiMesh` and `RenderingServer` calls;
 *       all methods must run on the Godot main thread.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"
#include "godot/vfx/vfx_dod.h"
#include "godot/vfx/vfx_particle_profile_resource.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief SceneTree DOD particle emitter synchronized with `DataOrientedVFX`.
 */
class IDEAM_PRESENTATION_API VfxParticleEmitter3D : public godot::Node3D {
    GDCLASS(VfxParticleEmitter3D, godot::Node3D)

private:
    bool enabled_           = true;
    bool emitting_          = true;
    bool auto_process_      = true;
    bool world_space_       = true;
    int32_t max_particles_  = 512;
    float amount_ratio_     = 1.0f;
    float prewarm_seconds_  = 0.0f;

    godot::Ref<VfxParticleProfileResource> profile_;
    godot::Ref<godot::Mesh> particle_mesh_;
    godot::Ref<godot::Material> particle_material_;
    godot::NodePath field_volume_path_;
    godot::NodePath gpu_sub_emitter_path_;

    VfxParticlePoolDOD pool_;
    float spawn_accumulator_       = 0.0f;
    uint32_t last_spawned_count_   = 0u;
    uint32_t last_expired_count_   = 0u;
    uint32_t last_gpu_sub_emits_   = 0u;
    bool coordinator_managed_      = false;
    bool prewarmed_once_           = false;

    godot::ObjectID multimesh_node_id_;
    godot::Ref<godot::MultiMesh> multimesh_;

    void _update_process_flag();
    void _ensure_render_resources();
    void _upload_multimesh();

protected:
    static void _bind_methods();

public:
    VfxParticleEmitter3D() = default;
    ~VfxParticleEmitter3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_emitting(bool p_emitting);
    [[nodiscard]] bool is_emitting() const noexcept { return emitting_; }

    void set_auto_process(bool p_auto);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_world_space(bool p_world);
    [[nodiscard]] bool get_world_space() const noexcept { return world_space_; }

    void set_max_particles(int32_t p_max);
    [[nodiscard]] int32_t get_max_particles() const noexcept { return max_particles_; }

    void set_amount_ratio(float p_ratio);
    [[nodiscard]] float get_amount_ratio() const noexcept { return amount_ratio_; }

    void set_prewarm_seconds(float p_seconds);
    [[nodiscard]] float get_prewarm_seconds() const noexcept { return prewarm_seconds_; }

    void set_profile(const godot::Ref<VfxParticleProfileResource> &p_profile);
    [[nodiscard]] godot::Ref<VfxParticleProfileResource> get_profile() const { return profile_; }

    void set_particle_mesh(const godot::Ref<godot::Mesh> &p_mesh);
    [[nodiscard]] godot::Ref<godot::Mesh> get_particle_mesh() const { return particle_mesh_; }

    void set_particle_material(const godot::Ref<godot::Material> &p_mat);
    [[nodiscard]] godot::Ref<godot::Material> get_particle_material() const { return particle_material_; }

    void set_field_volume_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_field_volume_path() const { return field_volume_path_; }

    void set_gpu_sub_emitter_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_gpu_sub_emitter_path() const { return gpu_sub_emitter_path_; }

    /** @brief Steps particle spawning, advection, curves, and `MultiMesh` upload. */
    int32_t step_simulation(float p_delta);

    /** @brief Coordinator entry point stepping particles through a shared `VfxDOD` instance. */
    int32_t step_simulation_with_dod(float p_delta, VfxDOD *p_opt_dod);

    /** @brief Immediately spawns `p_count` particles (or `profile.burst_count` when `< 0`). */
    int32_t trigger_burst(int32_t p_count = -1);

    /** @brief Clears all active particles and hides instances. */
    void clear_particles();

    [[nodiscard]] int32_t get_active_particle_count() const noexcept { return static_cast<int32_t>(pool_.active_count); }
    [[nodiscard]] uint32_t get_last_spawned_count() const noexcept { return last_spawned_count_; }
    [[nodiscard]] uint32_t get_last_expired_count() const noexcept { return last_expired_count_; }
    [[nodiscard]] uint32_t get_last_gpu_sub_emits() const noexcept { return last_gpu_sub_emits_; }

    /** @brief Returns a packed array of currently active particle positions. */
    [[nodiscard]] godot::PackedVector3Array get_particle_positions() const;

    void set_coordinator_managed(bool p_managed);
    [[nodiscard]] bool is_coordinator_managed() const noexcept { return coordinator_managed_; }
};

} // namespace ideam::godot_ext

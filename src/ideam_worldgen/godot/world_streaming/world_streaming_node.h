#pragma once

/**
 * @file world_streaming_node.h
 * @brief Runtime `Node3D` driver orchestrating targets, kernel pipeline, async pager pump,
 *        and `ToolRegistry` channel handler binding (`ideam_worldgen`).
 */

#include "export.h"
#include "godot/world_streaming/data_oriented_world_streaming.h"
#include "godot/world_streaming/instance_pool_resource.h"
#include "godot/world_streaming/instancing_channel_handler.h"
#include "godot/world_streaming/particle_channel_handler.h"
#include "godot/world_streaming/particle_stream_pool_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <memory>

namespace ideam::godot_ext {

/**
 * @brief SceneTree driver executing `DataOrientedWorldStreaming`, publishing `"ideam.streaming.kernel"`,
 *        and emitting cell residency / tier / page-I/O signals.
 */
class IDEAM_WORLDGEN_API WorldStreamingNode : public godot::Node3D {
    GDCLASS(WorldStreamingNode, godot::Node3D)

private:
    mutable godot::Ref<DataOrientedWorldStreaming> dod_streaming_;
    godot::TypedArray<godot::NodePath> target_paths_;
    godot::TypedArray<InstancePoolResource> instance_pools_;
    godot::TypedArray<ParticleStreamPoolResource> particle_pools_;
    float update_interval_           = 0.0f;
    bool auto_initialize_on_ready_   = true;
    bool auto_tick_in_process_       = true;
    bool editor_mirror_enabled_      = false;
    bool auto_attach_builtin_handlers_ = true;

    double accum_time_               = 0.0;
    godot::Vector3 prev_cam_pos_{0.0f, 0.0f, 0.0f};
    bool has_prev_cam_pos_           = false;
    bool kernel_published_           = false;

    std::unique_ptr<InstancingChannelHandler> instancing_handler_;
    std::unique_ptr<ParticleChannelHandler> particle_handler_;

    void _ensure_streaming() const;
    void _bind_registered_handlers();
    void _detach_builtin_handlers();
    void _sync_handler_pools();
    void _update_targets(float p_dt);

protected:
    static void _bind_methods();

public:
    WorldStreamingNode() = default;
    ~WorldStreamingNode() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    void set_dod_streaming(const godot::Ref<DataOrientedWorldStreaming> &p_streaming);
    [[nodiscard]] godot::Ref<DataOrientedWorldStreaming> get_dod_streaming() const;

    void set_target_paths(const godot::TypedArray<godot::NodePath> &p_paths);
    [[nodiscard]] godot::TypedArray<godot::NodePath> get_target_paths() const { return target_paths_; }

    void set_update_interval(float p_interval);
    [[nodiscard]] float get_update_interval() const noexcept { return update_interval_; }

    void set_auto_initialize_on_ready(bool p_enabled);
    [[nodiscard]] bool get_auto_initialize_on_ready() const noexcept { return auto_initialize_on_ready_; }

    void set_auto_tick_in_process(bool p_enabled);
    [[nodiscard]] bool get_auto_tick_in_process() const noexcept { return auto_tick_in_process_; }

    void set_instance_pools(const godot::TypedArray<InstancePoolResource> &p_pools);
    [[nodiscard]] godot::TypedArray<InstancePoolResource> get_instance_pools() const { return instance_pools_; }

    void set_particle_pools(const godot::TypedArray<ParticleStreamPoolResource> &p_pools);
    [[nodiscard]] godot::TypedArray<ParticleStreamPoolResource> get_particle_pools() const { return particle_pools_; }

    void set_editor_mirror_enabled(bool p_enabled);
    [[nodiscard]] bool get_editor_mirror_enabled() const noexcept { return editor_mirror_enabled_; }

    void set_auto_attach_builtin_handlers(bool p_enabled);
    [[nodiscard]] bool get_auto_attach_builtin_handlers() const noexcept { return auto_attach_builtin_handlers_; }

    /** @brief Forces rebuild/reattachment of built-in instancing and particle channel handlers. */
    void rebuild_render_handlers();

    /** @brief Copies edited `MultiMeshInstance3D` / `GPUParticles3D` mirror transforms back to DOD. */
    int sync_editor_mirrors_to_dod();

    /** @brief Executes one full streaming kernel tick, dispatches requests, and pumps async completions. */
    void step_streaming(float p_dt = 0.016f);
};

} // namespace ideam::godot_ext

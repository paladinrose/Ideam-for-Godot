#pragma once

/**
 * @file data_oriented_vfx.h
 * @brief SceneTree coordinator (`DataOrientedVFX`) batch-stepping registered
 *        `VfxFieldVolume3D`s, `VfxParticleEmitter3D`s, and `VfxTrailRibbon3D`s via
 *        `VfxDOD`, resolving viewer camera/XR poses via `"ideam.cinematography.query"`,
 *        and binding `VfxParticleStreamingHandler` to the D1.5a2 streaming contract.
 *
 * @note Thread-safety: Scene-tree node tracking objects via `godot::ObjectID`; all calls
 *       must run on the Godot main thread.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"
#include "godot/vfx/vfx_dod.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

class VfxFieldVolume3D;
class VfxParticleEmitter3D;
class VfxTrailRibbon3D;

/**
 * @brief SceneTree DOD VFX coordinator unifying particle pools, 3D force fields,
 *        trail ribbons, and D1.5a2 particle streaming telemetry.
 */
class IDEAM_PRESENTATION_API DataOrientedVFX : public godot::Node {
    GDCLASS(DataOrientedVFX, godot::Node)

private:
    static godot::ObjectID active_singleton_id_;

    bool auto_process_           = true;
    godot::NodePath viewer_camera_path_;
    float global_time_scale_     = 1.0f;
    bool enable_streaming_sync_  = true;

    VfxDOD dod_;
    std::vector<godot::ObjectID> registered_field_ids_;
    std::vector<godot::ObjectID> registered_emitter_ids_;
    std::vector<godot::ObjectID> registered_ribbon_ids_;
    bool is_ready_ = false;

    void _prune_stale_ids();
    [[nodiscard]] godot::Vector3 _resolve_viewer_position() const;

protected:
    static void _bind_methods();

public:
    DataOrientedVFX() = default;
    ~DataOrientedVFX() override;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Returns the active SceneTree `DataOrientedVFX` coordinator, or `nullptr`. */
    [[nodiscard]] static DataOrientedVFX *get_active_coordinator() noexcept;

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_viewer_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_viewer_camera_path() const { return viewer_camera_path_; }

    void set_global_time_scale(float p_scale);
    [[nodiscard]] float get_global_time_scale() const noexcept { return global_time_scale_; }

    void set_enable_streaming_sync(bool p_enable);
    [[nodiscard]] bool get_enable_streaming_sync() const noexcept { return enable_streaming_sync_; }

    bool register_field_volume(VfxFieldVolume3D *p_field);
    void unregister_field_volume(VfxFieldVolume3D *p_field);

    bool register_emitter(VfxParticleEmitter3D *p_emitter);
    void unregister_emitter(VfxParticleEmitter3D *p_emitter);

    bool register_trail_ribbon(VfxTrailRibbon3D *p_ribbon);
    void unregister_trail_ribbon(VfxTrailRibbon3D *p_ribbon);

    /** @brief Batch-steps registered fields, particle emitters, and trail ribbons over `p_delta` seconds. */
    int32_t step_batch(float p_delta);

    /** @brief Sums sampled velocity across all enabled `VfxFieldVolume3D` volumes at `p_world_pos`. */
    [[nodiscard]] godot::Vector3 sample_combined_field_velocity(const godot::Vector3 &p_world_pos);

    /** @brief Returns aggregated DOD counters for emitters, particles, fields, ribbons, and streaming. */
    [[nodiscard]] godot::Dictionary get_telemetry();

    /** @brief Returns `VfxParticleStreamingHandler` residency diagnostics. */
    [[nodiscard]] godot::Dictionary get_streaming_stats() const;

    /** @brief Direct read access to the underlying `VfxDOD` instance. */
    [[nodiscard]] const VfxDOD &get_dod() const noexcept { return dod_; }
};

} // namespace ideam::godot_ext

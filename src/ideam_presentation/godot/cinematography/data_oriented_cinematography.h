#pragma once

/**
 * @file data_oriented_cinematography.h
 * @brief SceneTree coordinator (`DataOrientedCinematography`) batch-stepping registered
 *        `ShadowNode3D`s, `LayeredCameraRig3D`s, and `CameraRig3D`s via `CinematographyDOD`,
 *        with first-class OpenXR stereo detection, `XROrigin3D` comfort driving, and
 *        frustum plane extraction.
 *
 * @note Thread-safety: Scene-tree node tracking objects via `godot::ObjectID`; all calls
 *       must run on the Godot main thread.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"
#include "godot/cinematography/cinematography_dod.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/plane.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

class ShadowNode3D;
class LayeredCameraRig3D;
class CameraRig3D;

/**
 * @brief SceneTree DOD cinematography coordinator unifying shadow transforms, layered XR/mono
 *        cameras, virtual camera rig blending, and frustum queries.
 */
class IDEAM_PRESENTATION_API DataOrientedCinematography : public godot::Node {
    GDCLASS(DataOrientedCinematography, godot::Node)

public:
    enum BlendEase : int32_t {
        EASE_LINEAR      = static_cast<int32_t>(core::CameraBlendEase::LINEAR),
        EASE_SMOOTHSTEP  = static_cast<int32_t>(core::CameraBlendEase::SMOOTHSTEP),
        EASE_CUBIC_IN_OUT = static_cast<int32_t>(core::CameraBlendEase::CUBIC_IN_OUT),
        EASE_EXPONENTIAL = static_cast<int32_t>(core::CameraBlendEase::EXPONENTIAL)
    };

private:
    static godot::ObjectID active_singleton_id_;

    bool auto_process_          = true;
    godot::NodePath output_camera_path_;
    godot::NodePath output_xr_origin_path_;
    int32_t blend_ease_         = EASE_SMOOTHSTEP;
    float blend_speed_          = 10.0f;
    bool auto_detect_xr_        = true;
    bool enforce_xr_comfort_    = true;

    CinematographyDOD dod_;
    std::vector<godot::ObjectID> registered_shadow_ids_;
    std::vector<godot::ObjectID> registered_layered_ids_;
    std::vector<godot::ObjectID> registered_rig_ids_;

    double clock_sec_           = 0.0;
    bool has_blended_pose_      = false;
    godot::Transform3D active_camera_pose_;
    bool is_ready_              = false;

    void _prune_stale_ids();
    void _capture_active_frustum(godot::Camera3D *p_cam);

protected:
    static void _bind_methods();

public:
    DataOrientedCinematography() = default;
    ~DataOrientedCinematography() override;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Returns the active SceneTree `DataOrientedCinematography` coordinator, or `nullptr`. */
    [[nodiscard]] static DataOrientedCinematography *get_active_coordinator() noexcept;

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_output_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_output_camera_path() const { return output_camera_path_; }

    void set_output_xr_origin_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_output_xr_origin_path() const { return output_xr_origin_path_; }

    void set_blend_ease(int32_t p_ease);
    [[nodiscard]] int32_t get_blend_ease() const noexcept { return blend_ease_; }

    void set_blend_speed(float p_speed);
    [[nodiscard]] float get_blend_speed() const noexcept { return blend_speed_; }

    void set_auto_detect_xr(bool p_auto);
    [[nodiscard]] bool get_auto_detect_xr() const noexcept { return auto_detect_xr_; }

    void set_enforce_xr_comfort(bool p_enforce);
    [[nodiscard]] bool get_enforce_xr_comfort() const noexcept { return enforce_xr_comfort_; }

    bool register_shadow_node(ShadowNode3D *p_node);
    void unregister_shadow_node(ShadowNode3D *p_node);

    bool register_layered_rig(LayeredCameraRig3D *p_rig);
    void unregister_layered_rig(LayeredCameraRig3D *p_rig);

    bool register_camera_rig(CameraRig3D *p_rig);
    void unregister_camera_rig(CameraRig3D *p_rig);

    /** @brief Batch-evaluates registered shadow nodes, camera rigs, layered rigs, and frustum state. */
    int32_t step_batch(float p_delta);

    /** @brief Returns `true` when OpenXR/XR is initialized with an active interface. */
    [[nodiscard]] bool is_xr_active() const;

    /** @brief Resolves `output_camera_path` or falls back to the active viewport's `Camera3D`. */
    [[nodiscard]] godot::Camera3D *get_active_camera() const;

    /** @brief Returns the 6 active frustum `Plane`s extracted from `CinematographyDOD`. */
    [[nodiscard]] godot::TypedArray<godot::Plane> get_active_frustum_planes() const;

    /** @brief Returns the active evaluated camera/rig world-space `Transform3D`. */
    [[nodiscard]] godot::Transform3D get_active_camera_pose() const noexcept { return active_camera_pose_; }

    /** @brief Returns aggregated DOD telemetry counters and XR status. */
    [[nodiscard]] godot::Dictionary get_telemetry();

    /** @brief Direct read access to the underlying `CinematographyDOD` instance. */
    [[nodiscard]] const CinematographyDOD &get_dod() const noexcept { return dod_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::DataOrientedCinematography::BlendEase);

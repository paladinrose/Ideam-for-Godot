#pragma once

/**
 * @file layered_camera_rig_3d.h
 * @brief XR-aware multi-camera layered-rendering rig (`LayeredCameraRig3D`) for portals,
 *        Valve-style 3D skyboxes, foreground viewmodel overlays, and PiP monitors.
 *
 * Unifies transform shadowing (via `evaluate_shadow_transform_single` or an external `ShadowNode3D`)
 * with optical/cull-mask/environment synchronization (`CameraLensProfileResource`), automatic
 * dual-eye OpenXR stereo sub-viewports, asymmetric frustum projection matching, and Lengyel
 * oblique near-plane portal clipping.
 *
 * @note Thread-safety: Scene-tree Node managing `Camera3D`, `SubViewport`, and `ShaderMaterial`;
 *       all calls must execute on the Godot main thread.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"
#include "godot/cinematography/camera_lens_profile_resource.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/plane.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Multi-camera layered-rendering rig with automatic monoscopic / OpenXR dual-eye stereo switching.
 */
class IDEAM_PRESENTATION_API LayeredCameraRig3D : public godot::Node3D {
    GDCLASS(LayeredCameraRig3D, godot::Node3D)

public:
    enum LayerRole : int32_t {
        ROLE_PORTAL            = static_cast<int32_t>(core::LayeredCameraRole::PORTAL),
        ROLE_SKYBOX_3D         = static_cast<int32_t>(core::LayeredCameraRole::SKYBOX_3D),
        ROLE_VIEWMODEL_OVERLAY = static_cast<int32_t>(core::LayeredCameraRole::VIEWMODEL_OVERLAY),
        ROLE_PIP_MONITOR       = static_cast<int32_t>(core::LayeredCameraRole::PIP_MONITOR),
        ROLE_CUSTOM            = static_cast<int32_t>(core::LayeredCameraRole::CUSTOM)
    };

    enum XRStereoMode : int32_t {
        XR_STEREO_AUTO            = static_cast<int32_t>(core::XRStereoMode::AUTO_DETECT_XR),
        XR_STEREO_FORCE_MONO      = static_cast<int32_t>(core::XRStereoMode::FORCE_MONO),
        XR_STEREO_FORCE_DUAL_EYE  = static_cast<int32_t>(core::XRStereoMode::FORCE_DUAL_EYE_STEREO)
    };

    enum SpaceMode : int32_t {
        SPACE_GLOBAL          = static_cast<int32_t>(core::ShadowSpaceMode::GLOBAL),
        SPACE_LOCAL           = static_cast<int32_t>(core::ShadowSpaceMode::LOCAL),
        SPACE_ANCHOR_RELATIVE = static_cast<int32_t>(core::ShadowSpaceMode::ANCHOR_RELATIVE),
        SPACE_PORTAL_RELATIVE = static_cast<int32_t>(core::ShadowSpaceMode::PORTAL_RELATIVE)
    };

    enum ApplyOrder : int32_t {
        ORDER_SCALE_THEN_OFFSET = static_cast<int32_t>(core::ShadowApplyOrder::SCALE_THEN_OFFSET),
        ORDER_OFFSET_THEN_SCALE = static_cast<int32_t>(core::ShadowApplyOrder::OFFSET_THEN_SCALE)
    };

    enum ProcessPhase : int32_t {
        PHASE_IDLE    = 0,
        PHASE_PHYSICS = 1,
        PHASE_MANUAL  = 2
    };

    enum XRIPDScaleMode : int32_t {
        IPD_MATCH_POSITION_SCALAR = static_cast<int32_t>(core::XRIPDScaleMode::MATCH_POSITION_SCALAR),
        IPD_UNITY_WORLD_SCALE     = static_cast<int32_t>(core::XRIPDScaleMode::UNITY_WORLD_SCALE),
        IPD_CUSTOM_SCALE          = static_cast<int32_t>(core::XRIPDScaleMode::CUSTOM_IPD_SCALE)
    };

private:
    bool enabled_              = true;
    int32_t layer_role_        = ROLE_PORTAL;
    int32_t process_phase_     = PHASE_IDLE;

    // --- Source, Shadow & Anchors ---
    godot::NodePath source_camera_path_;
    godot::NodePath shadow_node_path_;
    godot::NodePath source_anchor_path_;
    godot::NodePath target_anchor_path_;
    godot::NodePath xr_origin_path_;

    int32_t space_mode_        = SPACE_PORTAL_RELATIVE;
    int32_t apply_order_       = ORDER_SCALE_THEN_OFFSET;
    godot::Vector3 position_scalar_ = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 position_offset_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Vector3 rotation_scalar_ = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 rotation_offset_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Vector3 scale_scalar_    = godot::Vector3(1.0f, 1.0f, 1.0f);
    godot::Vector3 scale_offset_    = godot::Vector3(0.0f, 0.0f, 0.0f);
    float damping_speed_            = 0.0f;

    // --- Optical & Rendering Overrides ---
    godot::Ref<CameraLensProfileResource> lens_profile_;
    uint32_t render_cull_mask_          = 0x000FFFFFu;
    bool use_render_cull_mask_override_ = false;
    float fov_override_                 = 0.0f;
    float near_override_                = 0.0f;
    float far_override_                 = 0.0f;

    // --- SubViewport & Camera Rig ---
    bool manage_subviewports_           = true;
    float viewport_size_scale_          = 1.0f;
    godot::Vector2i fixed_viewport_size_;
    bool transparent_bg_                = false;
    bool own_world_3d_                  = false;
    int32_t msaa_3d_                    = godot::Viewport::MSAA_DISABLED;

    godot::NodePath target_camera_path_;
    godot::NodePath left_camera_path_;
    godot::NodePath right_camera_path_;

    // --- XR First-Class Controls ---
    int32_t xr_stereo_mode_             = XR_STEREO_AUTO;
    int32_t xr_ipd_scale_mode_          = IPD_UNITY_WORLD_SCALE;
    float xr_custom_ipd_scale_          = 1.0f;
    bool sync_xr_asymmetric_frustum_    = true;

    // --- Portal Oblique Clip Plane ---
    bool enable_portal_clip_plane_      = false;
    float portal_clip_plane_bias_       = 0.02f;

    // --- Runtime Managed Handles & State ---
    godot::ObjectID mono_viewport_id_;
    godot::ObjectID mono_camera_id_;
    godot::ObjectID left_viewport_id_;
    godot::ObjectID left_camera_id_;
    godot::ObjectID right_viewport_id_;
    godot::ObjectID right_camera_id_;

    bool coordinator_managed_           = false;
    bool last_xr_stereo_active_         = false;
    bool has_prev_eye_output_[2]        = {false, false};
    core::ShadowTransformOutputPOD prev_eye_output_[2]{};

    void _update_process_flags();
    void _ensure_managed_cameras(bool p_stereo);
    void _configure_viewport(godot::SubViewport *p_vp, const godot::Vector2i &p_size) const;
    [[nodiscard]] godot::Vector2i _compute_target_viewport_size() const;
    [[nodiscard]] godot::Camera3D *_resolve_source_camera() const;
    [[nodiscard]] godot::Node3D *_resolve_node3d(const godot::NodePath &p_path) const;
    [[nodiscard]] core::ShadowTransformConfigPOD _build_shadow_config_pod() const;
    void _apply_optical_settings(godot::Camera3D *p_cam, godot::Camera3D *p_src) const;

protected:
    static void _bind_methods();

public:
    LayeredCameraRig3D() = default;
    ~LayeredCameraRig3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;
    void _physics_process(double p_delta) override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_layer_role(int32_t p_role);
    [[nodiscard]] int32_t get_layer_role() const noexcept { return layer_role_; }

    void set_process_phase(int32_t p_phase);
    [[nodiscard]] int32_t get_process_phase() const noexcept { return process_phase_; }

    void set_source_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_source_camera_path() const { return source_camera_path_; }

    void set_shadow_node_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_shadow_node_path() const { return shadow_node_path_; }

    void set_source_anchor_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_source_anchor_path() const { return source_anchor_path_; }

    void set_target_anchor_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_target_anchor_path() const { return target_anchor_path_; }

    void set_xr_origin_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_xr_origin_path() const { return xr_origin_path_; }

    void set_space_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_space_mode() const noexcept { return space_mode_; }

    void set_apply_order(int32_t p_order);
    [[nodiscard]] int32_t get_apply_order() const noexcept { return apply_order_; }

    void set_position_scalar(const godot::Vector3 &p_scalar);
    [[nodiscard]] godot::Vector3 get_position_scalar() const noexcept { return position_scalar_; }

    void set_position_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_position_offset() const noexcept { return position_offset_; }

    void set_rotation_scalar(const godot::Vector3 &p_scalar);
    [[nodiscard]] godot::Vector3 get_rotation_scalar() const noexcept { return rotation_scalar_; }

    void set_rotation_offset(const godot::Vector3 &p_offset_deg);
    [[nodiscard]] godot::Vector3 get_rotation_offset() const noexcept { return rotation_offset_; }

    void set_scale_scalar(const godot::Vector3 &p_scalar);
    [[nodiscard]] godot::Vector3 get_scale_scalar() const noexcept { return scale_scalar_; }

    void set_scale_offset(const godot::Vector3 &p_offset);
    [[nodiscard]] godot::Vector3 get_scale_offset() const noexcept { return scale_offset_; }

    void set_damping_speed(float p_speed);
    [[nodiscard]] float get_damping_speed() const noexcept { return damping_speed_; }

    void set_lens_profile(const godot::Ref<CameraLensProfileResource> &p_profile);
    [[nodiscard]] godot::Ref<CameraLensProfileResource> get_lens_profile() const { return lens_profile_; }

    void set_render_cull_mask(uint32_t p_mask);
    [[nodiscard]] uint32_t get_render_cull_mask() const noexcept { return render_cull_mask_; }

    void set_use_render_cull_mask_override(bool p_enable);
    [[nodiscard]] bool get_use_render_cull_mask_override() const noexcept { return use_render_cull_mask_override_; }

    void set_fov_override(float p_fov);
    [[nodiscard]] float get_fov_override() const noexcept { return fov_override_; }

    void set_near_override(float p_near);
    [[nodiscard]] float get_near_override() const noexcept { return near_override_; }

    void set_far_override(float p_far);
    [[nodiscard]] float get_far_override() const noexcept { return far_override_; }

    void set_manage_subviewports(bool p_manage);
    [[nodiscard]] bool get_manage_subviewports() const noexcept { return manage_subviewports_; }

    void set_viewport_size_scale(float p_scale);
    [[nodiscard]] float get_viewport_size_scale() const noexcept { return viewport_size_scale_; }

    void set_fixed_viewport_size(const godot::Vector2i &p_size);
    [[nodiscard]] godot::Vector2i get_fixed_viewport_size() const noexcept { return fixed_viewport_size_; }

    void set_transparent_bg(bool p_transparent);
    [[nodiscard]] bool get_transparent_bg() const noexcept { return transparent_bg_; }

    void set_own_world_3d(bool p_own);
    [[nodiscard]] bool get_own_world_3d() const noexcept { return own_world_3d_; }

    void set_msaa_3d(int32_t p_msaa);
    [[nodiscard]] int32_t get_msaa_3d() const noexcept { return msaa_3d_; }

    void set_target_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_target_camera_path() const { return target_camera_path_; }

    void set_left_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_left_camera_path() const { return left_camera_path_; }

    void set_right_camera_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_right_camera_path() const { return right_camera_path_; }

    void set_xr_stereo_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_xr_stereo_mode() const noexcept { return xr_stereo_mode_; }

    void set_xr_ipd_scale_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_xr_ipd_scale_mode() const noexcept { return xr_ipd_scale_mode_; }

    void set_xr_custom_ipd_scale(float p_scale);
    [[nodiscard]] float get_xr_custom_ipd_scale() const noexcept { return xr_custom_ipd_scale_; }

    void set_sync_xr_asymmetric_frustum(bool p_sync);
    [[nodiscard]] bool get_sync_xr_asymmetric_frustum() const noexcept { return sync_xr_asymmetric_frustum_; }

    void set_enable_portal_clip_plane(bool p_enable);
    [[nodiscard]] bool get_enable_portal_clip_plane() const noexcept { return enable_portal_clip_plane_; }

    void set_portal_clip_plane_bias(float p_bias);
    [[nodiscard]] float get_portal_clip_plane_bias() const noexcept { return portal_clip_plane_bias_; }

    // --- Runtime Operations & Accessors ---

    /** @brief Synchronizes mono or stereo cameras, optical profiles, and XR frustums immediately. */
    void sync_now(float p_delta = 0.0f);

    /** @brief Returns `true` when dual-eye XR stereo rendering is active on this rig. */
    [[nodiscard]] bool is_xr_stereo_active() const;

    /** @brief Returns `2` when XR stereo is active, otherwise `1`. */
    [[nodiscard]] int32_t get_active_eye_count() const { return is_xr_stereo_active() ? 2 : 1; }

    [[nodiscard]] godot::Camera3D *get_primary_camera() const;
    [[nodiscard]] godot::Camera3D *get_left_eye_camera() const;
    [[nodiscard]] godot::Camera3D *get_right_eye_camera() const;
    [[nodiscard]] godot::SubViewport *get_left_eye_viewport() const;
    [[nodiscard]] godot::SubViewport *get_right_eye_viewport() const;
    [[nodiscard]] godot::Ref<godot::ViewportTexture> get_left_eye_texture() const;
    [[nodiscard]] godot::Ref<godot::ViewportTexture> get_right_eye_texture() const;

    /** @brief Computes the world-space exit portal clip plane derived from `target_anchor_path`. */
    [[nodiscard]] godot::Plane get_portal_clip_plane_world() const;

    /** @brief Computes Lengyel's oblique near-plane clip `Projection` for `p_eye_index`. */
    [[nodiscard]] godot::Projection get_oblique_projection(int32_t p_eye_index = 0) const;

    /** @brief Binds `left_eye_texture`, `right_eye_texture`, `use_stereo_views`, and `portal_clip_plane` to `p_material`. */
    void apply_to_portal_material(const godot::Ref<godot::ShaderMaterial> &p_material) const;

    /** @brief Applies canonical defaults for seamless 1:1 portal rendering (`SPACE_PORTAL_RELATIVE`, `IPD_UNITY_WORLD_SCALE`). */
    void apply_portal_preset();
    /** @brief Applies canonical defaults for Valve-style miniature 3D skybox rendering. */
    void apply_skybox_3d_preset(float p_skybox_scale = 0.0625f, uint32_t p_skybox_layer_mask = 1u << 19);
    /** @brief Applies canonical defaults for foreground viewmodel overlay rendering. */
    void apply_viewmodel_overlay_preset(uint32_t p_viewmodel_layer_mask = 1u << 18);

    void set_coordinator_managed(bool p_managed);
    [[nodiscard]] bool is_coordinator_managed() const noexcept { return coordinator_managed_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::LayeredCameraRig3D::LayerRole);
VARIANT_ENUM_CAST(ideam::godot_ext::LayeredCameraRig3D::XRStereoMode);
VARIANT_ENUM_CAST(ideam::godot_ext::LayeredCameraRig3D::SpaceMode);
VARIANT_ENUM_CAST(ideam::godot_ext::LayeredCameraRig3D::ApplyOrder);
VARIANT_ENUM_CAST(ideam::godot_ext::LayeredCameraRig3D::ProcessPhase);
VARIANT_ENUM_CAST(ideam::godot_ext::LayeredCameraRig3D::XRIPDScaleMode);

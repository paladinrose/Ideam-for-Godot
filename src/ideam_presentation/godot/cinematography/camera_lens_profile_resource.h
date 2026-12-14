#pragma once

/**
 * @file camera_lens_profile_resource.h
 * @brief Reusable optical, culling, and post-processing profile (`CameraLensProfileResource`)
 *        shared across `LayeredCameraRig3D` and `CameraRig3D` for portals, 3D skyboxes,
 *        viewmodel overlays, and XR-safe camera setups.
 *
 * @note Thread-safety: Resource property mutations and `apply_to_camera()` calls must run
 *       on the Godot main thread.
 */

#include "export.h"
#include "core/cinematography/cinematography_common.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/camera_attributes.hpp>
#include <godot_cpp/classes/compositor.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Shareable `Resource` controlling `Camera3D` projection, FOV/frustum, clip planes,
 *        render layer `cull_mask`, and optional `Environment` / `CameraAttributes` / `Compositor` overrides.
 */
class IDEAM_PRESENTATION_API CameraLensProfileResource : public godot::Resource {
    GDCLASS(CameraLensProfileResource, godot::Resource)

public:
    enum SyncMaskFlags : uint32_t {
        SYNC_PROJECTION  = core::camera_lens_sync_flags::PROJECTION,
        SYNC_FOV_SIZE    = core::camera_lens_sync_flags::FOV_SIZE,
        SYNC_CLIP_PLANES = core::camera_lens_sync_flags::CLIP_PLANES,
        SYNC_CULL_MASK   = core::camera_lens_sync_flags::CULL_MASK,
        SYNC_OFFSETS     = core::camera_lens_sync_flags::OFFSETS,
        SYNC_ENVIRONMENT = core::camera_lens_sync_flags::ENVIRONMENT,
        SYNC_ATTRIBUTES  = core::camera_lens_sync_flags::ATTRIBUTES,
        SYNC_COMPOSITOR  = core::camera_lens_sync_flags::COMPOSITOR,
        SYNC_XR_STEREO   = core::camera_lens_sync_flags::XR_STEREO,
        SYNC_ALL         = core::camera_lens_sync_flags::ALL
    };

private:
    uint32_t sync_mask_       = SYNC_PROJECTION | SYNC_FOV_SIZE | SYNC_CLIP_PLANES | SYNC_CULL_MASK | SYNC_OFFSETS | SYNC_XR_STEREO;
    bool inherit_from_source_ = true;

    int32_t projection_type_  = godot::Camera3D::PROJECTION_PERSPECTIVE;
    float fov_                = 75.0f;
    float size_               = 1.0f;
    godot::Vector2 frustum_offset_;
    int32_t keep_aspect_      = godot::Camera3D::KEEP_HEIGHT;
    float near_plane_         = 0.05f;
    float far_plane_          = 4000.0f;
    float h_offset_           = 0.0f;
    float v_offset_           = 0.0f;
    uint32_t cull_mask_       = 0x000FFFFFu;
    int32_t doppler_tracking_ = godot::Camera3D::DOPPLER_TRACKING_DISABLED;

    godot::Ref<godot::Environment> environment_override_;
    godot::Ref<godot::CameraAttributes> camera_attributes_override_;
    godot::Ref<godot::Compositor> compositor_override_;

protected:
    static void _bind_methods();

public:
    CameraLensProfileResource() = default;
    ~CameraLensProfileResource() override = default;

    void set_sync_mask(uint32_t p_mask);
    [[nodiscard]] uint32_t get_sync_mask() const noexcept { return sync_mask_; }

    void set_inherit_from_source(bool p_inherit);
    [[nodiscard]] bool get_inherit_from_source() const noexcept { return inherit_from_source_; }

    void set_projection_type(int32_t p_type);
    [[nodiscard]] int32_t get_projection_type() const noexcept { return projection_type_; }

    void set_fov(float p_fov);
    [[nodiscard]] float get_fov() const noexcept { return fov_; }

    void set_size(float p_size);
    [[nodiscard]] float get_size() const noexcept { return size_; }

    void set_frustum_offset(const godot::Vector2 &p_offset);
    [[nodiscard]] godot::Vector2 get_frustum_offset() const noexcept { return frustum_offset_; }

    void set_keep_aspect(int32_t p_keep);
    [[nodiscard]] int32_t get_keep_aspect() const noexcept { return keep_aspect_; }

    void set_near_plane(float p_near);
    [[nodiscard]] float get_near_plane() const noexcept { return near_plane_; }

    void set_far_plane(float p_far);
    [[nodiscard]] float get_far_plane() const noexcept { return far_plane_; }

    void set_h_offset(float p_offset);
    [[nodiscard]] float get_h_offset() const noexcept { return h_offset_; }

    void set_v_offset(float p_offset);
    [[nodiscard]] float get_v_offset() const noexcept { return v_offset_; }

    void set_cull_mask(uint32_t p_mask);
    [[nodiscard]] uint32_t get_cull_mask() const noexcept { return cull_mask_; }

    void set_doppler_tracking(int32_t p_tracking);
    [[nodiscard]] int32_t get_doppler_tracking() const noexcept { return doppler_tracking_; }

    void set_environment_override(const godot::Ref<godot::Environment> &p_env);
    [[nodiscard]] godot::Ref<godot::Environment> get_environment_override() const { return environment_override_; }

    void set_camera_attributes_override(const godot::Ref<godot::CameraAttributes> &p_attrs);
    [[nodiscard]] godot::Ref<godot::CameraAttributes> get_camera_attributes_override() const { return camera_attributes_override_; }

    void set_compositor_override(const godot::Ref<godot::Compositor> &p_compositor);
    [[nodiscard]] godot::Ref<godot::Compositor> get_compositor_override() const { return compositor_override_; }

    /**
     * @brief Applies optical, layer, and rendering overrides to `p_target` (optionally inheriting
     *        unset channels from `p_source` when `inherit_from_source` is enabled).
     */
    void apply_to_camera(godot::Camera3D *p_target, godot::Camera3D *p_source = nullptr) const;

    /** @brief Creates a preset profile configured for seamless 1:1 portal camera rendering. */
    [[nodiscard]] static godot::Ref<CameraLensProfileResource> create_portal_profile();
    /** @brief Creates a preset profile configured for Valve-style miniature 3D skybox rendering. */
    [[nodiscard]] static godot::Ref<CameraLensProfileResource> create_skybox_3d_profile(uint32_t p_skybox_layer_mask = 1u << 19);
    /** @brief Creates a preset profile configured for isolated foreground viewmodel overlay rendering. */
    [[nodiscard]] static godot::Ref<CameraLensProfileResource> create_viewmodel_overlay_profile(uint32_t p_viewmodel_layer_mask = 1u << 18);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::CameraLensProfileResource::SyncMaskFlags);

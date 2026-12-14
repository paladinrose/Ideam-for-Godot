#include "godot/cinematography/camera_lens_profile_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

void CameraLensProfileResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_sync_mask", "mask"), &CameraLensProfileResource::set_sync_mask);
    ClassDB::bind_method(D_METHOD("get_sync_mask"), &CameraLensProfileResource::get_sync_mask);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "sync_mask",
            PROPERTY_HINT_FLAGS,
            "Projection,FOV/Size,Clip Planes,Cull Mask,Offsets,Environment,Attributes,Compositor,XR Stereo"
        ),
        "set_sync_mask",
        "get_sync_mask"
    );

    ClassDB::bind_method(D_METHOD("set_inherit_from_source", "inherit"), &CameraLensProfileResource::set_inherit_from_source);
    ClassDB::bind_method(D_METHOD("get_inherit_from_source"), &CameraLensProfileResource::get_inherit_from_source);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "inherit_from_source"), "set_inherit_from_source", "get_inherit_from_source");

    ClassDB::bind_method(D_METHOD("set_projection_type", "type"), &CameraLensProfileResource::set_projection_type);
    ClassDB::bind_method(D_METHOD("get_projection_type"), &CameraLensProfileResource::get_projection_type);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "projection_type", PROPERTY_HINT_ENUM, "Perspective:0,Orthogonal:1,Frustum:2"), "set_projection_type", "get_projection_type");

    ClassDB::bind_method(D_METHOD("set_fov", "fov"), &CameraLensProfileResource::set_fov);
    ClassDB::bind_method(D_METHOD("get_fov"), &CameraLensProfileResource::get_fov);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fov", PROPERTY_HINT_RANGE, "1.0,179.0,0.1"), "set_fov", "get_fov");

    ClassDB::bind_method(D_METHOD("set_size", "size"), &CameraLensProfileResource::set_size);
    ClassDB::bind_method(D_METHOD("get_size"), &CameraLensProfileResource::get_size);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "size", PROPERTY_HINT_RANGE, "0.001,10000.0,0.01,or_greater"), "set_size", "get_size");

    ClassDB::bind_method(D_METHOD("set_frustum_offset", "offset"), &CameraLensProfileResource::set_frustum_offset);
    ClassDB::bind_method(D_METHOD("get_frustum_offset"), &CameraLensProfileResource::get_frustum_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "frustum_offset"), "set_frustum_offset", "get_frustum_offset");

    ClassDB::bind_method(D_METHOD("set_keep_aspect", "keep"), &CameraLensProfileResource::set_keep_aspect);
    ClassDB::bind_method(D_METHOD("get_keep_aspect"), &CameraLensProfileResource::get_keep_aspect);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "keep_aspect", PROPERTY_HINT_ENUM, "Keep Width:0,Keep Height:1"), "set_keep_aspect", "get_keep_aspect");

    ClassDB::bind_method(D_METHOD("set_near_plane", "near_plane"), &CameraLensProfileResource::set_near_plane);
    ClassDB::bind_method(D_METHOD("get_near_plane"), &CameraLensProfileResource::get_near_plane);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "near_plane", PROPERTY_HINT_RANGE, "0.001,100.0,0.001,or_greater"), "set_near_plane", "get_near_plane");

    ClassDB::bind_method(D_METHOD("set_far_plane", "far_plane"), &CameraLensProfileResource::set_far_plane);
    ClassDB::bind_method(D_METHOD("get_far_plane"), &CameraLensProfileResource::get_far_plane);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "far_plane", PROPERTY_HINT_RANGE, "0.1,100000.0,0.1,or_greater"), "set_far_plane", "get_far_plane");

    ClassDB::bind_method(D_METHOD("set_h_offset", "h_offset"), &CameraLensProfileResource::set_h_offset);
    ClassDB::bind_method(D_METHOD("get_h_offset"), &CameraLensProfileResource::get_h_offset);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "h_offset"), "set_h_offset", "get_h_offset");

    ClassDB::bind_method(D_METHOD("set_v_offset", "v_offset"), &CameraLensProfileResource::set_v_offset);
    ClassDB::bind_method(D_METHOD("get_v_offset"), &CameraLensProfileResource::get_v_offset);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "v_offset"), "set_v_offset", "get_v_offset");

    ClassDB::bind_method(D_METHOD("set_cull_mask", "mask"), &CameraLensProfileResource::set_cull_mask);
    ClassDB::bind_method(D_METHOD("get_cull_mask"), &CameraLensProfileResource::get_cull_mask);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "cull_mask", PROPERTY_HINT_LAYERS_3D_RENDER), "set_cull_mask", "get_cull_mask");

    ClassDB::bind_method(D_METHOD("set_doppler_tracking", "tracking"), &CameraLensProfileResource::set_doppler_tracking);
    ClassDB::bind_method(D_METHOD("get_doppler_tracking"), &CameraLensProfileResource::get_doppler_tracking);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "doppler_tracking", PROPERTY_HINT_ENUM, "Disabled:0,Idle Step:1,Physics Step:2"), "set_doppler_tracking", "get_doppler_tracking");

    ClassDB::bind_method(D_METHOD("set_environment_override", "environment"), &CameraLensProfileResource::set_environment_override);
    ClassDB::bind_method(D_METHOD("get_environment_override"), &CameraLensProfileResource::get_environment_override);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "environment_override", PROPERTY_HINT_RESOURCE_TYPE, "Environment"), "set_environment_override", "get_environment_override");

    ClassDB::bind_method(D_METHOD("set_camera_attributes_override", "attributes"), &CameraLensProfileResource::set_camera_attributes_override);
    ClassDB::bind_method(D_METHOD("get_camera_attributes_override"), &CameraLensProfileResource::get_camera_attributes_override);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "camera_attributes_override", PROPERTY_HINT_RESOURCE_TYPE, "CameraAttributes"), "set_camera_attributes_override", "get_camera_attributes_override");

    ClassDB::bind_method(D_METHOD("set_compositor_override", "compositor"), &CameraLensProfileResource::set_compositor_override);
    ClassDB::bind_method(D_METHOD("get_compositor_override"), &CameraLensProfileResource::get_compositor_override);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "compositor_override", PROPERTY_HINT_RESOURCE_TYPE, "Compositor"), "set_compositor_override", "get_compositor_override");

    ClassDB::bind_method(
        D_METHOD("apply_to_camera", "target", "source"),
        &CameraLensProfileResource::apply_to_camera,
        DEFVAL(godot::Variant())
    );
    ClassDB::bind_static_method("CameraLensProfileResource", D_METHOD("create_portal_profile"), &CameraLensProfileResource::create_portal_profile);
    ClassDB::bind_static_method(
        "CameraLensProfileResource",
        D_METHOD("create_skybox_3d_profile", "skybox_layer_mask"),
        &CameraLensProfileResource::create_skybox_3d_profile,
        DEFVAL(1u << 19)
    );
    ClassDB::bind_static_method(
        "CameraLensProfileResource",
        D_METHOD("create_viewmodel_overlay_profile", "viewmodel_layer_mask"),
        &CameraLensProfileResource::create_viewmodel_overlay_profile,
        DEFVAL(1u << 18)
    );

    BIND_ENUM_CONSTANT(SYNC_PROJECTION);
    BIND_ENUM_CONSTANT(SYNC_FOV_SIZE);
    BIND_ENUM_CONSTANT(SYNC_CLIP_PLANES);
    BIND_ENUM_CONSTANT(SYNC_CULL_MASK);
    BIND_ENUM_CONSTANT(SYNC_OFFSETS);
    BIND_ENUM_CONSTANT(SYNC_ENVIRONMENT);
    BIND_ENUM_CONSTANT(SYNC_ATTRIBUTES);
    BIND_ENUM_CONSTANT(SYNC_COMPOSITOR);
    BIND_ENUM_CONSTANT(SYNC_XR_STEREO);
    BIND_ENUM_CONSTANT(SYNC_ALL);
}

void CameraLensProfileResource::set_sync_mask(uint32_t p_mask) {
    sync_mask_ = p_mask;
    emit_changed();
}

void CameraLensProfileResource::set_inherit_from_source(bool p_inherit) {
    inherit_from_source_ = p_inherit;
    emit_changed();
}

void CameraLensProfileResource::set_projection_type(int32_t p_type) {
    projection_type_ = std::clamp<int32_t>(p_type, 0, 2);
    emit_changed();
}

void CameraLensProfileResource::set_fov(float p_fov) {
    fov_ = std::clamp(p_fov, 1.0f, 179.0f);
    emit_changed();
}

void CameraLensProfileResource::set_size(float p_size) {
    size_ = std::max(0.001f, p_size);
    emit_changed();
}

void CameraLensProfileResource::set_frustum_offset(const godot::Vector2 &p_offset) {
    frustum_offset_ = p_offset;
    emit_changed();
}

void CameraLensProfileResource::set_keep_aspect(int32_t p_keep) {
    keep_aspect_ = std::clamp<int32_t>(p_keep, 0, 1);
    emit_changed();
}

void CameraLensProfileResource::set_near_plane(float p_near) {
    near_plane_ = std::max(0.001f, p_near);
    if (far_plane_ <= near_plane_) {
        far_plane_ = near_plane_ + 0.1f;
    }
    emit_changed();
}

void CameraLensProfileResource::set_far_plane(float p_far) {
    far_plane_ = std::max(near_plane_ + 0.01f, p_far);
    emit_changed();
}

void CameraLensProfileResource::set_h_offset(float p_offset) {
    h_offset_ = p_offset;
    emit_changed();
}

void CameraLensProfileResource::set_v_offset(float p_offset) {
    v_offset_ = p_offset;
    emit_changed();
}

void CameraLensProfileResource::set_cull_mask(uint32_t p_mask) {
    cull_mask_ = p_mask;
    emit_changed();
}

void CameraLensProfileResource::set_doppler_tracking(int32_t p_tracking) {
    doppler_tracking_ = std::clamp<int32_t>(p_tracking, 0, 2);
    emit_changed();
}

void CameraLensProfileResource::set_environment_override(const godot::Ref<godot::Environment> &p_env) {
    environment_override_ = p_env;
    emit_changed();
}

void CameraLensProfileResource::set_camera_attributes_override(const godot::Ref<godot::CameraAttributes> &p_attrs) {
    camera_attributes_override_ = p_attrs;
    emit_changed();
}

void CameraLensProfileResource::set_compositor_override(const godot::Ref<godot::Compositor> &p_compositor) {
    compositor_override_ = p_compositor;
    emit_changed();
}

void CameraLensProfileResource::apply_to_camera(godot::Camera3D *p_target, godot::Camera3D *p_source) const {
    if (!p_target) {
        return;
    }
    const bool use_src = inherit_from_source_ && p_source != nullptr;

    if ((sync_mask_ & SYNC_PROJECTION) != 0u) {
        const auto proj = use_src
            ? p_source->get_projection()
            : static_cast<godot::Camera3D::ProjectionType>(projection_type_);
        p_target->set_projection(proj);
        p_target->set_keep_aspect_mode(use_src ? p_source->get_keep_aspect_mode() : static_cast<godot::Camera3D::KeepAspect>(keep_aspect_));
    }

    if ((sync_mask_ & SYNC_FOV_SIZE) != 0u) {
        p_target->set_fov(use_src ? p_source->get_fov() : fov_);
        p_target->set_size(use_src ? p_source->get_size() : size_);
        p_target->set_frustum_offset(use_src ? p_source->get_frustum_offset() : frustum_offset_);
    }

    if ((sync_mask_ & SYNC_CLIP_PLANES) != 0u) {
        const float n = use_src ? p_source->get_near() : near_plane_;
        const float f = use_src ? p_source->get_far() : far_plane_;
        p_target->set_near(std::max(0.001f, n));
        p_target->set_far(std::max(n + 0.01f, f));
    }

    if ((sync_mask_ & SYNC_CULL_MASK) != 0u) {
        // Explicit cull_mask on profile overrides source unless inherit_from_source_ is true and mask is full 20-bit default
        const uint32_t mask = (use_src && cull_mask_ == 0x000FFFFFu) ? p_source->get_cull_mask() : cull_mask_;
        p_target->set_cull_mask(mask);
    }

    if ((sync_mask_ & SYNC_OFFSETS) != 0u) {
        p_target->set_h_offset(use_src ? p_source->get_h_offset() : h_offset_);
        p_target->set_v_offset(use_src ? p_source->get_v_offset() : v_offset_);
        p_target->set_doppler_tracking(use_src ? p_source->get_doppler_tracking() : static_cast<godot::Camera3D::DopplerTracking>(doppler_tracking_));
    }

    if ((sync_mask_ & SYNC_ENVIRONMENT) != 0u) {
        if (environment_override_.is_valid()) {
            p_target->set_environment(environment_override_);
        } else if (use_src) {
            p_target->set_environment(p_source->get_environment());
        }
    }

    if ((sync_mask_ & SYNC_ATTRIBUTES) != 0u) {
        if (camera_attributes_override_.is_valid()) {
            p_target->set_attributes(camera_attributes_override_);
        } else if (use_src) {
            p_target->set_attributes(p_source->get_attributes());
        }
    }

    if ((sync_mask_ & SYNC_COMPOSITOR) != 0u) {
        if (compositor_override_.is_valid()) {
            p_target->set_compositor(compositor_override_);
        } else if (use_src) {
            p_target->set_compositor(p_source->get_compositor());
        }
    }
}

godot::Ref<CameraLensProfileResource> CameraLensProfileResource::create_portal_profile() {
    godot::Ref<CameraLensProfileResource> r;
    r.instantiate();
    r->set_inherit_from_source(true);
    r->set_sync_mask(SYNC_PROJECTION | SYNC_FOV_SIZE | SYNC_CLIP_PLANES | SYNC_OFFSETS | SYNC_ENVIRONMENT | SYNC_XR_STEREO);
    return r;
}

godot::Ref<CameraLensProfileResource> CameraLensProfileResource::create_skybox_3d_profile(uint32_t p_skybox_layer_mask) {
    godot::Ref<CameraLensProfileResource> r;
    r.instantiate();
    r->set_inherit_from_source(true);
    r->set_sync_mask(SYNC_PROJECTION | SYNC_FOV_SIZE | SYNC_CULL_MASK | SYNC_ENVIRONMENT | SYNC_XR_STEREO);
    r->set_cull_mask(p_skybox_layer_mask);
    r->set_near_plane(0.01f);
    r->set_far_plane(256.0f);
    return r;
}

godot::Ref<CameraLensProfileResource> CameraLensProfileResource::create_viewmodel_overlay_profile(uint32_t p_viewmodel_layer_mask) {
    godot::Ref<CameraLensProfileResource> r;
    r.instantiate();
    r->set_inherit_from_source(false);
    r->set_sync_mask(SYNC_PROJECTION | SYNC_FOV_SIZE | SYNC_CLIP_PLANES | SYNC_CULL_MASK | SYNC_XR_STEREO);
    r->set_fov(55.0f);
    r->set_near_plane(0.01f);
    r->set_far_plane(12.0f);
    r->set_cull_mask(p_viewmodel_layer_mask);
    return r;
}

} // namespace ideam::godot_ext

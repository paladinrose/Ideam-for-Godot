#include "godot/vr/ideam_xr_session_coordinator.h"

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/classes/xr_server.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>

using namespace godot;

namespace ideam::godot_ext {

IdeamXRSessionCoordinator *IdeamXRSessionCoordinator::singleton_ = nullptr;

void IdeamXRSessionCoordinator::_bind_methods() {
    BIND_ENUM_CONSTANT(XR_STATE_IDLE_DESKTOP);
    BIND_ENUM_CONSTANT(XR_STATE_EDITOR_VR_ACTIVE);
    BIND_ENUM_CONSTANT(XR_STATE_HANDING_OFF_TO_PLAYTEST);
    BIND_ENUM_CONSTANT(XR_STATE_PLAYTEST_OWNED_VR);
    BIND_ENUM_CONSTANT(XR_STATE_PLAYTEST_MONITOR_ONLY);
    BIND_ENUM_CONSTANT(XR_STATE_RECLAIMING_EDITOR_VR);

    ClassDB::bind_method(D_METHOD("set_editor_xr_viewport", "viewport"), &IdeamXRSessionCoordinator::set_editor_xr_viewport);
    ClassDB::bind_method(D_METHOD("get_editor_xr_viewport"), &IdeamXRSessionCoordinator::get_editor_xr_viewport);

    ClassDB::bind_method(
        D_METHOD("set_allow_editor_vr_during_monitor_playtest", "allow"),
        &IdeamXRSessionCoordinator::set_allow_editor_vr_during_monitor_playtest
    );
    ClassDB::bind_method(
        D_METHOD("get_allow_editor_vr_during_monitor_playtest"),
        &IdeamXRSessionCoordinator::get_allow_editor_vr_during_monitor_playtest
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "allow_editor_vr_during_monitor_playtest"),
        "set_allow_editor_vr_during_monitor_playtest",
        "get_allow_editor_vr_during_monitor_playtest"
    );

    ClassDB::bind_method(D_METHOD("set_reclaim_delay_sec", "seconds"), &IdeamXRSessionCoordinator::set_reclaim_delay_sec);
    ClassDB::bind_method(D_METHOD("get_reclaim_delay_sec"), &IdeamXRSessionCoordinator::get_reclaim_delay_sec);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "reclaim_delay_sec", PROPERTY_HINT_RANGE, "0.05,5.0,0.05,suffix:s"),
        "set_reclaim_delay_sec",
        "get_reclaim_delay_sec"
    );

    ClassDB::bind_method(D_METHOD("set_max_reclaim_retries", "retries"), &IdeamXRSessionCoordinator::set_max_reclaim_retries);
    ClassDB::bind_method(D_METHOD("get_max_reclaim_retries"), &IdeamXRSessionCoordinator::get_max_reclaim_retries);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "max_reclaim_retries", PROPERTY_HINT_RANGE, "1,60,1"),
        "set_max_reclaim_retries",
        "get_max_reclaim_retries"
    );

    ClassDB::bind_method(
        D_METHOD("set_vr_recommended_memory_scale", "scale"),
        &IdeamXRSessionCoordinator::set_vr_recommended_memory_scale
    );
    ClassDB::bind_method(
        D_METHOD("get_vr_recommended_memory_scale"),
        &IdeamXRSessionCoordinator::get_vr_recommended_memory_scale
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "vr_recommended_memory_scale", PROPERTY_HINT_RANGE, "0.1,1.0,0.05,suffix:x"),
        "set_vr_recommended_memory_scale",
        "get_vr_recommended_memory_scale"
    );

    ClassDB::bind_method(D_METHOD("get_session_state"), &IdeamXRSessionCoordinator::get_session_state);
    ClassDB::bind_method(D_METHOD("is_editor_vr_active"), &IdeamXRSessionCoordinator::is_editor_vr_active);
    ClassDB::bind_method(D_METHOD("is_playtest_active"), &IdeamXRSessionCoordinator::is_playtest_active);

    ClassDB::bind_method(
        D_METHOD("begin_editor_vr_session", "override_viewport"),
        &IdeamXRSessionCoordinator::begin_editor_vr_session,
        DEFVAL(Variant())
    );
    ClassDB::bind_method(D_METHOD("end_editor_vr_session"), &IdeamXRSessionCoordinator::end_editor_vr_session);
    ClassDB::bind_method(D_METHOD("toggle_editor_vr_session"), &IdeamXRSessionCoordinator::toggle_editor_vr_session);

    ClassDB::bind_method(
        D_METHOD("save_editor_vr_snapshot", "rig_transform", "workspace_state"),
        &IdeamXRSessionCoordinator::save_editor_vr_snapshot,
        DEFVAL(Dictionary())
    );
    ClassDB::bind_method(D_METHOD("get_saved_editor_vr_snapshot"), &IdeamXRSessionCoordinator::get_saved_editor_vr_snapshot);
    ClassDB::bind_method(D_METHOD("clear_saved_editor_vr_snapshot"), &IdeamXRSessionCoordinator::clear_saved_editor_vr_snapshot);

    ClassDB::bind_method(D_METHOD("prepare_for_playtest_launch"), &IdeamXRSessionCoordinator::prepare_for_playtest_launch);
    ClassDB::bind_method(
        D_METHOD("notify_playtest_session_started", "session_id"),
        &IdeamXRSessionCoordinator::notify_playtest_session_started
    );
    ClassDB::bind_method(
        D_METHOD("notify_playtest_xr_state_changed", "is_immersive"),
        &IdeamXRSessionCoordinator::notify_playtest_xr_state_changed
    );
    ClassDB::bind_method(
        D_METHOD("handle_playtest_headset_request", "session_id"),
        &IdeamXRSessionCoordinator::handle_playtest_headset_request
    );
    ClassDB::bind_method(
        D_METHOD("notify_playtest_session_stopped", "session_id"),
        &IdeamXRSessionCoordinator::notify_playtest_session_stopped
    );
    ClassDB::bind_method(
        D_METHOD("reclaim_editor_vr_during_monitor_playtest"),
        &IdeamXRSessionCoordinator::reclaim_editor_vr_during_monitor_playtest
    );

    ADD_SIGNAL(MethodInfo("xr_state_changed", PropertyInfo(Variant::INT, "new_state"), PropertyInfo(Variant::INT, "old_state")));
    ADD_SIGNAL(MethodInfo("editor_vr_snapshot_requested"));
    ADD_SIGNAL(MethodInfo("editor_vr_started"));
    ADD_SIGNAL(MethodInfo("editor_vr_ended"));
    ADD_SIGNAL(MethodInfo("editor_vr_restored", PropertyInfo(Variant::DICTIONARY, "snapshot")));
    ADD_SIGNAL(MethodInfo("editor_vr_reclaim_failed"));
    ADD_SIGNAL(MethodInfo("headset_released_for_playtest", PropertyInfo(Variant::INT, "session_id")));
    ADD_SIGNAL(MethodInfo("vr_memory_scale_recommended", PropertyInfo(Variant::FLOAT, "scale_factor")));
}

IdeamXRSessionCoordinator::IdeamXRSessionCoordinator() {
    if (!singleton_) {
        singleton_ = this;
    }
    set_process(true);
}

IdeamXRSessionCoordinator::~IdeamXRSessionCoordinator() {
    if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
        _teardown_editor_openxr();
    }
    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

void IdeamXRSessionCoordinator::_enter_tree() {
    if (!singleton_) {
        singleton_ = this;
    }
    set_process(true);
}

void IdeamXRSessionCoordinator::_exit_tree() {
    if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
        _teardown_editor_openxr();
        _set_state(XR_STATE_IDLE_DESKTOP);
    }
    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

void IdeamXRSessionCoordinator::_set_state(XRSessionOwnerState p_new_state) {
    if (state_ == p_new_state) {
        return;
    }
    const XRSessionOwnerState old_state = state_;
    state_ = p_new_state;
    emit_signal("xr_state_changed", static_cast<int32_t>(p_new_state), static_cast<int32_t>(old_state));
}

Viewport *IdeamXRSessionCoordinator::_resolve_editor_xr_viewport() const {
    if (editor_xr_viewport_id_.is_valid()) {
        if (Object *obj = ObjectDB::get_instance(editor_xr_viewport_id_)) {
            return Object::cast_to<Viewport>(obj);
        }
    }
    return nullptr;
}

void IdeamXRSessionCoordinator::set_editor_xr_viewport(Viewport *p_viewport) {
    editor_xr_viewport_id_ = p_viewport ? ObjectID(p_viewport->get_instance_id()) : ObjectID();
}

Viewport *IdeamXRSessionCoordinator::get_editor_xr_viewport() const {
    return _resolve_editor_xr_viewport();
}

void IdeamXRSessionCoordinator::set_allow_editor_vr_during_monitor_playtest(bool p_allow) {
    allow_editor_vr_during_monitor_playtest_ = p_allow;
}

void IdeamXRSessionCoordinator::set_reclaim_delay_sec(float p_seconds) {
    reclaim_delay_sec_ = std::clamp(p_seconds, 0.05f, 5.0f);
}

void IdeamXRSessionCoordinator::set_max_reclaim_retries(int32_t p_retries) {
    max_reclaim_retries_ = std::clamp(p_retries, 1, 60);
}

void IdeamXRSessionCoordinator::set_vr_recommended_memory_scale(float p_scale) {
    vr_recommended_memory_scale_ = std::clamp(p_scale, 0.1f, 1.0f);
}

bool IdeamXRSessionCoordinator::_try_initialize_editor_openxr() {
    XRServer *xrs = XRServer::get_singleton();
    if (!xrs) {
        return false;
    }

    Ref<XRInterface> openxr = xrs->find_interface("OpenXR");
    if (openxr.is_null()) {
        UtilityFunctions::push_warning("IdeamXRSessionCoordinator: OpenXR interface not found.");
        return false;
    }

    if (!openxr->is_initialized() && !openxr->initialize()) {
        return false;
    }

    if (DisplayServer *ds = DisplayServer::get_singleton()) {
        if (!cached_vsync_mode_) {
            original_vsync_mode_ = static_cast<int32_t>(ds->window_get_vsync_mode(0));
            cached_vsync_mode_ = true;
        }
        ds->window_set_vsync_mode(DisplayServer::VSYNC_DISABLED, 0);
    }

    if (Viewport *vp = _resolve_editor_xr_viewport()) {
        vp->set_use_xr(true);
    }

    return true;
}

void IdeamXRSessionCoordinator::_teardown_editor_openxr() {
    if (Viewport *vp = _resolve_editor_xr_viewport()) {
        vp->set_use_xr(false);
    }

    if (XRServer *xrs = XRServer::get_singleton()) {
        Ref<XRInterface> openxr = xrs->find_interface("OpenXR");
        if (openxr.is_valid() && openxr->is_initialized()) {
            openxr->uninitialize();
        }
    }

    if (cached_vsync_mode_) {
        if (DisplayServer *ds = DisplayServer::get_singleton()) {
            ds->window_set_vsync_mode(static_cast<DisplayServer::VSyncMode>(original_vsync_mode_), 0);
        }
        cached_vsync_mode_ = false;
    }
}

bool IdeamXRSessionCoordinator::begin_editor_vr_session(Viewport *p_override_viewport) {
    if (p_override_viewport) {
        set_editor_xr_viewport(p_override_viewport);
    }
    if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
        return true;
    }
    if (state_ == XR_STATE_PLAYTEST_OWNED_VR) {
        UtilityFunctions::push_warning("IdeamXRSessionCoordinator: Cannot start Editor VR while playtest owns OpenXR.");
        return false;
    }
    if (state_ == XR_STATE_PLAYTEST_MONITOR_ONLY && !allow_editor_vr_during_monitor_playtest_) {
        UtilityFunctions::push_warning(
            "IdeamXRSessionCoordinator: Playtest is active on monitor; enable allow_editor_vr_during_monitor_playtest "
            "or call reclaim_editor_vr_during_monitor_playtest() to override."
        );
        return false;
    }

    if (!_try_initialize_editor_openxr()) {
        return false;
    }

    _set_state(XR_STATE_EDITOR_VR_ACTIVE);
    emit_signal("vr_memory_scale_recommended", vr_recommended_memory_scale_);
    emit_signal("editor_vr_started");
    return true;
}

void IdeamXRSessionCoordinator::end_editor_vr_session() {
    if (state_ != XR_STATE_EDITOR_VR_ACTIVE) {
        return;
    }

    _teardown_editor_openxr();
    _set_state(XR_STATE_IDLE_DESKTOP);
    emit_signal("vr_memory_scale_recommended", 1.0f);
    emit_signal("editor_vr_ended");
}

bool IdeamXRSessionCoordinator::toggle_editor_vr_session() {
    if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
        end_editor_vr_session();
        return false;
    }
    return begin_editor_vr_session();
}

void IdeamXRSessionCoordinator::save_editor_vr_snapshot(
    const Transform3D &p_rig_transform,
    const Dictionary &p_workspace_state
) {
    saved_rig_transform_ = p_rig_transform;
    saved_workspace_state_ = p_workspace_state.duplicate(true);
    has_saved_snapshot_ = true;
}

Dictionary IdeamXRSessionCoordinator::get_saved_editor_vr_snapshot() const {
    Dictionary d;
    d["has_snapshot"] = has_saved_snapshot_;
    d["rig_transform"] = saved_rig_transform_;
    d["workspace_state"] = saved_workspace_state_;
    return d;
}

void IdeamXRSessionCoordinator::clear_saved_editor_vr_snapshot() {
    has_saved_snapshot_ = false;
    saved_rig_transform_ = Transform3D();
    saved_workspace_state_.clear();
}

bool IdeamXRSessionCoordinator::prepare_for_playtest_launch() {
    // Called synchronously before the child game process starts.
    if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
        resume_editor_vr_after_playtest_ = true;
        emit_signal("editor_vr_snapshot_requested");
        _teardown_editor_openxr();
        _set_state(XR_STATE_HANDING_OFF_TO_PLAYTEST);
        emit_signal("editor_vr_ended");
        return true;
    }
    return false;
}

void IdeamXRSessionCoordinator::notify_playtest_session_started(int32_t p_session_id) {
    active_playtest_session_id_ = p_session_id;
    if (state_ == XR_STATE_HANDING_OFF_TO_PLAYTEST || state_ == XR_STATE_IDLE_DESKTOP) {
        // Default to monitor-only until the playtest reports ideam_vr:xr_state_changed(true).
        _set_state(XR_STATE_PLAYTEST_MONITOR_ONLY);
    }
}

void IdeamXRSessionCoordinator::notify_playtest_xr_state_changed(bool p_is_immersive) {
    if (p_is_immersive) {
        if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
            resume_editor_vr_after_playtest_ = true;
            emit_signal("editor_vr_snapshot_requested");
            _teardown_editor_openxr();
            emit_signal("editor_vr_ended");
        }
        _set_state(XR_STATE_PLAYTEST_OWNED_VR);
    } else if (is_playtest_active()) {
        // Keep headset reserved for quick playtest switch back to immersive mode unless overridden.
        _set_state(XR_STATE_PLAYTEST_MONITOR_ONLY);
    }
}

bool IdeamXRSessionCoordinator::handle_playtest_headset_request(int32_t p_session_id) {
    active_playtest_session_id_ = p_session_id;
    if (state_ == XR_STATE_EDITOR_VR_ACTIVE) {
        resume_editor_vr_after_playtest_ = true;
        emit_signal("editor_vr_snapshot_requested");
        _teardown_editor_openxr();
        emit_signal("editor_vr_ended");
    }
    _set_state(XR_STATE_PLAYTEST_OWNED_VR);
    emit_signal("headset_released_for_playtest", p_session_id);
    return true;
}

void IdeamXRSessionCoordinator::notify_playtest_session_stopped(int32_t p_session_id) {
    if (active_playtest_session_id_ != -1 && active_playtest_session_id_ != p_session_id) {
        return;
    }
    active_playtest_session_id_ = -1;

    if (resume_editor_vr_after_playtest_) {
        reclaim_timer_ = reclaim_delay_sec_;
        reclaim_attempts_ = 0;
        _set_state(XR_STATE_RECLAIMING_EDITOR_VR);
    } else {
        _set_state(XR_STATE_IDLE_DESKTOP);
    }
}

bool IdeamXRSessionCoordinator::reclaim_editor_vr_during_monitor_playtest() {
    if (state_ != XR_STATE_PLAYTEST_MONITOR_ONLY) {
        return false;
    }
    if (!_try_initialize_editor_openxr()) {
        return false;
    }

    _set_state(XR_STATE_EDITOR_VR_ACTIVE);
    emit_signal("vr_memory_scale_recommended", vr_recommended_memory_scale_);
    emit_signal("editor_vr_started");
    return true;
}

void IdeamXRSessionCoordinator::_process(double p_delta) {
    if (state_ != XR_STATE_RECLAIMING_EDITOR_VR) {
        return;
    }

    reclaim_timer_ -= static_cast<float>(p_delta);
    if (reclaim_timer_ > 0.0f) {
        return;
    }

    reclaim_attempts_++;
    if (_try_initialize_editor_openxr()) {
        resume_editor_vr_after_playtest_ = false;
        _set_state(XR_STATE_EDITOR_VR_ACTIVE);
        emit_signal("vr_memory_scale_recommended", vr_recommended_memory_scale_);
        emit_signal("editor_vr_started");
        emit_signal("editor_vr_restored", get_saved_editor_vr_snapshot());
        return;
    }

    if (reclaim_attempts_ >= max_reclaim_retries_) {
        resume_editor_vr_after_playtest_ = false;
        _set_state(XR_STATE_IDLE_DESKTOP);
        emit_signal("vr_memory_scale_recommended", 1.0f);
        emit_signal("editor_vr_reclaim_failed");
        UtilityFunctions::push_warning(
            "IdeamXRSessionCoordinator: Failed to reclaim OpenXR session after playtest exit."
        );
        return;
    }

    reclaim_timer_ = reclaim_retry_interval_sec_;
}

} // namespace ideam::godot_ext

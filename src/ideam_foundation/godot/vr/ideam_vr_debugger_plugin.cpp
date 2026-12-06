#ifdef TOOLS_ENABLED

#include "godot/vr/ideam_vr_debugger_plugin.h"
#include "godot/vr/ideam_xr_session_coordinator.h"

#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

void IdeamVRDebuggerPlugin::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_session_started", "session_id"), &IdeamVRDebuggerPlugin::_on_session_started);
    ClassDB::bind_method(D_METHOD("_on_session_stopped", "session_id"), &IdeamVRDebuggerPlugin::_on_session_stopped);
    ClassDB::bind_method(D_METHOD("send_headset_released", "session_id"), &IdeamVRDebuggerPlugin::send_headset_released);
}

bool IdeamVRDebuggerPlugin::_has_capture(const String &p_capture) const {
    return p_capture == "ideam_vr";
}

bool IdeamVRDebuggerPlugin::_capture(
    const String &p_message,
    const Array &p_data,
    int32_t p_session_id
) {
    IdeamXRSessionCoordinator *coord = IdeamXRSessionCoordinator::get_singleton();
    if (!coord) {
        return false;
    }

    if (p_message == "ideam_vr:xr_state_changed") {
        const bool is_immersive = p_data.size() > 0 && static_cast<bool>(p_data[0]);
        coord->notify_playtest_xr_state_changed(is_immersive);
        return true;
    }

    if (p_message == "ideam_vr:request_headset") {
        coord->handle_playtest_headset_request(p_session_id);
        send_headset_released(p_session_id);
        return true;
    }

    return false;
}

void IdeamVRDebuggerPlugin::_setup_session(int32_t p_session_id) {
    Ref<EditorDebuggerSession> session = get_session(p_session_id);
    if (session.is_null()) {
        return;
    }

    session->connect("started", Callable(this, "_on_session_started").bind(p_session_id));
    session->connect("stopped", Callable(this, "_on_session_stopped").bind(p_session_id));
}

void IdeamVRDebuggerPlugin::_on_session_started(int32_t p_session_id) {
    if (IdeamXRSessionCoordinator *coord = IdeamXRSessionCoordinator::get_singleton()) {
        coord->notify_playtest_session_started(p_session_id);
    }
}

void IdeamVRDebuggerPlugin::_on_session_stopped(int32_t p_session_id) {
    if (IdeamXRSessionCoordinator *coord = IdeamXRSessionCoordinator::get_singleton()) {
        coord->notify_playtest_session_stopped(p_session_id);
    }
}

void IdeamVRDebuggerPlugin::send_headset_released(int32_t p_session_id) {
    Ref<EditorDebuggerSession> session = get_session(p_session_id);
    if (session.is_valid() && session->is_active()) {
        Array payload;
        payload.push_back(true);
        session->send_message("ideam_vr:headset_released", payload);
    }
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

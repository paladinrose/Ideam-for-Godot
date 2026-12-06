#pragma once

/**
 * @file ideam_vr_debugger_plugin.h
 * @brief Editor-side debugger IPC bridge coordinating OpenXR headset handoffs with playtest sessions.
 *
 * Listens on the `ideam_vr` debugger message namespace for playtest session start/stop
 * lifecycle events and immersive mode transitions (`ideam_vr:xr_state_changed`,
 * `ideam_vr:request_headset`), delegating ownership transitions to `IdeamXRSessionCoordinator`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/editor_debugger_plugin.hpp>
#include <godot_cpp/classes/editor_debugger_session.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief `EditorDebuggerPlugin` managing `ideam_vr:*` IPC between the Godot Editor and child playtests.
 */
class IDEAM_FOUNDATION_API IdeamVRDebuggerPlugin : public godot::EditorDebuggerPlugin {
    GDCLASS(IdeamVRDebuggerPlugin, godot::EditorDebuggerPlugin)

private:
    void _on_session_started(int32_t p_session_id);
    void _on_session_stopped(int32_t p_session_id);

protected:
    static void _bind_methods();

public:
    IdeamVRDebuggerPlugin() = default;
    ~IdeamVRDebuggerPlugin() override = default;

    /** @brief Returns `true` when `p_capture` equals `"ideam_vr"`. */
    bool _has_capture(const godot::String &p_capture) const override;

    /** @brief Handles incoming `ideam_vr:xr_state_changed` and `ideam_vr:request_headset` messages. */
    bool _capture(
        const godot::String &p_message,
        const godot::Array &p_data,
        int32_t p_session_id
    ) override;

    /** @brief Connects `started` and `stopped` lifecycle signals for `p_session_id`. */
    void _setup_session(int32_t p_session_id) override;

    /** @brief Sends `ideam_vr:headset_released` confirmation back to playtest `p_session_id`. */
    void send_headset_released(int32_t p_session_id);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

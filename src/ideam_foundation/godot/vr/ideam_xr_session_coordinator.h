#pragma once

/**
 * @file ideam_xr_session_coordinator.h
 * @brief OpenXR ownership and playtest handoff coordinator for editor and runtime VR workflows.
 *
 * Manages the single-process OpenXR ownership lifecycle across Godot Editor VR editing and
 * child playtest sessions (including runtime immersive <-> windowed switching):
 * `IDLE_DESKTOP -> EDITOR_VR_ACTIVE -> HANDING_OFF_TO_PLAYTEST ->`
 * `PLAYTEST_OWNED_VR / PLAYTEST_MONITOR_ONLY -> RECLAIMING_EDITOR_VR -> EDITOR_VR_ACTIVE`.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated and processed on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Ownership state machine for OpenXR headset arbitration between Editor and playtest.
 */
enum XRSessionOwnerState : int32_t {
    XR_STATE_IDLE_DESKTOP            = 0, ///< Flat desktop editing; OpenXR not held.
    XR_STATE_EDITOR_VR_ACTIVE        = 1, ///< Godot Editor process owns the OpenXR session.
    XR_STATE_HANDING_OFF_TO_PLAYTEST = 2, ///< Editor released OpenXR synchronously before playtest launch.
    XR_STATE_PLAYTEST_OWNED_VR       = 3, ///< Child playtest process owns OpenXR.
    XR_STATE_PLAYTEST_MONITOR_ONLY   = 4, ///< Playtest active on monitor (headset reserved by default).
    XR_STATE_RECLAIMING_EDITOR_VR    = 5  ///< Playtest exited; settling and reclaiming OpenXR for Editor.
};

/**
 * @brief Coordinates Editor OpenXR sessions, playtest handoffs, snapshots, and reclaim retries.
 */
class IDEAM_FOUNDATION_API IdeamXRSessionCoordinator : public godot::Node {
    GDCLASS(IdeamXRSessionCoordinator, godot::Node)

private:
    static IdeamXRSessionCoordinator *singleton_;

    XRSessionOwnerState state_ = XR_STATE_IDLE_DESKTOP;
    godot::ObjectID editor_xr_viewport_id_;
    int32_t original_vsync_mode_ = 1; // DisplayServer::VSYNC_ENABLED
    bool cached_vsync_mode_ = false;

    // --- Playtest Handoff State ---
    bool resume_editor_vr_after_playtest_ = false;
    bool allow_editor_vr_during_monitor_playtest_ = false;
    int32_t active_playtest_session_id_ = -1;

    // --- Reclaim Settle & Retry State ---
    float reclaim_delay_sec_ = 0.45f;
    float reclaim_retry_interval_sec_ = 0.25f;
    int32_t max_reclaim_retries_ = 12;
    float reclaim_timer_ = 0.0f;
    int32_t reclaim_attempts_ = 0;

    // --- Snapshot for Seamless Post-Playtest Restoration ---
    bool has_saved_snapshot_ = false;
    godot::Transform3D saved_rig_transform_;
    godot::Dictionary saved_workspace_state_;

    // --- Optional VR Memory Budget Recommendation (Hooks into MemoryManagerDOD) ---
    float vr_recommended_memory_scale_ = 0.65f;

    void _set_state(XRSessionOwnerState p_new_state);
    [[nodiscard]] godot::Viewport *_resolve_editor_xr_viewport() const;
    bool _try_initialize_editor_openxr();
    void _teardown_editor_openxr();

protected:
    static void _bind_methods();

public:
    IdeamXRSessionCoordinator();
    ~IdeamXRSessionCoordinator() override;

    /** @brief Returns the active `IdeamXRSessionCoordinator` singleton, or `nullptr` if none. */
    static IdeamXRSessionCoordinator *get_singleton() { return singleton_; }

    void _enter_tree() override;
    void _exit_tree() override;
    void _process(double p_delta) override;

    // --- Configuration Properties ---

    /** @brief Sets the `Viewport` bound to Editor OpenXR rendering. */
    void set_editor_xr_viewport(godot::Viewport *p_viewport);
    /** @brief Returns the `Viewport` bound to Editor OpenXR rendering, or `nullptr`. */
    [[nodiscard]] godot::Viewport *get_editor_xr_viewport() const;

    /** @brief Enables or disables Editor VR startup while a monitor-only playtest is running. */
    void set_allow_editor_vr_during_monitor_playtest(bool p_allow);
    /** @brief Returns `true` if Editor VR is allowed during monitor-only playtest sessions. */
    [[nodiscard]] bool get_allow_editor_vr_during_monitor_playtest() const noexcept {
        return allow_editor_vr_during_monitor_playtest_;
    }

    /** @brief Sets the initial settle delay in seconds before reclaiming OpenXR after playtest exit. */
    void set_reclaim_delay_sec(float p_seconds);
    /** @brief Returns the post-playtest OpenXR reclaim settle delay in seconds. */
    [[nodiscard]] float get_reclaim_delay_sec() const noexcept { return reclaim_delay_sec_; }

    /** @brief Sets the maximum number of OpenXR reclaim attempts after playtest exit. */
    void set_max_reclaim_retries(int32_t p_retries);
    /** @brief Returns the maximum number of OpenXR reclaim attempts. */
    [[nodiscard]] int32_t get_max_reclaim_retries() const noexcept { return max_reclaim_retries_; }

    /** @brief Sets the memory scale factor emitted via `vr_memory_scale_recommended` when entering VR. */
    void set_vr_recommended_memory_scale(float p_scale);
    /** @brief Returns the recommended memory budget scale factor for VR sessions. */
    [[nodiscard]] float get_vr_recommended_memory_scale() const noexcept { return vr_recommended_memory_scale_; }

    /** @brief Returns the current `XRSessionOwnerState`. */
    [[nodiscard]] XRSessionOwnerState get_session_state() const noexcept { return state_; }
    /** @brief Returns `true` when the Editor currently owns the active OpenXR session. */
    [[nodiscard]] bool is_editor_vr_active() const noexcept { return state_ == XR_STATE_EDITOR_VR_ACTIVE; }
    /** @brief Returns `true` while a child playtest session is active or in handoff. */
    [[nodiscard]] bool is_playtest_active() const noexcept {
        return state_ == XR_STATE_HANDING_OFF_TO_PLAYTEST ||
               state_ == XR_STATE_PLAYTEST_OWNED_VR ||
               state_ == XR_STATE_PLAYTEST_MONITOR_ONLY;
    }

    // --- Editor VR Session Lifecycle ---

    /**
     * @brief Initializes OpenXR on the Editor viewport and transitions to `XR_STATE_EDITOR_VR_ACTIVE`.
     * @param p_override_viewport Optional viewport overriding `editor_xr_viewport`.
     * @return `true` if OpenXR initialized or was already active for the Editor.
     */
    bool begin_editor_vr_session(godot::Viewport *p_override_viewport = nullptr);

    /** @brief Tears down Editor OpenXR ownership and returns to `XR_STATE_IDLE_DESKTOP`. */
    void end_editor_vr_session();

    /**
     * @brief Toggles Editor VR session state.
     * @return `true` if Editor VR is active after the toggle.
     */
    bool toggle_editor_vr_session();

    // --- Pose & Diegetic Workspace Snapshot ---

    /**
     * @brief Captures the VR rig transform and workspace panel visibility for post-playtest restore.
     * @param p_rig_transform Global transform of the VR origin/rig.
     * @param p_workspace_state Optional dictionary of panel visibility and selection state.
     */
    void save_editor_vr_snapshot(
        const godot::Transform3D &p_rig_transform,
        const godot::Dictionary &p_workspace_state = godot::Dictionary()
    );

    /** @brief Returns a dictionary containing `has_snapshot`, `rig_transform`, and `workspace_state`. */
    [[nodiscard]] godot::Dictionary get_saved_editor_vr_snapshot() const;

    /** @brief Clears any stored Editor VR rig and workspace snapshot. */
    void clear_saved_editor_vr_snapshot();

    // --- Playtest Handoff Hooks ---

    /**
     * @brief Synchronously releases Editor OpenXR ownership before a child playtest process spawns.
     * @return `true` if Editor VR was active and handed off.
     */
    bool prepare_for_playtest_launch();

    /** @brief Marks playtest debugger session `p_session_id` as started. */
    void notify_playtest_session_started(int32_t p_session_id);

    /** @brief Updates state when the playtest toggles between immersive XR and windowed monitor mode. */
    void notify_playtest_xr_state_changed(bool p_is_immersive);

    /**
     * @brief Releases Editor OpenXR (if active) so playtest `p_session_id` can claim the headset.
     * @return `true` when the handoff succeeded.
     */
    bool handle_playtest_headset_request(int32_t p_session_id);

    /** @brief Marks playtest session `p_session_id` as stopped and schedules OpenXR reclaim if needed. */
    void notify_playtest_session_stopped(int32_t p_session_id);

    /**
     * @brief Manually reclaims Editor OpenXR while a playtest is running in monitor-only mode.
     * @return `true` if Editor OpenXR re-initialized successfully.
     */
    bool reclaim_editor_vr_during_monitor_playtest();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::XRSessionOwnerState);

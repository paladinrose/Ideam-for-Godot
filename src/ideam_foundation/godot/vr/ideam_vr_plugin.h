#pragma once

/**
 * @file ideam_vr_plugin.h
 * @brief Godot EditorPlugin hosting Editor OpenXR editing, spatial rig mirror, and playtest handoffs.
 *
 * Responsibilities:
 * - Hosts `IdeamXRSessionCoordinator` in the editor scene tree so OpenXR reclaim polling ticks cleanly.
 * - Registers `IdeamVRDebuggerPlugin` to coordinate headset ownership with child playtest sessions.
 * - Overrides `_build()` to synchronously release any active Editor OpenXR session before Godot
 *   spawns a child playtest process, preventing OS-level OpenXR contention.
 * - Lazily mounts a shared-`World3D` XR `Window` containing `IdeamVRSpatialRig3D`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/vr/ideam_vr_debugger_plugin.h"
#include "godot/vr/ideam_vr_spatial_rig_3d.h"
#include "godot/vr/ideam_xr_session_coordinator.h"

#include <godot_cpp/classes/editor_plugin.hpp>
#include <godot_cpp/classes/window.hpp>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin entry point for the Ideam XR/MR/VR workstation and playtest coordinator.
 */
class IDEAM_FOUNDATION_API IdeamVRPlugin : public godot::EditorPlugin {
    GDCLASS(IdeamVRPlugin, godot::EditorPlugin)

private:
    static IdeamVRPlugin *singleton_;

    IdeamXRSessionCoordinator *coordinator_ = nullptr;
    godot::Ref<IdeamVRDebuggerPlugin> vr_debugger_plugin_;
    godot::Window *editor_xr_window_ = nullptr;
    IdeamVRSpatialRig3D *editor_vr_rig_ = nullptr;

    void _ensure_editor_xr_host();
    void _sync_editor_world_3d();

    void _on_toggle_editor_vr_menu();

protected:
    static void _bind_methods();

public:
    IdeamVRPlugin();
    ~IdeamVRPlugin() override;

    /** @brief Returns the active `IdeamVRPlugin` singleton instance, or `nullptr`. */
    static IdeamVRPlugin *get_singleton() { return singleton_; }

    void _enter_tree() override;
    void _exit_tree() override;
    bool _build() override;

    /** @brief Returns the owned `IdeamXRSessionCoordinator`, or `nullptr` if outside the tree. */
    [[nodiscard]] IdeamXRSessionCoordinator *get_coordinator() const noexcept { return coordinator_; }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

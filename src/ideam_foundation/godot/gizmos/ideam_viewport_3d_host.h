#pragma once

/**
 * @file ideam_viewport_3d_host.h
 * @brief Reusable 3D studio `SubViewportContainer` host (`IdeamViewport3DHost`).
 *
 * Powers Context 2 (Custom Editor 3D SubViewport inside `ToolWorkspace`) and
 * Context 4 (Runtime Dedicated Avatar Creator / Character Modeler):
 * - Lazily owns an isolated `SubViewport` with dedicated `World3D`, studio
 *   `DirectionalLight3D`, and `WorldEnvironment`.
 * - Provides smooth orbit / pan / zoom `Camera3D` rig (RMB / MMB drag + scroll wheel).
 * - Hosts an embedded `IdeamGizmoSession` so any `IdeamGizmo` works identically inside
 *   the SubViewport with `ToolContext` undo/redo and `Theme3DResource` reskinning.
 *
 * @note Thread-safety: Creates and manipulates Godot scene nodes and `RenderingServer`
 *       viewports; call only on the Godot main thread.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo_backend.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/sub_viewport_container.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Studio 3D viewport container embedding an isolated `World3D`, orbit camera, and `IdeamGizmoSession`.
 */
class IDEAM_FOUNDATION_API IdeamViewport3DHost : public godot::SubViewportContainer {
    GDCLASS(IdeamViewport3DHost, godot::SubViewportContainer)

private:
    godot::SubViewport *sub_viewport_     = nullptr;
    godot::Node3D *stage_root_            = nullptr;
    godot::Camera3D *camera_              = nullptr;
    godot::DirectionalLight3D *key_light_ = nullptr;
    godot::WorldEnvironment *world_env_   = nullptr;
    IdeamGizmoSession *gizmo_session_     = nullptr;
    godot::Ref<ToolContext> pending_tool_context_;
    bool viewport_initialized_            = false;

    godot::Vector3 orbit_target_ = godot::Vector3(0.0f, 0.9f, 0.0f);
    real_t orbit_distance_       = static_cast<real_t>(3.2);
    real_t orbit_yaw_rad_        = static_cast<real_t>(0.35);
    real_t orbit_pitch_rad_      = static_cast<real_t>(-0.20);
    bool orbiting_               = false;
    bool panning_                = false;

    void _ensure_viewport_setup();
    void _update_camera_transform();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    IdeamViewport3DHost();
    ~IdeamViewport3DHost() override = default;

    /** @brief Routes GUI input to the embedded `IdeamGizmoSession` before orbit/pan/zoom handling. */
    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    /** @brief Attaches `p_context` to the host and its embedded `IdeamGizmoSession`. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    /** @brief Returns the attached `ToolContext`. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const;

    /** @brief Returns the owned `SubViewport`, lazily constructing the studio rig if needed. */
    [[nodiscard]] godot::SubViewport *get_sub_viewport();
    /** @brief Returns the `Node3D` stage root inside the `SubViewport`, lazily initializing if needed. */
    [[nodiscard]] godot::Node3D *get_stage_root();
    /** @brief Returns the studio orbit `Camera3D`, lazily initializing if needed. */
    [[nodiscard]] godot::Camera3D *get_camera();
    /** @brief Returns the embedded `IdeamGizmoSession`, lazily initializing if needed. */
    [[nodiscard]] IdeamGizmoSession *get_gizmo_session();

    /** @brief Sets the 3D focal point orbited by the studio camera. */
    void set_orbit_target(const godot::Vector3 &p_target);
    /** @brief Returns the 3D focal point orbited by the studio camera. */
    [[nodiscard]] godot::Vector3 get_orbit_target() const noexcept { return orbit_target_; }

    /** @brief Sets the clamped distance between the orbit camera and `orbit_target`. */
    void set_orbit_distance(real_t p_distance);
    /** @brief Returns the distance between the orbit camera and `orbit_target`. */
    [[nodiscard]] real_t get_orbit_distance() const noexcept { return orbit_distance_; }

    /** @brief Resets orbit target, distance, yaw, and pitch to studio defaults. */
    void reset_camera();

    /**
     * @brief Reparents `p_node` under `stage_root` and optionally binds it as the active gizmo target.
     * @param p_node Preview `Node3D` to attach (ignored if `nullptr`).
     * @param p_set_as_gizmo_target If `true`, sets `p_node` as the `IdeamGizmoSession` target.
     */
    void attach_preview_node(godot::Node3D *p_node, bool p_set_as_gizmo_target = true);
};

} // namespace ideam::godot_ext

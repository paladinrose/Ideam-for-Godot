#pragma once

/**
 * @file ideam_gizmo_backend.h
 * @brief Trans-environment gizmo rendering backends, input adapters, and unified `IdeamGizmoSession`.
 *
 * Provides:
 * - `IdeamGizmoBackend`: Abstract backend interface implemented by Editor and Runtime backends.
 * - `IdeamEditorGizmoAdapter` (`#ifdef TOOLS_ENABLED`): `godot::EditorNode3DGizmoPlugin` bridging
 *   any `IdeamGizmo` into Godot's 3D Editor Viewport.
 * - `IdeamViewportGizmoBackend`: Runtime-safe `Node3D` backend rendering `IdeamGizmoDrawList`
 *   via `RenderingServer` (`ImmediateMesh` + handle/mesh instances) into any `World3D`.
 * - `IdeamGizmoSession`: High-level `Node3D` session orchestrating registered `IdeamGizmo`s,
 *   unified redraw invalidation, target transform tracking, camera/spatial raycasting,
 *   modifier states, and `ToolContext` undo/redo dispatch.
 *
 * @note Thread-safety: All classes interact with Godot `Node3D`, `RenderingServer`, and
 *       `EditorNode3DGizmoPlugin` APIs and must only be accessed on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/gizmos/ideam_gizmo.h"
#include "godot/gizmos/ideam_gizmo_style_resolver.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/immediate_mesh.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_node3d_gizmo.hpp>
#include <godot_cpp/classes/editor_node3d_gizmo_plugin.hpp>
#endif

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Abstract backend contract implemented by Editor and Runtime Viewport gizmo backends.
 */
class IDEAM_FOUNDATION_API IdeamGizmoBackend {
public:
    virtual ~IdeamGizmoBackend() = default;

    /** @brief Assigns the `IdeamGizmoStyleResolver` used to style emitted draw commands. */
    virtual void set_style_resolver(const godot::Ref<IdeamGizmoStyleResolver> &p_resolver) = 0;
    /** @brief Requests a redraw from the backend. */
    virtual void request_redraw() = 0;
    /** @brief Returns `true` for the Godot Editor viewport backend, `false` for runtime viewports. */
    [[nodiscard]] virtual bool is_editor_backend() const noexcept = 0;
};

#ifdef TOOLS_ENABLED
/**
 * @brief Context 1 Backend — Bridges any `Ref<IdeamGizmo>` into Godot's 3D Editor Viewport.
 */
class IDEAM_FOUNDATION_API IdeamEditorGizmoAdapter
    : public godot::EditorNode3DGizmoPlugin
    , public IdeamGizmoBackend {
    GDCLASS(IdeamEditorGizmoAdapter, godot::EditorNode3DGizmoPlugin)

private:
    godot::Ref<IdeamGizmo> gizmo_;
    godot::Ref<IdeamGizmoStyleResolver> style_resolver_;
    bool handle_material_created_ = false;
    bool drag_active_             = false;
    int32_t active_handle_id_     = -1;
    uint64_t last_target_id_      = 0u;
    godot::BitField<godot::KeyModifierMask> last_modifiers_ = 0;

    void _ensure_initialized();
    void _disconnect_style_resolver();
    void _connect_style_resolver();
    void _on_gizmo_redraw_requested();

protected:
    static void _bind_methods();

public:
    IdeamEditorGizmoAdapter() = default;
    ~IdeamEditorGizmoAdapter() override;

    /** @brief Binds the `IdeamGizmo` instance adapted to the Godot 3D Editor Viewport. */
    void set_ideam_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo);
    /** @brief Returns the adapted `IdeamGizmo` instance. */
    [[nodiscard]] godot::Ref<IdeamGizmo> get_ideam_gizmo() const { return gizmo_; }

    /** @brief Assigns a custom `IdeamGizmoStyleResolver` (instantiates a default if null). */
    void set_style_resolver(const godot::Ref<IdeamGizmoStyleResolver> &p_resolver) override;
    /** @brief Returns the active `IdeamGizmoStyleResolver`, lazily initializing it if needed. */
    [[nodiscard]] godot::Ref<IdeamGizmoStyleResolver> get_style_resolver();

    /** @brief Marks the most recently drawn target `Node3D`'s editor gizmos dirty. */
    void request_redraw() override;
    [[nodiscard]] bool is_editor_backend() const noexcept override { return true; }

    /**
     * @brief Propagates Shift/Ctrl/Alt modifier transitions from `IdeamEditorPlugin::_forward_3d_gui_input()`.
     * @param p_camera Active editor viewport camera.
     * @param p_event Forwarded input event.
     * @param p_selected_node Currently selected `Node3D` in the editor scene.
     * @return `EditorPlugin::AfterGUIInput` status (`0` = `AFTER_GUI_INPUT_PASS`).
     */
    int32_t forward_3d_gui_input(
            godot::Camera3D *p_camera,
            const godot::Ref<godot::InputEvent> &p_event,
            godot::Node3D *p_selected_node);

    // --- godot::EditorNode3DGizmoPlugin overrides ---
    [[nodiscard]] bool _has_gizmo(godot::Node3D *p_for_node_3d) const override;
    [[nodiscard]] godot::String _get_gizmo_name() const override;
    [[nodiscard]] int32_t _get_priority() const override;

    void _redraw(const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo) override;
    [[nodiscard]] godot::String _get_handle_name(
            const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
            int32_t p_handle_id,
            bool p_secondary) const override;
    [[nodiscard]] godot::Variant _get_handle_value(
            const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
            int32_t p_handle_id,
            bool p_secondary) const override;
    void _set_handle(
            const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
            int32_t p_handle_id,
            bool p_secondary,
            godot::Camera3D *p_camera,
            const godot::Vector2 &p_screen_pos) override;
    void _commit_handle(
            const godot::Ref<godot::EditorNode3DGizmo> &p_gizmo,
            int32_t p_handle_id,
            bool p_secondary,
            const godot::Variant &p_restore,
            bool p_cancel) override;
};
#endif // TOOLS_ENABLED

/**
 * @brief Contexts 2, 3, and 4 Backend — Runtime-safe `RenderingServer` gizmo renderer and ray picker.
 */
class IDEAM_FOUNDATION_API IdeamViewportGizmoBackend
    : public godot::Node3D
    , public IdeamGizmoBackend {
    GDCLASS(IdeamViewportGizmoBackend, godot::Node3D)

private:
    struct PickableHandle {
        int32_t gizmo_index = 0;
        int32_t handle_id   = 0;
        godot::Vector3 world_pos;
        real_t world_radius = static_cast<real_t>(0.045);
        bool secondary      = false;
    };

    struct RenderedInstance {
        godot::RID instance_rid;
        godot::Ref<godot::Mesh> mesh_ref;
        godot::Ref<godot::Material> material_ref;
    };

    godot::Ref<IdeamGizmoStyleResolver> style_resolver_;
    GizmoDepthTestMode depth_test_override_ = DEPTH_TEST_OVERLAY;
    bool use_depth_test_override_           = false;

    std::vector<RenderedInstance> rendered_instances_;
    std::vector<PickableHandle> pickable_handles_;

    void _ensure_style_resolver();
    void _clear_rendered_instances();
    void _sync_instance_visibility();
    void _submit_draw_list(
            int32_t p_gizmo_index,
            const godot::Transform3D &p_target_xform,
            const IdeamGizmoDrawList &p_list);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    IdeamViewportGizmoBackend() = default;
    ~IdeamViewportGizmoBackend() override;

    /** @brief Sets the `IdeamGizmoStyleResolver` used for command styling (instantiates a default if null). */
    void set_style_resolver(const godot::Ref<IdeamGizmoStyleResolver> &p_resolver) override;
    /** @brief Returns the active `IdeamGizmoStyleResolver`, lazily instantiating it if needed. */
    [[nodiscard]] godot::Ref<IdeamGizmoStyleResolver> get_style_resolver();

    /** @brief Overrides depth-testing mode for all submitted commands when `p_enabled` is `true`. */
    void set_depth_test_override(bool p_enabled, GizmoDepthTestMode p_mode = DEPTH_TEST_DIEGETIC_WORLD);

    /** @brief Frees all rendered `RenderingServer` instances and clears pickable handles for a new frame. */
    void begin_frame();

    /**
     * @brief Submits `p_list` transformed by `p_target_xform` into the current `World3D` scenario.
     * @param p_gizmo_index Owning gizmo index within the session.
     * @param p_target_xform World transform of the target `Node3D`.
     * @param p_list Command buffer built by `IdeamGizmo::build_draw_list()`.
     */
    void append_draw_list(
            int32_t p_gizmo_index,
            const godot::Transform3D &p_target_xform,
            const IdeamGizmoDrawList &p_list);

    /**
     * @brief Picks the closest handle intersected by `p_ray` using a ray-to-sphere test.
     * @param p_ray World-space ray to test.
     * @param r_gizmo_index Output index of the hit gizmo.
     * @param r_handle_id Output ID of the hit handle.
     * @param p_pick_radius_scale Hit-radius multiplier (`>= 1.0`).
     * @return `true` if a handle was hit.
     */
    [[nodiscard]] bool pick_handle(
            const GizmoRay &p_ray,
            int32_t &r_gizmo_index,
            int32_t &r_handle_id,
            real_t p_pick_radius_scale = static_cast<real_t>(1.65)) const;

    /** @brief Emits `redraw_requested` to notify an owning `IdeamGizmoSession`. */
    void request_redraw() override;
    [[nodiscard]] bool is_editor_backend() const noexcept override { return false; }
};

/**
 * @brief High-level runtime & SubViewport gizmo session coordinating registered `IdeamGizmo`s,
 *        unified redraw invalidation, target binding, ray picking, modifier states, and undo/redo.
 */
class IDEAM_FOUNDATION_API IdeamGizmoSession : public godot::Node3D {
    GDCLASS(IdeamGizmoSession, godot::Node3D)

private:
    godot::Ref<ToolContext> tool_context_;
    godot::Ref<IdeamGizmoStyleResolver> style_resolver_;
    IdeamViewportGizmoBackend *backend_ = nullptr;
    uint64_t backend_id_                = 0u;
    std::vector<godot::Ref<IdeamGizmo>> gizmos_;

    uint64_t target_node_id_ = 0u;
    uint64_t camera_node_id_ = 0u;
    godot::StringName active_tool_mode_;
    bool diegetic_depth_test_ = false;

    bool redraw_dirty_           = true;
    bool has_last_target_xform_  = false;
    godot::Transform3D last_target_xform_;

    int32_t hovered_gizmo_   = -1;
    int32_t hovered_handle_  = -1;
    bool is_dragging_        = false;
    int32_t drag_gizmo_      = -1;
    int32_t drag_handle_     = -1;
    godot::Vector2 press_screen_pos_;
    bool drag_moved_         = false;
    godot::BitField<godot::KeyModifierMask> modifiers_ = 0;

    void _ensure_backend();
    [[nodiscard]] IdeamViewportGizmoBackend *_resolve_backend() const;
    [[nodiscard]] godot::Node3D *_resolve_target() const;
    [[nodiscard]] godot::Camera3D *_resolve_camera() const;
    void _on_gizmo_redraw_requested();
    void _on_theme_3d_changed(const godot::Ref<Theme3DResource> &p_theme_3d);

    bool _begin_drag(
            godot::Node3D *p_target,
            int32_t p_gizmo_idx,
            int32_t p_handle_id,
            const GizmoRay &p_ray,
            bool p_has_screen_pos,
            const godot::Vector2 &p_screen_pos);
    bool _update_drag(godot::Node3D *p_target, const GizmoRay &p_ray);
    bool _commit_drag(godot::Node3D *p_target, bool p_cancel, bool p_allow_click);
    bool _update_hover(const GizmoRay &p_ray, real_t p_pick_radius_scale);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    IdeamGizmoSession();
    ~IdeamGizmoSession() override;

    /** @brief Binds the shared `ToolContext`, synchronizing `Theme3DResource` and undo/redo. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    /** @brief Returns the active `ToolContext`. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    /** @brief Sets the target `Node3D` manipulated by gizmos in this session. */
    void set_target_node(godot::Node3D *p_target);
    /** @brief Returns the active target `Node3D`, or `nullptr` if invalid/unset. */
    [[nodiscard]] godot::Node3D *get_target_node() const { return _resolve_target(); }

    /** @brief Sets an explicit `Camera3D` used for ray projection (falls back to viewport camera). */
    void set_camera(godot::Camera3D *p_camera);
    /** @brief Returns the explicit or viewport `Camera3D`. */
    [[nodiscard]] godot::Camera3D *get_camera() const { return _resolve_camera(); }

    /** @brief Propagates the active tool mode identifier to all registered gizmos. */
    void set_active_tool_mode(const godot::StringName &p_mode);
    /** @brief Returns the active tool mode identifier. */
    [[nodiscard]] godot::StringName get_active_tool_mode() const { return active_tool_mode_; }

    /** @brief Toggles world-integrated depth testing vs. X-ray overlay rendering. */
    void set_diegetic_depth_test(bool p_enabled);
    /** @brief Returns `true` when diegetic depth-tested rendering is enabled. */
    [[nodiscard]] bool is_diegetic_depth_test_enabled() const noexcept { return diegetic_depth_test_; }

    /** @brief Returns the session's `IdeamGizmoStyleResolver`, lazily creating backend state if needed. */
    [[nodiscard]] godot::Ref<IdeamGizmoStyleResolver> get_style_resolver();
    /** @brief Returns the owned `IdeamViewportGizmoBackend`, lazily creating it if needed. */
    [[nodiscard]] IdeamViewportGizmoBackend *get_backend();

    /** @brief Registers `p_gizmo` with this session and connects its `redraw_requested` signal. */
    void add_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo);
    /** @brief Unregisters `p_gizmo` from this session. */
    void remove_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo);
    /** @brief Unregisters all gizmos and clears any rendered geometry. */
    void clear_gizmos();

    /** @brief Canonical redraw invalidation entry point marking the session dirty for rebuild. */
    void request_redraw();
    /** @brief Compatibility alias forwarding to `request_redraw()`. */
    void mark_dirty() { request_redraw(); }
    /** @brief Returns `true` if a gizmo rebuild is pending. */
    [[nodiscard]] bool is_redraw_dirty() const noexcept { return redraw_dirty_; }

    /** @brief Immediately rebuilds and submits draw lists for all active gizmos. */
    void rebuild_gizmos_now();

    /**
     * @brief Routes a Godot `InputEvent` (mouse picking/dragging, modifier transitions, Escape, Ctrl+Z/Y).
     * @param p_event Incoming input event.
     * @return `true` if the event was consumed by a gizmo handle or shortcut.
     */
    bool handle_input_event(const godot::Ref<godot::InputEvent> &p_event);

    /**
     * @brief Trans-environment 3D world-ray entry point for spatial/XR controllers.
     * @param p_ray_origin World-space ray origin.
     * @param p_ray_dir World-space ray direction.
     * @param p_trigger_pressed `true` while the controller trigger is held.
     * @param p_trigger_just_pressed `true` on the frame the trigger was pressed.
     * @param p_trigger_just_released `true` on the frame the trigger was released.
     * @return `true` if the ray hovered, dragged, or committed a gizmo handle.
     */
    bool handle_spatial_ray(
            const godot::Vector3 &p_ray_origin,
            const godot::Vector3 &p_ray_dir,
            bool p_trigger_pressed,
            bool p_trigger_just_pressed,
            bool p_trigger_just_released);
};

} // namespace ideam::godot_ext

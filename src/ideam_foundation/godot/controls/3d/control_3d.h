#pragma once

/**
 * @file control_3d.h
 * @brief Lightweight 3D diegetic UI panel (`Node3D`) backed by `UIAtlasSubViewport`.
 *
 * Projects any Godot 2D `Control` onto a flat quad, a curved VR ergonomic arc
 * (`curvature_radians`), or an arbitrary custom `Mesh` from `Control3DTheme`.
 * Uses GPU `instance uniform vec4 atlas_uv_rect` so atlas repacks require zero mesh rebuilds.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/3d/control_3d_theme.h"
#include "godot/controls/3d/ui_atlas_subviewport.h"

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief World-space 3D diegetic UI panel projecting a 2D `Control` via a shared `UIAtlasSubViewport`.
 */
class IDEAM_FOUNDATION_API Control3D : public godot::Node3D {
    GDCLASS(Control3D, godot::Node3D)

private:
    godot::ObjectID atlas_viewport_id_;
    godot::ObjectID bound_control_id_;
    bool restore_control_on_release_ = false;

    godot::Ref<Control3DTheme> theme_3d_;
    godot::Vector2 panel_size_ = godot::Vector2(0.8f, 0.5f);
    float curvature_radians_ = 0.0f;
    int32_t curve_segments_ = 16;
    uint32_t collision_layer_ = 1u << 19;

    godot::MeshInstance3D *mesh_instance_ = nullptr;
    godot::Area3D *hit_area_ = nullptr;
    godot::CollisionShape3D *hit_shape_ = nullptr;

    bool is_hovered_ = false;
    bool is_pressed_ = false;
    godot::Vector2 last_local_uv_ = godot::Vector2(0.5f, 0.5f);

    void _ensure_internal_nodes();
    void _rebuild_panel_mesh_and_collider();
    void _apply_theme_3d();
    void _on_atlas_repacked();
    void _on_theme_changed();

    [[nodiscard]] UIAtlasSubViewport *_resolve_atlas() const;
    [[nodiscard]] godot::Control *_resolve_control() const;
    [[nodiscard]] godot::Vector2 _world_hit_to_local_uv(const godot::Vector3 &p_world_hit) const;

protected:
    static void _bind_methods();

public:
    Control3D() = default;
    ~Control3D() override;

    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Binds this panel to a shared `UIAtlasSubViewport`. */
    void set_atlas_viewport(UIAtlasSubViewport *p_atlas);
    /** @brief Returns the currently bound `UIAtlasSubViewport`, or `nullptr`. */
    [[nodiscard]] UIAtlasSubViewport *get_atlas_viewport() const { return _resolve_atlas(); }

    /** @brief Binds a 2D `Control` to render onto this 3D panel via the atlas. */
    void set_bound_control(godot::Control *p_control);
    /** @brief Returns the currently bound 2D `Control`, or `nullptr`. */
    [[nodiscard]] godot::Control *get_bound_control() const { return _resolve_control(); }

    /** @brief Controls whether `bound_control` is restored to its original parent when unbound/destroyed. */
    void set_restore_control_on_release(bool p_restore);
    /** @brief Returns `true` if `bound_control` is restored to its original parent on release. */
    [[nodiscard]] bool get_restore_control_on_release() const noexcept { return restore_control_on_release_; }

    /** @brief Assigns a `Control3DTheme` controlling 2D theme, custom mesh, tints, and blend shapes. */
    void set_theme_3d(const godot::Ref<Control3DTheme> &p_theme);
    /** @brief Returns the active `Control3DTheme`. */
    [[nodiscard]] godot::Ref<Control3DTheme> get_theme_3d() const { return theme_3d_; }

    /** @brief Sets physical panel dimensions `(width, height)` in meters (clamped to `>= 0.05`). */
    void set_panel_size(const godot::Vector2 &p_size);
    /** @brief Returns physical panel dimensions in meters. */
    [[nodiscard]] godot::Vector2 get_panel_size() const noexcept { return panel_size_; }

    /** @brief Sets cylindrical VR arc curvature in radians (`0` = flat quad, clamped `[0, pi]`). */
    void set_curvature_radians(float p_radians);
    /** @brief Returns cylindrical arc curvature in radians. */
    [[nodiscard]] float get_curvature_radians() const noexcept { return curvature_radians_; }

    /** @brief Sets the 3D physics collision layer bitmask for pointer raycasts. */
    void set_ui_collision_layer(uint32_t p_layer);
    /** @brief Returns the 3D physics collision layer bitmask. */
    [[nodiscard]] uint32_t get_ui_collision_layer() const noexcept { return collision_layer_; }

    /** @brief Returns the internal `Area3D` hit receiver, or `nullptr` prior to `_ready()`. */
    [[nodiscard]] godot::Area3D *get_hit_area() const noexcept { return hit_area_; }
    /** @brief Returns the internal `MeshInstance3D`, or `nullptr` prior to `_ready()`. */
    [[nodiscard]] godot::MeshInstance3D *get_mesh_instance() const noexcept { return mesh_instance_; }

    /** @brief Pushes the bound control's normalized UV rect into `instance uniform atlas_uv_rect`. */
    void sync_atlas_uv_uniform();

    /**
     * @brief Processes a 3D pointer interaction event and forwards it to the bound `UIAtlasSubViewport`.
     * @param p_event_type Interaction event type.
     * @param p_world_hit World-space ray intersection point on this panel.
     * @param p_world_origin World-space ray origin.
     * @param p_button_index Mouse button index (`1` = left).
     */
    void handle_pointer_event(
        SpatialPointerEventType p_event_type,
        const godot::Vector3 &p_world_hit,
        const godot::Vector3 &p_world_origin,
        int32_t p_button_index = 1
    );
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file spatial_pointer_3d.h
 * @brief Unified trans-environment 3D raycaster and poke pointer for `Control3D` panels.
 *
 * Casts a 3D laser ray along `-Z` (or from a desktop `Camera3D` mouse ray) against `Control3D`
 * `Area3D` surfaces with drag-target locking so sliders never drop mid-drag, supports direct
 * fingertip poke mode (`enable_direct_poke` + `poke_radius`), and exposes `is_hitting_ui()`
 * so `IdeamGizmoSession` yields cleanly to UI panels.
 *
 * @note Thread-safety: Scene-tree Node; must be updated and queried on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/3d/control_3d.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Trans-environment 3D pointer driving `Control3D` hover, press, drag, and poke events.
 */
class IDEAM_FOUNDATION_API SpatialPointer3D : public godot::Node3D {
    GDCLASS(SpatialPointer3D, godot::Node3D)

private:
    float max_distance_ = 12.0f;
    uint32_t ui_collision_mask_ = 1u << 19;
    bool pointer_enabled_ = true;
    bool show_laser_beam_ = true;

    bool enable_direct_poke_ = false;
    float poke_radius_ = 0.025f;

    godot::ObjectID hovered_control_id_;
    godot::ObjectID locked_control_id_;
    godot::Vector3 last_hit_point_;
    godot::Vector3 last_ray_origin_;
    bool has_hit_ = false;
    int32_t active_button_id_ = 1;

    godot::MeshInstance3D *beam_mesh_ = nullptr;
    godot::MeshInstance3D *reticle_mesh_ = nullptr;

    void _ensure_visuals();
    void _update_visuals(const godot::Vector3 &p_origin, const godot::Vector3 &p_dir, float p_hit_dist, bool p_hit);
    [[nodiscard]] Control3D *_raycast_control_3d(
        const godot::Vector3 &p_origin,
        const godot::Vector3 &p_dir,
        godot::Vector3 &r_hit_point
    ) const;
    void _process_ray(const godot::Vector3 &p_origin, const godot::Vector3 &p_dir);

protected:
    static void _bind_methods();

public:
    SpatialPointer3D() = default;
    ~SpatialPointer3D() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Sets maximum laser raycast distance in meters (`[0.2, 100.0]`, clamped). */
    void set_max_distance(float p_dist);
    /** @brief Returns maximum laser raycast distance in meters. */
    [[nodiscard]] float get_max_distance() const noexcept { return max_distance_; }

    /** @brief Sets the 3D physics collision mask tested against `Control3D` `Area3D` nodes. */
    void set_ui_collision_mask(uint32_t p_mask);
    /** @brief Returns the 3D physics collision mask. */
    [[nodiscard]] uint32_t get_ui_collision_mask() const noexcept { return ui_collision_mask_; }

    /** @brief Enables or disables pointer raycasting and laser beam rendering. */
    void set_pointer_enabled(bool p_enabled);
    /** @brief Returns `true` when pointer raycasting is active. */
    [[nodiscard]] bool get_pointer_enabled() const noexcept { return pointer_enabled_; }

    /** @brief Shows or hides the laser beam and hit reticle meshes. */
    void set_show_laser_beam(bool p_show);
    /** @brief Returns `true` when the laser beam and hit reticle are visible. */
    [[nodiscard]] bool get_show_laser_beam() const noexcept { return show_laser_beam_; }

    /** @brief Switches ray length from `max_distance` to short-range `poke_radius` for wrist UI. */
    void set_enable_direct_poke(bool p_enable);
    /** @brief Returns `true` when direct-poke range limiting is active. */
    [[nodiscard]] bool get_enable_direct_poke() const noexcept { return enable_direct_poke_; }

    /** @brief Sets the short-range poke reach in meters (`[0.005, 0.15]`, clamped). */
    void set_poke_radius(float p_radius);
    /** @brief Returns the short-range poke reach in meters. */
    [[nodiscard]] float get_poke_radius() const noexcept { return poke_radius_; }

    /** @brief Dispatches a button press and locks the currently hovered `Control3D` until release. */
    void press_button(int32_t p_button_id = 1);
    /** @brief Dispatches a button release and clears any locked drag target. */
    void release_button(int32_t p_button_id = 1);
    /** @brief Casts a pointer ray from a desktop `Camera3D` through `p_screen_pos`. */
    void update_from_camera_mouse(godot::Camera3D *p_camera, const godot::Vector2 &p_screen_pos);

    /** @brief Returns `true` while hovering or dragging a `Control3D` panel. */
    [[nodiscard]] bool is_hitting_ui() const noexcept { return has_hit_ || locked_control_id_.is_valid(); }
    /** @brief Returns the currently hovered `Control3D`, or `nullptr`. */
    [[nodiscard]] Control3D *get_hovered_control() const;
    /** @brief Returns the last world-space ray intersection point. */
    [[nodiscard]] godot::Vector3 get_last_hit_point() const noexcept { return last_hit_point_; }
};

} // namespace ideam::godot_ext

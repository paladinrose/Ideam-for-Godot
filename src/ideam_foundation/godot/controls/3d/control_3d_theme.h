#pragma once

/**
 * @file control_3d_theme.h
 * @brief Tactile 3D UI theme resource pairing a Godot 2D `Theme` with 3D mesh, material, tint, and blend-shape states.
 *
 * @note Thread-safety: Resource mutations must occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

/**
 * @brief Resource defining 2D and 3D visual styling and interactive hover/press feedback for `Control3D` panels.
 */
class IDEAM_FOUNDATION_API Control3DTheme : public godot::Resource {
    GDCLASS(Control3DTheme, godot::Resource)

private:
    godot::Ref<godot::Theme> ui_theme_;
    godot::Ref<godot::Mesh> panel_mesh_;
    godot::Ref<godot::Material> override_material_;

    godot::Color idle_tint_    = godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
    godot::Color hover_tint_   = godot::Color(1.05f, 1.08f, 1.12f, 1.0f);
    godot::Color pressed_tint_ = godot::Color(0.92f, 0.96f, 1.0f, 1.0f);

    godot::Dictionary hover_blend_shapes_;
    godot::Dictionary pressed_blend_shapes_;
    float blend_transition_speed_ = 14.0f;

protected:
    static void _bind_methods();

public:
    Control3DTheme() = default;
    ~Control3DTheme() override = default;

    /** @brief Sets the 2D `Theme` applied to `Control`s hosted inside `Control3D`. */
    void set_ui_theme(const godot::Ref<godot::Theme> &p_theme);
    /** @brief Returns the 2D `Theme` applied to hosted `Control`s. */
    [[nodiscard]] godot::Ref<godot::Theme> get_ui_theme() const { return ui_theme_; }

    /** @brief Sets an optional custom 3D panel `Mesh` replacing the default quad/arc mesh. */
    void set_panel_mesh(const godot::Ref<godot::Mesh> &p_mesh);
    /** @brief Returns the custom 3D panel `Mesh`, if assigned. */
    [[nodiscard]] godot::Ref<godot::Mesh> get_panel_mesh() const { return panel_mesh_; }

    /** @brief Sets an optional `Material` override replacing the shared atlas shader material. */
    void set_override_material(const godot::Ref<godot::Material> &p_mat);
    /** @brief Returns the optional `Material` override. */
    [[nodiscard]] godot::Ref<godot::Material> get_override_material() const { return override_material_; }

    /** @brief Sets the shader `panel_tint` color used when idle. */
    void set_idle_tint(const godot::Color &p_color);
    /** @brief Returns the idle tint color. */
    [[nodiscard]] godot::Color get_idle_tint() const noexcept { return idle_tint_; }

    /** @brief Sets the shader `panel_tint` color used while hovered. */
    void set_hover_tint(const godot::Color &p_color);
    /** @brief Returns the hover tint color. */
    [[nodiscard]] godot::Color get_hover_tint() const noexcept { return hover_tint_; }

    /** @brief Sets the shader `panel_tint` color used while pressed. */
    void set_pressed_tint(const godot::Color &p_color);
    /** @brief Returns the pressed tint color. */
    [[nodiscard]] godot::Color get_pressed_tint() const noexcept { return pressed_tint_; }

    /** @brief Sets target blend-shape weights (`StringName -> float`) applied on hover. */
    void set_hover_blend_shapes(const godot::Dictionary &p_shapes);
    /** @brief Returns the hover blend-shape target dictionary. */
    [[nodiscard]] godot::Dictionary get_hover_blend_shapes() const { return hover_blend_shapes_; }

    /** @brief Sets target blend-shape weights (`StringName -> float`) applied while pressed. */
    void set_pressed_blend_shapes(const godot::Dictionary &p_shapes);
    /** @brief Returns the pressed blend-shape target dictionary. */
    [[nodiscard]] godot::Dictionary get_pressed_blend_shapes() const { return pressed_blend_shapes_; }

    /** @brief Sets the blend-shape interpolation speed in weights/second (`[1.0, 60.0]`, clamped). */
    void set_blend_transition_speed(float p_speed);
    /** @brief Returns the blend-shape interpolation speed. */
    [[nodiscard]] float get_blend_transition_speed() const noexcept { return blend_transition_speed_; }
};

} // namespace ideam::godot_ext

#include "godot/controls/3d/control_3d_theme.h"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void Control3DTheme::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_ui_theme", "theme"), &Control3DTheme::set_ui_theme);
    ClassDB::bind_method(D_METHOD("get_ui_theme"), &Control3DTheme::get_ui_theme);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "ui_theme", PROPERTY_HINT_RESOURCE_TYPE, "Theme"), "set_ui_theme", "get_ui_theme");

    ClassDB::bind_method(D_METHOD("set_panel_mesh", "mesh"), &Control3DTheme::set_panel_mesh);
    ClassDB::bind_method(D_METHOD("get_panel_mesh"), &Control3DTheme::get_panel_mesh);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "panel_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_panel_mesh", "get_panel_mesh");

    ClassDB::bind_method(D_METHOD("set_override_material", "material"), &Control3DTheme::set_override_material);
    ClassDB::bind_method(D_METHOD("get_override_material"), &Control3DTheme::get_override_material);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "override_material", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_override_material", "get_override_material");

    ClassDB::bind_method(D_METHOD("set_idle_tint", "color"), &Control3DTheme::set_idle_tint);
    ClassDB::bind_method(D_METHOD("get_idle_tint"), &Control3DTheme::get_idle_tint);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "idle_tint"), "set_idle_tint", "get_idle_tint");

    ClassDB::bind_method(D_METHOD("set_hover_tint", "color"), &Control3DTheme::set_hover_tint);
    ClassDB::bind_method(D_METHOD("get_hover_tint"), &Control3DTheme::get_hover_tint);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "hover_tint"), "set_hover_tint", "get_hover_tint");

    ClassDB::bind_method(D_METHOD("set_pressed_tint", "color"), &Control3DTheme::set_pressed_tint);
    ClassDB::bind_method(D_METHOD("get_pressed_tint"), &Control3DTheme::get_pressed_tint);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "pressed_tint"), "set_pressed_tint", "get_pressed_tint");

    ClassDB::bind_method(D_METHOD("set_hover_blend_shapes", "shapes"), &Control3DTheme::set_hover_blend_shapes);
    ClassDB::bind_method(D_METHOD("get_hover_blend_shapes"), &Control3DTheme::get_hover_blend_shapes);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "hover_blend_shapes"), "set_hover_blend_shapes", "get_hover_blend_shapes");

    ClassDB::bind_method(D_METHOD("set_pressed_blend_shapes", "shapes"), &Control3DTheme::set_pressed_blend_shapes);
    ClassDB::bind_method(D_METHOD("get_pressed_blend_shapes"), &Control3DTheme::get_pressed_blend_shapes);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "pressed_blend_shapes"), "set_pressed_blend_shapes", "get_pressed_blend_shapes");

    ClassDB::bind_method(D_METHOD("set_blend_transition_speed", "speed"), &Control3DTheme::set_blend_transition_speed);
    ClassDB::bind_method(D_METHOD("get_blend_transition_speed"), &Control3DTheme::get_blend_transition_speed);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "blend_transition_speed", PROPERTY_HINT_RANGE, "1.0,60.0,0.5"),
        "set_blend_transition_speed",
        "get_blend_transition_speed"
    );
}

void Control3DTheme::set_ui_theme(const godot::Ref<godot::Theme> &p_theme) {
    ui_theme_ = p_theme;
    emit_changed();
}

void Control3DTheme::set_panel_mesh(const godot::Ref<godot::Mesh> &p_mesh) {
    panel_mesh_ = p_mesh;
    emit_changed();
}

void Control3DTheme::set_override_material(const godot::Ref<godot::Material> &p_mat) {
    override_material_ = p_mat;
    emit_changed();
}

void Control3DTheme::set_idle_tint(const godot::Color &p_color) {
    idle_tint_ = p_color;
    emit_changed();
}

void Control3DTheme::set_hover_tint(const godot::Color &p_color) {
    hover_tint_ = p_color;
    emit_changed();
}

void Control3DTheme::set_pressed_tint(const godot::Color &p_color) {
    pressed_tint_ = p_color;
    emit_changed();
}

void Control3DTheme::set_hover_blend_shapes(const godot::Dictionary &p_shapes) {
    hover_blend_shapes_ = p_shapes;
    emit_changed();
}

void Control3DTheme::set_pressed_blend_shapes(const godot::Dictionary &p_shapes) {
    pressed_blend_shapes_ = p_shapes;
    emit_changed();
}

void Control3DTheme::set_blend_transition_speed(float p_speed) {
    blend_transition_speed_ = std::clamp(p_speed, 1.0f, 60.0f);
    emit_changed();
}

} // namespace ideam::godot_ext

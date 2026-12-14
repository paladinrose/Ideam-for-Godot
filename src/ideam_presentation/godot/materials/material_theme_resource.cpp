#include "godot/materials/material_theme_resource.h"

#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/core/object.hpp>

namespace ideam::godot_ext {

void MaterialThemeResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_theme_name", "name"), &MaterialThemeResource::set_theme_name);
    ClassDB::bind_method(D_METHOD("get_theme_name"), &MaterialThemeResource::get_theme_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "theme_name"), "set_theme_name", "get_theme_name");

    ClassDB::bind_method(D_METHOD("set_palette_colors", "colors"), &MaterialThemeResource::set_palette_colors);
    ClassDB::bind_method(D_METHOD("get_palette_colors"), &MaterialThemeResource::get_palette_colors);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "palette_colors"), "set_palette_colors", "get_palette_colors");

    ClassDB::bind_method(D_METHOD("set_palette_textures", "textures"), &MaterialThemeResource::set_palette_textures);
    ClassDB::bind_method(D_METHOD("get_palette_textures"), &MaterialThemeResource::get_palette_textures);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "palette_textures"), "set_palette_textures", "get_palette_textures");

    ClassDB::bind_method(
        D_METHOD("set_material_color", "type", "name", "channel", "color"),
        &MaterialThemeResource::set_material_color
    );
    ClassDB::bind_method(
        D_METHOD("get_material_color", "type", "name", "channel", "fallback"),
        &MaterialThemeResource::get_material_color,
        DEFVAL(Color(1.0f, 0.0f, 1.0f, 1.0f))
    );
    ClassDB::bind_method(
        D_METHOD("has_material_color", "type", "name", "channel"),
        &MaterialThemeResource::has_material_color
    );
    ClassDB::bind_method(
        D_METHOD("remove_material_color", "type", "name", "channel"),
        &MaterialThemeResource::remove_material_color
    );

    ClassDB::bind_method(
        D_METHOD("set_material_texture", "type", "name", "channel", "texture"),
        &MaterialThemeResource::set_material_texture
    );
    ClassDB::bind_method(
        D_METHOD("get_material_texture", "type", "name", "channel"),
        &MaterialThemeResource::get_material_texture
    );
    ClassDB::bind_method(
        D_METHOD("has_material_texture", "type", "name", "channel"),
        &MaterialThemeResource::has_material_texture
    );
    ClassDB::bind_method(
        D_METHOD("remove_material_texture", "type", "name", "channel"),
        &MaterialThemeResource::remove_material_texture
    );

    ClassDB::bind_method(
        D_METHOD("resolve_material_style", "candidate_role_id", "parent_role_id", "candidate_tags"),
        &MaterialThemeResource::resolve_material_style,
        DEFVAL(0),
        DEFVAL(Ref<Resource>())
    );
    ClassDB::bind_method(
        D_METHOD("apply_theme_to_material", "material", "candidate_role_id", "parent_role_id", "candidate_tags"),
        &MaterialThemeResource::apply_theme_to_material,
        DEFVAL(0),
        DEFVAL(Ref<Resource>())
    );
    ClassDB::bind_method(
        D_METHOD("apply_theme_to_subtree", "root", "candidate_role_id", "parent_role_id", "candidate_tags"),
        &MaterialThemeResource::apply_theme_to_subtree,
        DEFVAL(0),
        DEFVAL(Ref<Resource>())
    );
}

godot::String MaterialThemeResource::_make_palette_key(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel
) {
    return godot::vformat("%s|%s|%s", p_type, p_name, p_channel);
}

void MaterialThemeResource::set_theme_name(const godot::String &p_name) {
    if (theme_name_ == p_name) return;
    theme_name_ = p_name;
    emit_changed();
}

void MaterialThemeResource::set_palette_colors(const godot::Dictionary &p_colors) {
    palette_colors_ = p_colors;
    emit_changed();
}

void MaterialThemeResource::set_palette_textures(const godot::Dictionary &p_textures) {
    palette_textures_ = p_textures;
    emit_changed();
}

void MaterialThemeResource::set_material_color(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel,
    const godot::Color &p_color
) {
    palette_colors_[_make_palette_key(p_type, p_name, p_channel)] = p_color;
    emit_changed();
}

godot::Color MaterialThemeResource::get_material_color(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel,
    const godot::Color &p_fallback
) const {
    const godot::String key = _make_palette_key(p_type, p_name, p_channel);
    if (palette_colors_.has(key)) {
        return palette_colors_[key];
    }
    return p_fallback;
}

bool MaterialThemeResource::has_material_color(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel
) const {
    return palette_colors_.has(_make_palette_key(p_type, p_name, p_channel));
}

bool MaterialThemeResource::remove_material_color(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel
) {
    const godot::String key = _make_palette_key(p_type, p_name, p_channel);
    if (palette_colors_.erase(key)) {
        emit_changed();
        return true;
    }
    return false;
}

void MaterialThemeResource::set_material_texture(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel,
    const godot::Ref<godot::Texture2D> &p_texture
) {
    palette_textures_[_make_palette_key(p_type, p_name, p_channel)] = p_texture;
    emit_changed();
}

godot::Ref<godot::Texture2D> MaterialThemeResource::get_material_texture(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel
) const {
    const godot::String key = _make_palette_key(p_type, p_name, p_channel);
    if (palette_textures_.has(key)) {
        return palette_textures_[key];
    }
    return {};
}

bool MaterialThemeResource::has_material_texture(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel
) const {
    const godot::String key = _make_palette_key(p_type, p_name, p_channel);
    if (!palette_textures_.has(key)) {
        return false;
    }
    const godot::Ref<godot::Texture2D> tex = palette_textures_[key];
    return tex.is_valid();
}

bool MaterialThemeResource::remove_material_texture(
    const godot::String &p_type,
    const godot::String &p_name,
    const godot::String &p_channel
) {
    const godot::String key = _make_palette_key(p_type, p_name, p_channel);
    if (palette_textures_.erase(key)) {
        emit_changed();
        return true;
    }
    return false;
}

godot::Ref<MaterialStyle3DResource> MaterialThemeResource::resolve_material_style(
    int32_t p_candidate_role_id,
    int32_t p_parent_role_id,
    const godot::Ref<godot::Resource> &p_candidate_tags
) const {
    const godot::Ref<Style3DResource> base = resolve_cascaded_style(
        p_candidate_role_id,
        p_parent_role_id,
        p_candidate_tags
    );
    if (base.is_null()) {
        return {};
    }
    auto *mat_style = godot::Object::cast_to<MaterialStyle3DResource>(base.ptr());
    if (mat_style) {
        return godot::Ref<MaterialStyle3DResource>(mat_style);
    }

    // Wrap base Style3DResource material override if a non-MaterialStyle rule won.
    if (base->get_material_override().is_valid()) {
        godot::Ref<MaterialStyle3DResource> wrapper;
        wrapper.instantiate();
        wrapper->set_material_override(base->get_material_override());
        return wrapper;
    }
    return {};
}

bool MaterialThemeResource::apply_theme_to_material(
    const godot::Ref<godot::Material> &p_material,
    int32_t p_candidate_role_id,
    int32_t p_parent_role_id,
    const godot::Ref<godot::Resource> &p_candidate_tags
) const {
    const godot::Ref<MaterialStyle3DResource> style = resolve_material_style(
        p_candidate_role_id,
        p_parent_role_id,
        p_candidate_tags
    );
    if (style.is_null()) {
        return false;
    }
    return style->apply_to_material(p_material);
}

int32_t MaterialThemeResource::apply_theme_to_subtree(
    godot::Node *p_root,
    int32_t p_candidate_role_id,
    int32_t p_parent_role_id,
    const godot::Ref<godot::Resource> &p_candidate_tags
) const {
    if (!p_root) {
        return 0;
    }
    const godot::Ref<MaterialStyle3DResource> style = resolve_material_style(
        p_candidate_role_id,
        p_parent_role_id,
        p_candidate_tags
    );
    if (style.is_null()) {
        return 0;
    }

    int32_t total = 0;
    if (auto *mesh = godot::Object::cast_to<godot::MeshInstance3D>(p_root)) {
        total += style->apply_to_mesh_instance(mesh, -1);
    }
    const int32_t child_count = p_root->get_child_count();
    for (int32_t i = 0; i < child_count; ++i) {
        total += apply_theme_to_subtree(
            p_root->get_child(i),
            p_candidate_role_id,
            p_parent_role_id,
            p_candidate_tags
        );
    }
    return total;
}

} // namespace ideam::godot_ext

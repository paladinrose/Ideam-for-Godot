#include "godot/materials/material_style_3d_resource.h"

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void MaterialStyle3DResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_has_albedo_override", "enabled"), &MaterialStyle3DResource::set_has_albedo_override);
    ClassDB::bind_method(D_METHOD("get_has_albedo_override"), &MaterialStyle3DResource::get_has_albedo_override);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "has_albedo_override"), "set_has_albedo_override", "get_has_albedo_override");

    ClassDB::bind_method(D_METHOD("set_albedo_color_override", "color"), &MaterialStyle3DResource::set_albedo_color_override);
    ClassDB::bind_method(D_METHOD("get_albedo_color_override"), &MaterialStyle3DResource::get_albedo_color_override);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "albedo_color_override"), "set_albedo_color_override", "get_albedo_color_override");

    ClassDB::bind_method(D_METHOD("set_has_emission_override", "enabled"), &MaterialStyle3DResource::set_has_emission_override);
    ClassDB::bind_method(D_METHOD("get_has_emission_override"), &MaterialStyle3DResource::get_has_emission_override);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "has_emission_override"), "set_has_emission_override", "get_has_emission_override");

    ClassDB::bind_method(D_METHOD("set_emission_color_override", "color"), &MaterialStyle3DResource::set_emission_color_override);
    ClassDB::bind_method(D_METHOD("get_emission_color_override"), &MaterialStyle3DResource::get_emission_color_override);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "emission_color_override"), "set_emission_color_override", "get_emission_color_override");

    ClassDB::bind_method(D_METHOD("set_roughness_override", "roughness"), &MaterialStyle3DResource::set_roughness_override);
    ClassDB::bind_method(D_METHOD("get_roughness_override"), &MaterialStyle3DResource::get_roughness_override);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "roughness_override", PROPERTY_HINT_RANGE, "-1.0,1.0,0.01"),
        "set_roughness_override",
        "get_roughness_override"
    );

    ClassDB::bind_method(D_METHOD("set_metallic_override", "metallic"), &MaterialStyle3DResource::set_metallic_override);
    ClassDB::bind_method(D_METHOD("get_metallic_override"), &MaterialStyle3DResource::get_metallic_override);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "metallic_override", PROPERTY_HINT_RANGE, "-1.0,1.0,0.01"),
        "set_metallic_override",
        "get_metallic_override"
    );

    ClassDB::bind_method(D_METHOD("set_color_parameters", "params"), &MaterialStyle3DResource::set_color_parameters);
    ClassDB::bind_method(D_METHOD("get_color_parameters"), &MaterialStyle3DResource::get_color_parameters);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "color_parameters"), "set_color_parameters", "get_color_parameters");

    ClassDB::bind_method(D_METHOD("set_scalar_parameters", "params"), &MaterialStyle3DResource::set_scalar_parameters);
    ClassDB::bind_method(D_METHOD("get_scalar_parameters"), &MaterialStyle3DResource::get_scalar_parameters);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "scalar_parameters"), "set_scalar_parameters", "get_scalar_parameters");

    ClassDB::bind_method(D_METHOD("set_texture_parameters", "params"), &MaterialStyle3DResource::set_texture_parameters);
    ClassDB::bind_method(D_METHOD("get_texture_parameters"), &MaterialStyle3DResource::get_texture_parameters);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "texture_parameters"), "set_texture_parameters", "get_texture_parameters");

    ClassDB::bind_method(D_METHOD("set_default_effect", "effect"), &MaterialStyle3DResource::set_default_effect);
    ClassDB::bind_method(D_METHOD("get_default_effect"), &MaterialStyle3DResource::get_default_effect);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "default_effect", PROPERTY_HINT_RESOURCE_TYPE, "MaterialEffectResource"),
        "set_default_effect",
        "get_default_effect"
    );

    ClassDB::bind_method(D_METHOD("set_color_parameter", "name", "color"), &MaterialStyle3DResource::set_color_parameter);
    ClassDB::bind_method(
        D_METHOD("get_color_parameter", "name", "fallback"),
        &MaterialStyle3DResource::get_color_parameter,
        DEFVAL(Color(1.0f, 1.0f, 1.0f, 1.0f))
    );
    ClassDB::bind_method(D_METHOD("set_scalar_parameter", "name", "value"), &MaterialStyle3DResource::set_scalar_parameter);
    ClassDB::bind_method(
        D_METHOD("get_scalar_parameter", "name", "fallback"),
        &MaterialStyle3DResource::get_scalar_parameter,
        DEFVAL(0.0f)
    );
    ClassDB::bind_method(D_METHOD("set_texture_parameter", "name", "texture"), &MaterialStyle3DResource::set_texture_parameter);
    ClassDB::bind_method(D_METHOD("get_texture_parameter", "name"), &MaterialStyle3DResource::get_texture_parameter);
    ClassDB::bind_method(D_METHOD("apply_to_material", "material"), &MaterialStyle3DResource::apply_to_material);
    ClassDB::bind_method(
        D_METHOD("apply_to_mesh_instance", "mesh", "surface_index"),
        &MaterialStyle3DResource::apply_to_mesh_instance,
        DEFVAL(-1)
    );
}

void MaterialStyle3DResource::set_has_albedo_override(bool p_enabled) {
    has_albedo_override_ = p_enabled;
    emit_changed();
}

void MaterialStyle3DResource::set_albedo_color_override(const godot::Color &p_color) {
    albedo_override_ = p_color;
    emit_changed();
}

void MaterialStyle3DResource::set_has_emission_override(bool p_enabled) {
    has_emission_override_ = p_enabled;
    emit_changed();
}

void MaterialStyle3DResource::set_emission_color_override(const godot::Color &p_color) {
    emission_override_ = p_color;
    emit_changed();
}

void MaterialStyle3DResource::set_roughness_override(float p_roughness) {
    roughness_override_ = (p_roughness < 0.0f) ? -1.0f : std::clamp(p_roughness, 0.0f, 1.0f);
    emit_changed();
}

void MaterialStyle3DResource::set_metallic_override(float p_metallic) {
    metallic_override_ = (p_metallic < 0.0f) ? -1.0f : std::clamp(p_metallic, 0.0f, 1.0f);
    emit_changed();
}

void MaterialStyle3DResource::set_color_parameters(const godot::Dictionary &p_params) {
    color_parameters_ = p_params;
    emit_changed();
}

void MaterialStyle3DResource::set_scalar_parameters(const godot::Dictionary &p_params) {
    scalar_parameters_ = p_params;
    emit_changed();
}

void MaterialStyle3DResource::set_texture_parameters(const godot::Dictionary &p_params) {
    texture_parameters_ = p_params;
    emit_changed();
}

void MaterialStyle3DResource::set_default_effect(const godot::Ref<MaterialEffectResource> &p_effect) {
    default_effect_ = p_effect;
    emit_changed();
}

void MaterialStyle3DResource::set_color_parameter(const godot::StringName &p_name, const godot::Color &p_color) {
    color_parameters_[p_name] = p_color;
    emit_changed();
}

godot::Color MaterialStyle3DResource::get_color_parameter(
    const godot::StringName &p_name,
    const godot::Color &p_fallback
) const {
    if (color_parameters_.has(p_name)) {
        return color_parameters_[p_name];
    }
    return p_fallback;
}

void MaterialStyle3DResource::set_scalar_parameter(const godot::StringName &p_name, float p_value) {
    scalar_parameters_[p_name] = p_value;
    emit_changed();
}

float MaterialStyle3DResource::get_scalar_parameter(const godot::StringName &p_name, float p_fallback) const {
    if (scalar_parameters_.has(p_name)) {
        return static_cast<float>(scalar_parameters_[p_name]);
    }
    return p_fallback;
}

void MaterialStyle3DResource::set_texture_parameter(
    const godot::StringName &p_name,
    const godot::Ref<godot::Texture2D> &p_texture
) {
    texture_parameters_[p_name] = p_texture;
    emit_changed();
}

godot::Ref<godot::Texture2D> MaterialStyle3DResource::get_texture_parameter(const godot::StringName &p_name) const {
    if (texture_parameters_.has(p_name)) {
        return texture_parameters_[p_name];
    }
    return {};
}

bool MaterialStyle3DResource::apply_to_material(const godot::Ref<godot::Material> &p_material) const {
    if (p_material.is_null()) {
        return false;
    }

    auto *sm = godot::Object::cast_to<godot::ShaderMaterial>(p_material.ptr());
    auto *bm = godot::Object::cast_to<godot::BaseMaterial3D>(p_material.ptr());

    if (bm) {
        if (has_albedo_override_) {
            bm->set_albedo(albedo_override_);
        }
        if (has_emission_override_) {
            bm->set_feature(godot::BaseMaterial3D::FEATURE_EMISSION, true);
            bm->set_emission(emission_override_);
        }
        if (roughness_override_ >= 0.0f) {
            bm->set_roughness(roughness_override_);
        }
        if (metallic_override_ >= 0.0f) {
            bm->set_metallic(metallic_override_);
        }
    } else if (sm) {
        if (has_albedo_override_) {
            sm->set_shader_parameter("albedo_color", albedo_override_);
        }
        if (has_emission_override_) {
            sm->set_shader_parameter("emission", emission_override_);
        }
        if (roughness_override_ >= 0.0f) {
            sm->set_shader_parameter("roughness", roughness_override_);
        }
        if (metallic_override_ >= 0.0f) {
            sm->set_shader_parameter("metallic", metallic_override_);
        }
    }

    auto apply_dict = [&](const godot::Dictionary &p_dict) {
        const godot::Array keys = p_dict.keys();
        for (int64_t i = 0; i < keys.size(); ++i) {
            const godot::StringName k = keys[i];
            const godot::Variant v    = p_dict[keys[i]];
            if (sm) {
                sm->set_shader_parameter(k, v);
            } else {
                p_material->set(k, v);
            }
        }
    };

    apply_dict(color_parameters_);
    apply_dict(scalar_parameters_);
    apply_dict(texture_parameters_);
    return true;
}

int32_t MaterialStyle3DResource::apply_to_mesh_instance(
    godot::MeshInstance3D *p_mesh,
    int32_t p_surface_index
) const {
    if (!p_mesh) {
        return 0;
    }

    const godot::Ref<godot::Material> override_mat = get_material_override();
    const int32_t count = p_mesh->get_surface_override_material_count();
    if (count <= 0) {
        if (override_mat.is_valid()) {
            p_mesh->set_material_override(override_mat);
            apply_to_material(override_mat);
            return 1;
        }
        return 0;
    }

    int32_t modified = 0;
    const int32_t begin = (p_surface_index >= 0) ? p_surface_index : 0;
    const int32_t end   = (p_surface_index >= 0) ? std::min(p_surface_index + 1, count) : count;

    for (int32_t idx = begin; idx < end; ++idx) {
        if (override_mat.is_valid()) {
            p_mesh->set_surface_override_material(idx, override_mat);
            apply_to_material(override_mat);
            ++modified;
        } else {
            const godot::Ref<godot::Material> active = p_mesh->get_active_material(idx);
            if (active.is_valid() && apply_to_material(active)) {
                ++modified;
            }
        }
    }
    return modified;
}

} // namespace ideam::godot_ext

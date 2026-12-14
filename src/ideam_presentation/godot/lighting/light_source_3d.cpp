#include "godot/lighting/light_source_3d.h"

#include "core/lighting/lighting_ops.h"

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/spot_light3d.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace ideam::godot_ext {

void LightSource3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_light_paths", "paths"), &LightSource3D::set_light_paths);
    ClassDB::bind_method(D_METHOD("get_light_paths"), &LightSource3D::get_light_paths);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "light_paths", PROPERTY_HINT_ARRAY_TYPE, "NodePath"),
        "set_light_paths",
        "get_light_paths"
    );

    ClassDB::bind_method(D_METHOD("set_auto_collect_child_lights", "enabled"), &LightSource3D::set_auto_collect_child_lights);
    ClassDB::bind_method(D_METHOD("get_auto_collect_child_lights"), &LightSource3D::get_auto_collect_child_lights);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_collect_child_lights"), "set_auto_collect_child_lights", "get_auto_collect_child_lights");

    ClassDB::bind_method(D_METHOD("set_is_lit", "lit"), &LightSource3D::set_is_lit);
    ClassDB::bind_method(D_METHOD("get_is_lit"), &LightSource3D::get_is_lit);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_lit"), "set_is_lit", "get_is_lit");

    ClassDB::bind_method(D_METHOD("set_energy", "energy"), &LightSource3D::set_energy);
    ClassDB::bind_method(D_METHOD("get_energy"), &LightSource3D::get_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "energy", PROPERTY_HINT_RANGE, "0.0,64.0,0.01,or_greater"), "set_energy", "get_energy");

    ClassDB::bind_method(D_METHOD("set_energy_to_emission", "ratio"), &LightSource3D::set_energy_to_emission);
    ClassDB::bind_method(D_METHOD("get_energy_to_emission"), &LightSource3D::get_energy_to_emission);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "energy_to_emission", PROPERTY_HINT_RANGE, "0.0,16.0,0.01,or_greater"), "set_energy_to_emission", "get_energy_to_emission");

    ClassDB::bind_method(D_METHOD("set_color", "color"), &LightSource3D::set_color);
    ClassDB::bind_method(D_METHOD("get_color"), &LightSource3D::get_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color"), "set_color", "get_color");

    ClassDB::bind_method(D_METHOD("set_use_color_temperature", "enabled"), &LightSource3D::set_use_color_temperature);
    ClassDB::bind_method(D_METHOD("get_use_color_temperature"), &LightSource3D::get_use_color_temperature);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_color_temperature"), "set_use_color_temperature", "get_use_color_temperature");

    ClassDB::bind_method(D_METHOD("set_color_temperature_kelvin", "kelvin"), &LightSource3D::set_color_temperature_kelvin);
    ClassDB::bind_method(D_METHOD("get_color_temperature_kelvin"), &LightSource3D::get_color_temperature_kelvin);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "color_temperature_kelvin", PROPERTY_HINT_RANGE, "1000,20000,50"), "set_color_temperature_kelvin", "get_color_temperature_kelvin");

    ADD_GROUP("Modulation & Budgeting", "");
    ClassDB::bind_method(D_METHOD("set_flicker_profile", "profile"), &LightSource3D::set_flicker_profile);
    ClassDB::bind_method(D_METHOD("get_flicker_profile"), &LightSource3D::get_flicker_profile);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "flicker_profile", PROPERTY_HINT_RESOURCE_TYPE, "LightFlickerProfileResource"),
        "set_flicker_profile",
        "get_flicker_profile"
    );

    ClassDB::bind_method(D_METHOD("set_flicker_enabled", "enabled"), &LightSource3D::set_flicker_enabled);
    ClassDB::bind_method(D_METHOD("get_flicker_enabled"), &LightSource3D::get_flicker_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "flicker_enabled"), "set_flicker_enabled", "get_flicker_enabled");

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &LightSource3D::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &LightSource3D::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_importance_priority", "priority"), &LightSource3D::set_importance_priority);
    ClassDB::bind_method(D_METHOD("get_importance_priority"), &LightSource3D::get_importance_priority);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "importance_priority", PROPERTY_HINT_RANGE, "0.01,100.0,0.05"), "set_importance_priority", "get_importance_priority");

    ClassDB::bind_method(D_METHOD("set_shadow_policy", "policy"), &LightSource3D::set_shadow_policy);
    ClassDB::bind_method(D_METHOD("get_shadow_policy"), &LightSource3D::get_shadow_policy);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "shadow_policy", PROPERTY_HINT_ENUM, "Auto Budget:0,Always On:1,Always Off:2"),
        "set_shadow_policy",
        "get_shadow_policy"
    );

    ADD_GROUP("Source Fixture Materials", "");
    ClassDB::bind_method(D_METHOD("set_source_mesh_paths", "paths"), &LightSource3D::set_source_mesh_paths);
    ClassDB::bind_method(D_METHOD("get_source_mesh_paths"), &LightSource3D::get_source_mesh_paths);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "source_mesh_paths", PROPERTY_HINT_ARRAY_TYPE, "NodePath"),
        "set_source_mesh_paths",
        "get_source_mesh_paths"
    );

    ClassDB::bind_method(D_METHOD("set_source_surface_indices", "indices"), &LightSource3D::set_source_surface_indices);
    ClassDB::bind_method(D_METHOD("get_source_surface_indices"), &LightSource3D::get_source_surface_indices);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "source_surface_indices"), "set_source_surface_indices", "get_source_surface_indices");

    ClassDB::bind_method(D_METHOD("set_toggle_mesh_shadows", "flags"), &LightSource3D::set_toggle_mesh_shadows);
    ClassDB::bind_method(D_METHOD("get_toggle_mesh_shadows"), &LightSource3D::get_toggle_mesh_shadows);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "toggle_mesh_shadows"), "set_toggle_mesh_shadows", "get_toggle_mesh_shadows");

    ClassDB::bind_method(D_METHOD("set_make_material_unique", "flags"), &LightSource3D::set_make_material_unique);
    ClassDB::bind_method(D_METHOD("get_make_material_unique"), &LightSource3D::get_make_material_unique);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "make_material_unique"), "set_make_material_unique", "get_make_material_unique");

    ClassDB::bind_method(D_METHOD("set_emission_shader_param", "param_name"), &LightSource3D::set_emission_shader_param);
    ClassDB::bind_method(D_METHOD("get_emission_shader_param"), &LightSource3D::get_emission_shader_param);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "emission_shader_param"), "set_emission_shader_param", "get_emission_shader_param");

    ClassDB::bind_method(D_METHOD("set_emission_energy_shader_param", "param_name"), &LightSource3D::set_emission_energy_shader_param);
    ClassDB::bind_method(D_METHOD("get_emission_energy_shader_param"), &LightSource3D::get_emission_energy_shader_param);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "emission_energy_shader_param"), "set_emission_energy_shader_param", "get_emission_energy_shader_param");

    ClassDB::bind_method(D_METHOD("gather_source_materials"), &LightSource3D::gather_source_materials);
    ClassDB::bind_method(D_METHOD("collect_child_lights"), &LightSource3D::collect_child_lights);
    ClassDB::bind_method(D_METHOD("add_light_node", "light"), &LightSource3D::add_light_node);
    ClassDB::bind_method(
        D_METHOD("add_source_mesh_node", "mesh", "surface_index", "toggle_shadow", "unique_material"),
        &LightSource3D::add_source_mesh_node,
        DEFVAL(0),
        DEFVAL(true),
        DEFVAL(true)
    );
    ClassDB::bind_method(D_METHOD("apply_state"), &LightSource3D::apply_state);
    ClassDB::bind_method(D_METHOD("step_modulation", "delta"), &LightSource3D::step_modulation);
    ClassDB::bind_method(D_METHOD("apply_budget_override", "energy_mult", "shadow_allowed", "visible_allowed"), &LightSource3D::apply_budget_override);
    ClassDB::bind_method(D_METHOD("reset_budget_override"), &LightSource3D::reset_budget_override);
    ClassDB::bind_method(D_METHOD("get_effective_color"), &LightSource3D::get_effective_color);
    ClassDB::bind_method(D_METHOD("get_effective_energy"), &LightSource3D::get_effective_energy);
    ClassDB::bind_method(D_METHOD("get_bound_light_count"), &LightSource3D::get_bound_light_count);
    ClassDB::bind_method(D_METHOD("get_bound_material_count"), &LightSource3D::get_bound_material_count);

    BIND_ENUM_CONSTANT(SHADOW_AUTO_BUDGET);
    BIND_ENUM_CONSTANT(SHADOW_ALWAYS_ON);
    BIND_ENUM_CONSTANT(SHADOW_ALWAYS_OFF);

    ADD_SIGNAL(MethodInfo("lit_changed", PropertyInfo(Variant::BOOL, "is_lit")));
    ADD_SIGNAL(MethodInfo(
        "modulation_applied",
        PropertyInfo(Variant::COLOR, "effective_color"),
        PropertyInfo(Variant::FLOAT, "effective_energy"),
        PropertyInfo(Variant::VECTOR3, "position_offset")
    ));
}

void LightSource3D::_ready() {
    is_ready_ = true;
    _resolve_lights();
    if (auto_collect_child_lights_) {
        collect_child_lights();
    }
    gather_source_materials();
    _sync_modulator_from_profile();
    apply_state();
}

void LightSource3D::_process(double p_delta) {
    if (!auto_process_ || !is_lit_) {
        return;
    }
    if (flicker_enabled_ && flicker_profile_.is_valid()) {
        step_modulation(static_cast<float>(p_delta));
    }
}

void LightSource3D::_sync_modulator_from_profile() {
    if (flicker_profile_.is_valid()) {
        const uint64_t id_seed = static_cast<uint64_t>(get_instance_id());
        modulator_ = flicker_profile_->to_modulator_pod(0u, id_seed != 0ULL ? id_seed : core::SeedStreamPOD::kDefaultSeed);
        modulator_initialized_ = true;
    } else {
        modulator_ = core::LightModulatorPOD{};
        modulator_.pattern = core::LightFlickerPattern::STEADY;
        modulator_.current_energy = 1.0f;
        modulator_initialized_ = false;
    }
}

void LightSource3D::_resolve_lights() {
    bound_lights_.clear();
    if (!is_inside_tree()) {
        return;
    }
    for (int64_t i = 0; i < light_paths_.size(); ++i) {
        const godot::NodePath path = light_paths_[i];
        if (path.is_empty()) {
            continue;
        }
        if (auto *lt = godot::Object::cast_to<godot::Light3D>(get_node_or_null(path))) {
            add_light_node(lt);
        }
    }
}

godot::Color LightSource3D::_compute_base_color() const noexcept {
    if (use_color_temperature_) {
        float rgb[3] = {1.0f, 1.0f, 1.0f};
        core::kelvin_to_linear_rgb(color_temperature_k_, rgb);
        return godot::Color(
            rgb[0] * color_.r,
            rgb[1] * color_.g,
            rgb[2] * color_.b,
            color_.a
        );
    }
    return color_;
}

void LightSource3D::_apply_to_targets() {
    const bool final_visible = is_lit_ && (!budget_override_active_ || budget_visible_allowed_);
    const float mod_mult = (flicker_enabled_ && modulator_initialized_) ? modulator_.current_energy : 1.0f;
    const float b_mult = budget_override_active_ ? budget_energy_mult_ : 1.0f;
    effective_energy_ = is_lit_ ? std::max(0.0f, energy_ * mod_mult * b_mult) : 0.0f;

    const godot::Color base_col = _compute_base_color();
    effective_color_ = base_col;

    // Apply color & position micro-offsets only when flicker is active.
    if (flicker_enabled_ && modulator_initialized_) {
        float c_off[3] = {0.0f, 0.0f, 0.0f};
        float p_off[3] = {0.0f, 0.0f, 0.0f};
        core::LightModulatorPOD tmp = modulator_;
        (void)core::lighting::step_light_modulators_batch(&tmp, 1u, 0.0f, nullptr, c_off, p_off);
        if ((modulator_.flags & core::light_modulator_flags::FLICKER_COLOR) != 0u) {
            effective_color_.r = std::max(0.0f, base_col.r + c_off[0]);
            effective_color_.g = std::max(0.0f, base_col.g + c_off[1]);
            effective_color_.b = std::max(0.0f, base_col.b + c_off[2]);
        }
        if ((modulator_.flags & core::light_modulator_flags::FLICKER_POSITION) != 0u) {
            current_pos_offset_ = godot::Vector3(p_off[0], p_off[1], p_off[2]);
        } else {
            current_pos_offset_ = godot::Vector3();
        }
    } else {
        current_pos_offset_ = godot::Vector3();
    }

    for (auto &entry : bound_lights_) {
        auto *lt = godot::Object::cast_to<godot::Light3D>(godot::ObjectDB::get_instance(entry.light_id));
        if (!lt) {
            continue;
        }
        if (!entry.has_base_pos) {
            entry.base_local_position = lt->get_position();
            entry.base_cast_shadow    = lt->has_shadow();
            entry.has_base_pos        = true;
        }
        lt->set_visible(final_visible);
        lt->set_color(effective_color_);
        lt->set_param(godot::Light3D::PARAM_ENERGY, effective_energy_);
        lt->set_position(entry.base_local_position + current_pos_offset_);

        if (shadow_policy_ == SHADOW_ALWAYS_OFF) {
            lt->set_shadow(false);
        } else if (shadow_policy_ == SHADOW_ALWAYS_ON) {
            lt->set_shadow(entry.base_cast_shadow || true);
        } else if (budget_override_active_) {
            lt->set_shadow(entry.base_cast_shadow && budget_shadow_allowed_);
        }
    }

    const float emission_energy = is_lit_ ? (effective_energy_ * std::max(0.0f, energy_to_emission_)) : 0.0f;
    for (const auto &me : bound_meshes_) {
        if (me.toggle_shadow) {
            if (auto *mesh = godot::Object::cast_to<godot::MeshInstance3D>(godot::ObjectDB::get_instance(me.mesh_id))) {
                mesh->set_cast_shadows_setting(
                    is_lit_
                        ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF
                        : godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON
                );
            }
        }
        if (!me.active_material.is_valid()) {
            continue;
        }
        if (auto *base_mat = godot::Object::cast_to<godot::BaseMaterial3D>(me.active_material.ptr())) {
            base_mat->set_feature(godot::BaseMaterial3D::FEATURE_EMISSION, is_lit_);
            base_mat->set_emission(effective_color_);
            base_mat->set_emission_energy_multiplier(emission_energy);
        } else if (auto *sh_mat = godot::Object::cast_to<godot::ShaderMaterial>(me.active_material.ptr())) {
            if (!emission_shader_param_.is_empty()) {
                sh_mat->set_shader_parameter(emission_shader_param_, effective_color_);
            }
            if (!emission_energy_shader_param_.is_empty()) {
                sh_mat->set_shader_parameter(emission_energy_shader_param_, emission_energy);
            }
        }
    }
}

void LightSource3D::set_light_paths(const godot::TypedArray<godot::NodePath> &p_paths) {
    light_paths_ = p_paths;
    if (is_ready_) {
        _resolve_lights();
        if (auto_collect_child_lights_) {
            collect_child_lights();
        }
        apply_state();
    }
}

void LightSource3D::set_auto_collect_child_lights(bool p_enabled) {
    auto_collect_child_lights_ = p_enabled;
    if (is_ready_ && p_enabled) {
        collect_child_lights();
        apply_state();
    }
}

void LightSource3D::set_is_lit(bool p_lit) {
    if (is_lit_ == p_lit) {
        return;
    }
    is_lit_ = p_lit;
    if (is_ready_) {
        apply_state();
    }
    emit_signal("lit_changed", is_lit_);
}

void LightSource3D::set_energy(float p_energy) {
    energy_ = std::max(0.0f, p_energy);
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_energy_to_emission(float p_ratio) {
    energy_to_emission_ = std::max(0.0f, p_ratio);
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_color(const godot::Color &p_color) {
    color_ = p_color;
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_use_color_temperature(bool p_enabled) {
    use_color_temperature_ = p_enabled;
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_color_temperature_kelvin(float p_kelvin) {
    color_temperature_k_ = std::clamp(p_kelvin, 1000.0f, 40000.0f);
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_flicker_profile(const godot::Ref<LightFlickerProfileResource> &p_profile) {
    flicker_profile_ = p_profile;
    _sync_modulator_from_profile();
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_flicker_enabled(bool p_enabled) {
    flicker_enabled_ = p_enabled;
    if (!flicker_enabled_) {
        current_pos_offset_ = godot::Vector3();
    }
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
}

void LightSource3D::set_importance_priority(float p_priority) {
    importance_priority_ = std::max(0.01f, p_priority);
}

void LightSource3D::set_shadow_policy(int32_t p_policy) {
    shadow_policy_ = std::clamp(p_policy, static_cast<int32_t>(SHADOW_AUTO_BUDGET), static_cast<int32_t>(SHADOW_ALWAYS_OFF));
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_source_mesh_paths(const godot::TypedArray<godot::NodePath> &p_paths) {
    source_mesh_paths_ = p_paths;
    if (is_ready_) {
        gather_source_materials();
        apply_state();
    }
}

void LightSource3D::set_source_surface_indices(const godot::PackedInt32Array &p_indices) {
    source_surface_indices_ = p_indices;
    if (is_ready_) {
        gather_source_materials();
        apply_state();
    }
}

void LightSource3D::set_toggle_mesh_shadows(const godot::Array &p_flags) {
    toggle_mesh_shadows_ = p_flags;
    if (is_ready_) {
        gather_source_materials();
        apply_state();
    }
}

void LightSource3D::set_make_material_unique(const godot::Array &p_flags) {
    make_material_unique_ = p_flags;
    if (is_ready_) {
        gather_source_materials();
        apply_state();
    }
}

void LightSource3D::set_emission_shader_param(const godot::StringName &p_param) {
    emission_shader_param_ = p_param;
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::set_emission_energy_shader_param(const godot::StringName &p_param) {
    emission_energy_shader_param_ = p_param;
    if (is_ready_) {
        apply_state();
    }
}

void LightSource3D::gather_source_materials() {
    bound_meshes_.clear();
    if (!is_inside_tree()) {
        return;
    }

    std::unordered_map<const godot::Material *, godot::Ref<godot::Material>> unique_cache;
    for (int64_t i = 0; i < source_mesh_paths_.size(); ++i) {
        const godot::NodePath path = source_mesh_paths_[i];
        if (path.is_empty()) {
            continue;
        }
        auto *mesh = godot::Object::cast_to<godot::MeshInstance3D>(get_node_or_null(path));
        if (!mesh) {
            continue;
        }

        const int32_t surf_idx = (i < source_surface_indices_.size()) ? std::max<int32_t>(0, source_surface_indices_[i]) : 0;
        const bool t_shadow    = (i < toggle_mesh_shadows_.size()) ? static_cast<bool>(toggle_mesh_shadows_[i]) : true;
        const bool mk_unique   = (i < make_material_unique_.size()) ? static_cast<bool>(make_material_unique_[i]) : true;

        godot::Ref<godot::Material> mat = mesh->get_surface_override_material(surf_idx);
        if (!mat.is_valid()) {
            mat = mesh->get_active_material(surf_idx);
        }

        godot::Ref<godot::Material> final_mat = mat;
        if (mat.is_valid() && mk_unique) {
            const auto it = unique_cache.find(mat.ptr());
            if (it != unique_cache.end()) {
                final_mat = it->second;
            } else {
                godot::Ref<godot::Material> dup = mat->duplicate();
                if (dup.is_valid()) {
                    dup->set_local_to_scene(true);
                    final_mat = dup;
                    unique_cache.emplace(mat.ptr(), final_mat);
                }
            }
            if (final_mat.is_valid()) {
                mesh->set_surface_override_material(surf_idx, final_mat);
            }
        }

        ManagedMeshEntry entry{};
        entry.mesh_id         = godot::ObjectID(mesh->get_instance_id());
        entry.surface_index   = surf_idx;
        entry.toggle_shadow   = t_shadow;
        entry.make_unique     = mk_unique;
        entry.active_material = final_mat;
        bound_meshes_.push_back(entry);
    }
}

void LightSource3D::collect_child_lights() {
    if (!is_inside_tree()) {
        return;
    }
    const int32_t child_count = get_child_count();
    for (int32_t i = 0; i < child_count; ++i) {
        if (auto *lt = godot::Object::cast_to<godot::Light3D>(get_child(i))) {
            add_light_node(lt);
        }
    }
}

void LightSource3D::add_light_node(godot::Light3D *p_light) {
    if (!p_light) {
        return;
    }
    const godot::ObjectID id(p_light->get_instance_id());
    for (const auto &e : bound_lights_) {
        if (e.light_id == id) {
            return;
        }
    }
    ManagedLightEntry entry{};
    entry.light_id            = id;
    entry.base_local_position = p_light->get_position();
    entry.base_cast_shadow    = p_light->has_shadow();
    entry.has_base_pos        = true;
    bound_lights_.push_back(entry);
}

void LightSource3D::add_source_mesh_node(
    godot::MeshInstance3D *p_mesh,
    int32_t p_surface_index,
    bool p_toggle_shadow,
    bool p_unique_material
) {
    if (!p_mesh) {
        return;
    }
    const int32_t surf_idx = std::max<int32_t>(0, p_surface_index);
    godot::Ref<godot::Material> mat = p_mesh->get_surface_override_material(surf_idx);
    if (!mat.is_valid()) {
        mat = p_mesh->get_active_material(surf_idx);
    }
    if (mat.is_valid() && p_unique_material) {
        godot::Ref<godot::Material> dup = mat->duplicate();
        if (dup.is_valid()) {
            dup->set_local_to_scene(true);
            mat = dup;
            p_mesh->set_surface_override_material(surf_idx, mat);
        }
    }

    ManagedMeshEntry entry{};
    entry.mesh_id         = godot::ObjectID(p_mesh->get_instance_id());
    entry.surface_index   = surf_idx;
    entry.toggle_shadow   = p_toggle_shadow;
    entry.make_unique     = p_unique_material;
    entry.active_material = mat;
    bound_meshes_.push_back(entry);
}

void LightSource3D::apply_state() {
    _apply_to_targets();
}

void LightSource3D::step_modulation(float p_delta) {
    if (!flicker_enabled_ || !modulator_initialized_) {
        return;
    }
    float c_off[3] = {0.0f, 0.0f, 0.0f};
    float p_off[3] = {0.0f, 0.0f, 0.0f};
    (void)core::lighting::step_light_modulators_batch(&modulator_, 1u, p_delta, nullptr, c_off, p_off);
    _apply_to_targets();
    emit_signal("modulation_applied", effective_color_, effective_energy_, current_pos_offset_);
}

void LightSource3D::apply_budget_override(float p_energy_mult, bool p_shadow_allowed, bool p_visible_allowed) {
    budget_override_active_ = true;
    budget_energy_mult_     = std::max(0.0f, p_energy_mult);
    budget_shadow_allowed_  = p_shadow_allowed;
    budget_visible_allowed_ = p_visible_allowed;
    _apply_to_targets();
}

void LightSource3D::reset_budget_override() {
    budget_override_active_ = false;
    budget_energy_mult_     = 1.0f;
    budget_shadow_allowed_  = true;
    budget_visible_allowed_ = true;
    _apply_to_targets();
}

core::LightInstancePOD LightSource3D::build_primary_light_pod(uint16_t p_owner_slot) const {
    core::LightInstancePOD pod{};
    const godot::Vector3 world_pos = is_inside_tree() ? get_global_position() : get_position();
    pod.position[0] = world_pos.x;
    pod.position[1] = world_pos.y;
    pod.position[2] = world_pos.z;

    const godot::Color base_col = _compute_base_color();
    pod.color_rgb[0] = base_col.r;
    pod.color_rgb[1] = base_col.g;
    pod.color_rgb[2] = base_col.b;
    pod.base_energy  = is_lit_ ? energy_ : 0.0f;
    pod.priority     = importance_priority_;
    pod.owner_slot   = p_owner_slot;
    pod.shadow_policy = static_cast<core::LightShadowPolicy>(shadow_policy_);
    pod.flags = is_lit_ ? core::light_instance_flags::ENABLED : 0u;
    if (use_color_temperature_) {
        pod.flags |= core::light_instance_flags::USE_KELVIN;
    }
    if (flicker_enabled_ && modulator_initialized_) {
        pod.flags |= core::light_instance_flags::HAS_MODULATOR;
    }

    for (const auto &entry : bound_lights_) {
        if (auto *lt = godot::Object::cast_to<godot::Light3D>(godot::ObjectDB::get_instance(entry.light_id))) {
            const godot::Vector3 lpos = lt->is_inside_tree() ? lt->get_global_position() : world_pos;
            pod.position[0] = lpos.x;
            pod.position[1] = lpos.y;
            pod.position[2] = lpos.z;
            if (lt->is_inside_tree()) {
                const godot::Vector3 fwd = -lt->get_global_transform().basis.get_column(2).normalized();
                pod.direction[0] = fwd.x;
                pod.direction[1] = fwd.y;
                pod.direction[2] = fwd.z;
            }
            if (godot::Object::cast_to<godot::DirectionalLight3D>(lt)) {
                pod.kind = core::LightKind::DIRECTIONAL;
                pod.range = 1000.0f;
            } else if (godot::Object::cast_to<godot::SpotLight3D>(lt)) {
                pod.kind = core::LightKind::SPOT;
                pod.range = lt->get_param(godot::Light3D::PARAM_RANGE);
                pod.attenuation = lt->get_param(godot::Light3D::PARAM_ATTENUATION);
                const float deg = lt->get_param(godot::Light3D::PARAM_SPOT_ANGLE);
                pod.spot_angle_cos = std::cos(deg * (core::kLightingPi / 180.0f));
            } else {
                pod.kind = core::LightKind::OMNI;
                pod.range = lt->get_param(godot::Light3D::PARAM_RANGE);
                pod.attenuation = lt->get_param(godot::Light3D::PARAM_ATTENUATION);
            }
            if (entry.base_cast_shadow || lt->has_shadow()) {
                pod.flags |= core::light_instance_flags::CAST_SHADOW_REQUESTED;
            }
            break;
        }
    }

    return pod;
}

} // namespace ideam::godot_ext

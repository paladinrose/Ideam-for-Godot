#include "godot/materials/material_fx.h"

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void MaterialFX::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_target_material", "material"), &MaterialFX::set_target_material);
    ClassDB::bind_method(D_METHOD("get_target_material"), &MaterialFX::get_target_material);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "target_material", PROPERTY_HINT_RESOURCE_TYPE, "Material"),
        "set_target_material",
        "get_target_material"
    );

    ClassDB::bind_method(D_METHOD("set_mesh_source", "path"), &MaterialFX::set_mesh_source);
    ClassDB::bind_method(D_METHOD("get_mesh_source"), &MaterialFX::get_mesh_source);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "mesh_source", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "MeshInstance3D"),
        "set_mesh_source",
        "get_mesh_source"
    );

    ClassDB::bind_method(D_METHOD("set_surface_channel", "channel"), &MaterialFX::set_surface_channel);
    ClassDB::bind_method(D_METHOD("get_surface_channel"), &MaterialFX::get_surface_channel);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "surface_channel", PROPERTY_HINT_RANGE, "0,64,1"),
        "set_surface_channel",
        "get_surface_channel"
    );

    ClassDB::bind_method(
        D_METHOD("set_use_instance_shader_parameters", "enabled"),
        &MaterialFX::set_use_instance_shader_parameters
    );
    ClassDB::bind_method(
        D_METHOD("get_use_instance_shader_parameters"),
        &MaterialFX::get_use_instance_shader_parameters
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "use_instance_shader_parameters"),
        "set_use_instance_shader_parameters",
        "get_use_instance_shader_parameters"
    );

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &MaterialFX::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &MaterialFX::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_epsilon", "epsilon"), &MaterialFX::set_epsilon);
    ClassDB::bind_method(D_METHOD("get_epsilon"), &MaterialFX::get_epsilon);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "epsilon", PROPERTY_HINT_RANGE, "0.0,0.1,0.0001"),
        "set_epsilon",
        "get_epsilon"
    );

    ClassDB::bind_method(D_METHOD("set_effects", "effects"), &MaterialFX::set_effects);
    ClassDB::bind_method(D_METHOD("get_effects"), &MaterialFX::get_effects);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "effects", PROPERTY_HINT_ARRAY_TYPE, "MaterialEffectResource"),
        "set_effects",
        "get_effects"
    );

    ClassDB::bind_method(
        D_METHOD("bind_mesh_instance", "mesh", "surface_channel"),
        &MaterialFX::bind_mesh_instance,
        DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("add_effect", "effect"), &MaterialFX::add_effect);
    ClassDB::bind_method(D_METHOD("remove_effect", "effect"), &MaterialFX::remove_effect);
    ClassDB::bind_method(D_METHOD("remove_effect_at", "index"), &MaterialFX::remove_effect_at);
    ClassDB::bind_method(D_METHOD("find_effect_index", "effect_name"), &MaterialFX::find_effect_index);

    ClassDB::bind_method(D_METHOD("set_effect_value", "index", "value"), &MaterialFX::set_effect_value);
    ClassDB::bind_method(D_METHOD("get_effect_value", "index"), &MaterialFX::get_effect_value);
    ClassDB::bind_method(
        D_METHOD("tween_effect", "index", "target_value", "duration", "override_priority"),
        &MaterialFX::tween_effect,
        DEFVAL(-1.0f),
        DEFVAL(-1)
    );
    ClassDB::bind_method(
        D_METHOD("tween_effect_by_name", "effect_name", "target_value", "duration", "override_priority"),
        &MaterialFX::tween_effect_by_name,
        DEFVAL(-1.0f),
        DEFVAL(-1)
    );
    ClassDB::bind_method(
        D_METHOD("tween_effect_to_default", "index", "duration"),
        &MaterialFX::tween_effect_to_default,
        DEFVAL(-1.0f)
    );
    ClassDB::bind_method(D_METHOD("stop_effect_tween", "index"), &MaterialFX::stop_effect_tween);
    ClassDB::bind_method(D_METHOD("reset_all_to_default"), &MaterialFX::reset_all_to_default);
    ClassDB::bind_method(D_METHOD("step_effects", "delta"), &MaterialFX::step_effects);
    ClassDB::bind_method(D_METHOD("evaluate_and_apply"), &MaterialFX::evaluate_and_apply);
    ClassDB::bind_method(D_METHOD("restore_base_values"), &MaterialFX::restore_base_values);
    ClassDB::bind_method(D_METHOD("get_telemetry"), &MaterialFX::get_telemetry);

    ADD_SIGNAL(MethodInfo("effect_added", PropertyInfo(Variant::OBJECT, "effect", PROPERTY_HINT_RESOURCE_TYPE, "MaterialEffectResource")));
    ADD_SIGNAL(MethodInfo("effect_removed", PropertyInfo(Variant::OBJECT, "effect", PROPERTY_HINT_RESOURCE_TYPE, "MaterialEffectResource")));
    ADD_SIGNAL(MethodInfo("effect_tween_started", PropertyInfo(Variant::INT, "effect_index")));
    ADD_SIGNAL(MethodInfo("effect_tween_finished", PropertyInfo(Variant::INT, "effect_index")));
    ADD_SIGNAL(MethodInfo("channels_applied", PropertyInfo(Variant::INT, "dirty_count")));
}

void MaterialFX::_ready() {
    if (is_ready_) {
        return;
    }
    is_ready_ = true;
    _sync_target_from_mesh();
    _rebuild_tracks_and_channels();
    evaluate_and_apply();
    set_process(auto_process_);
}

void MaterialFX::_process(double p_delta) {
    if (!auto_process_) {
        return;
    }
    step_effects(static_cast<float>(p_delta));
}

void MaterialFX::_sync_target_from_mesh() {
    if (!is_inside_tree() || mesh_source_.is_empty()) {
        return;
    }
    godot::Node *n = get_node_or_null(mesh_source_);
    auto *mesh     = godot::Object::cast_to<godot::MeshInstance3D>(n);
    if (!mesh) {
        return;
    }
    if (!use_instance_shader_params_ && target_material_.is_null()) {
        if (surface_channel_ >= 0 && surface_channel_ < mesh->get_surface_override_material_count()) {
            godot::Ref<godot::Material> mat = mesh->get_surface_override_material(surface_channel_);
            if (mat.is_null()) {
                mat = mesh->get_active_material(surface_channel_);
            }
            if (mat.is_valid()) {
                target_material_ = mat;
            }
        }
    }
}

godot::Variant MaterialFX::_read_target_property(const godot::StringName &p_name) const {
    if (use_instance_shader_params_ && is_inside_tree() && !mesh_source_.is_empty()) {
        if (auto *geom = godot::Object::cast_to<godot::GeometryInstance3D>(get_node_or_null(mesh_source_))) {
            return geom->get_instance_shader_parameter(p_name);
        }
    }
    if (target_material_.is_null()) {
        return godot::Variant();
    }
    if (auto *sm = godot::Object::cast_to<godot::ShaderMaterial>(target_material_.ptr())) {
        return sm->get_shader_parameter(p_name);
    }
    return target_material_->get(p_name);
}

void MaterialFX::_write_target_property(const godot::StringName &p_name, const godot::Variant &p_val) const {
    if (use_instance_shader_params_ && is_inside_tree() && !mesh_source_.is_empty()) {
        if (auto *geom = godot::Object::cast_to<godot::GeometryInstance3D>(get_node_or_null(mesh_source_))) {
            geom->set_instance_shader_parameter(p_name, p_val);
            return;
        }
    }
    if (target_material_.is_null()) {
        return;
    }
    if (auto *sm = godot::Object::cast_to<godot::ShaderMaterial>(target_material_.ptr())) {
        sm->set_shader_parameter(p_name, p_val);
        return;
    }
    target_material_->set(p_name, p_val);
}

void MaterialFX::_ensure_channel_slot(
    const godot::String &p_name,
    core::MaterialChannelValueKind p_kind,
    core::MaterialBlendMode p_blend_mode
) {
    if (p_name.is_empty()) {
        return;
    }
    const godot::CharString utf8 = p_name.utf8();
    const uint64_t hash          = core::fnv1a_64_material_channel(std::string_view(utf8.get_data(), static_cast<size_t>(utf8.length())));

    for (size_t i = 0u; i < channel_metas_.size(); ++i) {
        if (channel_metas_[i].hash == hash && channel_metas_[i].kind == p_kind) {
            return;
        }
    }

    ChannelSlotMeta meta;
    meta.hash          = hash;
    meta.property_name = godot::StringName(p_name);
    meta.kind          = p_kind;
    meta.blend_mode    = p_blend_mode;

    core::MaterialResolvedChannelPOD pod{};
    pod.channel_hash = hash;
    pod.value_kind   = p_kind;
    pod.blend_mode   = p_blend_mode;

    const godot::Variant cur = _read_target_property(meta.property_name);
    if (cur.get_type() != godot::Variant::NIL) {
        meta.base_captured = true;
        switch (p_kind) {
            case core::MaterialChannelValueKind::FLOAT:
                if (cur.get_type() == godot::Variant::FLOAT || cur.get_type() == godot::Variant::INT) {
                    pod.base_float     = static_cast<float>(cur);
                    pod.resolved_float = pod.base_float;
                }
                break;
            case core::MaterialChannelValueKind::COLOR:
                if (cur.get_type() == godot::Variant::COLOR) {
                    const godot::Color c = cur;
                    pod.base_rgba[0]     = c.r;
                    pod.base_rgba[1]     = c.g;
                    pod.base_rgba[2]     = c.b;
                    pod.base_rgba[3]     = c.a;
                    for (int k = 0; k < 4; ++k) {
                        pod.resolved_rgba[k] = pod.base_rgba[k];
                    }
                }
                break;
            case core::MaterialChannelValueKind::BOOL:
                if (cur.get_type() == godot::Variant::BOOL) {
                    pod.base_bool     = static_cast<bool>(cur) ? 1u : 0u;
                    pod.resolved_bool = pod.base_bool;
                }
                break;
            case core::MaterialChannelValueKind::TEXTURE:
                if (cur.get_type() == godot::Variant::OBJECT) {
                    meta.base_texture = cur;
                }
                break;
            default:
                break;
        }
    }

    channel_metas_.push_back(std::move(meta));
    dod_.resolved_channels().push_back(pod);
}

void MaterialFX::_rebuild_tracks_and_channels() {
    // Preserve normalized progress across rebuilds when possible.
    std::vector<float> prev_values(track_ids_.size(), -1.0f);
    for (size_t i = 0u; i < track_ids_.size(); ++i) {
        const size_t ti = dod_.find_track_index(track_ids_[i]);
        if (ti < dod_.tracks().size()) {
            prev_values[i] = dod_.tracks()[ti].current_value;
        }
    }

    dod_.clear();
    channel_metas_.clear();
    track_ids_.clear();

    for (int64_t i = 0; i < effects_.size(); ++i) {
        const godot::Ref<MaterialEffectResource> fx = effects_[i];
        if (fx.is_null()) {
            track_ids_.push_back(0u);
            continue;
        }

        const float init_val = (static_cast<size_t>(i) < prev_values.size() && prev_values[i] >= 0.0f)
            ? prev_values[i]
            : fx->get_default_value();

        const uint32_t tid = dod_.allocate_track(
            static_cast<uint32_t>(i),
            fx->get_priority(),
            init_val,
            fx->get_default_tween_duration(),
            static_cast<core::MaterialTrackEaseMode>(fx->get_ease_mode()),
            fx->get_loop(),
            fx->get_ping_pong()
        );
        track_ids_.push_back(tid);

        const auto f_blend = static_cast<core::MaterialBlendMode>(fx->get_float_blend_mode());
        const auto c_blend = static_cast<core::MaterialBlendMode>(fx->get_color_blend_mode());

        const godot::PackedStringArray f_targets = fx->get_float_targets();
        for (int64_t j = 0; j < f_targets.size(); ++j) {
            _ensure_channel_slot(f_targets[j], core::MaterialChannelValueKind::FLOAT, f_blend);
        }
        const godot::PackedStringArray c_targets = fx->get_color_targets();
        for (int64_t j = 0; j < c_targets.size(); ++j) {
            _ensure_channel_slot(c_targets[j], core::MaterialChannelValueKind::COLOR, c_blend);
        }
        const godot::PackedStringArray b_targets = fx->get_bool_targets();
        for (int64_t j = 0; j < b_targets.size(); ++j) {
            _ensure_channel_slot(b_targets[j], core::MaterialChannelValueKind::BOOL, core::MaterialBlendMode::PRIORITY);
        }
        const godot::PackedStringArray t_targets = fx->get_texture_targets();
        for (int64_t j = 0; j < t_targets.size(); ++j) {
            _ensure_channel_slot(t_targets[j], core::MaterialChannelValueKind::TEXTURE, core::MaterialBlendMode::PRIORITY);
        }
    }

    tracks_dirty_ = false;
}

uint32_t MaterialFX::_apply_resolved_channels(bool p_force_all) {
    uint32_t applied = 0u;
    auto &channels   = dod_.resolved_channels();
    for (size_t c = 0u; c < channels.size() && c < channel_metas_.size(); ++c) {
        const core::MaterialResolvedChannelPOD &ch = channels[c];
        if (!p_force_all && ch.dirty == 0u) {
            continue;
        }

        const ChannelSlotMeta &meta = channel_metas_[c];
        switch (ch.value_kind) {
            case core::MaterialChannelValueKind::FLOAT:
                _write_target_property(meta.property_name, ch.resolved_float);
                ++applied;
                break;
            case core::MaterialChannelValueKind::COLOR:
                _write_target_property(
                    meta.property_name,
                    godot::Color(ch.resolved_rgba[0], ch.resolved_rgba[1], ch.resolved_rgba[2], ch.resolved_rgba[3])
                );
                ++applied;
                break;
            case core::MaterialChannelValueKind::BOOL:
                _write_target_property(meta.property_name, ch.resolved_bool != 0u);
                ++applied;
                break;
            case core::MaterialChannelValueKind::TEXTURE: {
                if (ch.has_override != 0u && ch.resolved_texture_index > 0u &&
                    ch.resolved_texture_index <= sample_textures_.size()) {
                    _write_target_property(meta.property_name, sample_textures_[ch.resolved_texture_index - 1u]);
                } else if (meta.base_captured) {
                    _write_target_property(meta.property_name, meta.base_texture);
                }
                ++applied;
                break;
            }
            default:
                break;
        }
    }

    if (applied > 0u) {
        dod_.record_rid_syncs(applied);
        emit_signal("channels_applied", static_cast<int32_t>(applied));
    }
    return applied;
}

void MaterialFX::set_target_material(const godot::Ref<godot::Material> &p_material) {
    if (target_material_ == p_material) {
        return;
    }
    target_material_ = p_material;
    tracks_dirty_    = true;
    if (is_ready_) {
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
}

void MaterialFX::set_mesh_source(const godot::NodePath &p_path) {
    if (mesh_source_ == p_path) {
        return;
    }
    mesh_source_  = p_path;
    tracks_dirty_ = true;
    if (is_ready_) {
        _sync_target_from_mesh();
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
}

void MaterialFX::set_surface_channel(int32_t p_channel) {
    const int32_t clamped = std::max<int32_t>(0, p_channel);
    if (surface_channel_ == clamped) {
        return;
    }
    surface_channel_ = clamped;
    if (is_ready_) {
        _sync_target_from_mesh();
        evaluate_and_apply();
    }
}

void MaterialFX::set_use_instance_shader_parameters(bool p_enabled) {
    if (use_instance_shader_params_ == p_enabled) {
        return;
    }
    use_instance_shader_params_ = p_enabled;
    tracks_dirty_               = true;
    if (is_ready_) {
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
}

void MaterialFX::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
    if (is_ready_) {
        set_process(auto_process_);
    }
}

void MaterialFX::set_epsilon(float p_epsilon) {
    epsilon_ = std::max(0.0f, p_epsilon);
}

void MaterialFX::set_effects(const godot::TypedArray<MaterialEffectResource> &p_effects) {
    effects_      = p_effects;
    tracks_dirty_ = true;
    if (is_ready_) {
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
}

void MaterialFX::bind_mesh_instance(godot::MeshInstance3D *p_mesh, int32_t p_surface_channel) {
    surface_channel_ = std::max<int32_t>(0, p_surface_channel);
    if (!p_mesh) {
        mesh_source_ = godot::NodePath();
        return;
    }
    if (is_inside_tree() && p_mesh->is_inside_tree()) {
        mesh_source_ = get_path_to(p_mesh);
    }
    if (!use_instance_shader_params_ && surface_channel_ < p_mesh->get_surface_override_material_count()) {
        godot::Ref<godot::Material> mat = p_mesh->get_surface_override_material(surface_channel_);
        if (mat.is_null()) {
            mat = p_mesh->get_active_material(surface_channel_);
        }
        if (mat.is_valid()) {
            target_material_ = mat;
        }
    }
    tracks_dirty_ = true;
    if (is_ready_) {
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
}

int32_t MaterialFX::add_effect(const godot::Ref<MaterialEffectResource> &p_effect) {
    if (p_effect.is_null()) {
        return -1;
    }
    const int64_t existing = effects_.find(p_effect);
    if (existing >= 0) {
        return static_cast<int32_t>(existing);
    }
    const int32_t idx = static_cast<int32_t>(effects_.size());
    effects_.append(p_effect);
    tracks_dirty_ = true;
    if (is_ready_) {
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
    emit_signal("effect_added", p_effect);
    return idx;
}

void MaterialFX::remove_effect(const godot::Ref<MaterialEffectResource> &p_effect) {
    const int64_t idx = effects_.find(p_effect);
    if (idx >= 0) {
        remove_effect_at(static_cast<int32_t>(idx));
    }
}

void MaterialFX::remove_effect_at(int32_t p_index) {
    if (p_index < 0 || p_index >= effects_.size()) {
        return;
    }
    const godot::Ref<MaterialEffectResource> removed = effects_[p_index];
    effects_.remove_at(p_index);
    tracks_dirty_ = true;
    if (is_ready_) {
        _rebuild_tracks_and_channels();
        evaluate_and_apply();
    }
    emit_signal("effect_removed", removed);
}

int32_t MaterialFX::find_effect_index(const godot::StringName &p_name) const {
    for (int64_t i = 0; i < effects_.size(); ++i) {
        const godot::Ref<MaterialEffectResource> fx = effects_[i];
        if (fx.is_valid() && fx->get_effect_name() == p_name) {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

void MaterialFX::set_effect_value(int32_t p_index, float p_value) {
    if (tracks_dirty_) {
        _rebuild_tracks_and_channels();
    }
    if (p_index < 0 || static_cast<size_t>(p_index) >= track_ids_.size()) {
        return;
    }
    const size_t ti = dod_.find_track_index(track_ids_[static_cast<size_t>(p_index)]);
    if (ti < dod_.tracks().size()) {
        auto &trk        = dod_.tracks()[ti];
        trk.current_value = std::clamp(p_value, 0.0f, 1.0f);
        trk.flags        &= ~core::material_track_flags::TWEENING;
        trk.flags        |= core::material_track_flags::DIRTY;
        evaluate_and_apply();
    }
}

float MaterialFX::get_effect_value(int32_t p_index) const {
    if (p_index < 0 || static_cast<size_t>(p_index) >= track_ids_.size()) {
        return 0.0f;
    }
    const size_t ti = dod_.find_track_index(track_ids_[static_cast<size_t>(p_index)]);
    if (ti < dod_.tracks().size()) {
        return dod_.tracks()[ti].current_value;
    }
    return 0.0f;
}

void MaterialFX::tween_effect(
    int32_t p_index,
    float p_target_value,
    float p_duration,
    int32_t p_override_priority
) {
    if (tracks_dirty_) {
        _rebuild_tracks_and_channels();
    }
    if (p_index < 0 || static_cast<size_t>(p_index) >= track_ids_.size()) {
        return;
    }
    const size_t ti = dod_.find_track_index(track_ids_[static_cast<size_t>(p_index)]);
    if (ti >= dod_.tracks().size()) {
        return;
    }

    const godot::Ref<MaterialEffectResource> fx = effects_[p_index];
    auto &trk = dod_.tracks()[ti];
    trk.start_value  = trk.current_value;
    trk.target_value = std::clamp(p_target_value, 0.0f, 1.0f);
    trk.elapsed_time = 0.0f;
    trk.duration     = (p_duration >= 0.0f)
        ? p_duration
        : (fx.is_valid() ? fx->get_default_tween_duration() : 0.1f);
    if (p_override_priority >= 0) {
        trk.priority = p_override_priority;
    }
    trk.flags |= core::material_track_flags::ACTIVE | core::material_track_flags::TWEENING;

    emit_signal("effect_tween_started", p_index);

    if (trk.duration <= 1e-6f) {
        step_effects(0.0f);
    }
}

bool MaterialFX::tween_effect_by_name(
    const godot::StringName &p_name,
    float p_target_value,
    float p_duration,
    int32_t p_override_priority
) {
    const int32_t idx = find_effect_index(p_name);
    if (idx < 0) {
        return false;
    }
    tween_effect(idx, p_target_value, p_duration, p_override_priority);
    return true;
}

void MaterialFX::tween_effect_to_default(int32_t p_index, float p_duration) {
    if (p_index < 0 || p_index >= effects_.size()) {
        return;
    }
    const godot::Ref<MaterialEffectResource> fx = effects_[p_index];
    const float def_v = fx.is_valid() ? fx->get_default_value() : 0.0f;
    tween_effect(p_index, def_v, p_duration, -1);
}

void MaterialFX::stop_effect_tween(int32_t p_index) {
    if (p_index < 0 || static_cast<size_t>(p_index) >= track_ids_.size()) {
        return;
    }
    const size_t ti = dod_.find_track_index(track_ids_[static_cast<size_t>(p_index)]);
    if (ti < dod_.tracks().size()) {
        auto &trk = dod_.tracks()[ti];
        if ((trk.flags & core::material_track_flags::TWEENING) != 0u) {
            trk.flags    &= ~core::material_track_flags::TWEENING;
            trk.priority  = trk.base_priority;
            emit_signal("effect_tween_finished", p_index);
        }
    }
}

void MaterialFX::reset_all_to_default() {
    if (tracks_dirty_) {
        _rebuild_tracks_and_channels();
    }
    for (auto &trk : dod_.tracks()) {
        trk.current_value = trk.default_value;
        trk.priority      = trk.base_priority;
        trk.flags        &= ~core::material_track_flags::TWEENING;
        trk.flags        |= core::material_track_flags::DIRTY;
    }
    evaluate_and_apply();
}

int32_t MaterialFX::step_effects(float p_delta) {
    if (tracks_dirty_) {
        _rebuild_tracks_and_channels();
    }

    std::vector<uint8_t> was_tweening(dod_.tracks().size(), 0u);
    for (size_t i = 0u; i < dod_.tracks().size(); ++i) {
        was_tweening[i] = ((dod_.tracks()[i].flags & core::material_track_flags::TWEENING) != 0u) ? 1u : 0u;
    }

    dod_.step_tracks(p_delta);

    bool any_dirty = false;
    for (size_t i = 0u; i < dod_.tracks().size(); ++i) {
        const auto &trk = dod_.tracks()[i];
        if ((trk.flags & core::material_track_flags::DIRTY) != 0u) {
            any_dirty = true;
        }
        if (was_tweening[i] != 0u && (trk.flags & core::material_track_flags::TWEENING) == 0u) {
            emit_signal("effect_tween_finished", static_cast<int32_t>(trk.effect_index));
        }
    }

    if (!any_dirty) {
        return 0;
    }
    return evaluate_and_apply();
}

int32_t MaterialFX::evaluate_and_apply() {
    if (tracks_dirty_) {
        _rebuild_tracks_and_channels();
    }

    dod_.samples().clear();
    sample_textures_.clear();

    auto hash_name = [](const godot::String &p_s) -> uint64_t {
        const godot::CharString u = p_s.utf8();
        return core::fnv1a_64_material_channel(std::string_view(u.get_data(), static_cast<size_t>(u.length())));
    };

    for (size_t i = 0u; i < dod_.tracks().size(); ++i) {
        auto &trk = dod_.tracks()[i];
        trk.flags &= ~core::material_track_flags::DIRTY;
        if ((trk.flags & core::material_track_flags::ACTIVE) == 0u) {
            continue;
        }
        const int64_t fx_idx = static_cast<int64_t>(trk.effect_index);
        if (fx_idx < 0 || fx_idx >= effects_.size()) {
            continue;
        }
        const godot::Ref<MaterialEffectResource> fx = effects_[fx_idx];
        if (fx.is_null()) {
            continue;
        }

        const float t      = trk.current_value;
        const auto f_blend = static_cast<core::MaterialBlendMode>(fx->get_float_blend_mode());
        const auto c_blend = static_cast<core::MaterialBlendMode>(fx->get_color_blend_mode());

        const godot::PackedStringArray f_targets = fx->get_float_targets();
        for (int64_t j = 0; j < f_targets.size(); ++j) {
            if (f_targets[j].is_empty()) continue;
            core::MaterialEffectSamplePOD smp{};
            smp.channel_hash = hash_name(f_targets[j]);
            smp.track_id     = trk.track_id;
            smp.priority     = trk.priority;
            smp.value_kind   = core::MaterialChannelValueKind::FLOAT;
            smp.blend_mode   = f_blend;
            smp.float_value  = fx->sample_float(static_cast<int32_t>(j), t);
            dod_.samples().push_back(smp);
        }

        const godot::PackedStringArray c_targets = fx->get_color_targets();
        for (int64_t j = 0; j < c_targets.size(); ++j) {
            if (c_targets[j].is_empty()) continue;
            const godot::Color col = fx->sample_color(static_cast<int32_t>(j), t);
            core::MaterialEffectSamplePOD smp{};
            smp.channel_hash  = hash_name(c_targets[j]);
            smp.track_id      = trk.track_id;
            smp.priority      = trk.priority;
            smp.value_kind    = core::MaterialChannelValueKind::COLOR;
            smp.blend_mode    = c_blend;
            smp.color_rgba[0] = col.r;
            smp.color_rgba[1] = col.g;
            smp.color_rgba[2] = col.b;
            smp.color_rgba[3] = col.a;
            dod_.samples().push_back(smp);
        }

        const godot::PackedStringArray b_targets = fx->get_bool_targets();
        for (int64_t j = 0; j < b_targets.size(); ++j) {
            if (b_targets[j].is_empty()) continue;
            core::MaterialEffectSamplePOD smp{};
            smp.channel_hash = hash_name(b_targets[j]);
            smp.track_id     = trk.track_id;
            smp.priority     = trk.priority;
            smp.value_kind   = core::MaterialChannelValueKind::BOOL;
            smp.blend_mode   = core::MaterialBlendMode::PRIORITY;
            smp.bool_value   = fx->sample_bool(static_cast<int32_t>(j), t) ? 1u : 0u;
            dod_.samples().push_back(smp);
        }

        const godot::PackedStringArray t_targets = fx->get_texture_targets();
        for (int64_t j = 0; j < t_targets.size(); ++j) {
            if (t_targets[j].is_empty()) continue;
            const godot::Ref<godot::Texture2D> tex = fx->sample_texture(static_cast<int32_t>(j));
            if (tex.is_null()) continue;
            sample_textures_.push_back(tex);
            core::MaterialEffectSamplePOD smp{};
            smp.channel_hash  = hash_name(t_targets[j]);
            smp.track_id      = trk.track_id;
            smp.priority      = trk.priority;
            smp.value_kind    = core::MaterialChannelValueKind::TEXTURE;
            smp.blend_mode    = core::MaterialBlendMode::PRIORITY;
            smp.texture_index = static_cast<uint32_t>(sample_textures_.size());
            dod_.samples().push_back(smp);
        }
    }

    dod_.resolve_channels(epsilon_);
    return static_cast<int32_t>(_apply_resolved_channels(false));
}

void MaterialFX::restore_base_values() {
    auto &channels = dod_.resolved_channels();
    for (size_t c = 0u; c < channels.size() && c < channel_metas_.size(); ++c) {
        const ChannelSlotMeta &meta = channel_metas_[c];
        if (!meta.base_captured) {
            continue;
        }
        core::MaterialResolvedChannelPOD &ch = channels[c];
        switch (ch.value_kind) {
            case core::MaterialChannelValueKind::FLOAT:
                ch.resolved_float = ch.base_float;
                _write_target_property(meta.property_name, ch.base_float);
                break;
            case core::MaterialChannelValueKind::COLOR:
                for (int k = 0; k < 4; ++k) {
                    ch.resolved_rgba[k] = ch.base_rgba[k];
                }
                _write_target_property(
                    meta.property_name,
                    godot::Color(ch.base_rgba[0], ch.base_rgba[1], ch.base_rgba[2], ch.base_rgba[3])
                );
                break;
            case core::MaterialChannelValueKind::BOOL:
                ch.resolved_bool = ch.base_bool;
                _write_target_property(meta.property_name, ch.base_bool != 0u);
                break;
            case core::MaterialChannelValueKind::TEXTURE:
                ch.resolved_texture_index = 0u;
                _write_target_property(meta.property_name, meta.base_texture);
                break;
            default:
                break;
        }
        ch.dirty = 0u;
    }
}

godot::Dictionary MaterialFX::get_telemetry() const {
    const core::MaterialBatchTelemetryPOD &t = dod_.get_telemetry();
    godot::Dictionary d;
    d["active_track_count"]     = static_cast<int64_t>(t.active_track_count);
    d["completed_track_count"]  = static_cast<int64_t>(t.completed_track_count);
    d["resolved_channel_count"] = static_cast<int64_t>(t.resolved_channel_count);
    d["dirty_channel_count"]    = static_cast<int64_t>(t.dirty_channel_count);
    d["rid_sync_count"]         = static_cast<int64_t>(t.rid_sync_count);
    d["frame_counter"]          = static_cast<int64_t>(t.frame_counter);
    return d;
}

} // namespace ideam::godot_ext

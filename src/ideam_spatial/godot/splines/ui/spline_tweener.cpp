#include "godot/splines/ui/spline_tweener.h"

#include <godot_cpp/classes/canvas_item.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

// ============================================================================
// SplineTweenTrack Implementation
// ============================================================================

void SplineTweenTrack::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(TWEEN_TRACK_BLEND_SHAPE);
    BIND_ENUM_CONSTANT(TWEEN_TRACK_PROPERTY_LERP);
    BIND_ENUM_CONSTANT(TWEEN_TRACK_SHADER_PARAMETER);
    BIND_ENUM_CONSTANT(TWEEN_TRACK_VECTOR3_OFFSET);
    BIND_ENUM_CONSTANT(TWEEN_TRACK_COLOR_GRADIENT);

    ClassDB::bind_method(D_METHOD("set_track_name", "name"), &SplineTweenTrack::set_track_name);
    ClassDB::bind_method(D_METHOD("get_track_name"), &SplineTweenTrack::get_track_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "track_name"), "set_track_name", "get_track_name");

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &SplineTweenTrack::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &SplineTweenTrack::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_track_mode", "mode"), &SplineTweenTrack::set_track_mode);
    ClassDB::bind_method(D_METHOD("get_track_mode"), &SplineTweenTrack::get_track_mode);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "track_mode",
            PROPERTY_HINT_ENUM,
            "BlendShape Weight:0,Property Lerp:1,Shader Uniform:2,Spline3D Vector Offset:3,Spline4D Color Gradient:4"
        ),
        "set_track_mode",
        "get_track_mode"
    );

    ClassDB::bind_method(D_METHOD("set_target_subpath", "path"), &SplineTweenTrack::set_target_subpath);
    ClassDB::bind_method(D_METHOD("get_target_subpath"), &SplineTweenTrack::get_target_subpath);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_subpath"), "set_target_subpath", "get_target_subpath");

    ClassDB::bind_method(D_METHOD("set_target_key", "key"), &SplineTweenTrack::set_target_key);
    ClassDB::bind_method(D_METHOD("get_target_key"), &SplineTweenTrack::get_target_key);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "target_key"), "set_target_key", "get_target_key");

    ClassDB::bind_method(D_METHOD("set_weight_scale", "scale"), &SplineTweenTrack::set_weight_scale);
    ClassDB::bind_method(D_METHOD("get_weight_scale"), &SplineTweenTrack::get_weight_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "weight_scale"), "set_weight_scale", "get_weight_scale");

    ClassDB::bind_method(D_METHOD("set_weight_bias", "bias"), &SplineTweenTrack::set_weight_bias);
    ClassDB::bind_method(D_METHOD("get_weight_bias"), &SplineTweenTrack::get_weight_bias);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "weight_bias"), "set_weight_bias", "get_weight_bias");

    ClassDB::bind_method(D_METHOD("set_from_value", "val"), &SplineTweenTrack::set_from_value);
    ClassDB::bind_method(D_METHOD("get_from_value"), &SplineTweenTrack::get_from_value);
    ADD_PROPERTY(PropertyInfo(Variant::NIL, "from_value", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_NIL_IS_VARIANT), "set_from_value", "get_from_value");

    ClassDB::bind_method(D_METHOD("set_to_value", "val"), &SplineTweenTrack::set_to_value);
    ClassDB::bind_method(D_METHOD("get_to_value"), &SplineTweenTrack::get_to_value);
    ADD_PROPERTY(PropertyInfo(Variant::NIL, "to_value", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_NIL_IS_VARIANT), "set_to_value", "get_to_value");

    ClassDB::bind_method(D_METHOD("set_curve_1d", "curve"), &SplineTweenTrack::set_curve_1d);
    ClassDB::bind_method(D_METHOD("get_curve_1d"), &SplineTweenTrack::get_curve_1d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "curve_1d", PROPERTY_HINT_RESOURCE_TYPE, "Spline1DResource"),
        "set_curve_1d",
        "get_curve_1d"
    );

    ClassDB::bind_method(D_METHOD("set_offset_spline_3d", "spline"), &SplineTweenTrack::set_offset_spline_3d);
    ClassDB::bind_method(D_METHOD("get_offset_spline_3d"), &SplineTweenTrack::get_offset_spline_3d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "offset_spline_3d", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"),
        "set_offset_spline_3d",
        "get_offset_spline_3d"
    );

    ClassDB::bind_method(D_METHOD("set_color_spline_4d", "spline"), &SplineTweenTrack::set_color_spline_4d);
    ClassDB::bind_method(D_METHOD("get_color_spline_4d"), &SplineTweenTrack::get_color_spline_4d);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "color_spline_4d", PROPERTY_HINT_RESOURCE_TYPE, "Spline4DResource"),
        "set_color_spline_4d",
        "get_color_spline_4d"
    );

    ClassDB::bind_method(
        D_METHOD("sample_weight", "percent", "weighted"),
        &SplineTweenTrack::sample_weight,
        DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("sample_evaluated_variant", "percent", "weighted"),
        &SplineTweenTrack::sample_evaluated_variant,
        DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("apply_to_root", "root", "percent", "weighted"),
        &SplineTweenTrack::apply_to_root,
        DEFVAL(true)
    );

    ClassDB::bind_method(D_METHOD("_on_sub_spline_changed"), &SplineTweenTrack::_on_sub_spline_changed);
}

SplineTweenTrack::~SplineTweenTrack() {
    const godot::Callable cb(this, "_on_sub_spline_changed");
    if (curve_1d_.is_valid() && curve_1d_->is_connected("changed", cb)) {
        curve_1d_->disconnect("changed", cb);
    }
    if (offset_spline_3d_.is_valid() && offset_spline_3d_->is_connected("changed", cb)) {
        offset_spline_3d_->disconnect("changed", cb);
    }
    if (color_spline_4d_.is_valid() && color_spline_4d_->is_connected("changed", cb)) {
        color_spline_4d_->disconnect("changed", cb);
    }
}

void SplineTweenTrack::_on_sub_spline_changed() {
    emit_signal("geometry_changed");
    emit_changed();
}

godot::Dictionary SplineTweenTrack::get_snapshot_state() const {
    godot::Dictionary d;
    d["track_name"]     = track_name_;
    d["enabled"]        = enabled_;
    d["track_mode"]     = static_cast<int32_t>(track_mode_);
    d["target_subpath"] = target_subpath_;
    d["target_key"]     = target_key_;
    d["weight_scale"]   = weight_scale_;
    d["weight_bias"]    = weight_bias_;
    d["from_value"]     = from_value_;
    d["to_value"]       = to_value_;
    if (curve_1d_.is_valid()) {
        d["curve_1d_state"] = curve_1d_->get_snapshot_state();
    }
    return d;
}

void SplineTweenTrack::apply_snapshot_state(const godot::Dictionary &p_state) {
    if (p_state.has("track_name")) track_name_ = p_state["track_name"];
    if (p_state.has("enabled")) enabled_ = static_cast<bool>(p_state["enabled"]);
    if (p_state.has("track_mode")) track_mode_ = static_cast<SplineTweenTrackMode>(static_cast<int32_t>(p_state["track_mode"]));
    if (p_state.has("target_subpath")) target_subpath_ = p_state["target_subpath"];
    if (p_state.has("target_key")) target_key_ = p_state["target_key"];
    if (p_state.has("weight_scale")) weight_scale_ = static_cast<real_t>(p_state["weight_scale"]);
    if (p_state.has("weight_bias")) weight_bias_ = static_cast<real_t>(p_state["weight_bias"]);
    if (p_state.has("from_value")) from_value_ = p_state["from_value"];
    if (p_state.has("to_value")) to_value_ = p_state["to_value"];
    if (p_state.has("curve_1d_state")) {
        if (curve_1d_.is_null()) {
            set_curve_1d(Spline1DResource::create_zero_to_one());
        }
        if (curve_1d_.is_valid()) {
            curve_1d_->apply_snapshot_state(p_state["curve_1d_state"]);
        }
    }
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_track_name(const godot::String &p_name) {
    track_name_ = p_name;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_track_mode(SplineTweenTrackMode p_mode) {
    track_mode_ = p_mode;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_target_subpath(const godot::NodePath &p_path) {
    target_subpath_ = p_path;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_target_key(const godot::StringName &p_key) {
    target_key_ = p_key;
    if (track_name_ == "Track" && !godot::String(p_key).is_empty()) {
        track_name_ = godot::String(p_key);
    }
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_weight_scale(real_t p_scale) {
    weight_scale_ = p_scale;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_weight_bias(real_t p_bias) {
    weight_bias_ = p_bias;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_from_value(const godot::Variant &p_val) {
    from_value_ = p_val;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_to_value(const godot::Variant &p_val) {
    to_value_ = p_val;
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_curve_1d(const godot::Ref<Spline1DResource> &p_curve) {
    if (curve_1d_ == p_curve) return;
    const godot::Callable cb(this, "_on_sub_spline_changed");
    if (curve_1d_.is_valid() && curve_1d_->is_connected("changed", cb)) {
        curve_1d_->disconnect("changed", cb);
    }
    curve_1d_ = p_curve;
    if (curve_1d_.is_valid() && !curve_1d_->is_connected("changed", cb)) {
        curve_1d_->connect("changed", cb);
    }
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_offset_spline_3d(const godot::Ref<Spline3DResource> &p_spline) {
    if (offset_spline_3d_ == p_spline) return;
    const godot::Callable cb(this, "_on_sub_spline_changed");
    if (offset_spline_3d_.is_valid() && offset_spline_3d_->is_connected("changed", cb)) {
        offset_spline_3d_->disconnect("changed", cb);
    }
    offset_spline_3d_ = p_spline;
    if (offset_spline_3d_.is_valid() && !offset_spline_3d_->is_connected("changed", cb)) {
        offset_spline_3d_->connect("changed", cb);
    }
    _on_sub_spline_changed();
}

void SplineTweenTrack::set_color_spline_4d(const godot::Ref<Spline4DResource> &p_spline) {
    if (color_spline_4d_ == p_spline) return;
    const godot::Callable cb(this, "_on_sub_spline_changed");
    if (color_spline_4d_.is_valid() && color_spline_4d_->is_connected("changed", cb)) {
        color_spline_4d_->disconnect("changed", cb);
    }
    color_spline_4d_ = p_spline;
    if (color_spline_4d_.is_valid() && !color_spline_4d_->is_connected("changed", cb)) {
        color_spline_4d_->connect("changed", cb);
    }
    _on_sub_spline_changed();
}

real_t SplineTweenTrack::sample_weight(real_t p_percent, bool p_weighted) const {
    const real_t raw = (curve_1d_.is_valid() && curve_1d_->get_point_count() > 0)
        ? curve_1d_->sample(p_percent, p_weighted)
        : p_percent;
    return raw * weight_scale_ + weight_bias_;
}

godot::Variant SplineTweenTrack::sample_evaluated_variant(real_t p_percent, bool p_weighted) const {
    using namespace godot;
    const real_t w = sample_weight(p_percent, p_weighted);

    if (track_mode_ == TWEEN_TRACK_VECTOR3_OFFSET) {
        if (offset_spline_3d_.is_valid() && offset_spline_3d_->get_point_count() > 0) {
            const real_t clamped_t = std::clamp(w, static_cast<real_t>(0.0), static_cast<real_t>(1.0));
            return offset_spline_3d_->sample(clamped_t, p_weighted) * static_cast<float>(weight_scale_);
        }
        return Vector3(0.0f, static_cast<float>(w), 0.0f);
    }

    if (track_mode_ == TWEEN_TRACK_COLOR_GRADIENT) {
        if (color_spline_4d_.is_valid() && color_spline_4d_->get_point_count() > 0) {
            const real_t clamped_t = std::clamp(w, static_cast<real_t>(0.0), static_cast<real_t>(1.0));
            return color_spline_4d_->sample_color(clamped_t, p_weighted);
        }
        return Color(static_cast<float>(w), static_cast<float>(w), static_cast<float>(w), 1.0f);
    }

    if (track_mode_ == TWEEN_TRACK_BLEND_SHAPE) {
        return static_cast<float>(w);
    }

    if (from_value_.get_type() == to_value_.get_type()) {
        const float wf = static_cast<float>(w);
        switch (from_value_.get_type()) {
            case Variant::FLOAT:
            case Variant::INT: {
                const double a = static_cast<double>(from_value_);
                const double b = static_cast<double>(to_value_);
                return a + (b - a) * static_cast<double>(w);
            }
            case Variant::VECTOR2: {
                const Vector2 a = from_value_;
                const Vector2 b = to_value_;
                return a + (b - a) * wf;
            }
            case Variant::VECTOR3: {
                const Vector3 a = from_value_;
                const Vector3 b = to_value_;
                return a + (b - a) * wf;
            }
            case Variant::VECTOR4: {
                const Vector4 a = from_value_;
                const Vector4 b = to_value_;
                return a + (b - a) * wf;
            }
            case Variant::COLOR: {
                const Color a = from_value_;
                const Color b = to_value_;
                return Color(
                    a.r + (b.r - a.r) * wf,
                    a.g + (b.g - a.g) * wf,
                    a.b + (b.b - a.b) * wf,
                    a.a + (b.a - a.a) * wf
                );
            }
            default:
                break;
        }
    }
    return static_cast<float>(w);
}

void SplineTweenTrack::apply_to_root(godot::Node *p_root, real_t p_percent, bool p_weighted) const {
    using namespace godot;
    if (!enabled_ || !p_root) return;

    Node *target = (target_subpath_.is_empty() || String(target_subpath_) == ".")
        ? p_root
        : p_root->get_node_or_null(target_subpath_);
    if (!target) return;

    const real_t w = sample_weight(p_percent, p_weighted);

    switch (track_mode_) {
        case TWEEN_TRACK_BLEND_SHAPE: {
            MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(target);
            if (!mi || target_key_.is_empty()) break;
            const int32_t bs_idx = mi->find_blend_shape_by_name(target_key_);
            if (bs_idx >= 0) {
                mi->set_blend_shape_value(bs_idx, static_cast<float>(w));
            }
            break;
        }
        case TWEEN_TRACK_PROPERTY_LERP:
        case TWEEN_TRACK_VECTOR3_OFFSET:
        case TWEEN_TRACK_COLOR_GRADIENT: {
            if (target_key_.is_empty()) {
                if (track_mode_ == TWEEN_TRACK_VECTOR3_OFFSET) {
                    if (Node3D *n3d = Object::cast_to<Node3D>(target)) {
                        n3d->set_position(sample_evaluated_variant(p_percent, p_weighted));
                    }
                }
                break;
            }
            const Variant val = sample_evaluated_variant(p_percent, p_weighted);
            target->set_indexed(NodePath(String(target_key_)), val);
            break;
        }
        case TWEEN_TRACK_SHADER_PARAMETER: {
            if (target_key_.is_empty()) break;
            const Variant val = sample_evaluated_variant(p_percent, p_weighted);
            Ref<ShaderMaterial> smat;
            if (GeometryInstance3D *gi = Object::cast_to<GeometryInstance3D>(target)) {
                smat = gi->get_material_override();
                if (smat.is_null()) {
                    if (MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(target)) {
                        smat = mi->get_active_material(0);
                    }
                }
            } else if (CanvasItem *ci = Object::cast_to<CanvasItem>(target)) {
                smat = ci->get_material();
            }
            if (smat.is_valid()) {
                smat->set_shader_parameter(target_key_, val);
            }
            break;
        }
        default:
            break;
    }
}

// ============================================================================
// SplineTweenResource Implementation
// ============================================================================

void SplineTweenResource::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Spline Tween", "");

    ClassDB::bind_method(D_METHOD("set_duration", "duration"), &SplineTweenResource::set_duration);
    ClassDB::bind_method(D_METHOD("get_duration"), &SplineTweenResource::get_duration);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "duration"), "set_duration", "get_duration");

    ClassDB::bind_method(D_METHOD("set_loop_mode", "mode"), &SplineTweenResource::set_loop_mode);
    ClassDB::bind_method(D_METHOD("get_loop_mode"), &SplineTweenResource::get_loop_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "loop_mode", PROPERTY_HINT_ENUM, "Once:0,Wrap:1,Ping-Pong:2"),
        "set_loop_mode",
        "get_loop_mode"
    );

    ClassDB::bind_method(D_METHOD("set_use_weighted_time", "weighted"), &SplineTweenResource::set_use_weighted_time);
    ClassDB::bind_method(D_METHOD("get_use_weighted_time"), &SplineTweenResource::get_use_weighted_time);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_weighted_time"), "set_use_weighted_time", "get_use_weighted_time");

    ClassDB::bind_method(D_METHOD("set_tracks", "tracks"), &SplineTweenResource::set_tracks);
    ClassDB::bind_method(D_METHOD("get_tracks"), &SplineTweenResource::get_tracks);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "tracks", PROPERTY_HINT_ARRAY_TYPE, "SplineTweenTrack"),
        "set_tracks",
        "get_tracks"
    );

    ClassDB::bind_method(D_METHOD("get_track_count"), &SplineTweenResource::get_track_count);
    ClassDB::bind_method(D_METHOD("get_track", "index"), &SplineTweenResource::get_track);
    ClassDB::bind_method(D_METHOD("add_track", "track"), &SplineTweenResource::add_track);
    ClassDB::bind_method(
        D_METHOD("create_and_add_track", "name", "mode", "target_key"),
        &SplineTweenResource::create_and_add_track,
        DEFVAL(TWEEN_TRACK_BLEND_SHAPE),
        DEFVAL(StringName(""))
    );
    ClassDB::bind_method(D_METHOD("remove_track", "index"), &SplineTweenResource::remove_track);
    ClassDB::bind_method(D_METHOD("clear_tracks"), &SplineTweenResource::clear_tracks);
    ClassDB::bind_method(D_METHOD("evaluate_and_apply", "root", "percent"), &SplineTweenResource::evaluate_and_apply);

    ClassDB::bind_method(
        D_METHOD("commit_create_and_add_track", "name", "mode", "target_key"),
        &SplineTweenResource::commit_create_and_add_track,
        DEFVAL(TWEEN_TRACK_BLEND_SHAPE),
        DEFVAL(StringName(""))
    );
    ClassDB::bind_method(D_METHOD("commit_remove_track", "index"), &SplineTweenResource::commit_remove_track);
    ClassDB::bind_method(D_METHOD("commit_clear_tracks"), &SplineTweenResource::commit_clear_tracks);
    ClassDB::bind_method(
        D_METHOD("commit_populate_blend_shapes_from_mesh", "mesh_instance"),
        &SplineTweenResource::commit_populate_blend_shapes_from_mesh
    );

    ClassDB::bind_method(D_METHOD("_on_track_changed"), &SplineTweenResource::_on_track_changed);
}

SplineTweenResource::~SplineTweenResource() {
    for (const auto &tr : tracks_) {
        _disconnect_track(tr);
    }
}

void SplineTweenResource::_connect_track(const godot::Ref<SplineTweenTrack> &p_track) {
    if (p_track.is_null()) return;
    const godot::Callable cb(this, "_on_track_changed");
    if (!p_track->is_connected("changed", cb)) {
        p_track->connect("changed", cb);
    }
}

void SplineTweenResource::_disconnect_track(const godot::Ref<SplineTweenTrack> &p_track) {
    if (p_track.is_null()) return;
    const godot::Callable cb(this, "_on_track_changed");
    if (p_track->is_connected("changed", cb)) {
        p_track->disconnect("changed", cb);
    }
}

void SplineTweenResource::_on_track_changed() {
    emit_signal("geometry_changed");
    emit_changed();
}

godot::Dictionary SplineTweenResource::get_snapshot_state() const {
    godot::Dictionary d;
    d["duration"]          = duration_;
    d["loop_mode"]         = static_cast<int32_t>(loop_mode_);
    d["use_weighted_time"] = use_weighted_time_;

    godot::Array tr_states;
    for (const auto &tr : tracks_) {
        if (tr.is_valid()) {
            tr_states.push_back(tr->get_snapshot_state());
        }
    }
    d["track_states"] = tr_states;
    return d;
}

void SplineTweenResource::apply_snapshot_state(const godot::Dictionary &p_state) {
    if (p_state.has("duration")) duration_ = static_cast<real_t>(p_state["duration"]);
    if (p_state.has("loop_mode")) loop_mode_ = static_cast<SplineLoopMode>(static_cast<int32_t>(p_state["loop_mode"]));
    if (p_state.has("use_weighted_time")) use_weighted_time_ = static_cast<bool>(p_state["use_weighted_time"]);

    if (p_state.has("track_states")) {
        for (const auto &tr : tracks_) {
            _disconnect_track(tr);
        }
        tracks_.clear();
        const godot::Array arr = p_state["track_states"];
        for (int64_t i = 0; i < arr.size(); ++i) {
            godot::Ref<SplineTweenTrack> tr;
            tr.instantiate();
            tr->apply_snapshot_state(arr[i]);
            _connect_track(tr);
            tracks_.push_back(tr);
        }
    }
    _on_track_changed();
}

void SplineTweenResource::set_tracks(const godot::TypedArray<SplineTweenTrack> &p_tracks) {
    for (const auto &tr : tracks_) {
        _disconnect_track(tr);
    }
    tracks_.clear();
    tracks_.reserve(static_cast<size_t>(p_tracks.size()));
    for (int64_t i = 0; i < p_tracks.size(); ++i) {
        godot::Ref<SplineTweenTrack> tr = p_tracks[i];
        if (tr.is_valid()) {
            _connect_track(tr);
            tracks_.push_back(tr);
        }
    }
    _on_track_changed();
}

godot::TypedArray<SplineTweenTrack> SplineTweenResource::get_tracks() const {
    godot::TypedArray<SplineTweenTrack> out;
    out.resize(static_cast<int64_t>(tracks_.size()));
    for (size_t i = 0; i < tracks_.size(); ++i) {
        out[static_cast<int64_t>(i)] = tracks_[i];
    }
    return out;
}

godot::Ref<SplineTweenTrack> SplineTweenResource::get_track(int p_index) const {
    if (p_index < 0 || p_index >= static_cast<int>(tracks_.size())) return godot::Ref<SplineTweenTrack>();
    return tracks_[static_cast<size_t>(p_index)];
}

void SplineTweenResource::add_track(const godot::Ref<SplineTweenTrack> &p_track) {
    if (p_track.is_null()) return;
    _connect_track(p_track);
    tracks_.push_back(p_track);
    _on_track_changed();
}

godot::Ref<SplineTweenTrack> SplineTweenResource::create_and_add_track(
    const godot::String &p_name,
    SplineTweenTrackMode p_mode,
    const godot::StringName &p_target_key
) {
    godot::Ref<SplineTweenTrack> tr;
    tr.instantiate();
    tr->set_curve_1d(Spline1DResource::create_zero_to_one());
    tr->set_track_name(p_name);
    tr->set_track_mode(p_mode);
    tr->set_target_key(p_target_key);
    add_track(tr);
    return tr;
}

void SplineTweenResource::remove_track(int p_index) {
    if (p_index < 0 || p_index >= static_cast<int>(tracks_.size())) return;
    _disconnect_track(tracks_[static_cast<size_t>(p_index)]);
    tracks_.erase(tracks_.begin() + p_index);
    _on_track_changed();
}

void SplineTweenResource::clear_tracks() {
    if (tracks_.empty()) return;
    for (const auto &tr : tracks_) {
        _disconnect_track(tr);
    }
    tracks_.clear();
    _on_track_changed();
}

void SplineTweenResource::set_duration(real_t p_duration) {
    duration_ = std::max(static_cast<real_t>(0.01), p_duration);
    _on_track_changed();
}

void SplineTweenResource::set_loop_mode(SplineLoopMode p_mode) {
    loop_mode_ = p_mode;
    _on_track_changed();
}

void SplineTweenResource::set_use_weighted_time(bool p_weighted) {
    use_weighted_time_ = p_weighted;
    _on_track_changed();
}

void SplineTweenResource::evaluate_and_apply(godot::Node *p_root, real_t p_percent) const {
    if (!p_root) return;
    const real_t clamped_t = std::clamp(p_percent, static_cast<real_t>(0.0), static_cast<real_t>(1.0));
    for (const auto &tr : tracks_) {
        if (tr.is_valid() && tr->is_enabled()) {
            tr->apply_to_root(p_root, clamped_t, use_weighted_time_);
        }
    }
}

godot::Ref<SplineTweenTrack> SplineTweenResource::commit_create_and_add_track(
    const godot::String &p_name,
    SplineTweenTrackMode p_mode,
    const godot::StringName &p_target_key
) {
    const godot::Dictionary before = get_snapshot_state();
    godot::Ref<SplineTweenTrack> tr = create_and_add_track(p_name, p_mode, p_target_key);
    commit_snapshot_action("Add Spline Tween Track", before, get_snapshot_state());
    return tr;
}

void SplineTweenResource::commit_remove_track(int p_index) {
    if (p_index < 0 || p_index >= get_track_count()) return;
    const godot::Dictionary before = get_snapshot_state();
    remove_track(p_index);
    commit_snapshot_action("Remove Spline Tween Track", before, get_snapshot_state());
}

void SplineTweenResource::commit_clear_tracks() {
    if (tracks_.empty()) return;
    const godot::Dictionary before = get_snapshot_state();
    clear_tracks();
    commit_snapshot_action("Clear Spline Tween Tracks", before, get_snapshot_state());
}

int SplineTweenResource::commit_populate_blend_shapes_from_mesh(godot::MeshInstance3D *p_mesh_instance) {
    if (!p_mesh_instance || p_mesh_instance->get_mesh().is_null()) return 0;
    godot::Ref<godot::Mesh> mesh = p_mesh_instance->get_mesh();
    const int bs_count = mesh->_get_blend_shape_count();
    if (bs_count <= 0) return 0;

    const godot::Dictionary before = get_snapshot_state();
    int added = 0;
    for (int i = 0; i < bs_count; ++i) {
        const godot::StringName bs_name = mesh->_get_blend_shape_name(i);
        bool exists = false;
        for (const auto &tr : tracks_) {
            if (tr.is_valid() && tr->get_track_mode() == TWEEN_TRACK_BLEND_SHAPE && tr->get_target_key() == bs_name) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            create_and_add_track(godot::String(bs_name), TWEEN_TRACK_BLEND_SHAPE, bs_name);
            ++added;
        }
    }
    if (added > 0) {
        commit_snapshot_action("Populate BlendShape Spline Tracks", before, get_snapshot_state());
    }
    return added;
}

// ============================================================================
// SplineTweener (SceneTree Node) Implementation
// ============================================================================

void SplineTweener::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("tween_stepped", PropertyInfo(Variant::FLOAT, "percent")));
    ADD_SIGNAL(MethodInfo("tween_finished"));

    ClassDB::bind_method(D_METHOD("set_tween_resource", "tween"), &SplineTweener::set_tween_resource);
    ClassDB::bind_method(D_METHOD("get_tween_resource"), &SplineTweener::get_tween_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "tween_resource", PROPERTY_HINT_RESOURCE_TYPE, "SplineTweenResource"),
        "set_tween_resource",
        "get_tween_resource"
    );

    ClassDB::bind_method(D_METHOD("set_target_root_path", "path"), &SplineTweener::set_target_root_path);
    ClassDB::bind_method(D_METHOD("get_target_root_path"), &SplineTweener::get_target_root_path);
    ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_root_path"), "set_target_root_path", "get_target_root_path");

    ClassDB::bind_method(D_METHOD("set_process_mode_type", "mode"), &SplineTweener::set_process_mode_type);
    ClassDB::bind_method(D_METHOD("get_process_mode_type"), &SplineTweener::get_process_mode_type);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "process_mode_type", PROPERTY_HINT_ENUM, "Idle:0,Physics:1,Manual:2"),
        "set_process_mode_type",
        "get_process_mode_type"
    );

    ClassDB::bind_method(D_METHOD("set_playing", "playing"), &SplineTweener::set_playing);
    ClassDB::bind_method(D_METHOD("is_playing"), &SplineTweener::is_playing);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "playing"), "set_playing", "is_playing");

    ClassDB::bind_method(D_METHOD("set_autoplay", "autoplay"), &SplineTweener::set_autoplay);
    ClassDB::bind_method(D_METHOD("get_autoplay"), &SplineTweener::get_autoplay);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "autoplay"), "set_autoplay", "get_autoplay");

    ClassDB::bind_method(D_METHOD("set_speed_scale", "speed"), &SplineTweener::set_speed_scale);
    ClassDB::bind_method(D_METHOD("get_speed_scale"), &SplineTweener::get_speed_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed_scale"), "set_speed_scale", "get_speed_scale");

    ClassDB::bind_method(D_METHOD("set_current_percent", "percent"), &SplineTweener::set_current_percent);
    ClassDB::bind_method(D_METHOD("get_current_percent"), &SplineTweener::get_current_percent);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "current_percent", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"),
        "set_current_percent",
        "get_current_percent"
    );

    ClassDB::bind_method(D_METHOD("play", "from_start"), &SplineTweener::play, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("pause"), &SplineTweener::pause);
    ClassDB::bind_method(D_METHOD("stop", "reset"), &SplineTweener::stop, DEFVAL(true));
    ClassDB::bind_method(D_METHOD("step", "delta_seconds"), &SplineTweener::step);
    ClassDB::bind_method(
        D_METHOD("populate_blend_shape_tracks_from_target"),
        &SplineTweener::populate_blend_shape_tracks_from_target
    );

    ClassDB::bind_method(D_METHOD("_on_tween_resource_changed"), &SplineTweener::_on_tween_resource_changed);
}

SplineTweener::~SplineTweener() {
    if (tween_resource_.is_valid()) {
        const godot::Callable cb(this, "_on_tween_resource_changed");
        if (tween_resource_->is_connected("changed", cb)) {
            tween_resource_->disconnect("changed", cb);
        }
    }
}

void SplineTweener::_ready() {
    if (autoplay_ && !godot::Engine::get_singleton()->is_editor_hint()) {
        play(true);
    } else {
        _update_process_callbacks();
        _apply_current_percent();
    }
}

void SplineTweener::_process(double p_delta) {
    if (playing_ && process_mode_type_ == SPLINE_PROCESS_IDLE) {
        step(static_cast<real_t>(p_delta));
    }
}

void SplineTweener::_physics_process(double p_delta) {
    if (playing_ && process_mode_type_ == SPLINE_PROCESS_PHYSICS) {
        step(static_cast<real_t>(p_delta));
    }
}

void SplineTweener::_on_tween_resource_changed() {
    _apply_current_percent();
}

void SplineTweener::_update_process_callbacks() {
    set_process(playing_ && process_mode_type_ == SPLINE_PROCESS_IDLE);
    set_physics_process(playing_ && process_mode_type_ == SPLINE_PROCESS_PHYSICS);
}

godot::Node *SplineTweener::resolve_target_root() const {
    if (!is_inside_tree()) return nullptr;
    if (target_root_path_.is_empty()) return get_parent();
    return get_node_or_null(target_root_path_);
}

void SplineTweener::_apply_current_percent() {
    if (tween_resource_.is_null()) return;
    if (godot::Node *root = resolve_target_root()) {
        tween_resource_->evaluate_and_apply(root, current_percent_);
    }
    emit_signal("tween_stepped", current_percent_);
}

void SplineTweener::set_tween_resource(const godot::Ref<SplineTweenResource> &p_tween) {
    if (tween_resource_ == p_tween) return;
    const godot::Callable cb(this, "_on_tween_resource_changed");
    if (tween_resource_.is_valid() && tween_resource_->is_connected("changed", cb)) {
        tween_resource_->disconnect("changed", cb);
    }
    tween_resource_ = p_tween;
    if (tween_resource_.is_valid() && !tween_resource_->is_connected("changed", cb)) {
        tween_resource_->connect("changed", cb);
    }
    _apply_current_percent();
}

void SplineTweener::set_target_root_path(const godot::NodePath &p_path) {
    target_root_path_ = p_path;
    _apply_current_percent();
}

void SplineTweener::set_process_mode_type(SplineProcessMode p_mode) {
    process_mode_type_ = p_mode;
    _update_process_callbacks();
}

void SplineTweener::set_playing(bool p_playing) {
    playing_ = p_playing;
    _update_process_callbacks();
}

void SplineTweener::set_autoplay(bool p_autoplay) {
    autoplay_ = p_autoplay;
}

void SplineTweener::set_speed_scale(real_t p_speed) {
    speed_scale_ = p_speed;
}

void SplineTweener::set_current_percent(real_t p_percent) {
    current_percent_ = std::clamp(p_percent, static_cast<real_t>(0.0), static_cast<real_t>(1.0));
    _apply_current_percent();
}

void SplineTweener::play(bool p_from_start) {
    if (p_from_start) {
        current_percent_ = static_cast<real_t>(0.0);
        ping_pong_dir_   = static_cast<real_t>(1.0);
    }
    set_playing(true);
    _apply_current_percent();
}

void SplineTweener::pause() {
    set_playing(false);
}

void SplineTweener::stop(bool p_reset) {
    set_playing(false);
    if (p_reset) {
        current_percent_ = static_cast<real_t>(0.0);
        ping_pong_dir_   = static_cast<real_t>(1.0);
        _apply_current_percent();
    }
}

void SplineTweener::step(real_t p_delta_seconds) {
    if (tween_resource_.is_null()) return;
    const real_t dur           = std::max(static_cast<real_t>(0.01), tween_resource_->get_duration());
    const real_t step_p        = (p_delta_seconds * speed_scale_) / dur;
    const SplineLoopMode lmode = tween_resource_->get_loop_mode();

    real_t next_p = current_percent_ + step_p * ping_pong_dir_;
    if (lmode == SPLINE_LOOP_ONCE) {
        if (next_p >= static_cast<real_t>(1.0)) {
            current_percent_ = static_cast<real_t>(1.0);
            _apply_current_percent();
            set_playing(false);
            emit_signal("tween_finished");
            return;
        } else if (next_p <= static_cast<real_t>(0.0)) {
            current_percent_ = static_cast<real_t>(0.0);
        } else {
            current_percent_ = next_p;
        }
    } else if (lmode == SPLINE_LOOP_WRAP) {
        next_p = std::fmod(next_p, static_cast<real_t>(1.0));
        if (next_p < static_cast<real_t>(0.0)) next_p += static_cast<real_t>(1.0);
        current_percent_ = next_p;
    } else {
        if (next_p >= static_cast<real_t>(1.0)) {
            next_p         = static_cast<real_t>(2.0) - next_p;
            ping_pong_dir_ = static_cast<real_t>(-1.0);
        } else if (next_p <= static_cast<real_t>(0.0)) {
            next_p         = -next_p;
            ping_pong_dir_ = static_cast<real_t>(1.0);
        }
        current_percent_ = std::clamp(next_p, static_cast<real_t>(0.0), static_cast<real_t>(1.0));
    }

    _apply_current_percent();
}

int SplineTweener::populate_blend_shape_tracks_from_target() {
    godot::MeshInstance3D *mi = godot::Object::cast_to<godot::MeshInstance3D>(resolve_target_root());
    if (!mi) return 0;
    if (tween_resource_.is_null()) {
        godot::Ref<SplineTweenResource> created;
        created.instantiate();
        set_tween_resource(created);
    }
    const int added = tween_resource_->commit_populate_blend_shapes_from_mesh(mi);
    _apply_current_percent();
    return added;
}

} // namespace ideam::godot_ext

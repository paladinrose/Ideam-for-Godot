#include "godot/vr/spatial_divergence_monitor_3d.h"

#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>
#include <cmath>

using namespace godot;

namespace ideam::godot_ext {

void SpatialDivergenceMonitor3D::_bind_methods() {
    // --- Profile & Tracking ---
    ClassDB::bind_method(D_METHOD("set_profile", "profile"), &SpatialDivergenceMonitor3D::set_profile);
    ClassDB::bind_method(D_METHOD("get_profile"), &SpatialDivergenceMonitor3D::get_profile);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "profile", PROPERTY_HINT_RESOURCE_TYPE, "SpatialDivergenceProfile"),
        "set_profile",
        "get_profile"
    );

    ClassDB::bind_method(D_METHOD("set_reference_node_path", "path"), &SpatialDivergenceMonitor3D::set_reference_node_path);
    ClassDB::bind_method(D_METHOD("get_reference_node_path"), &SpatialDivergenceMonitor3D::get_reference_node_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "reference_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"),
        "set_reference_node_path",
        "get_reference_node_path"
    );

    ClassDB::bind_method(D_METHOD("set_reference_node", "node"), &SpatialDivergenceMonitor3D::set_reference_node);
    ClassDB::bind_method(D_METHOD("get_reference_node"), &SpatialDivergenceMonitor3D::get_reference_node);

    ClassDB::bind_method(D_METHOD("set_tracked_node_path", "path"), &SpatialDivergenceMonitor3D::set_tracked_node_path);
    ClassDB::bind_method(D_METHOD("get_tracked_node_path"), &SpatialDivergenceMonitor3D::get_tracked_node_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "tracked_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"),
        "set_tracked_node_path",
        "get_tracked_node_path"
    );

    ClassDB::bind_method(D_METHOD("set_tracked_node", "node"), &SpatialDivergenceMonitor3D::set_tracked_node);
    ClassDB::bind_method(D_METHOD("get_tracked_node"), &SpatialDivergenceMonitor3D::get_tracked_node);

    ClassDB::bind_method(D_METHOD("set_monitoring_enabled", "enabled"), &SpatialDivergenceMonitor3D::set_monitoring_enabled);
    ClassDB::bind_method(D_METHOD("is_monitoring_enabled"), &SpatialDivergenceMonitor3D::is_monitoring_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "monitoring_enabled"), "set_monitoring_enabled", "is_monitoring_enabled");

    ClassDB::bind_method(
        D_METHOD("set_use_interpolated_transforms", "interpolated"),
        &SpatialDivergenceMonitor3D::set_use_interpolated_transforms
    );
    ClassDB::bind_method(
        D_METHOD("get_use_interpolated_transforms"),
        &SpatialDivergenceMonitor3D::get_use_interpolated_transforms
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "use_interpolated_transforms"),
        "set_use_interpolated_transforms",
        "get_use_interpolated_transforms"
    );

    ClassDB::bind_method(D_METHOD("set_smoothing_hz", "hz"), &SpatialDivergenceMonitor3D::set_smoothing_hz);
    ClassDB::bind_method(D_METHOD("get_smoothing_hz"), &SpatialDivergenceMonitor3D::get_smoothing_hz);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "smoothing_hz", PROPERTY_HINT_RANGE, "0.0,60.0,0.5,suffix:Hz"),
        "set_smoothing_hz",
        "get_smoothing_hz"
    );

    ClassDB::bind_method(
        D_METHOD("set_signal_step_threshold", "step"),
        &SpatialDivergenceMonitor3D::set_signal_step_threshold
    );
    ClassDB::bind_method(D_METHOD("get_signal_step_threshold"), &SpatialDivergenceMonitor3D::get_signal_step_threshold);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "signal_step_threshold", PROPERTY_HINT_RANGE, "0.0,1.0,0.005"),
        "set_signal_step_threshold",
        "get_signal_step_threshold"
    );

    // --- Visual & Instance-Shader Driver ---
    ADD_GROUP("Visual & Shader Driver", "");

    ClassDB::bind_method(D_METHOD("set_visual_root_path", "path"), &SpatialDivergenceMonitor3D::set_visual_root_path);
    ClassDB::bind_method(D_METHOD("get_visual_root_path"), &SpatialDivergenceMonitor3D::get_visual_root_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "visual_root_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"),
        "set_visual_root_path",
        "get_visual_root_path"
    );

    ClassDB::bind_method(D_METHOD("set_visual_root", "node"), &SpatialDivergenceMonitor3D::set_visual_root);
    ClassDB::bind_method(D_METHOD("get_visual_root"), &SpatialDivergenceMonitor3D::get_visual_root);

    ClassDB::bind_method(
        D_METHOD("set_auto_hide_in_tolerance", "auto_hide"),
        &SpatialDivergenceMonitor3D::set_auto_hide_in_tolerance
    );
    ClassDB::bind_method(
        D_METHOD("get_auto_hide_in_tolerance"),
        &SpatialDivergenceMonitor3D::get_auto_hide_in_tolerance
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "auto_hide_in_tolerance"),
        "set_auto_hide_in_tolerance",
        "get_auto_hide_in_tolerance"
    );

    ClassDB::bind_method(D_METHOD("set_shader_target_paths", "paths"), &SpatialDivergenceMonitor3D::set_shader_target_paths);
    ClassDB::bind_method(D_METHOD("get_shader_target_paths"), &SpatialDivergenceMonitor3D::get_shader_target_paths);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "shader_target_paths", PROPERTY_HINT_ARRAY_TYPE, "NodePath"),
        "set_shader_target_paths",
        "get_shader_target_paths"
    );

    ClassDB::bind_method(D_METHOD("add_shader_target", "target"), &SpatialDivergenceMonitor3D::add_shader_target);
    ClassDB::bind_method(D_METHOD("remove_shader_target", "target"), &SpatialDivergenceMonitor3D::remove_shader_target);
    ClassDB::bind_method(D_METHOD("clear_shader_targets"), &SpatialDivergenceMonitor3D::clear_shader_targets);

    ClassDB::bind_method(D_METHOD("set_shader_scalar_param", "param"), &SpatialDivergenceMonitor3D::set_shader_scalar_param);
    ClassDB::bind_method(D_METHOD("get_shader_scalar_param"), &SpatialDivergenceMonitor3D::get_shader_scalar_param);
    ADD_PROPERTY(
        PropertyInfo(Variant::STRING_NAME, "shader_scalar_param"),
        "set_shader_scalar_param",
        "get_shader_scalar_param"
    );

    ClassDB::bind_method(D_METHOD("set_shader_color_param", "param"), &SpatialDivergenceMonitor3D::set_shader_color_param);
    ClassDB::bind_method(D_METHOD("get_shader_color_param"), &SpatialDivergenceMonitor3D::get_shader_color_param);
    ADD_PROPERTY(
        PropertyInfo(Variant::STRING_NAME, "shader_color_param"),
        "set_shader_color_param",
        "get_shader_color_param"
    );

    // --- XR Haptic Feedback ---
    ADD_GROUP("XR Haptics", "haptic_");

    ClassDB::bind_method(
        D_METHOD("set_haptic_controller_path", "path"),
        &SpatialDivergenceMonitor3D::set_haptic_controller_path
    );
    ClassDB::bind_method(D_METHOD("get_haptic_controller_path"), &SpatialDivergenceMonitor3D::get_haptic_controller_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "haptic_controller_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "XRController3D"),
        "set_haptic_controller_path",
        "get_haptic_controller_path"
    );

    ClassDB::bind_method(D_METHOD("set_haptic_controller", "controller"), &SpatialDivergenceMonitor3D::set_haptic_controller);
    ClassDB::bind_method(D_METHOD("get_haptic_controller"), &SpatialDivergenceMonitor3D::get_haptic_controller);

    ClassDB::bind_method(D_METHOD("set_haptic_action_name", "action"), &SpatialDivergenceMonitor3D::set_haptic_action_name);
    ClassDB::bind_method(D_METHOD("get_haptic_action_name"), &SpatialDivergenceMonitor3D::get_haptic_action_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "haptic_action_name"), "set_haptic_action_name", "get_haptic_action_name");

    ClassDB::bind_method(
        D_METHOD("set_haptic_on_band_escalated", "enabled"),
        &SpatialDivergenceMonitor3D::set_haptic_on_band_escalated
    );
    ClassDB::bind_method(
        D_METHOD("get_haptic_on_band_escalated"),
        &SpatialDivergenceMonitor3D::get_haptic_on_band_escalated
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "haptic_on_band_escalated"),
        "set_haptic_on_band_escalated",
        "get_haptic_on_band_escalated"
    );

    ClassDB::bind_method(
        D_METHOD("set_haptic_on_upper_limit", "enabled"),
        &SpatialDivergenceMonitor3D::set_haptic_on_upper_limit
    );
    ClassDB::bind_method(D_METHOD("get_haptic_on_upper_limit"), &SpatialDivergenceMonitor3D::get_haptic_on_upper_limit);
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "haptic_on_upper_limit"),
        "set_haptic_on_upper_limit",
        "get_haptic_on_upper_limit"
    );

    ClassDB::bind_method(D_METHOD("set_haptic_frequency", "frequency"), &SpatialDivergenceMonitor3D::set_haptic_frequency);
    ClassDB::bind_method(D_METHOD("get_haptic_frequency"), &SpatialDivergenceMonitor3D::get_haptic_frequency);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "haptic_frequency", PROPERTY_HINT_RANGE, "0.0,300.0,1.0,suffix:Hz"),
        "set_haptic_frequency",
        "get_haptic_frequency"
    );

    ClassDB::bind_method(
        D_METHOD("set_haptic_escalation_amplitude", "amplitude"),
        &SpatialDivergenceMonitor3D::set_haptic_escalation_amplitude
    );
    ClassDB::bind_method(
        D_METHOD("get_haptic_escalation_amplitude"),
        &SpatialDivergenceMonitor3D::get_haptic_escalation_amplitude
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "haptic_escalation_amplitude", PROPERTY_HINT_RANGE, "0.0,1.0,0.02"),
        "set_haptic_escalation_amplitude",
        "get_haptic_escalation_amplitude"
    );

    ClassDB::bind_method(
        D_METHOD("set_haptic_escalation_duration_sec", "seconds"),
        &SpatialDivergenceMonitor3D::set_haptic_escalation_duration_sec
    );
    ClassDB::bind_method(
        D_METHOD("get_haptic_escalation_duration_sec"),
        &SpatialDivergenceMonitor3D::get_haptic_escalation_duration_sec
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "haptic_escalation_duration_sec", PROPERTY_HINT_RANGE, "0.005,0.5,0.005,suffix:s"),
        "set_haptic_escalation_duration_sec",
        "get_haptic_escalation_duration_sec"
    );

    ClassDB::bind_method(
        D_METHOD("set_haptic_upper_limit_amplitude", "amplitude"),
        &SpatialDivergenceMonitor3D::set_haptic_upper_limit_amplitude
    );
    ClassDB::bind_method(
        D_METHOD("get_haptic_upper_limit_amplitude"),
        &SpatialDivergenceMonitor3D::get_haptic_upper_limit_amplitude
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "haptic_upper_limit_amplitude", PROPERTY_HINT_RANGE, "0.0,1.0,0.02"),
        "set_haptic_upper_limit_amplitude",
        "get_haptic_upper_limit_amplitude"
    );

    ClassDB::bind_method(
        D_METHOD("set_haptic_upper_limit_duration_sec", "seconds"),
        &SpatialDivergenceMonitor3D::set_haptic_upper_limit_duration_sec
    );
    ClassDB::bind_method(
        D_METHOD("get_haptic_upper_limit_duration_sec"),
        &SpatialDivergenceMonitor3D::get_haptic_upper_limit_duration_sec
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "haptic_upper_limit_duration_sec", PROPERTY_HINT_RANGE, "0.005,1.0,0.005,suffix:s"),
        "set_haptic_upper_limit_duration_sec",
        "get_haptic_upper_limit_duration_sec"
    );

    // --- Runtime Queries & Control ---
    ClassDB::bind_method(D_METHOD("evaluate_now", "delta"), &SpatialDivergenceMonitor3D::evaluate_now, DEFVAL(0.0));
    ClassDB::bind_method(D_METHOD("reset_state"), &SpatialDivergenceMonitor3D::reset_state);

    ClassDB::bind_method(D_METHOD("get_linear_distance"), &SpatialDivergenceMonitor3D::get_linear_distance);
    ClassDB::bind_method(D_METHOD("get_angular_radians"), &SpatialDivergenceMonitor3D::get_angular_radians);
    ClassDB::bind_method(D_METHOD("get_metric_value"), &SpatialDivergenceMonitor3D::get_metric_value);
    ClassDB::bind_method(D_METHOD("get_normalized_divergence"), &SpatialDivergenceMonitor3D::get_normalized_divergence);
    ClassDB::bind_method(
        D_METHOD("get_raw_normalized_divergence"),
        &SpatialDivergenceMonitor3D::get_raw_normalized_divergence
    );
    ClassDB::bind_method(D_METHOD("get_divergence_vector"), &SpatialDivergenceMonitor3D::get_divergence_vector);
    ClassDB::bind_method(D_METHOD("get_current_band"), &SpatialDivergenceMonitor3D::get_current_band);
    ClassDB::bind_method(D_METHOD("get_current_band_name"), &SpatialDivergenceMonitor3D::get_current_band_name);
    ClassDB::bind_method(D_METHOD("is_within_tolerance"), &SpatialDivergenceMonitor3D::is_within_tolerance);
    ClassDB::bind_method(D_METHOD("is_upper_limit_exceeded"), &SpatialDivergenceMonitor3D::is_upper_limit_exceeded);
    ClassDB::bind_method(D_METHOD("get_upper_limit_dwell_sec"), &SpatialDivergenceMonitor3D::get_upper_limit_dwell_sec);
    ClassDB::bind_method(D_METHOD("sample_current_color"), &SpatialDivergenceMonitor3D::sample_current_color);

    ClassDB::bind_method(D_METHOD("_on_profile_changed"), &SpatialDivergenceMonitor3D::_on_profile_changed);

    // --- Signals ---
    ADD_SIGNAL(MethodInfo(
        "band_escalated",
        PropertyInfo(Variant::INT, "new_band"),
        PropertyInfo(Variant::INT, "prev_band"),
        PropertyInfo(Variant::STRING_NAME, "band_name"),
        PropertyInfo(Variant::FLOAT, "distance")
    ));
    ADD_SIGNAL(MethodInfo(
        "band_deescalated",
        PropertyInfo(Variant::INT, "new_band"),
        PropertyInfo(Variant::INT, "prev_band"),
        PropertyInfo(Variant::STRING_NAME, "band_name"),
        PropertyInfo(Variant::FLOAT, "distance")
    ));
    ADD_SIGNAL(MethodInfo("tolerance_exited", PropertyInfo(Variant::FLOAT, "distance")));
    ADD_SIGNAL(MethodInfo("tolerance_entered", PropertyInfo(Variant::FLOAT, "distance")));
    ADD_SIGNAL(MethodInfo("upper_limit_exceeded", PropertyInfo(Variant::FLOAT, "distance")));
    ADD_SIGNAL(MethodInfo("upper_limit_recovered", PropertyInfo(Variant::FLOAT, "distance")));
    ADD_SIGNAL(MethodInfo(
        "divergence_changed",
        PropertyInfo(Variant::FLOAT, "distance"),
        PropertyInfo(Variant::FLOAT, "normalized")
    ));
}

SpatialDivergenceMonitor3D::~SpatialDivergenceMonitor3D() {
    if (profile_.is_valid() && profile_->is_connected("changed", Callable(this, "_on_profile_changed"))) {
        profile_->disconnect("changed", Callable(this, "_on_profile_changed"));
    }
}

void SpatialDivergenceMonitor3D::_ready() {
    _resolve_all_paths();
    set_process(monitoring_enabled_);
    if (get_reference_node() && get_tracked_node()) {
        evaluate_now(0.0);
    } else {
        _sync_visual_visibility();
    }
}

void SpatialDivergenceMonitor3D::_process(double p_delta) {
    if (!monitoring_enabled_ || !is_inside_tree()) {
        return;
    }
    evaluate_now(p_delta);
}

void SpatialDivergenceMonitor3D::_resolve_all_paths() {
    if (!is_inside_tree()) {
        return;
    }
    if (!reference_node_path_.is_empty()) {
        if (Node3D *n = Object::cast_to<Node3D>(get_node_or_null(reference_node_path_))) {
            reference_node_id_ = ObjectID(n->get_instance_id());
        }
    }
    if (!tracked_node_path_.is_empty()) {
        if (Node3D *n = Object::cast_to<Node3D>(get_node_or_null(tracked_node_path_))) {
            tracked_node_id_ = ObjectID(n->get_instance_id());
        }
    }
    if (!visual_root_path_.is_empty()) {
        if (Node3D *n = Object::cast_to<Node3D>(get_node_or_null(visual_root_path_))) {
            visual_root_id_ = ObjectID(n->get_instance_id());
        }
    }
    if (!haptic_controller_path_.is_empty()) {
        if (XRController3D *ctrl = Object::cast_to<XRController3D>(get_node_or_null(haptic_controller_path_))) {
            haptic_controller_id_ = ObjectID(ctrl->get_instance_id());
        }
    }
    _resolve_shader_target_paths();
}

void SpatialDivergenceMonitor3D::_resolve_shader_target_paths() {
    if (!is_inside_tree()) {
        return;
    }
    for (int64_t i = 0; i < shader_target_paths_.size(); ++i) {
        const NodePath path = shader_target_paths_[i];
        if (path.is_empty()) {
            continue;
        }
        if (GeometryInstance3D *geom = Object::cast_to<GeometryInstance3D>(get_node_or_null(path))) {
            add_shader_target(geom);
        }
    }
}

Node3D *SpatialDivergenceMonitor3D::_resolve_node3d(const ObjectID &p_id) const {
    if (p_id.is_valid()) {
        return Object::cast_to<Node3D>(ObjectDB::get_instance(p_id));
    }
    return nullptr;
}

XRController3D *SpatialDivergenceMonitor3D::_resolve_haptic_controller() const {
    if (haptic_controller_id_.is_valid()) {
        return Object::cast_to<XRController3D>(ObjectDB::get_instance(haptic_controller_id_));
    }
    return nullptr;
}

void SpatialDivergenceMonitor3D::_sync_visual_visibility() {
    if (!auto_hide_in_tolerance_) {
        return;
    }
    if (Node3D *vis = get_visual_root()) {
        vis->set_visible(state_.current_band > 0);
    }
}

void SpatialDivergenceMonitor3D::_push_shader_parameters(bool p_force) {
    if (shader_target_ids_.empty()) {
        return;
    }
    const float shaped = state_.shaped_normalized;
    if (!p_force && !shader_dirty_ && std::abs(shaped - last_pushed_shader_normalized_) < 1e-4f) {
        return;
    }

    const bool push_scalar = !shader_scalar_param_.is_empty();
    const bool push_color = !shader_color_param_.is_empty() && profile_.is_valid() && profile_->get_color_gradient().is_valid();
    if (!push_scalar && !push_color) {
        return;
    }

    const Color sampled_color = push_color ? profile_->sample_color(shaped) : Color(1.0f, 1.0f, 1.0f, 1.0f);

    bool pruned_any = false;
    for (ObjectID &id : shader_target_ids_) {
        GeometryInstance3D *geom = id.is_valid() ? Object::cast_to<GeometryInstance3D>(ObjectDB::get_instance(id)) : nullptr;
        if (!geom) {
            id = ObjectID();
            pruned_any = true;
            continue;
        }
        if (push_scalar) {
            geom->set_instance_shader_parameter(shader_scalar_param_, shaped);
        }
        if (push_color) {
            geom->set_instance_shader_parameter(shader_color_param_, sampled_color);
        }
    }

    if (pruned_any) {
        std::erase_if(shader_target_ids_, [](const ObjectID &p_id) { return !p_id.is_valid(); });
    }

    last_pushed_shader_normalized_ = shaped;
    shader_dirty_ = false;
}

void SpatialDivergenceMonitor3D::_trigger_haptic(float p_amplitude, float p_duration_sec) const {
    if (haptic_action_name_.is_empty() || p_amplitude <= 0.0f) {
        return;
    }
    if (XRController3D *ctrl = _resolve_haptic_controller()) {
        if (ctrl->is_inside_tree()) {
            ctrl->trigger_haptic_pulse(haptic_action_name_, haptic_frequency_, p_amplitude, p_duration_sec, 0.0);
        }
    }
}

void SpatialDivergenceMonitor3D::_on_profile_changed() {
    shader_dirty_ = true;
}

void SpatialDivergenceMonitor3D::evaluate_now(double p_delta) {
    Node3D *ref_node = get_reference_node();
    Node3D *trk_node = get_tracked_node();
    if (!ref_node || !trk_node) {
        return;
    }

    const Transform3D ref_xf =
        (use_interpolated_transforms_ && ref_node->is_inside_tree())
            ? ref_node->get_global_transform_interpolated()
            : ref_node->get_global_transform();
    const Transform3D trk_xf =
        (use_interpolated_transforms_ && trk_node->is_inside_tree())
            ? trk_node->get_global_transform_interpolated()
            : trk_node->get_global_transform();

    const Vector3 delta_pos = trk_xf.origin - ref_xf.origin;
    const Quaternion q_ref = ref_xf.basis.orthonormalized().get_rotation_quaternion();
    const Quaternion q_trk = trk_xf.basis.orthonormalized().get_rotation_quaternion();
    const float angular_err = q_ref.angle_to(q_trk);

    core::SpatialDivergenceConfigView cfg{};
    if (profile_.is_valid()) {
        cfg = profile_->to_config_view(smoothing_hz_);
    } else {
        cfg.smoothing_hz = smoothing_hz_;
    }

    const bool was_initialized = (state_.initialized != 0u);
    const core::SpatialDivergenceStepResult step = core::evaluate_divergence_step(
        state_,
        cfg,
        delta_pos.x,
        delta_pos.y,
        delta_pos.z,
        angular_err,
        static_cast<float>(std::max(0.0, p_delta))
    );

    if (profile_.is_valid()) {
        state_.shaped_normalized = profile_->sample_response(state_.normalized);
    }

    if (!was_initialized || step.new_band != step.prev_band) {
        _sync_visual_visibility();
    }
    _push_shader_parameters(!was_initialized);

    if (!was_initialized) {
        if (signal_step_threshold_ > 0.0f) {
            last_emitted_normalized_ = state_.shaped_normalized;
        }
        return;
    }

    // Discrete monotonic band escalation / de-escalation
    if (step.new_band > step.prev_band) {
        for (int32_t b = step.prev_band + 1; b <= step.new_band; ++b) {
            const StringName label = profile_.is_valid()
                ? profile_->get_band_name(b)
                : StringName(String("Band_") + String::num_int64(b));
            emit_signal("band_escalated", b, b - 1, label, state_.metric_value);
        }
        if (haptic_on_band_escalated_) {
            _trigger_haptic(haptic_escalation_amplitude_, haptic_escalation_duration_sec_);
        }
    } else if (step.new_band < step.prev_band) {
        for (int32_t b = step.prev_band - 1; b >= step.new_band; --b) {
            const StringName label = profile_.is_valid()
                ? profile_->get_band_name(b)
                : StringName(String("Band_") + String::num_int64(b));
            emit_signal("band_deescalated", b, b + 1, label, state_.metric_value);
        }
    }

    if (step.exited_tolerance != 0u) {
        emit_signal("tolerance_exited", state_.metric_value);
    }
    if (step.entered_tolerance != 0u) {
        emit_signal("tolerance_entered", state_.metric_value);
    }

    if (step.exceeded_upper_limit != 0u) {
        if (haptic_on_upper_limit_) {
            _trigger_haptic(haptic_upper_limit_amplitude_, haptic_upper_limit_duration_sec_);
        }
        emit_signal("upper_limit_exceeded", state_.metric_value);
    }
    if (step.recovered_upper_limit != 0u) {
        emit_signal("upper_limit_recovered", state_.metric_value);
    }

    // Opt-in quantized continuous signal
    if (signal_step_threshold_ > 0.0f) {
        const float cur = state_.shaped_normalized;
        const bool hit_endpoint =
            (cur == 0.0f && last_emitted_normalized_ > 0.0f) ||
            (cur == 1.0f && last_emitted_normalized_ < 1.0f);
        if (last_emitted_normalized_ < 0.0f ||
            hit_endpoint ||
            std::abs(cur - last_emitted_normalized_) >= signal_step_threshold_) {
            last_emitted_normalized_ = cur;
            emit_signal("divergence_changed", state_.metric_value, cur);
        }
    }
}

void SpatialDivergenceMonitor3D::reset_state() {
    state_ = core::SpatialDivergenceStatePOD{};
    last_emitted_normalized_ = -1.0f;
    last_pushed_shader_normalized_ = -1.0f;
    shader_dirty_ = true;
    _sync_visual_visibility();
}

StringName SpatialDivergenceMonitor3D::get_current_band_name() const {
    if (profile_.is_valid()) {
        return profile_->get_band_name(state_.current_band);
    }
    return StringName(String("Band_") + String::num_int64(state_.current_band));
}

Color SpatialDivergenceMonitor3D::sample_current_color() const {
    if (profile_.is_valid()) {
        return profile_->sample_color(state_.shaped_normalized);
    }
    return Color(1.0f, 1.0f, 1.0f, 1.0f);
}

void SpatialDivergenceMonitor3D::set_profile(const Ref<SpatialDivergenceProfile> &p_profile) {
    if (profile_.is_valid() && profile_->is_connected("changed", Callable(this, "_on_profile_changed"))) {
        profile_->disconnect("changed", Callable(this, "_on_profile_changed"));
    }
    profile_ = p_profile;
    if (profile_.is_valid()) {
        profile_->connect("changed", Callable(this, "_on_profile_changed"));
    }
    shader_dirty_ = true;
}

void SpatialDivergenceMonitor3D::set_reference_node_path(const NodePath &p_path) {
    reference_node_path_ = p_path;
    if (is_inside_tree()) {
        Node3D *n = p_path.is_empty() ? nullptr : Object::cast_to<Node3D>(get_node_or_null(p_path));
        reference_node_id_ = n ? ObjectID(n->get_instance_id()) : ObjectID();
    }
}

void SpatialDivergenceMonitor3D::set_reference_node(Node3D *p_node) {
    reference_node_id_ = p_node ? ObjectID(p_node->get_instance_id()) : ObjectID();
    reference_node_path_ = NodePath();
}

void SpatialDivergenceMonitor3D::set_tracked_node_path(const NodePath &p_path) {
    tracked_node_path_ = p_path;
    if (is_inside_tree()) {
        Node3D *n = p_path.is_empty() ? nullptr : Object::cast_to<Node3D>(get_node_or_null(p_path));
        tracked_node_id_ = n ? ObjectID(n->get_instance_id()) : ObjectID();
    }
}

void SpatialDivergenceMonitor3D::set_tracked_node(Node3D *p_node) {
    tracked_node_id_ = p_node ? ObjectID(p_node->get_instance_id()) : ObjectID();
    tracked_node_path_ = NodePath();
}

void SpatialDivergenceMonitor3D::set_monitoring_enabled(bool p_enabled) {
    monitoring_enabled_ = p_enabled;
    if (is_inside_tree()) {
        set_process(p_enabled);
    }
}

void SpatialDivergenceMonitor3D::set_use_interpolated_transforms(bool p_interpolated) {
    use_interpolated_transforms_ = p_interpolated;
}

void SpatialDivergenceMonitor3D::set_smoothing_hz(float p_hz) {
    smoothing_hz_ = std::clamp(p_hz, 0.0f, 60.0f);
}

void SpatialDivergenceMonitor3D::set_signal_step_threshold(float p_step) {
    signal_step_threshold_ = std::clamp(p_step, 0.0f, 1.0f);
    if (signal_step_threshold_ <= 0.0f) {
        last_emitted_normalized_ = -1.0f;
    }
}

void SpatialDivergenceMonitor3D::set_visual_root_path(const NodePath &p_path) {
    visual_root_path_ = p_path;
    if (is_inside_tree()) {
        Node3D *n = p_path.is_empty() ? nullptr : Object::cast_to<Node3D>(get_node_or_null(p_path));
        visual_root_id_ = n ? ObjectID(n->get_instance_id()) : ObjectID();
        _sync_visual_visibility();
    }
}

void SpatialDivergenceMonitor3D::set_visual_root(Node3D *p_node) {
    visual_root_id_ = p_node ? ObjectID(p_node->get_instance_id()) : ObjectID();
    visual_root_path_ = NodePath();
    _sync_visual_visibility();
}

void SpatialDivergenceMonitor3D::set_auto_hide_in_tolerance(bool p_auto_hide) {
    auto_hide_in_tolerance_ = p_auto_hide;
    _sync_visual_visibility();
}

void SpatialDivergenceMonitor3D::set_shader_target_paths(const TypedArray<NodePath> &p_paths) {
    shader_target_paths_ = p_paths;
    shader_target_ids_.clear();
    _resolve_shader_target_paths();
    shader_dirty_ = true;
}

void SpatialDivergenceMonitor3D::add_shader_target(GeometryInstance3D *p_target) {
    if (!p_target) {
        return;
    }
    const ObjectID id(p_target->get_instance_id());
    for (const ObjectID &existing : shader_target_ids_) {
        if (existing == id) {
            return;
        }
    }
    shader_target_ids_.push_back(id);
    shader_dirty_ = true;
}

void SpatialDivergenceMonitor3D::remove_shader_target(GeometryInstance3D *p_target) {
    if (!p_target) {
        return;
    }
    const ObjectID id(p_target->get_instance_id());
    std::erase_if(shader_target_ids_, [id](const ObjectID &p_existing) { return p_existing == id; });
}

void SpatialDivergenceMonitor3D::clear_shader_targets() {
    shader_target_ids_.clear();
    shader_target_paths_.clear();
}

void SpatialDivergenceMonitor3D::set_shader_scalar_param(const StringName &p_param) {
    shader_scalar_param_ = p_param;
    shader_dirty_ = true;
}

void SpatialDivergenceMonitor3D::set_shader_color_param(const StringName &p_param) {
    shader_color_param_ = p_param;
    shader_dirty_ = true;
}

void SpatialDivergenceMonitor3D::set_haptic_controller_path(const NodePath &p_path) {
    haptic_controller_path_ = p_path;
    if (is_inside_tree()) {
        XRController3D *ctrl = p_path.is_empty() ? nullptr : Object::cast_to<XRController3D>(get_node_or_null(p_path));
        haptic_controller_id_ = ctrl ? ObjectID(ctrl->get_instance_id()) : ObjectID();
    }
}

void SpatialDivergenceMonitor3D::set_haptic_controller(XRController3D *p_controller) {
    haptic_controller_id_ = p_controller ? ObjectID(p_controller->get_instance_id()) : ObjectID();
    haptic_controller_path_ = NodePath();
}

void SpatialDivergenceMonitor3D::set_haptic_action_name(const String &p_action) {
    haptic_action_name_ = p_action;
}

void SpatialDivergenceMonitor3D::set_haptic_on_band_escalated(bool p_enabled) {
    haptic_on_band_escalated_ = p_enabled;
}

void SpatialDivergenceMonitor3D::set_haptic_on_upper_limit(bool p_enabled) {
    haptic_on_upper_limit_ = p_enabled;
}

void SpatialDivergenceMonitor3D::set_haptic_frequency(float p_freq) {
    haptic_frequency_ = std::clamp(p_freq, 0.0f, 300.0f);
}

void SpatialDivergenceMonitor3D::set_haptic_escalation_amplitude(float p_amp) {
    haptic_escalation_amplitude_ = std::clamp(p_amp, 0.0f, 1.0f);
}

void SpatialDivergenceMonitor3D::set_haptic_escalation_duration_sec(float p_sec) {
    haptic_escalation_duration_sec_ = std::clamp(p_sec, 0.005f, 0.5f);
}

void SpatialDivergenceMonitor3D::set_haptic_upper_limit_amplitude(float p_amp) {
    haptic_upper_limit_amplitude_ = std::clamp(p_amp, 0.0f, 1.0f);
}

void SpatialDivergenceMonitor3D::set_haptic_upper_limit_duration_sec(float p_sec) {
    haptic_upper_limit_duration_sec_ = std::clamp(p_sec, 0.005f, 1.0f);
}

} // namespace ideam::godot_ext

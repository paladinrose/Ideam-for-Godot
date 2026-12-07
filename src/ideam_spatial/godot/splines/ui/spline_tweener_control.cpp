#include "godot/splines/ui/spline_tweener_control.h"

#include "godot/splines/spline_1d/spline_1d_control.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

void SplineTweenerControl::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_tween_resource", "tween"), &SplineTweenerControl::set_tween_resource);
    ClassDB::bind_method(D_METHOD("get_tween_resource"), &SplineTweenerControl::get_tween_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "tween_resource", PROPERTY_HINT_RESOURCE_TYPE, "SplineTweenResource"),
        "set_tween_resource",
        "get_tween_resource"
    );

    ClassDB::bind_method(D_METHOD("refresh_ui"), &SplineTweenerControl::refresh_ui);

    ClassDB::bind_method(D_METHOD("_on_tween_changed"), &SplineTweenerControl::_on_tween_changed);
    ClassDB::bind_method(D_METHOD("_on_scrub_changed", "val"), &SplineTweenerControl::_on_scrub_changed);
    ClassDB::bind_method(D_METHOD("_on_duration_changed", "val"), &SplineTweenerControl::_on_duration_changed);
    ClassDB::bind_method(D_METHOD("_on_loop_mode_selected", "idx"), &SplineTweenerControl::_on_loop_mode_selected);
    ClassDB::bind_method(D_METHOD("_on_weighted_toggled", "weighted"), &SplineTweenerControl::_on_weighted_toggled);

    ClassDB::bind_method(D_METHOD("_on_play_pressed"), &SplineTweenerControl::_on_play_pressed);
    ClassDB::bind_method(D_METHOD("_on_pause_pressed"), &SplineTweenerControl::_on_pause_pressed);
    ClassDB::bind_method(D_METHOD("_on_stop_pressed"), &SplineTweenerControl::_on_stop_pressed);

    ClassDB::bind_method(D_METHOD("_on_add_blend_shape_track_pressed"), &SplineTweenerControl::_on_add_blend_shape_track_pressed);
    ClassDB::bind_method(D_METHOD("_on_add_property_track_pressed"), &SplineTweenerControl::_on_add_property_track_pressed);
    ClassDB::bind_method(D_METHOD("_on_add_shader_track_pressed"), &SplineTweenerControl::_on_add_shader_track_pressed);
    ClassDB::bind_method(D_METHOD("_on_add_offset_3d_track_pressed"), &SplineTweenerControl::_on_add_offset_3d_track_pressed);
    ClassDB::bind_method(D_METHOD("_on_import_target_blend_shapes_pressed"), &SplineTweenerControl::_on_import_target_blend_shapes_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_tracks_pressed"), &SplineTweenerControl::_on_clear_tracks_pressed);

    ClassDB::bind_method(D_METHOD("_on_track_enabled_toggled", "enabled", "track_idx"), &SplineTweenerControl::_on_track_enabled_toggled);
    ClassDB::bind_method(D_METHOD("_on_track_mode_selected", "mode_idx", "track_idx"), &SplineTweenerControl::_on_track_mode_selected);
    ClassDB::bind_method(D_METHOD("_on_track_key_submitted", "key", "track_idx"), &SplineTweenerControl::_on_track_key_submitted);
    ClassDB::bind_method(D_METHOD("_on_track_scale_changed", "scale", "track_idx"), &SplineTweenerControl::_on_track_scale_changed);
    ClassDB::bind_method(D_METHOD("_on_track_curve_toggle_pressed", "track_idx"), &SplineTweenerControl::_on_track_curve_toggle_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_track_pressed", "track_idx"), &SplineTweenerControl::_on_remove_track_pressed);
}

SplineTweenerControl::SplineTweenerControl() {
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    _build_ui();
}

SplineTweenerControl::~SplineTweenerControl() {
    if (tween_resource_.is_valid()) {
        const godot::Callable cb(this, "_on_tween_changed");
        if (tween_resource_->is_connected("changed", cb)) {
            tween_resource_->disconnect("changed", cb);
        }
    }
}

void SplineTweenerControl::_build_ui() {
    using namespace godot;

    // 1. Master Timeline Scrubber & Preview Transport Bar
    HBoxContainer *transport_bar = memnew(HBoxContainer);
    transport_bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(transport_bar);

    Button *play_btn = memnew(Button);
    play_btn->set_text("Play");
    play_btn->connect("pressed", Callable(this, "_on_play_pressed"));
    transport_bar->add_child(play_btn);

    Button *pause_btn = memnew(Button);
    pause_btn->set_text("Pause");
    pause_btn->connect("pressed", Callable(this, "_on_pause_pressed"));
    transport_bar->add_child(pause_btn);

    Button *stop_btn = memnew(Button);
    stop_btn->set_text("Stop");
    stop_btn->connect("pressed", Callable(this, "_on_stop_pressed"));
    transport_bar->add_child(stop_btn);

    Label *t_lbl = memnew(Label);
    t_lbl->set_text("  t:");
    transport_bar->add_child(t_lbl);

    scrub_slider_ = memnew(HSlider);
    scrub_slider_->set_min(0.0);
    scrub_slider_->set_max(1.0);
    scrub_slider_->set_step(0.005);
    scrub_slider_->set_value(0.0);
    scrub_slider_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    scrub_slider_->connect("value_changed", Callable(this, "_on_scrub_changed"));
    transport_bar->add_child(scrub_slider_);

    scrub_spin_ = memnew(SpinBox);
    scrub_spin_->set_min(0.0);
    scrub_spin_->set_max(1.0);
    scrub_spin_->set_step(0.01);
    scrub_spin_->set_value(0.0);
    scrub_spin_->connect("value_changed", Callable(this, "_on_scrub_changed"));
    transport_bar->add_child(scrub_spin_);

    duration_spin_ = memnew(SpinBox);
    duration_spin_->set_min(0.05);
    duration_spin_->set_max(120.0);
    duration_spin_->set_step(0.05);
    duration_spin_->set_value(1.0);
    duration_spin_->set_suffix("s");
    duration_spin_->connect("value_changed", Callable(this, "_on_duration_changed"));
    transport_bar->add_child(duration_spin_);

    loop_mode_opt_ = memnew(OptionButton);
    loop_mode_opt_->add_item("Once", SPLINE_LOOP_ONCE);
    loop_mode_opt_->add_item("Wrap", SPLINE_LOOP_WRAP);
    loop_mode_opt_->add_item("Ping-Pong", SPLINE_LOOP_PING_PONG);
    loop_mode_opt_->select(1);
    loop_mode_opt_->connect("item_selected", Callable(this, "_on_loop_mode_selected"));
    transport_bar->add_child(loop_mode_opt_);

    weighted_check_ = memnew(CheckBox);
    weighted_check_->set_text("Weighted %");
    weighted_check_->set_pressed(true);
    weighted_check_->connect("toggled", Callable(this, "_on_weighted_toggled"));
    transport_bar->add_child(weighted_check_);

    // 2. Track Management & BlendShape Discovery Toolbar
    HBoxContainer *add_bar = memnew(HBoxContainer);
    add_bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(add_bar);

    Button *add_bs_btn = memnew(Button);
    add_bs_btn->set_text("+ BlendShape");
    add_bs_btn->connect("pressed", Callable(this, "_on_add_blend_shape_track_pressed"));
    add_bar->add_child(add_bs_btn);

    Button *add_prop_btn = memnew(Button);
    add_prop_btn->set_text("+ Property");
    add_prop_btn->connect("pressed", Callable(this, "_on_add_property_track_pressed"));
    add_bar->add_child(add_prop_btn);

    Button *add_shd_btn = memnew(Button);
    add_shd_btn->set_text("+ Shader Param");
    add_shd_btn->connect("pressed", Callable(this, "_on_add_shader_track_pressed"));
    add_bar->add_child(add_shd_btn);

    Button *add_off_btn = memnew(Button);
    add_off_btn->set_text("+ 3D Offset");
    add_off_btn->connect("pressed", Callable(this, "_on_add_offset_3d_track_pressed"));
    add_bar->add_child(add_off_btn);

    Button *import_bs_btn = memnew(Button);
    import_bs_btn->set_text("Auto-Import Target BlendShapes");
    import_bs_btn->connect("pressed", Callable(this, "_on_import_target_blend_shapes_pressed"));
    add_bar->add_child(import_bs_btn);

    Button *clr_btn = memnew(Button);
    clr_btn->set_text("Clear All");
    clr_btn->connect("pressed", Callable(this, "_on_clear_tracks_pressed"));
    add_bar->add_child(clr_btn);

    // 3. Dynamic Multi-Track Stack
    tracks_vbox_ = memnew(VBoxContainer);
    tracks_vbox_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(tracks_vbox_);

    // 4. Summary Footer
    summary_label_ = memnew(Label);
    add_child(summary_label_);
}

void SplineTweenerControl::set_tween_resource(const godot::Ref<SplineTweenResource> &p_tween) {
    if (tween_resource_ == p_tween) return;
    const godot::Callable cb(this, "_on_tween_changed");
    if (tween_resource_.is_valid() && tween_resource_->is_connected("changed", cb)) {
        tween_resource_->disconnect("changed", cb);
    }
    tween_resource_ = p_tween;
    if (tween_resource_.is_valid() && !tween_resource_->is_connected("changed", cb)) {
        tween_resource_->connect("changed", cb);
    }
    refresh_ui();
}

void SplineTweenerControl::set_bound_tweener_node(SplineTweener *p_node) {
    bound_tweener_node_ = p_node;
    if (bound_tweener_node_ && bound_tweener_node_->get_tween_resource().is_valid()) {
        set_tween_resource(bound_tweener_node_->get_tween_resource());
    }
}

void SplineTweenerControl::_on_tween_changed() {
    if (!is_updating_ui_) {
        _update_summary_label();
    }
}

void SplineTweenerControl::refresh_ui() {
    is_updating_ui_ = true;

    if (tween_resource_.is_valid()) {
        if (duration_spin_) duration_spin_->set_value(tween_resource_->get_duration());
        if (loop_mode_opt_) loop_mode_opt_->select(static_cast<int>(tween_resource_->get_loop_mode()));
        if (weighted_check_) weighted_check_->set_pressed(tween_resource_->get_use_weighted_time());
    }
    if (bound_tweener_node_) {
        const double p = static_cast<double>(bound_tweener_node_->get_current_percent());
        if (scrub_slider_) scrub_slider_->set_value(p);
        if (scrub_spin_) scrub_spin_->set_value(p);
    }

    _rebuild_track_cards();
    _update_summary_label();

    is_updating_ui_ = false;
}

void SplineTweenerControl::_rebuild_track_cards() {
    using namespace godot;
    if (!tracks_vbox_) return;

    while (tracks_vbox_->get_child_count() > 0) {
        Node *child = tracks_vbox_->get_child(0);
        tracks_vbox_->remove_child(child);
        memdelete(child);
    }

    if (tween_resource_.is_null()) return;

    const int n_tracks = tween_resource_->get_track_count();
    const real_t cur_t = scrub_slider_ ? static_cast<real_t>(scrub_slider_->get_value()) : static_cast<real_t>(0.0);

    for (int i = 0; i < n_tracks; ++i) {
        Ref<SplineTweenTrack> tr = tween_resource_->get_track(i);
        if (tr.is_null()) continue;

        VBoxContainer *card = memnew(VBoxContainer);
        card->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        tracks_vbox_->add_child(card);

        HBoxContainer *hdr = memnew(HBoxContainer);
        hdr->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        card->add_child(hdr);

        CheckBox *en_chk = memnew(CheckBox);
        en_chk->set_text("#" + String::num_int64(i));
        en_chk->set_pressed(tr->is_enabled());
        en_chk->connect("toggled", Callable(this, "_on_track_enabled_toggled").bind(i));
        hdr->add_child(en_chk);

        OptionButton *mode_opt = memnew(OptionButton);
        mode_opt->add_item("BlendShape", TWEEN_TRACK_BLEND_SHAPE);
        mode_opt->add_item("Property", TWEEN_TRACK_PROPERTY_LERP);
        mode_opt->add_item("Shader Param", TWEEN_TRACK_SHADER_PARAMETER);
        mode_opt->add_item("3D Offset", TWEEN_TRACK_VECTOR3_OFFSET);
        mode_opt->add_item("Color 4D", TWEEN_TRACK_COLOR_GRADIENT);
        mode_opt->select(static_cast<int>(tr->get_track_mode()));
        mode_opt->connect("item_selected", Callable(this, "_on_track_mode_selected").bind(i));
        hdr->add_child(mode_opt);

        LineEdit *key_edit = memnew(LineEdit);
        key_edit->set_placeholder("BlendShape / Property / Uniform Name");
        key_edit->set_text(String(tr->get_target_key()));
        key_edit->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        key_edit->connect("text_changed", Callable(this, "_on_track_key_submitted").bind(i));
        hdr->add_child(key_edit);

        SpinBox *scale_spin = memnew(SpinBox);
        scale_spin->set_min(-100.0);
        scale_spin->set_max(100.0);
        scale_spin->set_step(0.05);
        scale_spin->set_value(tr->get_weight_scale());
        scale_spin->set_prefix("x");
        scale_spin->connect("value_changed", Callable(this, "_on_track_scale_changed").bind(i));
        hdr->add_child(scale_spin);

        Label *val_lbl = memnew(Label);
        val_lbl->set_text(" w=" + String::num(static_cast<double>(tr->sample_weight(cur_t)), 2) + " ");
        hdr->add_child(val_lbl);

        Button *toggle_curve_btn = memnew(Button);
        toggle_curve_btn->set_text("Curve");
        toggle_curve_btn->connect("pressed", Callable(this, "_on_track_curve_toggle_pressed").bind(i));
        hdr->add_child(toggle_curve_btn);

        Button *rem_btn = memnew(Button);
        rem_btn->set_text("X");
        rem_btn->connect("pressed", Callable(this, "_on_remove_track_pressed").bind(i));
        hdr->add_child(rem_btn);

        // Embedded Spline1DControl for sculpting this track's weight curve and section completion weights
        Spline1DControl *s1d_ctrl = memnew(Spline1DControl);
        s1d_ctrl->set_name("TrackSpline1DControl");
        s1d_ctrl->set_spline(tr->get_curve_1d());
        card->add_child(s1d_ctrl);

        HSeparator *sep = memnew(HSeparator);
        card->add_child(sep);
    }
}

void SplineTweenerControl::_update_summary_label() {
    using namespace godot;
    if (!summary_label_) return;
    if (tween_resource_.is_null()) {
        summary_label_->set_text("No SplineTweenResource bound.");
        return;
    }
    const int n_tracks = tween_resource_->get_track_count();
    const double cur_t = scrub_slider_ ? scrub_slider_->get_value() : 0.0;
    summary_label_->set_text(
        "Tracks: " + String::num_int64(n_tracks) +
        "  |  Completion t = " + String::num(cur_t * 100.0, 1) + "%" +
        "  |  Duration: " + String::num(static_cast<double>(tween_resource_->get_duration()), 2) + "s"
    );
}

void SplineTweenerControl::_on_scrub_changed(double p_val) {
    if (is_updating_ui_) return;
    is_updating_ui_ = true;
    if (scrub_slider_) scrub_slider_->set_value(p_val);
    if (scrub_spin_) scrub_spin_->set_value(p_val);

    if (bound_tweener_node_) {
        bound_tweener_node_->set_current_percent(static_cast<real_t>(p_val));
    }
    _update_summary_label();
    is_updating_ui_ = false;
}

void SplineTweenerControl::_on_duration_changed(double p_val) {
    if (is_updating_ui_ || tween_resource_.is_null()) return;
    tween_resource_->set_duration(static_cast<real_t>(p_val));
}

void SplineTweenerControl::_on_loop_mode_selected(int p_idx) {
    if (is_updating_ui_ || tween_resource_.is_null() || !loop_mode_opt_) return;
    tween_resource_->set_loop_mode(static_cast<SplineLoopMode>(loop_mode_opt_->get_item_id(p_idx)));
}

void SplineTweenerControl::_on_weighted_toggled(bool p_weighted) {
    if (is_updating_ui_ || tween_resource_.is_null()) return;
    tween_resource_->set_use_weighted_time(p_weighted);
}

void SplineTweenerControl::_on_play_pressed() {
    if (bound_tweener_node_) bound_tweener_node_->play(false);
}

void SplineTweenerControl::_on_pause_pressed() {
    if (bound_tweener_node_) bound_tweener_node_->pause();
}

void SplineTweenerControl::_on_stop_pressed() {
    if (bound_tweener_node_) {
        bound_tweener_node_->stop(true);
        refresh_ui();
    }
}

void SplineTweenerControl::_on_add_blend_shape_track_pressed() {
    if (tween_resource_.is_null()) return;
    const int idx = tween_resource_->get_track_count();
    const godot::String name = "BlendShape_" + godot::String::num_int64(idx);
    tween_resource_->commit_create_and_add_track(name, TWEEN_TRACK_BLEND_SHAPE, godot::StringName(name));
    refresh_ui();
}

void SplineTweenerControl::_on_add_property_track_pressed() {
    if (tween_resource_.is_null()) return;
    tween_resource_->commit_create_and_add_track(
        "PropertyTrack",
        TWEEN_TRACK_PROPERTY_LERP,
        godot::StringName("scale")
    );
    refresh_ui();
}

void SplineTweenerControl::_on_add_shader_track_pressed() {
    if (tween_resource_.is_null()) return;
    tween_resource_->commit_create_and_add_track(
        "ShaderParamTrack",
        TWEEN_TRACK_SHADER_PARAMETER,
        godot::StringName("dissolve_amount")
    );
    refresh_ui();
}

void SplineTweenerControl::_on_add_offset_3d_track_pressed() {
    if (tween_resource_.is_null()) return;
    godot::Ref<SplineTweenTrack> tr = tween_resource_->commit_create_and_add_track(
        "Spline3DOffsetTrack",
        TWEEN_TRACK_VECTOR3_OFFSET,
        godot::StringName("position")
    );
    if (tr.is_valid() && tr->get_offset_spline_3d().is_null()) {
        tr->set_offset_spline_3d(Spline3DResource::create_line(
            godot::Vector3(0.0f, 0.0f, 0.0f),
            godot::Vector3(0.0f, 1.5f, 0.0f),
            3
        ));
    }
    refresh_ui();
}

void SplineTweenerControl::_on_import_target_blend_shapes_pressed() {
    if (bound_tweener_node_) {
        bound_tweener_node_->populate_blend_shape_tracks_from_target();
        refresh_ui();
    }
}

void SplineTweenerControl::_on_clear_tracks_pressed() {
    if (tween_resource_.is_null()) return;
    tween_resource_->commit_clear_tracks();
    refresh_ui();
}

void SplineTweenerControl::_on_track_enabled_toggled(bool p_enabled, int p_track_idx) {
    if (is_updating_ui_ || tween_resource_.is_null()) return;
    godot::Ref<SplineTweenTrack> tr = tween_resource_->get_track(p_track_idx);
    if (tr.is_valid()) tr->set_enabled(p_enabled);
}

void SplineTweenerControl::_on_track_mode_selected(int p_mode_idx, int p_track_idx) {
    if (is_updating_ui_ || tween_resource_.is_null()) return;
    godot::Ref<SplineTweenTrack> tr = tween_resource_->get_track(p_track_idx);
    if (tr.is_valid()) tr->set_track_mode(static_cast<SplineTweenTrackMode>(p_mode_idx));
}

void SplineTweenerControl::_on_track_key_submitted(const godot::String &p_key, int p_track_idx) {
    if (is_updating_ui_ || tween_resource_.is_null()) return;
    godot::Ref<SplineTweenTrack> tr = tween_resource_->get_track(p_track_idx);
    if (tr.is_valid()) tr->set_target_key(godot::StringName(p_key));
}

void SplineTweenerControl::_on_track_scale_changed(double p_scale, int p_track_idx) {
    if (is_updating_ui_ || tween_resource_.is_null()) return;
    godot::Ref<SplineTweenTrack> tr = tween_resource_->get_track(p_track_idx);
    if (tr.is_valid()) tr->set_weight_scale(static_cast<real_t>(p_scale));
}

void SplineTweenerControl::_on_track_curve_toggle_pressed(int p_track_idx) {
    if (!tracks_vbox_ || p_track_idx < 0 || p_track_idx >= tracks_vbox_->get_child_count()) return;
    godot::Node *card = tracks_vbox_->get_child(p_track_idx);
    if (!card) return;
    godot::Control *ctrl = godot::Object::cast_to<godot::Control>(card->get_node_or_null("TrackSpline1DControl"));
    if (ctrl) {
        ctrl->set_visible(!ctrl->is_visible());
    }
}

void SplineTweenerControl::_on_remove_track_pressed(int p_track_idx) {
    if (tween_resource_.is_null()) return;
    tween_resource_->commit_remove_track(p_track_idx);
    refresh_ui();
}

} // namespace ideam::godot_ext

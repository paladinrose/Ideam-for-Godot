#pragma once

/**
 * @file spline_tweener_control.h
 * @brief Interactive Multi-Track Spline Tween & BlendShape Editor (`SplineTweenerControl`).
 *
 * Mounts a master `[0.0 .. 1.0]` playback scrubber, transport buttons, track generator buttons,
 * and a dynamic stack of per-track `Spline1DControl` weight curve editors.
 */

#include "export.h"
#include "godot/splines/ui/spline_tweener.h"

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/h_slider.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Multi-track timeline scrubber and curve editor for `SplineTweenResource` and `SplineTweener`.
 */
class IDEAM_SPATIAL_API SplineTweenerControl : public godot::VBoxContainer {
    GDCLASS(SplineTweenerControl, godot::VBoxContainer)

private:
    godot::Ref<SplineTweenResource> tween_resource_;
    SplineTweener *bound_tweener_node_ = nullptr;
    bool is_updating_ui_               = false;

    // --- Master Timeline & Transport Bar ---
    godot::HSlider *scrub_slider_       = nullptr;
    godot::SpinBox *scrub_spin_         = nullptr;
    godot::SpinBox *duration_spin_      = nullptr;
    godot::OptionButton *loop_mode_opt_ = nullptr;
    godot::CheckBox *weighted_check_    = nullptr;

    // --- Dynamic Track Cards Container ---
    godot::VBoxContainer *tracks_vbox_  = nullptr;
    godot::Label *summary_label_        = nullptr;

    void _build_ui();
    void _rebuild_track_cards();
    void _update_summary_label();

    // --- Internal Callbacks ---
    void _on_tween_changed();
    void _on_scrub_changed(double p_val);
    void _on_duration_changed(double p_val);
    void _on_loop_mode_selected(int p_idx);
    void _on_weighted_toggled(bool p_weighted);

    void _on_play_pressed();
    void _on_pause_pressed();
    void _on_stop_pressed();

    void _on_add_blend_shape_track_pressed();
    void _on_add_property_track_pressed();
    void _on_add_shader_track_pressed();
    void _on_add_offset_3d_track_pressed();
    void _on_import_target_blend_shapes_pressed();
    void _on_clear_tracks_pressed();

    void _on_track_enabled_toggled(bool p_enabled, int p_track_idx);
    void _on_track_mode_selected(int p_mode_idx, int p_track_idx);
    void _on_track_key_submitted(const godot::String &p_key, int p_track_idx);
    void _on_track_scale_changed(double p_scale, int p_track_idx);
    void _on_track_curve_toggle_pressed(int p_track_idx);
    void _on_remove_track_pressed(int p_track_idx);

protected:
    static void _bind_methods();

public:
    SplineTweenerControl();
    ~SplineTweenerControl() override;

    void set_tween_resource(const godot::Ref<SplineTweenResource> &p_tween);
    [[nodiscard]] godot::Ref<SplineTweenResource> get_tween_resource() const { return tween_resource_; }

    void set_bound_tweener_node(SplineTweener *p_node);
    [[nodiscard]] SplineTweener *get_bound_tweener_node() const noexcept { return bound_tweener_node_; }

    void refresh_ui();
};

} // namespace ideam::godot_ext

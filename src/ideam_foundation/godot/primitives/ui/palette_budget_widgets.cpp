#include "godot/primitives/ui/palette_budget_widgets.h"

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/theme_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/rect2.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] inline godot::Color apply_squint_luma(const godot::Color &p_c, bool p_squint) noexcept {
    if (!p_squint) {
        return p_c;
    }
    const float luma = 0.2126f * p_c.r + 0.7152f * p_c.g + 0.0722f * p_c.b;
    return godot::Color(luma, luma, luma, p_c.a);
}

[[nodiscard]] inline godot::Color auto_contrast_text(const godot::Color &p_bg) noexcept {
    const float luma = 0.2126f * p_bg.r + 0.7152f * p_bg.g + 0.0722f * p_bg.b;
    return (luma > 0.54f) ? godot::Color(0.08f, 0.08f, 0.08f, 1.0f) : godot::Color(0.95f, 0.95f, 0.95f, 1.0f);
}

} // namespace

// ============================================================================
// PaletteProportionBar
// ============================================================================

PaletteProportionBar::PaletteProportionBar() {
    set_custom_minimum_size(godot::Vector2(0.0f, 32.0f));
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_mouse_filter(Control::MOUSE_FILTER_STOP);
}

PaletteProportionBar::~PaletteProportionBar() {
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (palette_->is_connected("changed", cb)) {
            palette_->disconnect("changed", cb);
        }
    }
}

void PaletteProportionBar::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("swatch_clicked", PropertyInfo(Variant::INT, "index")));
    ADD_SIGNAL(MethodInfo("weights_changed"));
    ADD_SIGNAL(MethodInfo("weights_committed"));

    ClassDB::bind_method(D_METHOD("set_palette", "palette"), &PaletteProportionBar::set_palette);
    ClassDB::bind_method(D_METHOD("get_palette"), &PaletteProportionBar::get_palette);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"), "set_palette", "get_palette");

    ClassDB::bind_method(D_METHOD("set_selected_index", "index"), &PaletteProportionBar::set_selected_index);
    ClassDB::bind_method(D_METHOD("get_selected_index"), &PaletteProportionBar::get_selected_index);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "selected_index"), "set_selected_index", "get_selected_index");

    ClassDB::bind_method(D_METHOD("set_squint_mode", "enabled"), &PaletteProportionBar::set_squint_mode);
    ClassDB::bind_method(D_METHOD("is_squint_mode"), &PaletteProportionBar::is_squint_mode);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "squint_mode"), "set_squint_mode", "is_squint_mode");

    ClassDB::bind_method(D_METHOD("_on_palette_changed"), &PaletteProportionBar::_on_palette_changed);
}

void PaletteProportionBar::_on_palette_changed() {
    queue_redraw();
}

void PaletteProportionBar::set_palette(const godot::Ref<PaletteBudgetResource> &p_palette) {
    if (palette_ == p_palette) {
        return;
    }
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (palette_->is_connected("changed", cb)) {
            palette_->disconnect("changed", cb);
        }
    }
    palette_ = p_palette;
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (!palette_->is_connected("changed", cb)) {
            palette_->connect("changed", cb);
        }
    }
    queue_redraw();
}

void PaletteProportionBar::set_selected_index(int p_index) {
    if (selected_index_ != p_index) {
        selected_index_ = p_index;
        queue_redraw();
    }
}

void PaletteProportionBar::set_squint_mode(bool p_enabled) {
    if (squint_mode_ != p_enabled) {
        squint_mode_ = p_enabled;
        queue_redraw();
    }
}

int PaletteProportionBar::_hit_test_divider(float p_x) const {
    if (palette_.is_null()) return -1;
    const godot::PackedFloat32Array pcts = palette_->get_swatch_percentages();
    const float w = std::max(1.0f, get_size().x);
    float acc = 0.0f;
    for (int64_t i = 0; i + 1 < pcts.size(); ++i) {
        acc += pcts[i] * 0.01f;
        const float dx = acc * w;
        if (std::abs(p_x - dx) <= 6.0f) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int PaletteProportionBar::_hit_test_segment(float p_x) const {
    if (palette_.is_null()) return -1;
    const godot::PackedFloat32Array pcts = palette_->get_swatch_percentages();
    const float w = std::max(1.0f, get_size().x);
    float acc = 0.0f;
    for (int64_t i = 0; i < pcts.size(); ++i) {
        const float x0 = acc * w;
        acc += pcts[i] * 0.01f;
        const float x1 = acc * w;
        if (p_x >= x0 && p_x <= x1) {
            return static_cast<int>(i);
        }
    }
    return pcts.is_empty() ? -1 : static_cast<int>(pcts.size() - 1);
}

void PaletteProportionBar::_draw() {
    const godot::Vector2 sz = get_size();
    const godot::Rect2 full(godot::Vector2(), sz);
    draw_rect(full, godot::Color(0.12f, 0.12f, 0.14f, 1.0f), true);

    if (palette_.is_null() || palette_->get_swatch_count() == 0) {
        draw_rect(full, godot::Color(0.32f, 0.34f, 0.38f, 1.0f), false, 1.0f);
        if (auto font = get_theme_default_font(); font.is_valid()) {
            draw_string(font, godot::Vector2(8.0f, sz.y * 0.5f + 5.0f), "No swatches — click + Add Swatch", godot::HORIZONTAL_ALIGNMENT_LEFT, -1, 12, godot::Color(0.68f, 0.70f, 0.74f));
        }
        return;
    }

    const godot::PackedColorArray cols   = palette_->get_swatch_colors();
    const godot::PackedFloat32Array pcts = palette_->get_swatch_percentages();
    const int64_t n = std::min(cols.size(), pcts.size());
    const float w = std::max(1.0f, sz.x);
    auto font = get_theme_default_font();

    float x = 0.0f;
    for (int64_t i = 0; i < n; ++i) {
        const float seg_w = (i == n - 1) ? std::max(0.0f, w - x) : (pcts[i] * 0.01f * w);
        const godot::Rect2 seg_rect(godot::Vector2(x, 0.0f), godot::Vector2(seg_w, sz.y));
        const godot::Color draw_col = apply_squint_luma(cols[i], squint_mode_);
        draw_rect(seg_rect, draw_col, true);

        if (i == selected_index_) {
            draw_rect(seg_rect.grow(-1.0f), godot::Color(1.0f, 1.0f, 1.0f, 0.92f), false, 2.0f);
        }

        if (font.is_valid() && seg_w >= 34.0f) {
            const godot::String lbl = godot::String::num(pcts[i], 0) + "%";
            draw_string(
                font,
                godot::Vector2(x + 4.0f, sz.y * 0.5f + 4.0f),
                lbl,
                godot::HORIZONTAL_ALIGNMENT_CENTER,
                seg_w - 8.0f,
                12,
                auto_contrast_text(draw_col)
            );
        }

        x += seg_w;
        if (i + 1 < n) {
            const bool active = (dragging_divider_ == i || hovered_divider_ == i);
            const godot::Color div_col = active
                ? godot::Color(1.0f, 0.92f, 0.35f, 1.0f)
                : godot::Color(0.08f, 0.08f, 0.10f, 0.90f);
            const float div_w = active ? 3.0f : 2.0f;
            draw_rect(godot::Rect2(godot::Vector2(x - div_w * 0.5f, 0.0f), godot::Vector2(div_w, sz.y)), div_col, true);
        }
    }

    draw_rect(full, godot::Color(0.35f, 0.37f, 0.42f, 0.85f), false, 1.0f);
}

void PaletteProportionBar::_gui_input(const godot::Ref<godot::InputEvent> &p_event) {
    if (palette_.is_null() || palette_->get_swatch_count() == 0) {
        return;
    }

    if (auto *mm = godot::Object::cast_to<godot::InputEventMouseMotion>(p_event.ptr())) {
        const float mx = mm->get_position().x;
        if (dragging_divider_ >= 0 && dragging_divider_ + 1 < static_cast<int>(drag_start_pcts_.size())) {
            const float w = std::max(1.0f, get_size().x);
            float prefix = 0.0f;
            for (int i = 0; i < dragging_divider_; ++i) {
                prefix += drag_start_pcts_[static_cast<size_t>(i)];
            }
            const float pair_total = drag_start_pcts_[static_cast<size_t>(dragging_divider_)] +
                                     drag_start_pcts_[static_cast<size_t>(dragging_divider_ + 1)];
            const float target_pct = std::clamp(mx / w * 100.0f - prefix, 2.0f, std::max(2.0f, pair_total - 2.0f));
            const float left_pct   = target_pct;
            const float right_pct  = std::max(2.0f, pair_total - left_pct);

            palette_->set_swatch_weight_at(dragging_divider_, left_pct);
            palette_->set_swatch_weight_at(dragging_divider_ + 1, right_pct);
            emit_signal("weights_changed");
            queue_redraw();
            accept_event();
            return;
        }
        const int hov = _hit_test_divider(mx);
        if (hov != hovered_divider_) {
            hovered_divider_ = hov;
            set_default_cursor_shape(hov >= 0 ? CURSOR_HSIZE : CURSOR_POINTING_HAND);
            queue_redraw();
        }
    } else if (auto *mb = godot::Object::cast_to<godot::InputEventMouseButton>(p_event.ptr())) {
        if (mb->get_button_index() != godot::MOUSE_BUTTON_LEFT) {
            return;
        }
        const float mx = mb->get_position().x;
        if (mb->is_pressed()) {
            const int div = _hit_test_divider(mx);
            if (div >= 0) {
                dragging_divider_ = div;
                palette_->begin_undo_transaction("Adjust Palette Weights");
                const godot::PackedFloat32Array pcts = palette_->get_swatch_percentages();
                drag_start_pcts_.resize(static_cast<size_t>(pcts.size()));
                for (int64_t i = 0; i < pcts.size(); ++i) {
                    drag_start_pcts_[static_cast<size_t>(i)] = pcts[i];
                }
                accept_event();
            } else {
                const int seg = _hit_test_segment(mx);
                if (seg >= 0) {
                    selected_index_ = seg;
                    emit_signal("swatch_clicked", seg);
                    queue_redraw();
                    accept_event();
                }
            }
        } else if (dragging_divider_ >= 0) {
            dragging_divider_ = -1;
            drag_start_pcts_.clear();
            palette_->commit_undo_transaction();
            emit_signal("weights_committed");
            queue_redraw();
            accept_event();
        }
    }
}

// ============================================================================
// DualRangeGradientSlider
// ============================================================================

DualRangeGradientSlider::DualRangeGradientSlider() {
    set_custom_minimum_size(godot::Vector2(0.0f, 22.0f));
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_mouse_filter(Control::MOUSE_FILTER_STOP);
}

void DualRangeGradientSlider::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(GRADIENT_SATURATION);
    BIND_ENUM_CONSTANT(GRADIENT_VALUE);
    BIND_ENUM_CONSTANT(GRADIENT_HUE);

    ADD_SIGNAL(MethodInfo("range_changed", PropertyInfo(Variant::FLOAT, "min_val"), PropertyInfo(Variant::FLOAT, "max_val")));
    ADD_SIGNAL(MethodInfo("range_committed", PropertyInfo(Variant::FLOAT, "min_val"), PropertyInfo(Variant::FLOAT, "max_val")));

    ClassDB::bind_method(D_METHOD("set_gradient_mode", "mode"), &DualRangeGradientSlider::set_gradient_mode);
    ClassDB::bind_method(D_METHOD("get_gradient_mode"), &DualRangeGradientSlider::get_gradient_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "gradient_mode", PROPERTY_HINT_ENUM, "Saturation,Value,Hue"), "set_gradient_mode", "get_gradient_mode");

    ClassDB::bind_method(D_METHOD("set_min_value", "val"), &DualRangeGradientSlider::set_min_value);
    ClassDB::bind_method(D_METHOD("get_min_value"), &DualRangeGradientSlider::get_min_value);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_value", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_min_value", "get_min_value");

    ClassDB::bind_method(D_METHOD("set_max_value", "val"), &DualRangeGradientSlider::set_max_value);
    ClassDB::bind_method(D_METHOD("get_max_value"), &DualRangeGradientSlider::get_max_value);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_value", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_max_value", "get_max_value");

    ClassDB::bind_method(
        D_METHOD("set_range_values", "min_val", "max_val", "emit_signal"),
        &DualRangeGradientSlider::set_range_values,
        DEFVAL(false)
    );

    ClassDB::bind_method(D_METHOD("set_reference_hue", "hue"), &DualRangeGradientSlider::set_reference_hue);
    ClassDB::bind_method(D_METHOD("get_reference_hue"), &DualRangeGradientSlider::get_reference_hue);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reference_hue", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_reference_hue", "get_reference_hue");

    ClassDB::bind_method(D_METHOD("set_reference_sat", "sat"), &DualRangeGradientSlider::set_reference_sat);
    ClassDB::bind_method(D_METHOD("get_reference_sat"), &DualRangeGradientSlider::get_reference_sat);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reference_sat", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_reference_sat", "get_reference_sat");

    ClassDB::bind_method(D_METHOD("set_reference_val", "val"), &DualRangeGradientSlider::set_reference_val);
    ClassDB::bind_method(D_METHOD("get_reference_val"), &DualRangeGradientSlider::get_reference_val);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reference_val", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_reference_val", "get_reference_val");

    ClassDB::bind_method(D_METHOD("set_squint_mode", "enabled"), &DualRangeGradientSlider::set_squint_mode);
    ClassDB::bind_method(D_METHOD("is_squint_mode"), &DualRangeGradientSlider::is_squint_mode);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "squint_mode"), "set_squint_mode", "is_squint_mode");

    ClassDB::bind_method(D_METHOD("set_disabled", "disabled"), &DualRangeGradientSlider::set_disabled);
    ClassDB::bind_method(D_METHOD("is_disabled"), &DualRangeGradientSlider::is_disabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "disabled"), "set_disabled", "is_disabled");
}

void DualRangeGradientSlider::set_gradient_mode(int p_mode) {
    gradient_mode_ = std::clamp<int>(p_mode, GRADIENT_SATURATION, GRADIENT_HUE);
    queue_redraw();
}

void DualRangeGradientSlider::set_min_value(float p_val) {
    set_range_values(p_val, std::max(p_val, max_value_), false);
}

void DualRangeGradientSlider::set_max_value(float p_val) {
    set_range_values(std::min(min_value_, p_val), p_val, false);
}

void DualRangeGradientSlider::set_range_values(float p_min_val, float p_max_val, bool p_emit_signal) {
    const float lo = std::clamp(std::min(p_min_val, p_max_val), 0.0f, 1.0f);
    const float hi = std::clamp(std::max(p_min_val, p_max_val), 0.0f, 1.0f);
    min_value_ = lo;
    max_value_ = hi;
    queue_redraw();
    if (p_emit_signal) {
        emit_signal("range_changed", min_value_, max_value_);
    }
}

void DualRangeGradientSlider::set_reference_hue(float p_hue) {
    reference_hue_ = std::clamp(p_hue, 0.0f, 1.0f);
    queue_redraw();
}

void DualRangeGradientSlider::set_reference_sat(float p_sat) {
    reference_sat_ = std::clamp(p_sat, 0.0f, 1.0f);
    queue_redraw();
}

void DualRangeGradientSlider::set_reference_val(float p_val) {
    reference_val_ = std::clamp(p_val, 0.0f, 1.0f);
    queue_redraw();
}

void DualRangeGradientSlider::set_squint_mode(bool p_enabled) {
    if (squint_mode_ != p_enabled) {
        squint_mode_ = p_enabled;
        queue_redraw();
    }
}

void DualRangeGradientSlider::set_disabled(bool p_disabled) {
    if (disabled_ != p_disabled) {
        disabled_ = p_disabled;
        queue_redraw();
    }
}

float DualRangeGradientSlider::_x_to_t(float p_x) const noexcept {
    const float pad = 5.0f;
    const float usable = std::max(1.0f, get_size().x - pad * 2.0f);
    return std::clamp((p_x - pad) / usable, 0.0f, 1.0f);
}

float DualRangeGradientSlider::_t_to_x(float p_t) const noexcept {
    const float pad = 5.0f;
    const float usable = std::max(1.0f, get_size().x - pad * 2.0f);
    return pad + std::clamp(p_t, 0.0f, 1.0f) * usable;
}

int DualRangeGradientSlider::_hit_test(float p_x) const noexcept {
    const float x_min = _t_to_x(min_value_);
    const float x_max = _t_to_x(max_value_);
    const float d_min = std::abs(p_x - x_min);
    const float d_max = std::abs(p_x - x_max);
    if (d_min <= 8.0f && d_min <= d_max) return DRAG_MIN;
    if (d_max <= 8.0f) return DRAG_MAX;
    if (p_x > x_min && p_x < x_max) return DRAG_WINDOW;
    return (d_min < d_max) ? DRAG_MIN : DRAG_MAX;
}

godot::Color DualRangeGradientSlider::_sample_gradient(float p_t) const noexcept {
    godot::Color c;
    if (gradient_mode_ == GRADIENT_SATURATION) {
        c = godot::Color::from_hsv(reference_hue_, p_t, reference_val_, 1.0f);
    } else if (gradient_mode_ == GRADIENT_VALUE) {
        c = godot::Color::from_hsv(reference_hue_, reference_sat_ * 0.25f, p_t, 1.0f);
    } else {
        c = godot::Color::from_hsv(p_t, reference_sat_, reference_val_, 1.0f);
    }
    return apply_squint_luma(c, squint_mode_);
}

void DualRangeGradientSlider::_draw() {
    const godot::Vector2 sz = get_size();
    const float pad = 5.0f;
    const float bar_y = 3.0f;
    const float bar_h = std::max(6.0f, sz.y - 6.0f);
    const float usable = std::max(1.0f, sz.x - pad * 2.0f);

    // 32-slice smooth gradient strip
    constexpr int kSlices = 32;
    const float sw = usable / static_cast<float>(kSlices);
    for (int i = 0; i < kSlices; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(kSlices);
        draw_rect(
            godot::Rect2(godot::Vector2(pad + static_cast<float>(i) * sw, bar_y), godot::Vector2(sw + 0.5f, bar_h)),
            _sample_gradient(t),
            true
        );
    }

    const float x_min = _t_to_x(min_value_);
    const float x_max = _t_to_x(max_value_);

    // Dim out-of-range regions
    const godot::Color dim_col(0.05f, 0.05f, 0.07f, disabled_ ? 0.45f : 0.72f);
    if (x_min > pad) {
        draw_rect(godot::Rect2(godot::Vector2(pad, bar_y), godot::Vector2(x_min - pad, bar_h)), dim_col, true);
    }
    if (x_max < pad + usable) {
        draw_rect(godot::Rect2(godot::Vector2(x_max, bar_y), godot::Vector2(pad + usable - x_max, bar_h)), dim_col, true);
    }

    // Active range border
    if (!disabled_) {
        draw_rect(
            godot::Rect2(godot::Vector2(x_min, bar_y), godot::Vector2(std::max(1.0f, x_max - x_min), bar_h)),
            godot::Color(1.0f, 1.0f, 1.0f, 0.85f),
            false,
            1.5f
        );
    }

    // Outer frame
    draw_rect(godot::Rect2(godot::Vector2(pad, bar_y), godot::Vector2(usable, bar_h)), godot::Color(0.32f, 0.34f, 0.38f, 0.9f), false, 1.0f);

    // Draw thumbs
    auto draw_thumb = [&](float p_x, bool p_active) {
        const godot::Rect2 tr(godot::Vector2(p_x - 4.0f, 1.0f), godot::Vector2(8.0f, sz.y - 2.0f));
        draw_rect(tr, p_active ? godot::Color(1.0f, 0.92f, 0.40f, 1.0f) : godot::Color(0.92f, 0.93f, 0.96f, 1.0f), true);
        draw_rect(tr, godot::Color(0.10f, 0.11f, 0.14f, 1.0f), false, 1.0f);
    };
    if (!disabled_) {
        draw_thumb(x_min, drag_target_ == DRAG_MIN || hovered_target_ == DRAG_MIN);
        draw_thumb(x_max, drag_target_ == DRAG_MAX || hovered_target_ == DRAG_MAX);
    }
}

void DualRangeGradientSlider::_gui_input(const godot::Ref<godot::InputEvent> &p_event) {
    if (disabled_) {
        return;
    }

    if (auto *mm = godot::Object::cast_to<godot::InputEventMouseMotion>(p_event.ptr())) {
        const float mx = mm->get_position().x;
        if (drag_target_ != DRAG_NONE) {
            const float t = _x_to_t(mx);
            if (drag_target_ == DRAG_MIN) {
                min_value_ = std::clamp(t, 0.0f, max_value_);
            } else if (drag_target_ == DRAG_MAX) {
                max_value_ = std::clamp(t, min_value_, 1.0f);
            } else if (drag_target_ == DRAG_WINDOW) {
                const float dt = _x_to_t(mx) - _x_to_t(drag_anchor_x_);
                const float span = drag_start_max_ - drag_start_min_;
                const float new_min = std::clamp(drag_start_min_ + dt, 0.0f, 1.0f - span);
                min_value_ = new_min;
                max_value_ = new_min + span;
            }
            emit_signal("range_changed", min_value_, max_value_);
            queue_redraw();
            accept_event();
            return;
        }
        const int hov = _hit_test(mx);
        if (hov != hovered_target_) {
            hovered_target_ = hov;
            set_default_cursor_shape((hov == DRAG_MIN || hov == DRAG_MAX) ? CURSOR_HSIZE : CURSOR_MOVE);
            queue_redraw();
        }
    } else if (auto *mb = godot::Object::cast_to<godot::InputEventMouseButton>(p_event.ptr())) {
        if (mb->get_button_index() != godot::MOUSE_BUTTON_LEFT) {
            return;
        }
        if (mb->is_pressed()) {
            const float mx = mb->get_position().x;
            drag_target_ = _hit_test(mx);
            drag_anchor_x_ = mx;
            drag_start_min_ = min_value_;
            drag_start_max_ = max_value_;
            const float t = _x_to_t(mx);
            if (drag_target_ == DRAG_MIN) min_value_ = std::clamp(t, 0.0f, max_value_);
            else if (drag_target_ == DRAG_MAX) max_value_ = std::clamp(t, min_value_, 1.0f);
            emit_signal("range_changed", min_value_, max_value_);
            queue_redraw();
            accept_event();
        } else if (drag_target_ != DRAG_NONE) {
            drag_target_ = DRAG_NONE;
            emit_signal("range_committed", min_value_, max_value_);
            queue_redraw();
            accept_event();
        }
    }
}

// ============================================================================
// PaletteClampPreviewStrip
// ============================================================================

PaletteClampPreviewStrip::PaletteClampPreviewStrip() {
    set_custom_minimum_size(godot::Vector2(0.0f, 46.0f));
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
}

PaletteClampPreviewStrip::~PaletteClampPreviewStrip() {
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (palette_->is_connected("changed", cb)) {
            palette_->disconnect("changed", cb);
        }
    }
}

void PaletteClampPreviewStrip::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_palette", "palette"), &PaletteClampPreviewStrip::set_palette);
    ClassDB::bind_method(D_METHOD("get_palette"), &PaletteClampPreviewStrip::get_palette);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"), "set_palette", "get_palette");

    ClassDB::bind_method(D_METHOD("set_focus_tier", "tier"), &PaletteClampPreviewStrip::set_focus_tier);
    ClassDB::bind_method(D_METHOD("get_focus_tier"), &PaletteClampPreviewStrip::get_focus_tier);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "focus_tier", PROPERTY_HINT_RANGE, "0,3,1"), "set_focus_tier", "get_focus_tier");

    ClassDB::bind_method(D_METHOD("set_squint_mode", "enabled"), &PaletteClampPreviewStrip::set_squint_mode);
    ClassDB::bind_method(D_METHOD("is_squint_mode"), &PaletteClampPreviewStrip::is_squint_mode);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "squint_mode"), "set_squint_mode", "is_squint_mode");

    ClassDB::bind_method(D_METHOD("_on_palette_changed"), &PaletteClampPreviewStrip::_on_palette_changed);
}

void PaletteClampPreviewStrip::_on_palette_changed() {
    queue_redraw();
}

void PaletteClampPreviewStrip::set_palette(const godot::Ref<PaletteBudgetResource> &p_palette) {
    if (palette_ == p_palette) return;
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (palette_->is_connected("changed", cb)) {
            palette_->disconnect("changed", cb);
        }
    }
    palette_ = p_palette;
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (!palette_->is_connected("changed", cb)) {
            palette_->connect("changed", cb);
        }
    }
    queue_redraw();
}

void PaletteClampPreviewStrip::set_focus_tier(int p_tier) {
    const int clamped = std::clamp(p_tier, 0, 3);
    if (focus_tier_ != clamped) {
        focus_tier_ = clamped;
        queue_redraw();
    }
}

void PaletteClampPreviewStrip::set_squint_mode(bool p_enabled) {
    if (squint_mode_ != p_enabled) {
        squint_mode_ = p_enabled;
        queue_redraw();
    }
}

void PaletteClampPreviewStrip::_draw() {
    const godot::Vector2 sz = get_size();
    const float label_w = 28.0f;
    const float usable_w = std::max(1.0f, sz.x - label_w);
    const float half_h = sz.y * 0.5f;

    draw_rect(godot::Rect2(godot::Vector2(), sz), godot::Color(0.11f, 0.12f, 0.14f, 1.0f), true);

    if (auto font = get_theme_default_font(); font.is_valid()) {
        draw_string(font, godot::Vector2(4.0f, half_h * 0.5f + 4.0f), "In", godot::HORIZONTAL_ALIGNMENT_LEFT, -1, 11, godot::Color(0.75f, 0.77f, 0.80f));
        draw_string(font, godot::Vector2(4.0f, half_h + half_h * 0.5f + 4.0f), "Out", godot::HORIZONTAL_ALIGNMENT_LEFT, -1, 11, godot::Color(0.75f, 0.77f, 0.80f));
    }

    // Build 12 vivid hue samples + palette's own swatches
    std::vector<godot::Color> samples;
    samples.reserve(24);
    for (int i = 0; i < 12; ++i) {
        samples.push_back(godot::Color::from_hsv(static_cast<float>(i) / 12.0f, 0.90f, 0.92f, 1.0f));
    }
    if (palette_.is_valid()) {
        const godot::PackedColorArray sc = palette_->get_swatch_colors();
        for (int64_t i = 0; i < sc.size(); ++i) {
            samples.push_back(sc[i]);
        }
    }

    const float col_w = usable_w / static_cast<float>(std::max<size_t>(1, samples.size()));
    for (size_t i = 0; i < samples.size(); ++i) {
        const godot::Color in_c = samples[i];
        const godot::Color out_c = palette_.is_valid()
            ? palette_->clamp_color(in_c, focus_tier_, false)
            : in_c;
        const float x = label_w + static_cast<float>(i) * col_w;
        draw_rect(godot::Rect2(godot::Vector2(x, 0.0f), godot::Vector2(col_w + 0.5f, half_h - 1.0f)), apply_squint_luma(in_c, squint_mode_), true);
        draw_rect(godot::Rect2(godot::Vector2(x, half_h + 1.0f), godot::Vector2(col_w + 0.5f, half_h - 1.0f)), apply_squint_luma(out_c, squint_mode_), true);
    }

    draw_rect(godot::Rect2(godot::Vector2(label_w, half_h - 0.5f), godot::Vector2(usable_w, 1.0f)), godot::Color(0.05f, 0.05f, 0.06f, 1.0f), true);
    draw_rect(godot::Rect2(godot::Vector2(label_w, 0.0f), godot::Vector2(usable_w, sz.y)), godot::Color(0.32f, 0.34f, 0.38f, 0.85f), false, 1.0f);
}

} // namespace ideam::godot_ext

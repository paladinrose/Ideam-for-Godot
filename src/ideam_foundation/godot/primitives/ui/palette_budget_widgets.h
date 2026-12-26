#pragma once

/**
 * @file palette_budget_widgets.h
 * @brief Custom-drawn visual widgets supporting `PaletteBudgetEditorControl`:
 *        - `PaletteProportionBar`: stacked proportional bar with draggable dividers.
 *        - `DualRangeGradientSlider`: dual-thumb min/max range slider over HSV gradient strips.
 *        - `PaletteClampPreviewStrip`: live Input -> Clamped Output strip with Rec.709 Squint Test.
 *
 * @note Layer: `ideam_foundation/godot/primitives/ui/`.
 * @note Thread-safety: `godot::Control` drawing and input; main thread only.
 */

#include "export.h"
#include "godot/primitives/palette_budget_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Horizontal stacked proportion bar with draggable dividers for editing palette swatch shares.
 */
class IDEAM_FOUNDATION_API PaletteProportionBar : public godot::Control {
    GDCLASS(PaletteProportionBar, godot::Control)

private:
    godot::Ref<PaletteBudgetResource> palette_;
    int selected_index_ = -1;
    int hovered_divider_ = -1;
    int dragging_divider_ = -1;
    bool squint_mode_ = false;
    std::vector<float> drag_start_pcts_;

    [[nodiscard]] int _hit_test_divider(float p_x) const;
    [[nodiscard]] int _hit_test_segment(float p_x) const;
    void _on_palette_changed();

protected:
    static void _bind_methods();

public:
    PaletteProportionBar();
    ~PaletteProportionBar() override;

    void _draw() override;
    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    void set_palette(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette() const { return palette_; }

    void set_selected_index(int p_index);
    [[nodiscard]] int get_selected_index() const noexcept { return selected_index_; }

    void set_squint_mode(bool p_enabled);
    [[nodiscard]] bool is_squint_mode() const noexcept { return squint_mode_; }
};

/**
 * @brief Dual-thumb min/max range slider drawn over a live Saturation, Value, or Hue gradient strip.
 */
class IDEAM_FOUNDATION_API DualRangeGradientSlider : public godot::Control {
    GDCLASS(DualRangeGradientSlider, godot::Control)

public:
    enum GradientMode : int32_t {
        GRADIENT_SATURATION = 0,
        GRADIENT_VALUE      = 1,
        GRADIENT_HUE        = 2
    };

private:
    enum DragTarget : int32_t {
        DRAG_NONE   = 0,
        DRAG_MIN    = 1,
        DRAG_MAX    = 2,
        DRAG_WINDOW = 3
    };

    int gradient_mode_ = GRADIENT_SATURATION;
    float min_value_ = 0.0f;
    float max_value_ = 1.0f;
    float reference_hue_ = 0.05f;
    float reference_sat_ = 0.75f;
    float reference_val_ = 0.85f;
    bool squint_mode_ = false;
    bool disabled_ = false;

    int drag_target_ = DRAG_NONE;
    int hovered_target_ = DRAG_NONE;
    float drag_anchor_x_ = 0.0f;
    float drag_start_min_ = 0.0f;
    float drag_start_max_ = 1.0f;

    [[nodiscard]] float _x_to_t(float p_x) const noexcept;
    [[nodiscard]] float _t_to_x(float p_t) const noexcept;
    [[nodiscard]] int _hit_test(float p_x) const noexcept;
    [[nodiscard]] godot::Color _sample_gradient(float p_t) const noexcept;

protected:
    static void _bind_methods();

public:
    DualRangeGradientSlider();
    ~DualRangeGradientSlider() override = default;

    void _draw() override;
    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    void set_gradient_mode(int p_mode);
    [[nodiscard]] int get_gradient_mode() const noexcept { return gradient_mode_; }

    void set_min_value(float p_val);
    [[nodiscard]] float get_min_value() const noexcept { return min_value_; }

    void set_max_value(float p_val);
    [[nodiscard]] float get_max_value() const noexcept { return max_value_; }

    void set_range_values(float p_min_val, float p_max_val, bool p_emit_signal = false);

    void set_reference_hue(float p_hue);
    [[nodiscard]] float get_reference_hue() const noexcept { return reference_hue_; }

    void set_reference_sat(float p_sat);
    [[nodiscard]] float get_reference_sat() const noexcept { return reference_sat_; }

    void set_reference_val(float p_val);
    [[nodiscard]] float get_reference_val() const noexcept { return reference_val_; }

    void set_squint_mode(bool p_enabled);
    [[nodiscard]] bool is_squint_mode() const noexcept { return squint_mode_; }

    void set_disabled(bool p_disabled);
    [[nodiscard]] bool is_disabled() const noexcept { return disabled_; }
};

/**
 * @brief Live before/after color strip comparing raw inputs against `PaletteBudgetResource::clamp_color()`.
 */
class IDEAM_FOUNDATION_API PaletteClampPreviewStrip : public godot::Control {
    GDCLASS(PaletteClampPreviewStrip, godot::Control)

private:
    godot::Ref<PaletteBudgetResource> palette_;
    int focus_tier_ = 0;
    bool squint_mode_ = false;

    void _on_palette_changed();

protected:
    static void _bind_methods();

public:
    PaletteClampPreviewStrip();
    ~PaletteClampPreviewStrip() override;

    void _draw() override;

    void set_palette(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette() const { return palette_; }

    void set_focus_tier(int p_tier);
    [[nodiscard]] int get_focus_tier() const noexcept { return focus_tier_; }

    void set_squint_mode(bool p_enabled);
    [[nodiscard]] bool is_squint_mode() const noexcept { return squint_mode_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::DualRangeGradientSlider::GradientMode);

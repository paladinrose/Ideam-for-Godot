#pragma once

/**
 * @file circular_gauge.h
 * @brief Configurable radial progress, ring-buffer, and multi-layer gauge control.
 *
 * Renders concentric radial bands or pie arcs with optional [Curve]-modulated thickness,
 * slot subdivision ticks, hazard overflow striping, and accessible read/write markers.
 *
 * @note Thread-safety: Scene-tree Control; must be mutated and drawn on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Radial gauge and ring-buffer telemetry visualizer extending `godot::Control`.
 */
class IDEAM_FOUNDATION_API CircularGauge : public godot::Control {
    GDCLASS(CircularGauge, godot::Control)

public:
    /**
     * @brief Angular sweep direction for gauge arc interpolation.
     */
    enum GaugeDirection {
        DIRECTION_CLOCKWISE = 0,         ///< Sweeps clockwise from `start_angle` toward `end_angle`.
        DIRECTION_COUNTER_CLOCKWISE = 1  ///< Sweeps counter-clockwise along the negated angular step.
    };

private:
    GaugeDirection direction = DIRECTION_CLOCKWISE;
    int marker_count = 2;

    // Angle and Value mapping
    float start_angle = 0.0f;  // In degrees
    float end_angle = 360.0f;  // In degrees
    float min_value = 0.0f;
    float max_value = 100.0f;

    // Marker values
    float value_1 = 0.0f; // Tail / Read Index
    float value_2 = 0.0f; // Head / Write Index

    // Drawing properties
    bool draw_as_band = true;
    godot::Ref<godot::Curve> width_curve;

    // Ring Buffer Specifics
    bool is_wrapped = false;
    bool is_full = false;
    bool is_overflowing = false;

    // Slot Subdivision & Concentric Tuple Layers
    int slot_count = 0;
    bool draw_slot_ticks = true;
    bool draw_head_tail_markers = true;
    godot::PackedColorArray layer_colors;

    // Custom Color Overrides (theme fallbacks applied when alpha == 0)
    godot::Color custom_bg_color = godot::Color(0, 0, 0, 0);
    godot::Color custom_fill_color = godot::Color(0, 0, 0, 0);
    godot::Color custom_overflow_color = godot::Color(0, 0, 0, 0);

    // Drawing helpers
    void _draw_gauge_segment(
            float p_start_rad,
            float p_end_rad,
            float p_outer_radius,
            float p_inner_radius,
            const godot::Color &p_color);
    void _draw_hazard_stripes(
            float p_start_rad,
            float p_end_rad,
            float p_outer_radius,
            float p_inner_radius);
    void _draw_markers(
            const godot::Vector2 &p_center,
            float p_outer_radius,
            float p_inner_radius,
            const godot::Color &p_head_col,
            const godot::Color &p_tail_col);
    [[nodiscard]] float _value_to_angle(float p_value) const;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    CircularGauge();
    ~CircularGauge() override = default;

    /** @brief Sets the angular sweep direction (`GaugeDirection`). */
    void set_direction(int p_direction);
    /** @brief Returns the active angular sweep direction (`GaugeDirection`). */
    [[nodiscard]] int get_direction() const;

    /** @brief Sets the number of active value markers (`1` or `2`). */
    void set_marker_count(int p_count);
    /** @brief Returns the active marker count (`1` or `2`). */
    [[nodiscard]] int get_marker_count() const;

    /** @brief Sets the start angle in degrees. */
    void set_start_angle(float p_angle);
    /** @brief Returns the start angle in degrees. */
    [[nodiscard]] float get_start_angle() const;

    /** @brief Sets the end angle in degrees. */
    void set_end_angle(float p_angle);
    /** @brief Returns the end angle in degrees. */
    [[nodiscard]] float get_end_angle() const;

    /** @brief Sets the minimum scalar value mapped to `start_angle`. */
    void set_min_value(float p_val);
    /** @brief Returns the minimum scalar value. */
    [[nodiscard]] float get_min_value() const;

    /** @brief Sets the maximum scalar value mapped to `end_angle`. */
    void set_max_value(float p_val);
    /** @brief Returns the maximum scalar value. */
    [[nodiscard]] float get_max_value() const;

    /** @brief Sets the primary/tail marker value, clamped to `[min_value, max_value]`. */
    void set_value_1(float p_val);
    /** @brief Returns the primary/tail marker value. */
    [[nodiscard]] float get_value_1() const;

    /** @brief Sets the secondary/head marker value, clamped to `[min_value, max_value]`. */
    void set_value_2(float p_val);
    /** @brief Returns the secondary/head marker value. */
    [[nodiscard]] float get_value_2() const;

    /** @brief Toggles between hollow annular band mode (`true`) and filled pie sector mode (`false`). */
    void set_draw_as_band(bool p_band);
    /** @brief Returns `true` when rendering as an annular band. */
    [[nodiscard]] bool get_draw_as_band() const;

    /** @brief Assigns an optional `Curve` modulating band thickness along the gauge arc. */
    void set_width_curve(const godot::Ref<godot::Curve> &p_curve);
    /** @brief Returns the active width modulation `Curve`. */
    [[nodiscard]] godot::Ref<godot::Curve> get_width_curve() const;

    /** @brief Marks a two-marker ring gauge as wrapped past the seam (`[value_1, end]` + `[start, value_2]`). */
    void set_is_wrapped(bool p_wrapped);
    /** @brief Returns `true` when wrapped ring fill mode is active. */
    [[nodiscard]] bool get_is_wrapped() const;

    /** @brief Forces full-span active fill across all concentric layers. */
    void set_is_full(bool p_full);
    /** @brief Returns `true` when full-span fill is enabled. */
    [[nodiscard]] bool get_is_full() const;

    /** @brief Toggles hazard overflow striping across the gauge band. */
    void set_is_overflowing(bool p_overflowing);
    /** @brief Returns `true` when hazard overflow striping is active. */
    [[nodiscard]] bool get_is_overflowing() const;

    /** @brief Sets the number of discrete slot divisions for tick rendering. */
    void set_slot_count(int p_slots);
    /** @brief Returns the configured slot tick count. */
    [[nodiscard]] int get_slot_count() const;

    /** @brief Toggles rendering of slot subdivision ticks when `slot_count > 0`. */
    void set_draw_slot_ticks(bool p_draw);
    /** @brief Returns `true` when slot ticks are rendered. */
    [[nodiscard]] bool get_draw_slot_ticks() const;

    /** @brief Toggles accessible head (triangle) and tail (diamond) markers when `marker_count >= 2`. */
    void set_draw_head_tail_markers(bool p_draw);
    /** @brief Returns `true` when head/tail markers are rendered. */
    [[nodiscard]] bool get_draw_head_tail_markers() const;

    /** @brief Sets per-layer colors for concentric multi-column ring visualization. */
    void set_layer_colors(const godot::PackedColorArray &p_colors);
    /** @brief Returns the concentric layer color array. */
    [[nodiscard]] godot::PackedColorArray get_layer_colors() const;

    /** @brief Sets a custom background color override (alpha `0` falls back to theme). */
    void set_custom_bg_color(const godot::Color &p_col);
    /** @brief Returns the custom background color override. */
    [[nodiscard]] godot::Color get_custom_bg_color() const;

    /** @brief Sets a custom active fill color override (alpha `0` falls back to theme). */
    void set_custom_fill_color(const godot::Color &p_col);
    /** @brief Returns the custom active fill color override. */
    [[nodiscard]] godot::Color get_custom_fill_color() const;

    /** @brief Sets a custom overflow hazard color override (alpha `0` falls back to theme). */
    void set_custom_overflow_color(const godot::Color &p_col);
    /** @brief Returns the custom overflow color override. */
    [[nodiscard]] godot::Color get_custom_overflow_color() const;

    /** @brief Returns the minimum control size `(180, 180)`. */
    godot::Vector2 _get_minimum_size() const override;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::CircularGauge::GaugeDirection);

#pragma once

/**
 * @file tutorial_spotlight_overlay.h
 * @brief Guided UI Layer visual spotlight dimmer and anchored callout bubble.
 *
 * - `TutorialCalloutBubble`: Anchored instruction and value-entry coaching card.
 * - `TutorialSpotlightOverlay`: 4-quad dimmer mask tracking a target `Control` safely via
 *   `godot::ObjectID` (or an explicit global `Rect2`) with cutout click pass-through.
 *
 * @note Thread-safety: Scene-tree `Control`s; build child widgets lazily in `_ready()` and
 *       mutate only on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Floating instruction and value-coaching card anchored beside a spotlight cutout.
 */
class IDEAM_FOUNDATION_API TutorialCalloutBubble : public godot::PanelContainer {
    GDCLASS(TutorialCalloutBubble, godot::PanelContainer)

private:
    godot::VBoxContainer *vbox_     = nullptr;
    godot::Label *title_label_      = nullptr;
    godot::RichTextLabel *body_rtl_ = nullptr;
    godot::Label *coach_hint_label_ = nullptr;
    godot::Button *dismiss_btn_     = nullptr;

    godot::String pending_title_;
    godot::String pending_body_;
    godot::String pending_coach_hint_;

    void _ensure_ui();
    void _apply_content();

protected:
    static void _bind_methods();

public:
    TutorialCalloutBubble();
    ~TutorialCalloutBubble() override = default;

    void _ready() override;

    /**
     * @brief Updates the callout title, BBCode instruction body, and optional value-coach hint.
     * @param p_title Callout heading text.
     * @param p_body BBCode-formatted body text.
     * @param p_coach_hint Optional coaching hint (hidden when empty).
     */
    void set_callout_content(
            const godot::String &p_title,
            const godot::String &p_body,
            const godot::String &p_coach_hint = "");

    /** @brief Internal handler for the dismiss button. */
    void _on_dismiss_pressed();
};

/**
 * @brief Full-screen dimmer overlay carving an interactive cutout over a target UI control or rect.
 */
class IDEAM_FOUNDATION_API TutorialSpotlightOverlay : public godot::Control {
    GDCLASS(TutorialSpotlightOverlay, godot::Control)

private:
    godot::ObjectID tracked_control_id_;
    godot::Rect2 cutout_rect_;
    float cutout_padding_     = 6.0f;
    godot::Color dimmer_color_ = godot::Color(0.02f, 0.03f, 0.06f, 0.62f);
    godot::Color border_color_ = godot::Color(0.28f, 0.68f, 1.0f, 0.95f);
    TutorialCalloutBubble *callout_bubble_ = nullptr;

    void _ensure_ui();
    void _sync_cutout_and_callout();

protected:
    static void _bind_methods();

public:
    TutorialSpotlightOverlay();
    ~TutorialSpotlightOverlay() override = default;

    void _ready() override;
    void _process(double p_delta) override;
    void _draw() override;
    bool _has_point(const godot::Vector2 &p_point) const override;

    /**
     * @brief Highlights `p_target` in the active scene tree and displays an anchored callout.
     * @param p_target Control to track and expose through the dimmer cutout.
     * @param p_title Callout heading text.
     * @param p_message BBCode-formatted instruction message.
     * @param p_coach_hint Optional value-coaching hint.
     */
    void spotlight_control(
            godot::Control *p_target,
            const godot::String &p_title,
            const godot::String &p_message,
            const godot::String &p_coach_hint = "");

    /**
     * @brief Highlights an explicit global `Rect2` (e.g., projected 3D gizmo bounds) with a callout.
     * @param p_global_rect Cutout rectangle in global viewport coordinates.
     * @param p_title Callout heading text.
     * @param p_message BBCode-formatted instruction message.
     * @param p_coach_hint Optional value-coaching hint.
     */
    void spotlight_rect(
            const godot::Rect2 &p_global_rect,
            const godot::String &p_title,
            const godot::String &p_message,
            const godot::String &p_coach_hint = "");

    /** @brief Hides the spotlight overlay, stops tracking, and emits `spotlight_cleared`. */
    void clear_spotlight();

    /** @brief Sets the dimmer mask color outside the cutout. */
    void set_dimmer_color(const godot::Color &p_color) {
        dimmer_color_ = p_color;
        queue_redraw();
    }
    /** @brief Returns the dimmer mask color. */
    [[nodiscard]] godot::Color get_dimmer_color() const { return dimmer_color_; }

    /** @brief Sets the highlight border color drawn around the cutout. */
    void set_border_color(const godot::Color &p_color) {
        border_color_ = p_color;
        queue_redraw();
    }
    /** @brief Returns the cutout border color. */
    [[nodiscard]] godot::Color get_border_color() const { return border_color_; }

    /** @brief Internal handler invoked when the callout bubble is dismissed. */
    void _on_callout_dismissed();
};

} // namespace ideam::godot_ext

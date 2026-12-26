#pragma once

/**
 * @file palette_budget_editor_control.h
 * @brief Visual swatch, proportion bar, and per-tier HSV clamp editor (`DomainToolInterface`)
 *        for `PaletteBudgetResource`.
 *
 * Modeled after Coolors / Photoshop Swatches / Adobe Color with a built-in Rec.709 Squint Test
 * toggle and live Input -> Clamped Output preview strip.
 */

#include "export.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/primitives/ui/palette_budget_widgets.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/menu_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <array>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 `DomainToolInterface` visual editor for `PaletteBudgetResource`.
 */
class IDEAM_FOUNDATION_API PaletteBudgetEditorControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(PaletteBudgetEditorControl, godot::VBoxContainer)

private:
    godot::Ref<PaletteBudgetResource> palette_;
    godot::Ref<ToolContext> tool_context_;
    int selected_swatch_index_ = -1;
    int active_focus_tier_ = 0;
    bool squint_mode_ = false;
    bool ui_built_ = false;
    bool syncing_ui_ = false;
    bool rebuild_queued_ = false;

    // Header
    godot::Label *title_label_ = nullptr;
    godot::Button *squint_btn_ = nullptr;
    godot::MenuButton *preset_btn_ = nullptr;

    // Proportion Bar & Swatches
    PaletteProportionBar *proportion_bar_ = nullptr;
    godot::Label *swatches_header_label_ = nullptr;
    godot::VBoxContainer *swatch_list_box_ = nullptr;

    // Selected swatch jitter controls
    godot::HBoxContainer *jitter_row_ = nullptr;
    godot::SpinBox *hue_jitter_spin_ = nullptr;
    godot::SpinBox *val_jitter_spin_ = nullptr;

    // Per-tier HSV / Value / Contrast Clamps
    std::array<godot::Button *, 4> tier_btns_{};
    godot::CheckBox *bypass_cb_ = nullptr;
    godot::Label *sat_readout_ = nullptr;
    DualRangeGradientSlider *sat_slider_ = nullptr;
    godot::Label *val_readout_ = nullptr;
    DualRangeGradientSlider *val_slider_ = nullptr;
    godot::SpinBox *contrast_spin_ = nullptr;
    godot::SpinBox *hue_shift_spin_ = nullptr;
    PaletteClampPreviewStrip *preview_strip_ = nullptr;

    void _ensure_ui();
    void _connect_palette_signals();
    void _disconnect_palette_signals();
    void _queue_rebuild_swatches();
    void _rebuild_swatch_cards();
    void _sync_jitter_row();
    void _sync_tier_clamp_ui();
    void _apply_tier_clamp_from_ui();
    void _update_swatch_from_row(int p_index);

    void _on_palette_changed();
    void _on_preset_id_pressed(int p_id);
    void _on_squint_toggled(bool p_enabled);
    void _on_bar_swatch_clicked(int p_index);
    void _on_bar_weights_changed();
    void _on_add_swatch_pressed();
    void _on_row_color_changed(const godot::Color &p_color, int p_index);
    void _on_row_role_submitted(const godot::String &p_text, int p_index);
    void _on_row_weight_changed(double p_val, int p_index);
    void _on_row_tier_selected(int p_item, int p_index);
    void _on_row_accent_toggled(bool p_pressed, int p_index);
    void _on_row_select_pressed(int p_index);
    void _on_row_remove_pressed(int p_index);
    void _on_jitter_changed(double p_val);
    void _on_tier_btn_pressed(int p_tier);
    void _on_bypass_toggled(bool p_pressed);
    void _on_sat_range_changed(float p_min, float p_max);
    void _on_val_range_changed(float p_min, float p_max);
    void _on_clamp_spin_changed(double p_val);

protected:
    static void _bind_methods();

public:
    PaletteBudgetEditorControl();
    ~PaletteBudgetEditorControl() override;

    void _ready() override;
    void _exit_tree() override;

    void bind_domain_asset(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override { return godot::StringName("PaletteBudgetEditor"); }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_palette(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette() const { return palette_; }

    void set_active_focus_tier(int p_tier);
    [[nodiscard]] int get_active_focus_tier() const noexcept { return active_focus_tier_; }

    void set_squint_mode(bool p_enabled);
    [[nodiscard]] bool is_squint_mode() const noexcept { return squint_mode_; }

    void refresh_view();
};

} // namespace ideam::godot_ext

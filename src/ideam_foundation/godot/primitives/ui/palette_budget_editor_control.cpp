#include "godot/primitives/ui/palette_budget_editor_control.h"

#include <godot_cpp/classes/color_picker_button.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

PaletteBudgetEditorControl::PaletteBudgetEditorControl() {
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_v_size_flags(Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(this, "primitives.palette_budget_editor");
    domain_tool::attach_help_topic(this, godot::StringName("PaletteBudgetEditor"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
}

PaletteBudgetEditorControl::~PaletteBudgetEditorControl() {
    _disconnect_palette_signals();
}

void PaletteBudgetEditorControl::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("palette_modified", PropertyInfo(Variant::OBJECT, "palette")));

    ClassDB::bind_method(D_METHOD("set_palette", "palette"), &PaletteBudgetEditorControl::set_palette);
    ClassDB::bind_method(D_METHOD("get_palette"), &PaletteBudgetEditorControl::get_palette);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"), "set_palette", "get_palette");

    ClassDB::bind_method(D_METHOD("set_active_focus_tier", "tier"), &PaletteBudgetEditorControl::set_active_focus_tier);
    ClassDB::bind_method(D_METHOD("get_active_focus_tier"), &PaletteBudgetEditorControl::get_active_focus_tier);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_focus_tier", PROPERTY_HINT_RANGE, "0,3,1"), "set_active_focus_tier", "get_active_focus_tier");

    ClassDB::bind_method(D_METHOD("set_squint_mode", "enabled"), &PaletteBudgetEditorControl::set_squint_mode);
    ClassDB::bind_method(D_METHOD("is_squint_mode"), &PaletteBudgetEditorControl::is_squint_mode);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "squint_mode"), "set_squint_mode", "is_squint_mode");

    ClassDB::bind_method(D_METHOD("refresh_view"), &PaletteBudgetEditorControl::refresh_view);
    ClassDB::bind_method(D_METHOD("_rebuild_swatch_cards"), &PaletteBudgetEditorControl::_rebuild_swatch_cards);
    ClassDB::bind_method(D_METHOD("_on_palette_changed"), &PaletteBudgetEditorControl::_on_palette_changed);
    ClassDB::bind_method(D_METHOD("_on_preset_id_pressed", "id"), &PaletteBudgetEditorControl::_on_preset_id_pressed);
    ClassDB::bind_method(D_METHOD("_on_squint_toggled", "enabled"), &PaletteBudgetEditorControl::_on_squint_toggled);
    ClassDB::bind_method(D_METHOD("_on_bar_swatch_clicked", "index"), &PaletteBudgetEditorControl::_on_bar_swatch_clicked);
    ClassDB::bind_method(D_METHOD("_on_bar_weights_changed"), &PaletteBudgetEditorControl::_on_bar_weights_changed);
    ClassDB::bind_method(D_METHOD("_on_add_swatch_pressed"), &PaletteBudgetEditorControl::_on_add_swatch_pressed);
    ClassDB::bind_method(D_METHOD("_on_row_color_changed", "color", "index"), &PaletteBudgetEditorControl::_on_row_color_changed);
    ClassDB::bind_method(D_METHOD("_on_row_role_submitted", "text", "index"), &PaletteBudgetEditorControl::_on_row_role_submitted);
    ClassDB::bind_method(D_METHOD("_on_row_weight_changed", "val", "index"), &PaletteBudgetEditorControl::_on_row_weight_changed);
    ClassDB::bind_method(D_METHOD("_on_row_tier_selected", "item", "index"), &PaletteBudgetEditorControl::_on_row_tier_selected);
    ClassDB::bind_method(D_METHOD("_on_row_accent_toggled", "pressed", "index"), &PaletteBudgetEditorControl::_on_row_accent_toggled);
    ClassDB::bind_method(D_METHOD("_on_row_select_pressed", "index"), &PaletteBudgetEditorControl::_on_row_select_pressed);
    ClassDB::bind_method(D_METHOD("_on_row_remove_pressed", "index"), &PaletteBudgetEditorControl::_on_row_remove_pressed);
    ClassDB::bind_method(D_METHOD("_on_jitter_changed", "val"), &PaletteBudgetEditorControl::_on_jitter_changed);
    ClassDB::bind_method(D_METHOD("_on_tier_btn_pressed", "tier"), &PaletteBudgetEditorControl::_on_tier_btn_pressed);
    ClassDB::bind_method(D_METHOD("_on_bypass_toggled", "pressed"), &PaletteBudgetEditorControl::_on_bypass_toggled);
    ClassDB::bind_method(D_METHOD("_on_sat_range_changed", "min_val", "max_val"), &PaletteBudgetEditorControl::_on_sat_range_changed);
    ClassDB::bind_method(D_METHOD("_on_val_range_changed", "min_val", "max_val"), &PaletteBudgetEditorControl::_on_val_range_changed);
    ClassDB::bind_method(D_METHOD("_on_clamp_spin_changed", "val"), &PaletteBudgetEditorControl::_on_clamp_spin_changed);
}

void PaletteBudgetEditorControl::_ready() {
    _ensure_ui();
    refresh_view();
}

void PaletteBudgetEditorControl::_exit_tree() {
    _disconnect_palette_signals();
}

godot::PackedStringArray PaletteBudgetEditorControl::get_domain_semantic_tags() const {
    return godot::PackedStringArray({"tier1", "palette", "color", "budget", "squint"});
}

void PaletteBudgetEditorControl::bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
    set_palette(godot::Ref<PaletteBudgetResource>(p_asset));
}

void PaletteBudgetEditorControl::_connect_palette_signals() {
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (!palette_->is_connected("changed", cb)) {
            palette_->connect("changed", cb);
        }
    }
}

void PaletteBudgetEditorControl::_disconnect_palette_signals() {
    if (palette_.is_valid()) {
        const godot::Callable cb(this, "_on_palette_changed");
        if (palette_->is_connected("changed", cb)) {
            palette_->disconnect("changed", cb);
        }
    }
}

void PaletteBudgetEditorControl::_ensure_ui() {
    if (ui_built_) {
        return;
    }
    ui_built_ = true;

    // 1. Header Bar
    auto *hdr = memnew(godot::HBoxContainer);
    add_child(hdr);

    title_label_ = memnew(godot::Label);
    title_label_->set_text("Palette Budget");
    title_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    hdr->add_child(title_label_);

    preset_btn_ = memnew(godot::MenuButton);
    preset_btn_->set_text("Presets");
    auto *pp = preset_btn_->get_popup();
    pp->add_item("70/20/10 Studio", 0);
    pp->add_item("Alchemist Workshop", 1);
    pp->add_item("Pastel Storybook", 2);
    pp->add_item("High-Contrast Noir", 3);
    pp->connect("id_pressed", godot::Callable(this, "_on_preset_id_pressed"));
    hdr->add_child(preset_btn_);

    squint_btn_ = memnew(godot::Button);
    squint_btn_->set_text("Squint (Luma)");
    squint_btn_->set_toggle_mode(true);
    squint_btn_->set_tooltip_text("Toggle Rec.709 grayscale luminance view to verify value separation.");
    squint_btn_->connect("toggled", godot::Callable(this, "_on_squint_toggled"));
    hdr->add_child(squint_btn_);

    // 2. Interactive Proportion Bar
    proportion_bar_ = memnew(PaletteProportionBar);
    proportion_bar_->connect("swatch_clicked", godot::Callable(this, "_on_bar_swatch_clicked"));
    proportion_bar_->connect("weights_changed", godot::Callable(this, "_on_bar_weights_changed"));
    add_child(proportion_bar_);

    // 3. Swatches Section
    auto *sw_hdr = memnew(godot::HBoxContainer);
    add_child(sw_hdr);

    swatches_header_label_ = memnew(godot::Label);
    swatches_header_label_->set_text("Swatches (0)");
    swatches_header_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    sw_hdr->add_child(swatches_header_label_);

    auto *add_sw_btn = memnew(godot::Button);
    add_sw_btn->set_text("+ Add Swatch");
    add_sw_btn->connect("pressed", godot::Callable(this, "_on_add_swatch_pressed"));
    sw_hdr->add_child(add_sw_btn);

    swatch_list_box_ = memnew(godot::VBoxContainer);
    swatch_list_box_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(swatch_list_box_);

    jitter_row_ = memnew(godot::HBoxContainer);
    jitter_row_->set_visible(false);
    add_child(jitter_row_);
    auto *hj_lbl = memnew(godot::Label); hj_lbl->set_text("Hue Jitter"); jitter_row_->add_child(hj_lbl);
    hue_jitter_spin_ = memnew(godot::SpinBox);
    hue_jitter_spin_->set_min(0.0); hue_jitter_spin_->set_max(0.25); hue_jitter_spin_->set_step(0.005);
    hue_jitter_spin_->connect("value_changed", godot::Callable(this, "_on_jitter_changed"));
    jitter_row_->add_child(hue_jitter_spin_);
    auto *vj_lbl = memnew(godot::Label); vj_lbl->set_text("Val Jitter"); jitter_row_->add_child(vj_lbl);
    val_jitter_spin_ = memnew(godot::SpinBox);
    val_jitter_spin_->set_min(0.0); val_jitter_spin_->set_max(0.35); val_jitter_spin_->set_step(0.01);
    val_jitter_spin_->connect("value_changed", godot::Callable(this, "_on_jitter_changed"));
    jitter_row_->add_child(val_jitter_spin_);

    add_child(memnew(godot::HSeparator));

    // 4. Per-Tier HSV / Value / Contrast Clamp Envelopes
    auto *tier_bar = memnew(godot::HBoxContainer);
    add_child(tier_bar);
    auto *t_lbl = memnew(godot::Label);
    t_lbl->set_text("Tier Clamps:");
    tier_bar->add_child(t_lbl);

    static constexpr const char *kTierNames[4] = { "BG", "Sec", "Focal", "Hero" };
    for (int t = 0; t < 4; ++t) {
        auto *b = memnew(godot::Button);
        b->set_text(kTierNames[t]);
        b->set_toggle_mode(true);
        b->set_pressed_no_signal(t == active_focus_tier_);
        b->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        b->connect("pressed", godot::Callable(this, "_on_tier_btn_pressed").bind(t));
        tier_bar->add_child(b);
        tier_btns_[static_cast<size_t>(t)] = b;
    }

    bypass_cb_ = memnew(godot::CheckBox);
    bypass_cb_->set_text("Bypass Clamp (allow vivid hero colors)");
    bypass_cb_->connect("toggled", godot::Callable(this, "_on_bypass_toggled"));
    add_child(bypass_cb_);

    auto *sat_hdr = memnew(godot::HBoxContainer);
    add_child(sat_hdr);
    auto *sat_lbl = memnew(godot::Label); sat_lbl->set_text("Saturation"); sat_lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    sat_hdr->add_child(sat_lbl);
    sat_readout_ = memnew(godot::Label); sat_readout_->set_text("0.00 .. 0.45");
    sat_hdr->add_child(sat_readout_);

    sat_slider_ = memnew(DualRangeGradientSlider);
    sat_slider_->set_gradient_mode(DualRangeGradientSlider::GRADIENT_SATURATION);
    sat_slider_->connect("range_changed", godot::Callable(this, "_on_sat_range_changed"));
    add_child(sat_slider_);

    auto *val_hdr = memnew(godot::HBoxContainer);
    add_child(val_hdr);
    auto *val_lbl = memnew(godot::Label); val_lbl->set_text("Value (Luma)"); val_lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    val_hdr->add_child(val_lbl);
    val_readout_ = memnew(godot::Label); val_readout_->set_text("0.20 .. 0.72");
    val_hdr->add_child(val_readout_);

    val_slider_ = memnew(DualRangeGradientSlider);
    val_slider_->set_gradient_mode(DualRangeGradientSlider::GRADIENT_VALUE);
    val_slider_->connect("range_changed", godot::Callable(this, "_on_val_range_changed"));
    add_child(val_slider_);

    auto *misc_row = memnew(godot::HBoxContainer);
    add_child(misc_row);
    auto *c_lbl = memnew(godot::Label); c_lbl->set_text("Contrast"); misc_row->add_child(c_lbl);
    contrast_spin_ = memnew(godot::SpinBox);
    contrast_spin_->set_min(0.25); contrast_spin_->set_max(2.0); contrast_spin_->set_step(0.05); contrast_spin_->set_value(1.0);
    contrast_spin_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    contrast_spin_->connect("value_changed", godot::Callable(this, "_on_clamp_spin_changed"));
    misc_row->add_child(contrast_spin_);

    auto *hs_lbl = memnew(godot::Label); hs_lbl->set_text("Hue Limit"); misc_row->add_child(hs_lbl);
    hue_shift_spin_ = memnew(godot::SpinBox);
    hue_shift_spin_->set_min(0.0); hue_shift_spin_->set_max(0.5); hue_shift_spin_->set_step(0.01); hue_shift_spin_->set_value(0.08);
    hue_shift_spin_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    hue_shift_spin_->connect("value_changed", godot::Callable(this, "_on_clamp_spin_changed"));
    misc_row->add_child(hue_shift_spin_);

    // 5. Live Input -> Output Clamp Preview Strip
    preview_strip_ = memnew(PaletteClampPreviewStrip);
    add_child(preview_strip_);
}

void PaletteBudgetEditorControl::set_palette(const godot::Ref<PaletteBudgetResource> &p_palette) {
    if (palette_ == p_palette) {
        return;
    }
    _disconnect_palette_signals();
    palette_ = p_palette;
    _connect_palette_signals();
    selected_swatch_index_ = (palette_.is_valid() && palette_->get_swatch_count() > 0) ? 0 : -1;
    refresh_view();
}

void PaletteBudgetEditorControl::set_active_focus_tier(int p_tier) {
    const int clamped = std::clamp(p_tier, 0, 3);
    active_focus_tier_ = clamped;
    _ensure_ui();
    for (int t = 0; t < 4; ++t) {
        if (tier_btns_[static_cast<size_t>(t)]) {
            tier_btns_[static_cast<size_t>(t)]->set_pressed_no_signal(t == clamped);
        }
    }
    if (preview_strip_) {
        preview_strip_->set_focus_tier(clamped);
    }
    _sync_tier_clamp_ui();
}

void PaletteBudgetEditorControl::set_squint_mode(bool p_enabled) {
    squint_mode_ = p_enabled;
    _ensure_ui();
    if (squint_btn_) squint_btn_->set_pressed_no_signal(p_enabled);
    if (proportion_bar_) proportion_bar_->set_squint_mode(p_enabled);
    if (sat_slider_) sat_slider_->set_squint_mode(p_enabled);
    if (val_slider_) val_slider_->set_squint_mode(p_enabled);
    if (preview_strip_) preview_strip_->set_squint_mode(p_enabled);
}

void PaletteBudgetEditorControl::refresh_view() {
    _ensure_ui();
    if (title_label_) {
        title_label_->set_text(palette_.is_valid() ? ("Palette: " + palette_->get_palette_name()) : "Palette Budget");
    }
    if (proportion_bar_) {
        proportion_bar_->set_palette(palette_);
        proportion_bar_->set_selected_index(selected_swatch_index_);
        proportion_bar_->set_squint_mode(squint_mode_);
    }
    if (preview_strip_) {
        preview_strip_->set_palette(palette_);
        preview_strip_->set_focus_tier(active_focus_tier_);
        preview_strip_->set_squint_mode(squint_mode_);
    }
    _rebuild_swatch_cards();
    _sync_jitter_row();
    _sync_tier_clamp_ui();
}

void PaletteBudgetEditorControl::_queue_rebuild_swatches() {
    if (!rebuild_queued_) {
        rebuild_queued_ = true;
        call_deferred("_rebuild_swatch_cards");
    }
}

void PaletteBudgetEditorControl::_on_palette_changed() {
    if (syncing_ui_) {
        return;
    }
    if (title_label_ && palette_.is_valid()) {
        title_label_->set_text("Palette: " + palette_->get_palette_name());
    }
    if (proportion_bar_) proportion_bar_->queue_redraw();
    if (preview_strip_) preview_strip_->queue_redraw();
    _sync_tier_clamp_ui();
    _queue_rebuild_swatches();
}

void PaletteBudgetEditorControl::_rebuild_swatch_cards() {
    rebuild_queued_ = false;
    _ensure_ui();
    if (!swatch_list_box_) {
        return;
    }
    while (swatch_list_box_->get_child_count() > 0) {
        godot::Node *child = swatch_list_box_->get_child(0);
        swatch_list_box_->remove_child(child);
        child->queue_free();
    }

    if (palette_.is_null()) {
        swatches_header_label_->set_text("Swatches (0)");
        return;
    }

    const godot::Array swatches = palette_->get_swatches();
    const godot::PackedFloat32Array pcts = palette_->get_swatch_percentages();
    const int64_t n = swatches.size();
    swatches_header_label_->set_text(godot::vformat("Swatches (%d)", static_cast<int>(n)));
    if (selected_swatch_index_ >= n) {
        selected_swatch_index_ = static_cast<int>(n) - 1;
    }

    for (int64_t i = 0; i < n; ++i) {
        if (swatches[i].get_type() != godot::Variant::DICTIONARY) continue;
        const godot::Dictionary d = swatches[i];
        const godot::String role = godot::String(d.get("role", "Swatch"));
        const godot::Color col(d.get("color", godot::Color(0.6f, 0.6f, 0.6f, 1.0f)));
        const int tier = std::clamp<int>(static_cast<int>(d.get("focus_tier", 0)), 0, 3);
        const bool is_accent = static_cast<bool>(d.get("is_accent", false));
        const float pct = (i < pcts.size()) ? pcts[i] : 0.0f;

        float weight = pct;
        if (auto dist = palette_->get_swatch_distribution(); dist.is_valid()) {
            const godot::Array cats = dist->get_categories();
            if (i < cats.size() && cats[i].get_type() == godot::Variant::DICTIONARY) {
                weight = static_cast<float>(static_cast<double>(godot::Dictionary(cats[i]).get("weight", pct)));
            }
        }

        auto *row = memnew(godot::HBoxContainer);
        row->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        swatch_list_box_->add_child(row);

        auto *sel_btn = memnew(godot::Button);
        sel_btn->set_toggle_mode(true);
        sel_btn->set_pressed_no_signal(static_cast<int>(i) == selected_swatch_index_);
        sel_btn->set_text(static_cast<int>(i) == selected_swatch_index_ ? ">" : " ");
        sel_btn->set_custom_minimum_size(godot::Vector2(20.0f, 0.0f));
        sel_btn->connect("pressed", godot::Callable(this, "_on_row_select_pressed").bind(static_cast<int>(i)));
        row->add_child(sel_btn);

        auto *cp = memnew(godot::ColorPickerButton);
        cp->set_pick_color(col);
        cp->set_edit_alpha(false);
        cp->set_custom_minimum_size(godot::Vector2(28.0f, 0.0f));
        cp->connect("color_changed", godot::Callable(this, "_on_row_color_changed").bind(static_cast<int>(i)));
        row->add_child(cp);

        auto *role_edit = memnew(godot::LineEdit);
        role_edit->set_text(role);
        role_edit->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        role_edit->set_custom_minimum_size(godot::Vector2(64.0f, 0.0f));
        role_edit->connect("text_submitted", godot::Callable(this, "_on_row_role_submitted").bind(static_cast<int>(i)));
        row->add_child(role_edit);

        auto *wt_spin = memnew(godot::SpinBox);
        wt_spin->set_min(0.1);
        wt_spin->set_max(1000.0);
        wt_spin->set_step(1.0);
        wt_spin->set_value(weight);
        wt_spin->set_custom_minimum_size(godot::Vector2(56.0f, 0.0f));
        wt_spin->set_tooltip_text(godot::vformat("Weight (normalized: %.1f%%)", pct));
        wt_spin->connect("value_changed", godot::Callable(this, "_on_row_weight_changed").bind(static_cast<int>(i)));
        row->add_child(wt_spin);

        auto *pct_lbl = memnew(godot::Label);
        pct_lbl->set_text(godot::vformat("%2.0f%%", pct));
        pct_lbl->set_custom_minimum_size(godot::Vector2(34.0f, 0.0f));
        pct_lbl->set_horizontal_alignment(godot::HORIZONTAL_ALIGNMENT_RIGHT);
        row->add_child(pct_lbl);

        auto *tier_opt = memnew(godot::OptionButton);
        tier_opt->add_item("BG", 0);
        tier_opt->add_item("Sec", 1);
        tier_opt->add_item("Foc", 2);
        tier_opt->add_item("Hero", 3);
        tier_opt->select(tier);
        tier_opt->connect("item_selected", godot::Callable(this, "_on_row_tier_selected").bind(static_cast<int>(i)));
        row->add_child(tier_opt);

        auto *acc_btn = memnew(godot::Button);
        acc_btn->set_text("A");
        acc_btn->set_toggle_mode(true);
        acc_btn->set_pressed_no_signal(is_accent);
        acc_btn->set_tooltip_text("Mark as accent swatch");
        acc_btn->connect("toggled", godot::Callable(this, "_on_row_accent_toggled").bind(static_cast<int>(i)));
        row->add_child(acc_btn);

        auto *del_btn = memnew(godot::Button);
        del_btn->set_text("×");
        del_btn->set_tooltip_text("Remove swatch");
        del_btn->connect("pressed", godot::Callable(this, "_on_row_remove_pressed").bind(static_cast<int>(i)));
        row->add_child(del_btn);
    }

    _sync_jitter_row();
}

void PaletteBudgetEditorControl::_sync_jitter_row() {
    if (!jitter_row_ || palette_.is_null() || selected_swatch_index_ < 0 || selected_swatch_index_ >= palette_->get_swatch_count()) {
        if (jitter_row_) jitter_row_->set_visible(false);
        return;
    }
    const godot::Array swatches = palette_->get_swatches();
    if (swatches[selected_swatch_index_].get_type() != godot::Variant::DICTIONARY) {
        jitter_row_->set_visible(false);
        return;
    }
    const godot::Dictionary d = swatches[selected_swatch_index_];
    jitter_row_->set_visible(true);
    syncing_ui_ = true;
    hue_jitter_spin_->set_value(static_cast<double>(d.get("hue_jitter", 0.02)));
    val_jitter_spin_->set_value(static_cast<double>(d.get("val_jitter", 0.05)));
    syncing_ui_ = false;

    if (sat_slider_ && val_slider_) {
        const godot::Color c(d.get("color", godot::Color(0.8f, 0.4f, 0.3f, 1.0f)));
        sat_slider_->set_reference_hue(c.get_h());
        sat_slider_->set_reference_val(std::max(0.35f, c.get_v()));
        val_slider_->set_reference_hue(c.get_h());
        val_slider_->set_reference_sat(c.get_s());
    }
}

void PaletteBudgetEditorControl::_sync_tier_clamp_ui() {
    if (!bypass_cb_ || !sat_slider_ || !val_slider_ || palette_.is_null()) {
        return;
    }
    const godot::Dictionary clamp = palette_->get_tier_clamp(active_focus_tier_);
    const float min_s = static_cast<float>(static_cast<double>(clamp.get("min_saturation", 0.0)));
    const float max_s = static_cast<float>(static_cast<double>(clamp.get("max_saturation", 1.0)));
    const float min_v = static_cast<float>(static_cast<double>(clamp.get("min_value", 0.0)));
    const float max_v = static_cast<float>(static_cast<double>(clamp.get("max_value", 1.0)));
    const float contrast = static_cast<float>(static_cast<double>(clamp.get("contrast_scale", 1.0)));
    const float hue_lim = static_cast<float>(static_cast<double>(clamp.get("hue_shift_limit", 0.08)));
    const bool bypass = static_cast<bool>(clamp.get("bypass_clamp", false));

    syncing_ui_ = true;
    bypass_cb_->set_pressed_no_signal(bypass);
    sat_slider_->set_disabled(bypass);
    val_slider_->set_disabled(bypass);
    sat_slider_->set_range_values(min_s, max_s, false);
    val_slider_->set_range_values(min_v, max_v, false);
    sat_readout_->set_text(godot::vformat("%.2f .. %.2f", min_s, max_s));
    val_readout_->set_text(godot::vformat("%.2f .. %.2f", min_v, max_v));
    contrast_spin_->set_value(contrast);
    hue_shift_spin_->set_value(hue_lim);
    contrast_spin_->set_editable(!bypass);
    hue_shift_spin_->set_editable(!bypass);
    syncing_ui_ = false;
}

void PaletteBudgetEditorControl::_apply_tier_clamp_from_ui() {
    if (syncing_ui_ || palette_.is_null()) {
        return;
    }
    syncing_ui_ = true;
    palette_->set_tier_clamp(
            active_focus_tier_,
            sat_slider_->get_min_value(),
            sat_slider_->get_max_value(),
            val_slider_->get_min_value(),
            val_slider_->get_max_value(),
            bypass_cb_->is_pressed(),
            static_cast<float>(contrast_spin_->get_value()),
            static_cast<float>(hue_shift_spin_->get_value()));
    syncing_ui_ = false;
    if (preview_strip_) preview_strip_->queue_redraw();
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_on_preset_id_pressed(int p_id) {
    if (palette_.is_null()) return;
    palette_->apply_starter_preset(p_id);
    selected_swatch_index_ = (palette_->get_swatch_count() > 0) ? 0 : -1;
    refresh_view();
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_on_squint_toggled(bool p_enabled) {
    set_squint_mode(p_enabled);
}

void PaletteBudgetEditorControl::_on_bar_swatch_clicked(int p_index) {
    selected_swatch_index_ = p_index;
    _queue_rebuild_swatches();
    _sync_jitter_row();
}

void PaletteBudgetEditorControl::_on_bar_weights_changed() {
    _queue_rebuild_swatches();
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_on_add_swatch_pressed() {
    if (palette_.is_null()) return;
    const int idx = palette_->get_swatch_count();
    const godot::Color default_col = godot::Color::from_hsv(static_cast<float>((idx * 37) % 100) * 0.01f, 0.55f, 0.78f, 1.0f);
    palette_->add_swatch(
            godot::StringName(godot::vformat("Swatch %d", idx + 1)),
            default_col,
            15.0f,
            active_focus_tier_,
            active_focus_tier_ >= 2);
    selected_swatch_index_ = palette_->get_swatch_count() - 1;
    refresh_view();
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_update_swatch_from_row(int p_index) {
    if (syncing_ui_ || palette_.is_null() || !swatch_list_box_) return;
    if (p_index < 0 || p_index >= swatch_list_box_->get_child_count() || p_index >= palette_->get_swatch_count()) return;

    auto *row = swatch_list_box_->get_child(p_index);
    auto *cp = godot::Object::cast_to<godot::ColorPickerButton>(row->get_child(1));
    auto *role_edit = godot::Object::cast_to<godot::LineEdit>(row->get_child(2));
    auto *wt_spin = godot::Object::cast_to<godot::SpinBox>(row->get_child(3));
    auto *tier_opt = godot::Object::cast_to<godot::OptionButton>(row->get_child(5));
    auto *acc_btn = godot::Object::cast_to<godot::Button>(row->get_child(6));
    if (!cp || !role_edit || !wt_spin || !tier_opt || !acc_btn) return;

    const godot::Array swatches = palette_->get_swatches();
    const godot::Dictionary old = swatches[p_index];
    const float hj = static_cast<float>(static_cast<double>(old.get("hue_jitter", 0.02)));
    const float vj = static_cast<float>(static_cast<double>(old.get("val_jitter", 0.05)));

    syncing_ui_ = true;
    palette_->update_swatch_at(
            p_index,
            godot::StringName(role_edit->get_text()),
            cp->get_pick_color(),
            static_cast<float>(wt_spin->get_value()),
            tier_opt->get_selected_id(),
            acc_btn->is_pressed(),
            hj,
            vj);
    syncing_ui_ = false;
    if (proportion_bar_) proportion_bar_->queue_redraw();
    if (preview_strip_) preview_strip_->queue_redraw();
    if (p_index == selected_swatch_index_) _sync_jitter_row();
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_on_row_color_changed(const godot::Color &/*p_color*/, int p_index) {
    _update_swatch_from_row(p_index);
}
void PaletteBudgetEditorControl::_on_row_role_submitted(const godot::String &/*p_text*/, int p_index) {
    _update_swatch_from_row(p_index);
}
void PaletteBudgetEditorControl::_on_row_weight_changed(double /*p_val*/, int p_index) {
    _update_swatch_from_row(p_index);
    _queue_rebuild_swatches();
}
void PaletteBudgetEditorControl::_on_row_tier_selected(int /*p_item*/, int p_index) {
    _update_swatch_from_row(p_index);
}
void PaletteBudgetEditorControl::_on_row_accent_toggled(bool /*p_pressed*/, int p_index) {
    _update_swatch_from_row(p_index);
}
void PaletteBudgetEditorControl::_on_row_select_pressed(int p_index) {
    selected_swatch_index_ = p_index;
    if (proportion_bar_) proportion_bar_->set_selected_index(p_index);
    _queue_rebuild_swatches();
    _sync_jitter_row();
}

void PaletteBudgetEditorControl::_on_row_remove_pressed(int p_index) {
    if (palette_.is_null() || p_index < 0 || p_index >= palette_->get_swatch_count()) return;
    const godot::Array swatches = palette_->get_swatches();
    if (swatches[p_index].get_type() == godot::Variant::DICTIONARY) {
        const godot::StringName role = godot::Dictionary(swatches[p_index]).get("role", godot::StringName());
        palette_->remove_swatch(role);
    }
    if (selected_swatch_index_ >= palette_->get_swatch_count()) {
        selected_swatch_index_ = palette_->get_swatch_count() - 1;
    }
    if (proportion_bar_) {
        proportion_bar_->set_selected_index(selected_swatch_index_);
        proportion_bar_->queue_redraw();
    }
    if (preview_strip_) {
        preview_strip_->queue_redraw();
    }
    _sync_jitter_row();
    _queue_rebuild_swatches();
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_on_jitter_changed(double /*p_val*/) {
    if (syncing_ui_ || palette_.is_null() || selected_swatch_index_ < 0 || selected_swatch_index_ >= palette_->get_swatch_count()) {
        return;
    }
    const godot::Array swatches = palette_->get_swatches();
    godot::Dictionary d = swatches[selected_swatch_index_];
    const godot::StringName role = d.get("role", godot::StringName("Swatch"));
    const godot::Color col(d.get("color", godot::Color(0.5f, 0.5f, 0.5f, 1.0f)));
    const int tier = static_cast<int>(d.get("focus_tier", 0));
    const bool is_accent = static_cast<bool>(d.get("is_accent", false));
    float weight = 1.0f;
    if (auto dist = palette_->get_swatch_distribution(); dist.is_valid()) {
        const godot::Array cats = dist->get_categories();
        if (selected_swatch_index_ < cats.size()) {
            weight = static_cast<float>(static_cast<double>(godot::Dictionary(cats[selected_swatch_index_]).get("weight", 1.0)));
        }
    }
    syncing_ui_ = true;
    palette_->update_swatch_at(
            selected_swatch_index_,
            role,
            col,
            weight,
            tier,
            is_accent,
            static_cast<float>(hue_jitter_spin_->get_value()),
            static_cast<float>(val_jitter_spin_->get_value()));
    syncing_ui_ = false;
    emit_signal("palette_modified", palette_);
}

void PaletteBudgetEditorControl::_on_tier_btn_pressed(int p_tier) {
    set_active_focus_tier(p_tier);
}

void PaletteBudgetEditorControl::_on_bypass_toggled(bool /*p_pressed*/) {
    _apply_tier_clamp_from_ui();
    _sync_tier_clamp_ui();
}

void PaletteBudgetEditorControl::_on_sat_range_changed(float p_min, float p_max) {
    if (sat_readout_) sat_readout_->set_text(godot::vformat("%.2f .. %.2f", p_min, p_max));
    _apply_tier_clamp_from_ui();
}

void PaletteBudgetEditorControl::_on_val_range_changed(float p_min, float p_max) {
    if (val_readout_) val_readout_->set_text(godot::vformat("%.2f .. %.2f", p_min, p_max));
    _apply_tier_clamp_from_ui();
}

void PaletteBudgetEditorControl::_on_clamp_spin_changed(double /*p_val*/) {
    _apply_tier_clamp_from_ui();
}

} // namespace ideam::godot_ext

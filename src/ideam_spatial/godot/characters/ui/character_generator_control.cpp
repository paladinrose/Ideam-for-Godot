#include "godot/characters/ui/character_generator_control.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <cmath>

using namespace godot;

namespace ideam::godot_ext {

void CharacterGeneratorControl::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_character_instance", "instance"), &CharacterGeneratorControl::set_character_instance);
    ClassDB::bind_method(D_METHOD("get_character_instance"), &CharacterGeneratorControl::get_character_instance);
    ClassDB::bind_method(D_METHOD("set_gallery_bank", "bank"), &CharacterGeneratorControl::set_gallery_bank);
    ClassDB::bind_method(D_METHOD("get_gallery_bank"), &CharacterGeneratorControl::get_gallery_bank);
    ClassDB::bind_method(D_METHOD("set_tool_context", "context"), &CharacterGeneratorControl::set_tool_context);
    ClassDB::bind_method(D_METHOD("get_tool_context"), &CharacterGeneratorControl::get_tool_context);
    ClassDB::bind_method(D_METHOD("get_active_lod"), &CharacterGeneratorControl::get_active_lod);

    ClassDB::bind_method(D_METHOD("_on_slider_changed", "value", "param_name"), &CharacterGeneratorControl::_on_slider_changed);
    ClassDB::bind_method(D_METHOD("_on_randomize_pressed"), &CharacterGeneratorControl::_on_randomize_pressed);
    ClassDB::bind_method(D_METHOD("_on_reset_defaults_pressed"), &CharacterGeneratorControl::_on_reset_defaults_pressed);
    ClassDB::bind_method(D_METHOD("_on_lod_selected", "index"), &CharacterGeneratorControl::_on_lod_selected);
    ClassDB::bind_method(D_METHOD("_on_details_toggled", "pressed"), &CharacterGeneratorControl::_on_details_toggled);
    ClassDB::bind_method(D_METHOD("_on_clear_details_pressed"), &CharacterGeneratorControl::_on_clear_details_pressed);
    ClassDB::bind_method(D_METHOD("_on_apply_detail_preset_pressed", "preset_id"), &CharacterGeneratorControl::_on_apply_detail_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &CharacterGeneratorControl::_on_help_pressed);
    ClassDB::bind_method(D_METHOD("_on_instance_changed"), &CharacterGeneratorControl::_on_instance_changed);

    ClassDB::bind_method(D_METHOD("_on_mutation_preset_selected", "index"), &CharacterGeneratorControl::_on_mutation_preset_selected);
    ClassDB::bind_method(D_METHOD("_on_mutation_phase_changed", "phase"), &CharacterGeneratorControl::_on_mutation_phase_changed);
    ClassDB::bind_method(D_METHOD("_on_mutation_reroll_pressed"), &CharacterGeneratorControl::_on_mutation_reroll_pressed);

    ADD_SIGNAL(MethodInfo("lod_changed", PropertyInfo(Variant::INT, "lod_level")));
    ADD_SIGNAL(MethodInfo("mutation_phase_changed", PropertyInfo(Variant::FLOAT, "phase")));
}

CharacterGeneratorControl::CharacterGeneratorControl() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);
}

void CharacterGeneratorControl::_ensure_resources() {
    if (gallery_bank_.is_null()) {
        gallery_bank_.instantiate();
    }
    if (mutation_profile_.is_null()) {
        mutation_profile_.instantiate();
    }
}

void CharacterGeneratorControl::_ready() {
    _ensure_resources();
    if (!ui_built_) {
        ui_built_ = true;
        domain_tool::stamp_ui_selector(this, "characters.generator");
        domain_tool::attach_help_topic(this, get_domain_tool_id());
        domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
        _build_ui();
    }
    _rebuild_parameter_sliders();
    _refresh_telemetry();
}

PackedStringArray CharacterGeneratorControl::get_domain_semantic_tags() const {
    PackedStringArray tags;
    tags.append("characters");
    tags.append("generator");
    tags.append("sliders");
    tags.append("loomis");
    return tags;
}

void CharacterGeneratorControl::_build_ui() {
    _ensure_resources();

    auto *bar = memnew(HBoxContainer);
    bar->add_theme_constant_override("separation", 6);
    add_child(bar);

    auto *rand_btn = memnew(Button);
    rand_btn->set_text("Randomize");
    domain_tool::stamp_ui_selector(rand_btn, "characters.generator.randomize_btn");
    rand_btn->connect("pressed", Callable(this, "_on_randomize_pressed"));
    bar->add_child(rand_btn);

    auto *seed_lbl = memnew(Label);
    seed_lbl->set_text("Seed:");
    bar->add_child(seed_lbl);

    seed_spin_ = memnew(SpinBox);
    seed_spin_->set_min(0);
    seed_spin_->set_max(999999);
    seed_spin_->set_value(1337);
    domain_tool::stamp_ui_selector(seed_spin_, "characters.generator.seed_spin");
    bar->add_child(seed_spin_);

    auto *reset_btn = memnew(Button);
    reset_btn->set_text("Reset Defaults");
    domain_tool::stamp_ui_selector(reset_btn, "characters.generator.reset_btn");
    reset_btn->connect("pressed", Callable(this, "_on_reset_defaults_pressed"));
    bar->add_child(reset_btn);

    lod_opt_ = memnew(OptionButton);
    lod_opt_->add_item("LOD 0 (Full)", 0);
    lod_opt_->add_item("LOD 1 (50%)", 1);
    lod_opt_->add_item("LOD 2 (25%)", 2);
    lod_opt_->add_item("LOD 3 (Cage)", 3);
    domain_tool::stamp_ui_selector(lod_opt_, "characters.generator.lod_selector");
    lod_opt_->connect("item_selected", Callable(this, "_on_lod_selected"));
    bar->add_child(lod_opt_);

    auto *help_btn = memnew(Button);
    help_btn->set_text("?");
    help_btn->set_tooltip_text("Open IdeamTutorials help for Character Generator Mode");
    domain_tool::stamp_ui_selector(help_btn, "characters.generator.help_btn");
    help_btn->connect("pressed", Callable(this, "_on_help_pressed"));
    bar->add_child(help_btn);

    auto *scroll = memnew(ScrollContainer);
    scroll->set_h_size_flags(SIZE_EXPAND_FILL);
    scroll->set_v_size_flags(SIZE_EXPAND_FILL);
    scroll->set_custom_minimum_size(Vector2(260.0f, 160.0f));
    add_child(scroll);

    sliders_vbox_ = memnew(VBoxContainer);
    sliders_vbox_->set_h_size_flags(SIZE_EXPAND_FILL);
    sliders_vbox_->add_theme_constant_override("separation", 4);
    scroll->add_child(sliders_vbox_);

    // Quick Layer 4 Non-Destructive Details Strip
    auto *detail_bar = memnew(HBoxContainer);
    detail_bar->add_theme_constant_override("separation", 6);
    add_child(detail_bar);

    details_toggle_ = memnew(CheckButton);
    details_toggle_->set_text("Details");
    details_toggle_->set_pressed(true);
    details_toggle_->set_tooltip_text("Non-destructively toggle asymmetric detail overrides and surface deltas.");
    domain_tool::stamp_ui_selector(details_toggle_, "characters.generator.details_toggle");
    details_toggle_->connect("toggled", Callable(this, "_on_details_toggled"));
    detail_bar->add_child(details_toggle_);

    const TypedArray<Dictionary> details = gallery_bank_->get_presets_for_bank(BANK_DETAIL);
    for (int64_t i = 0; i < details.size(); ++i) {
        const Dictionary d = details[i];
        auto *b = memnew(Button);
        b->set_text(String("+ ") + String(d.get("display_name", "Detail")));
        b->connect("pressed", Callable(this, "_on_apply_detail_preset_pressed").bind(String(d.get("id", ""))));
        detail_bar->add_child(b);
    }

    auto *clear_btn = memnew(Button);
    clear_btn->set_text("Clear Details");
    domain_tool::stamp_ui_selector(clear_btn, "characters.generator.clear_details_btn");
    clear_btn->connect("pressed", Callable(this, "_on_clear_details_pressed"));
    detail_bar->add_child(clear_btn);

    // Progressive Metamorphic Mutation Strip
    auto *mut_bar = memnew(HBoxContainer);
    mut_bar->add_theme_constant_override("separation", 6);
    add_child(mut_bar);

    auto *mut_lbl = memnew(Label);
    mut_lbl->set_text("Mutation:");
    mut_bar->add_child(mut_lbl);

    mutation_preset_opt_ = memnew(OptionButton);
    mutation_preset_opt_->add_item("None", 0);
    mutation_preset_opt_->add_item("Asymmetric Hypertrophy", 1);
    mutation_preset_opt_->add_item("Radial Bloom", 2);
    mutation_preset_opt_->add_item("Sporadic (Seeded)", 3);
    mutation_preset_opt_->add_item("G-Stage (Ideal Male 8H)", 4);
    domain_tool::stamp_ui_selector(mutation_preset_opt_, "characters.generator.mutation_preset");
    mutation_preset_opt_->connect("item_selected", Callable(this, "_on_mutation_preset_selected"));
    mut_bar->add_child(mutation_preset_opt_);

    mutation_phase_slider_ = memnew(HSlider);
    mutation_phase_slider_->set_min(0.0);
    mutation_phase_slider_->set_max(1.0);
    mutation_phase_slider_->set_step(0.01);
    mutation_phase_slider_->set_value(0.0);
    mutation_phase_slider_->set_h_size_flags(SIZE_EXPAND_FILL);
    mutation_phase_slider_->set_custom_minimum_size(Vector2(110.0f, 0.0f));
    domain_tool::stamp_ui_selector(mutation_phase_slider_, "characters.generator.mutation_phase");
    mutation_phase_slider_->connect("value_changed", Callable(this, "_on_mutation_phase_changed"));
    mut_bar->add_child(mutation_phase_slider_);

    mutation_phase_lbl_ = memnew(Label);
    mutation_phase_lbl_->set_text("0%");
    mutation_phase_lbl_->set_custom_minimum_size(Vector2(38.0f, 0.0f));
    mut_bar->add_child(mutation_phase_lbl_);

    auto *mut_reroll_btn = memnew(Button);
    mut_reroll_btn->set_text("Mutate");
    mut_reroll_btn->set_tooltip_text("Generate a new sporadic metamorphic mutation from the current seed.");
    domain_tool::stamp_ui_selector(mut_reroll_btn, "characters.generator.mutation_reroll_btn");
    mut_reroll_btn->connect("pressed", Callable(this, "_on_mutation_reroll_pressed"));
    mut_bar->add_child(mut_reroll_btn);

    bridge_telemetry_lbl_ = memnew(Label);
    bridge_telemetry_lbl_->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
    bridge_telemetry_lbl_->add_theme_color_override("font_color", Color(0.75f, 0.90f, 1.0f));
    add_child(bridge_telemetry_lbl_);

    balance_telemetry_lbl_ = memnew(Label);
    balance_telemetry_lbl_->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
    add_child(balance_telemetry_lbl_);
}

void CharacterGeneratorControl::bind_domain_asset(const Ref<Resource> &p_asset, const Ref<ToolContext> &p_context) {
    set_tool_context(p_context);
    if (Ref<LoomisCharacter3DResource> ci = p_asset; ci.is_valid()) {
        set_character_instance(ci);
    }
}

void CharacterGeneratorControl::set_tool_context(const Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
    if (instance_.is_valid() && tool_context_.is_valid() && tool_context_->get_undo_redo().is_valid()) {
        instance_->set_undo_redo(tool_context_->get_undo_redo());
    }
}

void CharacterGeneratorControl::set_character_instance(const Ref<LoomisCharacter3DResource> &p_instance) {
    const Callable cb(this, "_on_instance_changed");
    if (instance_.is_valid() && instance_->is_connected("changed", cb)) instance_->disconnect("changed", cb);
    instance_ = p_instance;
    if (instance_.is_valid()) {
        if (tool_context_.is_valid() && tool_context_->get_undo_redo().is_valid()) {
            instance_->set_undo_redo(tool_context_->get_undo_redo());
        }
        if (!instance_->is_connected("changed", cb)) instance_->connect("changed", cb);
    }
    has_baseline_scaffold_snapshot_ = false;
    if (instance_.is_valid() && instance_->get_body_plan().is_valid() &&
        instance_->get_body_plan()->get_base_scaffold().is_valid()) {
        baseline_scaffold_snapshot_ = instance_->get_body_plan()->get_base_scaffold()->get_core_scaffold();
        has_baseline_scaffold_snapshot_ = true;
    }
    if (mutation_phase_slider_) mutation_phase_slider_->set_value(0.0);
    if (mutation_phase_lbl_) mutation_phase_lbl_->set_text("0%");
    _rebuild_parameter_sliders();
    _refresh_telemetry();
}

void CharacterGeneratorControl::_rebuild_parameter_sliders() {
    if (!sliders_vbox_) return;
    rebuilding_sliders_ = true;

    while (sliders_vbox_->get_child_count() > 0) {
        Node *ch = sliders_vbox_->get_child(0);
        sliders_vbox_->remove_child(ch);
        ch->queue_free();
    }

    if (!instance_.is_valid() || !instance_->get_body_plan().is_valid()) {
        auto *lbl = memnew(Label);
        lbl->set_text("Bind a LoomisCharacter3DResource with a BodyPlanResource to edit bounded parameters.");
        sliders_vbox_->add_child(lbl);
        rebuilding_sliders_ = false;
        return;
    }

    const TypedArray<Dictionary> bounds = instance_->get_body_plan()->get_parameter_bounds_list();
    for (int64_t i = 0; i < bounds.size(); ++i) {
        const Dictionary b = bounds[i];
        const String pname = b.get("name", "param");
        const double min_v = double(b.get("min_value", 0.0));
        const double max_v = double(b.get("max_value", 1.0));
        const double cur_v = static_cast<double>(instance_->get_parameter_value(pname));

        auto *row = memnew(HBoxContainer);
        row->add_theme_constant_override("separation", 8);
        sliders_vbox_->add_child(row);

        auto *lbl = memnew(Label);
        lbl->set_text(pname);
        lbl->set_custom_minimum_size(Vector2(130.0f, 0.0f));
        row->add_child(lbl);

        auto *sld = memnew(HSlider);
        sld->set_min(min_v);
        sld->set_max(max_v);
        sld->set_step((max_v - min_v) * 0.01);
        sld->set_value(cur_v);
        sld->set_h_size_flags(SIZE_EXPAND_FILL);
        sld->connect("value_changed", Callable(this, "_on_slider_changed").bind(pname));
        row->add_child(sld);

        auto *val_lbl = memnew(Label);
        val_lbl->set_text(String::num(cur_v, 2));
        val_lbl->set_custom_minimum_size(Vector2(48.0f, 0.0f));
        row->add_child(val_lbl);
    }

    rebuilding_sliders_ = false;
}

void CharacterGeneratorControl::_refresh_telemetry() {
    if (!instance_.is_valid() || !instance_->get_body_plan().is_valid()) return;

    if (details_toggle_) {
        syncing_details_toggle_ = true;
        details_toggle_->set_pressed(instance_->get_details_enabled());
        syncing_details_toggle_ = false;
    }

    const TypedArray<Dictionary> regimes = instance_->get_evaluated_bridge_regimes();
    String br_text = "Topological Bridges: ";
    for (int64_t i = 0; i < regimes.size(); ++i) {
        const Dictionary d = regimes[i];
        const int r = int(d.get("active_regime", 0));
        const char *r_str = (r == 2) ? "DEEP_FOLD" : ((r == 1) ? "CREASE" : "SMOOTH");
        if (i > 0) br_text += String("  |  ");
        br_text += String(d.get("name", "Bridge")) + String(": ") + String(r_str) +
                   String(" (") + String::num(double(d.get("evaluated_metric", 0.0)), 2) + String(")");
    }
    if (bridge_telemetry_lbl_) bridge_telemetry_lbl_->set_text(br_text);

    const Dictionary bal = instance_->get_balance_report();
    if (balance_telemetry_lbl_) {
        balance_telemetry_lbl_->set_text(
            String("Character: ") + instance_->get_character_name() +
            String("  |  LOD ") + String::num_int64(active_lod_) +
            String("  |  Details: ") + (instance_->get_details_enabled() ? String("ON") : String("OFF")) +
            String(" (") + String::num_int64(instance_->get_detail_override_count()) + String(" overrides)") +
            String("  |  Loomis Balance: ") + (bool(bal.get("is_balanced", true)) ? String("Balanced") : String("Off-Balance"))
        );
    }
}

void CharacterGeneratorControl::_on_slider_changed(double p_val, const String &p_param_name) {
    if (rebuilding_sliders_ || !instance_.is_valid()) return;
    instance_->commit_set_parameter_value(p_param_name, static_cast<real_t>(p_val));
}

void CharacterGeneratorControl::_on_randomize_pressed() {
    if (!instance_.is_valid()) return;
    const int64_t seed = seed_spin_ ? static_cast<int64_t>(seed_spin_->get_value()) : 1337;
    instance_->randomize_within_bounds(seed);
    if (seed_spin_) seed_spin_->set_value(static_cast<double>((seed + 1) % 999999));
    _rebuild_parameter_sliders();
}

void CharacterGeneratorControl::_on_reset_defaults_pressed() {
    if (!instance_.is_valid() || !instance_->get_body_plan().is_valid()) return;
    const TypedArray<Dictionary> bounds = instance_->get_body_plan()->get_parameter_bounds_list();
    for (int64_t i = 0; i < bounds.size(); ++i) {
        const Dictionary b = bounds[i];
        instance_->set_parameter_value(String(b.get("name", "")), static_cast<real_t>(double(b.get("default_value", 0.0))));
    }
    _rebuild_parameter_sliders();
}

void CharacterGeneratorControl::_on_lod_selected(int p_index) {
    active_lod_ = std::clamp(p_index, 0, 3);
    _refresh_telemetry();
    emit_signal("lod_changed", active_lod_);
}

void CharacterGeneratorControl::_on_details_toggled(bool p_pressed) {
    if (syncing_details_toggle_ || !instance_.is_valid()) return;
    if (tool_context_.is_valid() && tool_context_->get_undo_redo().is_valid()) {
        auto ur = tool_context_->get_undo_redo();
        const bool old_val = instance_->get_details_enabled();
        if (old_val != p_pressed) {
            ur->create_action(p_pressed ? "Enable Character Details" : "Disable Character Details");
            ur->add_do_method(instance_.ptr(), "set_details_enabled", p_pressed);
            ur->add_undo_method(instance_.ptr(), "set_details_enabled", old_val);
            ur->commit_action();
        }
    } else {
        instance_->set_details_enabled(p_pressed);
    }
}

void CharacterGeneratorControl::_on_clear_details_pressed() {
    if (instance_.is_valid()) {
        instance_->clear_all_detail_overrides();
    }
}

void CharacterGeneratorControl::_on_apply_detail_preset_pressed(const String &p_preset_id) {
    _ensure_resources();
    if (instance_.is_valid() && gallery_bank_.is_valid()) {
        gallery_bank_->apply_preset_to_character_instance(p_preset_id, instance_);
    }
}

void CharacterGeneratorControl::_on_help_pressed() {
    domain_tool::request_control_help(this, tool_context_, get_domain_tool_id());
}

void CharacterGeneratorControl::_on_instance_changed() {
    _refresh_telemetry();
}

void CharacterGeneratorControl::_on_mutation_preset_selected(int p_index) {
    _ensure_resources();
    const int seed = seed_spin_ ? static_cast<int>(seed_spin_->get_value()) : 1337;
    if (p_index == 0) {
        mutation_profile_->clear_rules();
    } else if (p_index == 1) {
        mutation_profile_->load_asymmetric_hypertrophy_preset();
    } else if (p_index == 2) {
        mutation_profile_->load_radial_bloom_preset();
    } else if (p_index == 3) {
        mutation_profile_->generate_sporadic_preset(seed);
    } else {
        mutation_profile_->load_resident_evil_g_stage_preset();
    }
    if (mutation_phase_slider_) {
        _on_mutation_phase_changed(mutation_phase_slider_->get_value());
    }
}

void CharacterGeneratorControl::_on_mutation_phase_changed(double p_phase) {
    _ensure_resources();
    const float phase = std::clamp(static_cast<float>(p_phase), 0.0f, 1.0f);
    if (mutation_phase_lbl_) {
        mutation_phase_lbl_->set_text(String::num_int64(static_cast<int64_t>(std::round(phase * 100.0f))) + "%");
    }
    if (!instance_.is_valid() || !instance_->get_body_plan().is_valid()) return;
    auto sc = instance_->get_body_plan()->get_base_scaffold();
    if (!sc.is_valid() || !mutation_profile_.is_valid()) return;

    if (!has_baseline_scaffold_snapshot_) {
        baseline_scaffold_snapshot_ = sc->get_core_scaffold();
        has_baseline_scaffold_snapshot_ = true;
    }

    core::MetamorphicCore eval_core = mutation_profile_->get_core();
    eval_core.set_mutation_phase(phase);
    eval_core.apply_to_scaffold(sc->get_core_scaffold_mut(), baseline_scaffold_snapshot_);
    sc->emit_changed();

    if (phase > 1e-4f && eval_core.breaks_bilateral_symmetry() && !instance_->get_details_enabled()) {
        instance_->set_details_enabled(true);
    }
    emit_signal("mutation_phase_changed", phase);
}

void CharacterGeneratorControl::_on_mutation_reroll_pressed() {
    _ensure_resources();
    const int seed = seed_spin_ ? static_cast<int>(seed_spin_->get_value()) : 1337;
    mutation_profile_->generate_sporadic_preset(seed);
    if (seed_spin_) seed_spin_->set_value(static_cast<double>((seed + 1) % 999999));
    if (mutation_preset_opt_) mutation_preset_opt_->select(3);
    if (mutation_phase_slider_) {
        if (mutation_phase_slider_->get_value() < 0.05) {
            mutation_phase_slider_->set_value(0.65);
        } else {
            _on_mutation_phase_changed(mutation_phase_slider_->get_value());
        }
    }
}

} // namespace ideam::godot_ext

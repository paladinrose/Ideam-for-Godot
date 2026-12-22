#include "godot/primitives/ui/primitive_budget_inspector_control.h"

#include "godot/primitives/budget_distribution_resource.h"
#include "godot/primitives/palette_budget_resource.h"

#include <godot_cpp/classes/h_box_container.hpp>

namespace ideam::godot_ext {

PrimitiveBudgetInspectorControl::PrimitiveBudgetInspectorControl() {
    domain_tool::stamp_ui_selector(this, "primitives.budget_inspector");
    domain_tool::attach_help_topic(this, godot::StringName("PrimitiveBudgetInspector"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
    _ensure_ui();
}

void PrimitiveBudgetInspectorControl::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_target_resource", "resource"), &PrimitiveBudgetInspectorControl::set_target_resource);
    ClassDB::bind_method(D_METHOD("get_target_resource"), &PrimitiveBudgetInspectorControl::get_target_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "target_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "Resource"), "set_target_resource", "get_target_resource");

    ClassDB::bind_method(D_METHOD("refresh_view"), &PrimitiveBudgetInspectorControl::refresh_view);
    ClassDB::bind_method(D_METHOD("get_summary_text"), &PrimitiveBudgetInspectorControl::get_summary_text);
    ClassDB::bind_method(D_METHOD("_on_preset_pressed"), &PrimitiveBudgetInspectorControl::_on_preset_pressed);

    ADD_SIGNAL(godot::MethodInfo("asset_modified", PropertyInfo(Variant::OBJECT, "resource")));
}

godot::PackedStringArray PrimitiveBudgetInspectorControl::get_domain_semantic_tags() const {
    godot::PackedStringArray tags;
    tags.push_back("tier1");
    tags.push_back("budget");
    tags.push_back("palette");
    return tags;
}

void PrimitiveBudgetInspectorControl::_ensure_ui() {
    if (title_label_) return;
    title_label_ = memnew(godot::Label);
    title_label_->set_text("Budget / Palette Inspector");
    add_child(title_label_);

    summary_label_ = memnew(godot::Label);
    summary_label_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    summary_label_->set_text("No resource bound.");
    add_child(summary_label_);

    godot::HBoxContainer *actions = memnew(godot::HBoxContainer);
    add_child(actions);

    preset_button_ = memnew(godot::Button);
    preset_button_->set_text("Apply 70/20/10 Preset");
    preset_button_->connect("pressed", godot::Callable(this, "_on_preset_pressed"));
    actions->add_child(preset_button_);

    refresh_button_ = memnew(godot::Button);
    refresh_button_->set_text("Refresh");
    refresh_button_->connect("pressed", godot::Callable(this, "refresh_view"));
    actions->add_child(refresh_button_);
}

void PrimitiveBudgetInspectorControl::bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
    set_target_resource(p_asset);
}

void PrimitiveBudgetInspectorControl::set_target_resource(const godot::Ref<godot::Resource> &p_resource) {
    target_resource_ = p_resource;
    refresh_view();
}

void PrimitiveBudgetInspectorControl::_on_preset_pressed() {
    if (auto *budget = godot::Object::cast_to<BudgetDistributionResource>(target_resource_.ptr())) {
        const auto preset = BudgetDistributionResource::create_70_20_10_preset();
        budget->set_categories(preset->get_categories());
        refresh_view();
        emit_signal("asset_modified", target_resource_);
    } else if (auto *palette = godot::Object::cast_to<PaletteBudgetResource>(target_resource_.ptr())) {
        if (palette->get_swatch_distribution().is_valid()) {
            const auto preset = BudgetDistributionResource::create_70_20_10_preset();
            palette->get_swatch_distribution()->set_categories(preset->get_categories());
        }
        refresh_view();
        emit_signal("asset_modified", target_resource_);
    }
}

void PrimitiveBudgetInspectorControl::refresh_view() {
    _ensure_ui();
    if (auto *budget = godot::Object::cast_to<BudgetDistributionResource>(target_resource_.ptr())) {
        title_label_->set_text("Budget: " + budget->get_distribution_name());
        const auto names = budget->get_category_names();
        const auto pcts = budget->get_normalized_percentages();
        godot::String text = godot::String::num_int64(names.size()) + " categories";
        for (int64_t i = 0; i < names.size() && i < pcts.size(); ++i) {
            text += "\n- " + names[i] + ": " + godot::String::num(pcts[i], 1) + "%";
        }
        summary_label_->set_text(text);
    } else if (auto *palette = godot::Object::cast_to<PaletteBudgetResource>(target_resource_.ptr())) {
        title_label_->set_text("Palette: " + palette->get_palette_name());
        const godot::Color sample = palette->clamp_color(godot::Color(1.0f, 0.0f, 0.0f), BudgetDistributionResource::FOCUS_BACKGROUND, false);
        summary_label_->set_text(
                godot::String::num_int64(palette->get_swatch_count()) + " swatches | BG clamp red -> (" +
                godot::String::num(sample.get_s(), 2) + " sat, " + godot::String::num(sample.get_v(), 2) + " val)");
    } else {
        title_label_->set_text("Budget / Palette Inspector");
        summary_label_->set_text("No BudgetDistributionResource or PaletteBudgetResource bound.");
    }
}

godot::String PrimitiveBudgetInspectorControl::get_summary_text() const {
    return summary_label_ ? summary_label_->get_text() : godot::String();
}

} // namespace ideam::godot_ext

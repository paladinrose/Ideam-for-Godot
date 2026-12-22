#include "godot/primitives/ui/primitive_constraint_inspector_control.h"

#include "godot/primitives/constraint_matrix_resource.h"
#include "godot/primitives/parametric_modifier_schema.h"
#include "godot/primitives/response_catalog_resource.h"

namespace ideam::godot_ext {

PrimitiveConstraintInspectorControl::PrimitiveConstraintInspectorControl() {
    domain_tool::stamp_ui_selector(this, "primitives.constraint_inspector");
    domain_tool::attach_help_topic(this, godot::StringName("PrimitiveConstraintInspector"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
    _ensure_ui();
}

void PrimitiveConstraintInspectorControl::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_target_resource", "resource"), &PrimitiveConstraintInspectorControl::set_target_resource);
    ClassDB::bind_method(D_METHOD("get_target_resource"), &PrimitiveConstraintInspectorControl::get_target_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "target_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "Resource"), "set_target_resource", "get_target_resource");

    ClassDB::bind_method(D_METHOD("refresh_view"), &PrimitiveConstraintInspectorControl::refresh_view);
    ClassDB::bind_method(D_METHOD("get_summary_text"), &PrimitiveConstraintInspectorControl::get_summary_text);

    ADD_SIGNAL(godot::MethodInfo("asset_modified", PropertyInfo(Variant::OBJECT, "resource")));
}

godot::PackedStringArray PrimitiveConstraintInspectorControl::get_domain_semantic_tags() const {
    godot::PackedStringArray tags;
    tags.push_back("tier1");
    tags.push_back("constraint");
    tags.push_back("modifiers");
    tags.push_back("responses");
    return tags;
}

void PrimitiveConstraintInspectorControl::_ensure_ui() {
    if (title_label_) return;
    title_label_ = memnew(godot::Label);
    title_label_->set_text("Constraint / Modifier Inspector");
    add_child(title_label_);

    summary_label_ = memnew(godot::Label);
    summary_label_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    summary_label_->set_text("No resource bound.");
    add_child(summary_label_);

    refresh_button_ = memnew(godot::Button);
    refresh_button_->set_text("Refresh");
    refresh_button_->connect("pressed", godot::Callable(this, "refresh_view"));
    add_child(refresh_button_);
}

void PrimitiveConstraintInspectorControl::bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
    set_target_resource(p_asset);
}

void PrimitiveConstraintInspectorControl::set_target_resource(const godot::Ref<godot::Resource> &p_resource) {
    target_resource_ = p_resource;
    refresh_view();
}

void PrimitiveConstraintInspectorControl::refresh_view() {
    _ensure_ui();
    if (auto *mat = godot::Object::cast_to<ConstraintMatrixResource>(target_resource_.ptr())) {
        title_label_->set_text("Matrix: " + mat->get_matrix_name());
        summary_label_->set_text(
                godot::String::num_int64(mat->get_axis_count()) + " axes, " +
                godot::String::num_int64(mat->get_cells().size()) + " defined cells");
    } else if (auto *schema = godot::Object::cast_to<ParametricModifierSchema>(target_resource_.ptr())) {
        title_label_->set_text("Modifiers: " + schema->get_schema_name());
        const auto names = schema->get_field_names();
        godot::String text = godot::String::num_int64(names.size()) + " fields";
        for (int64_t i = 0; i < names.size(); ++i) {
            text += "\n- " + names[i];
        }
        summary_label_->set_text(text);
    } else if (auto *cat = godot::Object::cast_to<ResponseCatalogResource>(target_resource_.ptr())) {
        title_label_->set_text("Responses: " + cat->get_catalog_name());
        summary_label_->set_text(godot::String::num_int64(cat->get_response_count()) + " entries");
    } else {
        title_label_->set_text("Constraint / Modifier Inspector");
        summary_label_->set_text("No constraint, modifier schema, or response catalog bound.");
    }
}

godot::String PrimitiveConstraintInspectorControl::get_summary_text() const {
    return summary_label_ ? summary_label_->get_text() : godot::String();
}

} // namespace ideam::godot_ext

#include "godot/images/ui/image_filter_stack_control.h"

#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/h_split_container.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void ImageFilterStackControl::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_processing_asset", "asset"), &ImageFilterStackControl::set_processing_asset);
    ClassDB::bind_method(D_METHOD("get_processing_asset"), &ImageFilterStackControl::get_processing_asset);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "processing_asset", PROPERTY_HINT_RESOURCE_TYPE, "ImageProcessingAssetResource"),
        "set_processing_asset",
        "get_processing_asset"
    );

    ClassDB::bind_method(D_METHOD("evaluate_and_refresh"), &ImageFilterStackControl::evaluate_and_refresh);
    ClassDB::bind_method(D_METHOD("export_for_materializer"), &ImageFilterStackControl::export_for_materializer);

    ClassDB::bind_method(D_METHOD("_on_asset_pipeline_changed"), &ImageFilterStackControl::_on_asset_pipeline_changed);
    ClassDB::bind_method(D_METHOD("_on_add_step_pressed"), &ImageFilterStackControl::_on_add_step_pressed);
    ClassDB::bind_method(D_METHOD("_on_step_selected", "index"), &ImageFilterStackControl::_on_step_selected);
    ClassDB::bind_method(D_METHOD("_on_toggle_step_pressed"), &ImageFilterStackControl::_on_toggle_step_pressed);
    ClassDB::bind_method(D_METHOD("_on_move_up_pressed"), &ImageFilterStackControl::_on_move_up_pressed);
    ClassDB::bind_method(D_METHOD("_on_move_down_pressed"), &ImageFilterStackControl::_on_move_down_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_step_pressed"), &ImageFilterStackControl::_on_remove_step_pressed);
    ClassDB::bind_method(D_METHOD("_on_reset_step_pressed"), &ImageFilterStackControl::_on_reset_step_pressed);
    ClassDB::bind_method(D_METHOD("_on_param_float_changed", "value", "key"), &ImageFilterStackControl::_on_param_float_changed);
    ClassDB::bind_method(D_METHOD("_on_param_int_changed", "value", "key"), &ImageFilterStackControl::_on_param_int_changed);
    ClassDB::bind_method(D_METHOD("_on_param_enum_changed", "index", "key"), &ImageFilterStackControl::_on_param_enum_changed);
    ClassDB::bind_method(D_METHOD("_on_param_bool_toggled", "pressed", "key"), &ImageFilterStackControl::_on_param_bool_toggled);
    ClassDB::bind_method(D_METHOD("_on_material_set_changed", "text"), &ImageFilterStackControl::_on_material_set_changed);
    ClassDB::bind_method(D_METHOD("_on_slot_selected", "index"), &ImageFilterStackControl::_on_slot_selected);
    ClassDB::bind_method(D_METHOD("_on_export_dir_changed", "text"), &ImageFilterStackControl::_on_export_dir_changed);
    ClassDB::bind_method(D_METHOD("_on_export_fmt_selected", "index"), &ImageFilterStackControl::_on_export_fmt_selected);
    ClassDB::bind_method(D_METHOD("_on_auto_normal_toggled", "pressed"), &ImageFilterStackControl::_on_auto_normal_toggled);
    ClassDB::bind_method(D_METHOD("_on_evaluate_pressed"), &ImageFilterStackControl::_on_evaluate_pressed);
    ClassDB::bind_method(D_METHOD("_on_export_pressed"), &ImageFilterStackControl::_on_export_pressed);

    ADD_SIGNAL(MethodInfo("commit_completed", PropertyInfo(Variant::STRING, "action_name")));
    ADD_SIGNAL(MethodInfo("materializer_exported", PropertyInfo(Variant::DICTIONARY, "manifest")));
}

ImageFilterStackControl::~ImageFilterStackControl() {
    _disconnect_asset();
}

void ImageFilterStackControl::_disconnect_asset() {
    if (asset_.is_valid()) {
        const godot::Callable cb(this, "_on_asset_pipeline_changed");
        if (asset_->is_connected("pipeline_changed", cb)) {
            asset_->disconnect("pipeline_changed", cb);
        }
    }
}

void ImageFilterStackControl::_ready() {
    _build_ui();
    _sync_all_from_asset();
}

void ImageFilterStackControl::_build_ui() {
    if (ui_built_) return;
    ui_built_ = true;

    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);

    auto *split = memnew(godot::HSplitContainer);
    split->set_h_size_flags(SIZE_EXPAND_FILL);
    split->set_v_size_flags(SIZE_EXPAND_FILL);
    split->set_split_offset(330);
    add_child(split);

    auto *left_scroll = memnew(godot::ScrollContainer);
    left_scroll->set_custom_minimum_size(godot::Vector2(310.0f, 0.0f));
    left_scroll->set_v_size_flags(SIZE_EXPAND_FILL);
    split->add_child(left_scroll);

    auto *left_col = memnew(godot::VBoxContainer);
    left_col->set_h_size_flags(SIZE_EXPAND_FILL);
    left_col->add_theme_constant_override("separation", 8);
    left_scroll->add_child(left_col);

    // Section 1: Filter Stack
    auto *stack_sec = tool_ui::create_inspector_section(left_col, "Filter Pipeline Stack", "images.filter_stack.section");

    auto *add_row = memnew(godot::HBoxContainer);
    add_row->add_theme_constant_override("separation", 4);
    stack_sec->add_child(add_row);

    add_op_opt_ = memnew(godot::OptionButton);
    add_op_opt_->set_h_size_flags(SIZE_EXPAND_FILL);
    for (int32_t op = 0; op <= static_cast<int32_t>(ImagePipelineStepResource::OP_EXTRACT_CHANNEL); ++op) {
        add_op_opt_->add_item(
            ImagePipelineStepResource::get_operation_display_name(static_cast<ImagePipelineStepResource::OperationType>(op)),
            op
        );
    }
    add_row->add_child(add_op_opt_);

    add_step_btn_ = tool_ui::create_action_button(
        add_row,
        "+ Add Step",
        "Append a filter step to the image pipeline",
        godot::Callable(this, "_on_add_step_pressed"),
        "images.filter_stack.add_step"
    );

    steps_list_ = memnew(godot::ItemList);
    steps_list_->set_custom_minimum_size(godot::Vector2(0.0f, 140.0f));
    steps_list_->set_h_size_flags(SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(steps_list_, "images.filter_stack.steps_list");
    steps_list_->connect("item_selected", godot::Callable(this, "_on_step_selected"));
    stack_sec->add_child(steps_list_);

    auto *btns_row = memnew(godot::HBoxContainer);
    btns_row->add_theme_constant_override("separation", 4);
    stack_sec->add_child(btns_row);
    tool_ui::create_action_button(btns_row, "Toggle", "Enable/disable selected step", godot::Callable(this, "_on_toggle_step_pressed"));
    tool_ui::create_action_button(btns_row, "Up", "Move selected step earlier", godot::Callable(this, "_on_move_up_pressed"));
    tool_ui::create_action_button(btns_row, "Down", "Move selected step later", godot::Callable(this, "_on_move_down_pressed"));
    tool_ui::create_action_button(btns_row, "Remove", "Remove selected step", godot::Callable(this, "_on_remove_step_pressed"));
    tool_ui::create_action_button(btns_row, "Reset", "Reset step parameters to defaults", godot::Callable(this, "_on_reset_step_pressed"));

    // Section 2: Step Parameters
    params_box_ = tool_ui::create_inspector_section(left_col, "Selected Step Parameters", "images.filter_stack.params");

    // Section 3: Materializer Export
    auto *mat_sec = tool_ui::create_inspector_section(left_col, "Materializer PBR Export", "images.filter_stack.materializer");

    material_set_edit_ = memnew(godot::LineEdit);
    material_set_edit_->connect("text_changed", godot::Callable(this, "_on_material_set_changed"));
    tool_ui::create_labeled_row(mat_sec, "Material Set", material_set_edit_);

    slot_opt_ = memnew(godot::OptionButton);
    slot_opt_->add_item("Albedo", ImageProcessingAssetResource::SLOT_ALBEDO);
    slot_opt_->add_item("Normal", ImageProcessingAssetResource::SLOT_NORMAL);
    slot_opt_->add_item("Height", ImageProcessingAssetResource::SLOT_HEIGHT);
    slot_opt_->add_item("Roughness", ImageProcessingAssetResource::SLOT_ROUGHNESS);
    slot_opt_->add_item("Metallic", ImageProcessingAssetResource::SLOT_METALLIC);
    slot_opt_->add_item("AO", ImageProcessingAssetResource::SLOT_AO);
    slot_opt_->add_item("ORM", ImageProcessingAssetResource::SLOT_ORM);
    slot_opt_->add_item("Mask", ImageProcessingAssetResource::SLOT_MASK);
    slot_opt_->connect("item_selected", godot::Callable(this, "_on_slot_selected"));
    tool_ui::create_labeled_row(mat_sec, "Target Slot", slot_opt_);

    export_dir_edit_ = memnew(godot::LineEdit);
    export_dir_edit_->connect("text_changed", godot::Callable(this, "_on_export_dir_changed"));
    tool_ui::create_labeled_row(mat_sec, "Export Dir", export_dir_edit_);

    export_fmt_opt_ = memnew(godot::OptionButton);
    export_fmt_opt_->add_item("png", 0);
    export_fmt_opt_->add_item("exr", 1);
    export_fmt_opt_->add_item("webp", 2);
    export_fmt_opt_->connect("item_selected", godot::Callable(this, "_on_export_fmt_selected"));
    tool_ui::create_labeled_row(mat_sec, "Format", export_fmt_opt_);

    auto_normal_chk_ = memnew(godot::CheckBox);
    auto_normal_chk_->set_text("Auto-Generate Normal Map");
    auto_normal_chk_->connect("toggled", godot::Callable(this, "_on_auto_normal_toggled"));
    mat_sec->add_child(auto_normal_chk_);

    auto *export_row = memnew(godot::HBoxContainer);
    export_row->add_theme_constant_override("separation", 6);
    mat_sec->add_child(export_row);
    tool_ui::create_action_button(
        export_row,
        "Evaluate",
        "Re-run all enabled pipeline steps",
        godot::Callable(this, "_on_evaluate_pressed")
    );
    tool_ui::create_action_button(
        export_row,
        "Export for Materializer",
        "Write PBR texture set to disk for IdeamMaterials Materializer",
        godot::Callable(this, "_on_export_pressed"),
        "images.filter_stack.export_btn"
    );

    status_lbl_ = memnew(godot::Label);
    status_lbl_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    mat_sec->add_child(status_lbl_);

    // Right Column: Preview Canvas
    preview_ctrl_ = memnew(ImagePreviewCanvasControl);
    split->add_child(preview_ctrl_);
}

godot::PackedStringArray ImageFilterStackControl::get_domain_semantic_tags() const {
    godot::PackedStringArray tags;
    tags.append("images");
    tags.append("filter_stack");
    tags.append("pbr");
    tags.append("materializer");
    return tags;
}

void ImageFilterStackControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    tool_context_ = p_context;
    if (auto *proc = p_asset.is_valid() ? godot::Object::cast_to<ImageProcessingAssetResource>(p_asset.ptr()) : nullptr) {
        set_processing_asset(godot::Ref<ImageProcessingAssetResource>(proc));
    } else {
        set_processing_asset({});
    }
}

void ImageFilterStackControl::set_processing_asset(const godot::Ref<ImageProcessingAssetResource> &p_asset) {
    if (asset_ == p_asset) {
        _sync_all_from_asset();
        return;
    }
    _disconnect_asset();
    asset_               = p_asset;
    selected_step_index_ = -1;
    if (asset_.is_valid()) {
        asset_->connect("pipeline_changed", godot::Callable(this, "_on_asset_pipeline_changed"));
    }
    _sync_all_from_asset();
}

void ImageFilterStackControl::_sync_all_from_asset() {
    if (!ui_built_) return;
    _rebuild_steps_list();
    _rebuild_step_parameters();
    _sync_export_controls();
    evaluate_and_refresh();
}

void ImageFilterStackControl::_rebuild_steps_list() {
    if (!steps_list_) return;
    steps_list_->clear();
    if (asset_.is_null()) {
        selected_step_index_ = -1;
        return;
    }

    const godot::TypedArray<ImagePipelineStepResource> steps = asset_->get_steps();
    for (int64_t i = 0; i < steps.size(); ++i) {
        godot::Ref<ImagePipelineStepResource> s = steps[i];
        if (s.is_null()) continue;
        const godot::String prefix = s->is_enabled() ? "[ON] " : "[OFF] ";
        const int32_t item_idx     = steps_list_->add_item(godot::vformat("%d. %s%s", i + 1, prefix, s->get_step_name()));
        if (!s->is_enabled()) {
            steps_list_->set_item_custom_fg_color(item_idx, godot::Color(0.55f, 0.58f, 0.62f));
        }
    }

    if (steps.is_empty()) {
        selected_step_index_ = -1;
    } else {
        selected_step_index_ = std::clamp<int32_t>(selected_step_index_, 0, static_cast<int32_t>(steps.size()) - 1);
        steps_list_->select(selected_step_index_);
    }
}

void ImageFilterStackControl::_rebuild_step_parameters() {
    if (!params_box_) return;
    // Preserve heading label + separator (first 2 children created by create_inspector_section).
    for (int i = params_box_->get_child_count() - 1; i >= 2; --i) {
        godot::Node *ch = params_box_->get_child(i);
        params_box_->remove_child(ch);
        ch->queue_free();
    }

    if (asset_.is_null()) {
        return;
    }
    const godot::TypedArray<ImagePipelineStepResource> steps = asset_->get_steps();
    if (selected_step_index_ < 0 || selected_step_index_ >= steps.size()) {
        auto *lbl = memnew(godot::Label);
        lbl->set_text("Select a filter step to edit parameters.");
        params_box_->add_child(lbl);
        return;
    }

    godot::Ref<ImagePipelineStepResource> step = steps[selected_step_index_];
    if (step.is_null()) return;

    const godot::Dictionary params = step->get_parameters();
    auto add_float_spin = [&](const char *p_label, const char *p_key, double p_min, double p_max, double p_step, double p_def) {
        auto *sb = memnew(godot::SpinBox);
        sb->set_min(p_min);
        sb->set_max(p_max);
        sb->set_step(p_step);
        sb->set_value_no_signal(static_cast<double>(params.get(p_key, p_def)));
        sb->connect("value_changed", godot::Callable(this, "_on_param_float_changed").bind(godot::String(p_key)));
        tool_ui::create_labeled_row(params_box_, p_label, sb);
    };
    auto add_int_spin = [&](const char *p_label, const char *p_key, int64_t p_min, int64_t p_max, int64_t p_def) {
        auto *sb = memnew(godot::SpinBox);
        sb->set_min(static_cast<double>(p_min));
        sb->set_max(static_cast<double>(p_max));
        sb->set_step(1.0);
        sb->set_value_no_signal(static_cast<double>(static_cast<int64_t>(params.get(p_key, p_def))));
        sb->connect("value_changed", godot::Callable(this, "_on_param_int_changed").bind(godot::String(p_key)));
        tool_ui::create_labeled_row(params_box_, p_label, sb);
    };
    auto add_bool_chk = [&](const char *p_label, const char *p_key, bool p_def) {
        auto *chk = memnew(godot::CheckBox);
        chk->set_text(p_label);
        chk->set_pressed_no_signal(static_cast<bool>(params.get(p_key, p_def)));
        chk->connect("toggled", godot::Callable(this, "_on_param_bool_toggled").bind(godot::String(p_key)));
        params_box_->add_child(chk);
    };

    switch (step->get_operation_type()) {
        case ImagePipelineStepResource::OP_NORMAL_FROM_HEIGHTMAP: {
            add_float_spin("Bump Strength", "bump_strength", 0.0, 64.0, 0.05, 4.0);
            auto *k_opt = memnew(godot::OptionButton);
            k_opt->add_item("Sobel 3x3", 0);
            k_opt->add_item("Scharr 3x3", 1);
            k_opt->select(std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(params.get("kernel_mode", 0))), 0, 1));
            k_opt->connect("item_selected", godot::Callable(this, "_on_param_enum_changed").bind(godot::String("kernel_mode")));
            tool_ui::create_labeled_row(params_box_, "Kernel", k_opt);
            add_bool_chk("Wrap Seamless Borders", "wrap_seamless", true);
            add_bool_chk("Invert Green Y (DX)", "invert_green_y", false);
            break;
        }
        case ImagePipelineStepResource::OP_BILATERAL_DENOISE:
            add_int_spin("Kernel Radius", "kernel_radius", 1, 8, 2);
            add_float_spin("Sigma Spatial", "sigma_spatial", 0.1, 16.0, 0.05, 2.0);
            add_float_spin("Sigma Range", "sigma_range", 0.005, 2.0, 0.005, 0.12);
            break;
        case ImagePipelineStepResource::OP_MORPHOLOGICAL_FILTER: {
            auto *op_opt = memnew(godot::OptionButton);
            op_opt->add_item("Erode", 0);
            op_opt->add_item("Dilate", 1);
            op_opt->add_item("Open", 2);
            op_opt->add_item("Close", 3);
            op_opt->add_item("Gradient", 4);
            op_opt->select(std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(params.get("operation_mode", 0))), 0, 4));
            op_opt->connect("item_selected", godot::Callable(this, "_on_param_enum_changed").bind(godot::String("operation_mode")));
            tool_ui::create_labeled_row(params_box_, "Operation", op_opt);

            auto *shp_opt = memnew(godot::OptionButton);
            shp_opt->add_item("Box", 0);
            shp_opt->add_item("Cross", 1);
            shp_opt->add_item("Disk", 2);
            shp_opt->select(std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(params.get("structuring_shape", 2))), 0, 2));
            shp_opt->connect("item_selected", godot::Callable(this, "_on_param_enum_changed").bind(godot::String("structuring_shape")));
            tool_ui::create_labeled_row(params_box_, "Shape", shp_opt);

            add_int_spin("Radius", "radius", 1, 16, 1);
            break;
        }
        case ImagePipelineStepResource::OP_HISTOGRAM_EQUALIZE:
            add_float_spin("Blend Factor", "blend_factor", 0.0, 1.0, 0.01, 1.0);
            add_float_spin("CLAHE Clip Limit", "clahe_clip_limit", 0.0, 16.0, 0.1, 0.0);
            break;
        case ImagePipelineStepResource::OP_SEAMLESS_TILE_BLEND:
            add_float_spin("Margin Ratio", "blend_margin_ratio", 0.01, 0.5, 0.01, 0.2);
            add_bool_chk("Variance Preserving", "variance_preserving", false);
            break;
        case ImagePipelineStepResource::OP_MIPMAP_DOWNSAMPLE: {
            auto *f_opt = memnew(godot::OptionButton);
            f_opt->add_item("2x2 Box", 0);
            f_opt->add_item("Lanczos-2", 1);
            f_opt->add_item("Max-Pooling", 2);
            f_opt->add_item("Min-Pooling", 3);
            f_opt->select(std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(params.get("filter_mode", 0))), 0, 3));
            f_opt->connect("item_selected", godot::Callable(this, "_on_param_enum_changed").bind(godot::String("filter_mode")));
            tool_ui::create_labeled_row(params_box_, "Filter", f_opt);
            break;
        }
        case ImagePipelineStepResource::OP_SOBEL_GRADIENT: {
            auto *lbl = memnew(godot::Label);
            lbl->set_text("No parameters (evaluates 3x3 Sobel luminance gradient).");
            lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
            params_box_->add_child(lbl);
            break;
        }
        case ImagePipelineStepResource::OP_EXTRACT_CHANNEL: {
            auto *c_opt = memnew(godot::OptionButton);
            c_opt->add_item("Red (0)", 0);
            c_opt->add_item("Green (1)", 1);
            c_opt->add_item("Blue (2)", 2);
            c_opt->add_item("Alpha (3)", 3);
            c_opt->select(std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(params.get("channel", 0))), 0, 3));
            c_opt->connect("item_selected", godot::Callable(this, "_on_param_enum_changed").bind(godot::String("channel")));
            tool_ui::create_labeled_row(params_box_, "Channel", c_opt);
            break;
        }
        default:
            break;
    }
}

void ImageFilterStackControl::_sync_export_controls() {
    if (!ui_built_ || asset_.is_null()) return;
    updating_ui_ = true;
    if (material_set_edit_) {
        material_set_edit_->set_text(asset_->get_material_set_name());
    }
    if (slot_opt_) {
        slot_opt_->select(static_cast<int32_t>(asset_->get_target_slot()));
    }
    if (export_dir_edit_) {
        export_dir_edit_->set_text(asset_->get_export_directory());
    }
    if (export_fmt_opt_) {
        const godot::String fmt = asset_->get_export_format();
        if (fmt == "exr") export_fmt_opt_->select(1);
        else if (fmt == "webp") export_fmt_opt_->select(2);
        else export_fmt_opt_->select(0);
    }
    if (auto_normal_chk_) {
        auto_normal_chk_->set_pressed_no_signal(asset_->get_auto_generate_normal_map());
    }
    updating_ui_ = false;
}

void ImageFilterStackControl::evaluate_and_refresh() {
    if (!preview_ctrl_) return;
    if (asset_.is_null()) {
        preview_ctrl_->set_preview_images({}, {});
        return;
    }
    preview_ctrl_->set_preview_images(asset_->evaluate_pipeline(), asset_->resolve_source_image());
}

godot::Dictionary ImageFilterStackControl::export_for_materializer() {
    godot::Dictionary manifest;
    if (asset_.is_null()) {
        manifest["success"] = false;
        return manifest;
    }

    manifest = asset_->export_for_materializer();
    const bool ok = static_cast<bool>(manifest.get("success", false));
    if (status_lbl_) {
        if (ok) {
            const godot::PackedStringArray saved = manifest.get("saved_files", godot::PackedStringArray());
            status_lbl_->set_text(godot::vformat("Exported %d texture(s) to %s", saved.size(), godot::String(manifest.get("export_directory", ""))));
        } else {
            status_lbl_->set_text("Export failed: assign a valid source texture/image first.");
        }
    }
    if (ok) {
        emit_signal("materializer_exported", manifest);
    }
    return manifest;
}

void ImageFilterStackControl::_commit_step_param(
    const godot::String &p_key,
    const godot::Variant &p_value,
    const godot::String &p_action_label
) {
    if (updating_ui_ || asset_.is_null()) return;
    const godot::TypedArray<ImagePipelineStepResource> steps = asset_->get_steps();
    if (selected_step_index_ < 0 || selected_step_index_ >= steps.size()) return;
    godot::Ref<ImagePipelineStepResource> step = steps[selected_step_index_];
    if (step.is_null()) return;

    godot::Dictionary params = step->get_parameters().duplicate();
    params[p_key]            = p_value;
    step->set_parameters(params);
    if (tool_context_.is_valid()) {
        tool_context_->mark_asset_dirty(asset_, true);
    }
    emit_signal("commit_completed", p_action_label);
}

void ImageFilterStackControl::_on_asset_pipeline_changed() {
    if (!ui_built_) return;
    _rebuild_steps_list();
    _rebuild_step_parameters();
    _sync_export_controls();
    evaluate_and_refresh();
}

void ImageFilterStackControl::_on_add_step_pressed() {
    if (asset_.is_null() || !add_op_opt_) return;
    const auto op = static_cast<ImagePipelineStepResource::OperationType>(
        add_op_opt_->get_item_id(add_op_opt_->get_selected())
    );
    godot::Ref<ImagePipelineStepResource> step;
    step.instantiate();
    step->set_operation_type(op);
    step->reset_default_parameters();
    selected_step_index_ = static_cast<int32_t>(asset_->add_step(step));
    if (tool_context_.is_valid()) {
        tool_context_->mark_asset_dirty(asset_, true);
    }
    emit_signal("commit_completed", "Add Image Filter Step");
}

void ImageFilterStackControl::_on_step_selected(int64_t p_index) {
    selected_step_index_ = static_cast<int32_t>(p_index);
    _rebuild_step_parameters();
}

void ImageFilterStackControl::_on_toggle_step_pressed() {
    if (asset_.is_null()) return;
    const godot::TypedArray<ImagePipelineStepResource> steps = asset_->get_steps();
    if (selected_step_index_ < 0 || selected_step_index_ >= steps.size()) return;
    godot::Ref<ImagePipelineStepResource> step = steps[selected_step_index_];
    if (step.is_null()) return;
    step->set_enabled(!step->is_enabled());
    emit_signal("commit_completed", "Toggle Image Filter Step");
}

void ImageFilterStackControl::_on_move_up_pressed() {
    if (asset_.is_null() || selected_step_index_ <= 0) return;
    if (asset_->move_step(selected_step_index_, selected_step_index_ - 1)) {
        selected_step_index_--;
        emit_signal("commit_completed", "Reorder Image Filter Step");
    }
}

void ImageFilterStackControl::_on_move_down_pressed() {
    if (asset_.is_null()) return;
    const int64_t next = static_cast<int64_t>(selected_step_index_) + 1;
    if (asset_->move_step(selected_step_index_, next)) {
        selected_step_index_++;
        emit_signal("commit_completed", "Reorder Image Filter Step");
    }
}

void ImageFilterStackControl::_on_remove_step_pressed() {
    if (asset_.is_null() || selected_step_index_ < 0) return;
    if (asset_->remove_step(selected_step_index_)) {
        selected_step_index_ = std::max<int32_t>(-1, selected_step_index_ - 1);
        emit_signal("commit_completed", "Remove Image Filter Step");
    }
}

void ImageFilterStackControl::_on_reset_step_pressed() {
    if (asset_.is_null()) return;
    const godot::TypedArray<ImagePipelineStepResource> steps = asset_->get_steps();
    if (selected_step_index_ < 0 || selected_step_index_ >= steps.size()) return;
    godot::Ref<ImagePipelineStepResource> step = steps[selected_step_index_];
    if (step.is_null()) return;
    step->reset_default_parameters();
    emit_signal("commit_completed", "Reset Image Step Parameters");
}

void ImageFilterStackControl::_on_param_float_changed(double p_val, const godot::String &p_key) {
    _commit_step_param(p_key, p_val, godot::String("Edit ") + p_key);
}

void ImageFilterStackControl::_on_param_int_changed(double p_val, const godot::String &p_key) {
    _commit_step_param(p_key, static_cast<int64_t>(p_val), godot::String("Edit ") + p_key);
}

void ImageFilterStackControl::_on_param_enum_changed(int64_t p_index, const godot::String &p_key) {
    _commit_step_param(p_key, p_index, godot::String("Select ") + p_key);
}

void ImageFilterStackControl::_on_param_bool_toggled(bool p_pressed, const godot::String &p_key) {
    _commit_step_param(p_key, p_pressed, godot::String("Toggle ") + p_key);
}

void ImageFilterStackControl::_on_material_set_changed(const godot::String &p_text) {
    if (updating_ui_ || asset_.is_null()) return;
    asset_->set_material_set_name(p_text);
}

void ImageFilterStackControl::_on_slot_selected(int64_t p_index) {
    if (updating_ui_ || asset_.is_null() || !slot_opt_) return;
    asset_->set_target_slot(static_cast<ImageProcessingAssetResource::PbrChannelSlot>(
        slot_opt_->get_item_id(static_cast<int32_t>(p_index))
    ));
}

void ImageFilterStackControl::_on_export_dir_changed(const godot::String &p_text) {
    if (updating_ui_ || asset_.is_null()) return;
    asset_->set_export_directory(p_text);
}

void ImageFilterStackControl::_on_export_fmt_selected(int64_t p_index) {
    if (updating_ui_ || asset_.is_null() || !export_fmt_opt_) return;
    asset_->set_export_format(export_fmt_opt_->get_item_text(static_cast<int32_t>(p_index)));
}

void ImageFilterStackControl::_on_auto_normal_toggled(bool p_pressed) {
    if (updating_ui_ || asset_.is_null()) return;
    asset_->set_auto_generate_normal_map(p_pressed);
}

void ImageFilterStackControl::_on_evaluate_pressed() {
    evaluate_and_refresh();
}

void ImageFilterStackControl::_on_export_pressed() {
    export_for_materializer();
}

} // namespace ideam::godot_ext

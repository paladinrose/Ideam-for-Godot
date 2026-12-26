#include "godot/geometry/ui/vector_graphic_editor_control.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/callable.hpp>
#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#endif

#include <algorithm>

namespace ideam::godot_ext {

namespace {

void scan_editor_fs_if_res(const godot::String &p_path) {
#ifdef TOOLS_ENABLED
    if (p_path.begins_with("res://") && godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint()) {
        if (auto *ei = godot::EditorInterface::get_singleton()) {
            if (auto *efs = ei->get_resource_filesystem()) {
                efs->scan();
            }
        }
    }
#else
    (void)p_path;
#endif
}

} // namespace

VectorGraphicEditorControl::VectorGraphicEditorControl() {
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_v_size_flags(Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(this, "geometry.vector_graphic_editor");
    domain_tool::attach_help_topic(this, godot::StringName("VectorGraphicEditor"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
}

VectorGraphicEditorControl::~VectorGraphicEditorControl() {
    _disconnect_graphic_signals();
    _cleanup_picker();
}

void VectorGraphicEditorControl::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_graphic", "graphic"), &VectorGraphicEditorControl::set_graphic);
    ClassDB::bind_method(D_METHOD("get_graphic"), &VectorGraphicEditorControl::get_graphic);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "graphic", PROPERTY_HINT_RESOURCE_TYPE, "VectorGraphicResource"), "set_graphic", "get_graphic");

    ClassDB::bind_method(D_METHOD("set_palette_budget", "palette"), &VectorGraphicEditorControl::set_palette_budget);
    ClassDB::bind_method(D_METHOD("get_palette_budget"), &VectorGraphicEditorControl::get_palette_budget);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette_budget", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"), "set_palette_budget", "get_palette_budget");

    ClassDB::bind_method(D_METHOD("get_canvas"), &VectorGraphicEditorControl::get_canvas);
    ClassDB::bind_method(D_METHOD("refresh_view"), &VectorGraphicEditorControl::refresh_view);

    ClassDB::bind_method(D_METHOD("_on_graphic_changed"), &VectorGraphicEditorControl::_on_graphic_changed);
    ClassDB::bind_method(D_METHOD("_on_tool_pressed", "tool_id"), &VectorGraphicEditorControl::_on_tool_pressed);
    ClassDB::bind_method(D_METHOD("_on_grid_selected", "idx"), &VectorGraphicEditorControl::_on_grid_selected);
    ClassDB::bind_method(D_METHOD("_on_snap_toggled", "enabled"), &VectorGraphicEditorControl::_on_snap_toggled);
    ClassDB::bind_method(D_METHOD("_on_stroke_width_changed", "val"), &VectorGraphicEditorControl::_on_stroke_width_changed);
    ClassDB::bind_method(D_METHOD("_on_target_mode_pressed", "stroke"), &VectorGraphicEditorControl::_on_target_mode_pressed);
    ClassDB::bind_method(D_METHOD("_on_swatch_pressed", "slot"), &VectorGraphicEditorControl::_on_swatch_pressed);
    ClassDB::bind_method(D_METHOD("_on_no_stroke_pressed"), &VectorGraphicEditorControl::_on_no_stroke_pressed);
    ClassDB::bind_method(D_METHOD("_on_eyedropper_picked", "slot"), &VectorGraphicEditorControl::_on_eyedropper_picked);
    ClassDB::bind_method(D_METHOD("_on_add_mark_pressed"), &VectorGraphicEditorControl::_on_add_mark_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_marks_pressed"), &VectorGraphicEditorControl::_on_clear_marks_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_all_pressed"), &VectorGraphicEditorControl::_on_clear_all_pressed);
    ClassDB::bind_method(D_METHOD("_on_import_svg_pressed"), &VectorGraphicEditorControl::_on_import_svg_pressed);
    ClassDB::bind_method(D_METHOD("_on_export_svg_pressed"), &VectorGraphicEditorControl::_on_export_svg_pressed);
    ClassDB::bind_method(D_METHOD("_on_import_spline_2d_pressed"), &VectorGraphicEditorControl::_on_import_spline_2d_pressed);
    ClassDB::bind_method(D_METHOD("_on_spline_link_changed", "link"), &VectorGraphicEditorControl::_on_spline_link_changed);
    ClassDB::bind_method(D_METHOD("_on_export_png_pressed"), &VectorGraphicEditorControl::_on_export_png_pressed);
    ClassDB::bind_method(D_METHOD("_on_picker_asset_selected", "result"), &VectorGraphicEditorControl::_on_picker_asset_selected);
}

void VectorGraphicEditorControl::_ready() {
    _ensure_ui();
    refresh_view();
}

void VectorGraphicEditorControl::_exit_tree() {
    _disconnect_graphic_signals();
    _cleanup_picker();
}

void VectorGraphicEditorControl::_cleanup_picker() {
    if (asset_picker_id_ != 0u) {
        if (auto *win = godot::Object::cast_to<godot::Window>(godot::ObjectDB::get_instance(godot::ObjectID(asset_picker_id_)))) {
            win->hide();
            win->queue_free();
        }
        asset_picker_id_ = 0u;
    }
}

IdeamAssetPicker *VectorGraphicEditorControl::_get_or_create_picker() {
    auto *picker = asset_picker_id_ != 0u
        ? godot::Object::cast_to<IdeamAssetPicker>(godot::ObjectDB::get_instance(godot::ObjectID(asset_picker_id_)))
        : nullptr;
    if (!picker) {
        picker = memnew(IdeamAssetPicker);
        picker->connect("asset_selected", godot::Callable(this, "_on_picker_asset_selected"));
        if (godot::SceneTree *tree = get_tree()) {
            if (godot::Window *root = tree->get_root()) {
                root->add_child(picker);
            }
        }
        asset_picker_id_ = picker->get_instance_id();
    }
    return picker;
}

godot::PackedStringArray VectorGraphicEditorControl::get_domain_semantic_tags() const {
    return godot::PackedStringArray({"tier1", "2D", "vector", "svg", "icon"});
}

void VectorGraphicEditorControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    tool_context_ = p_context;
    set_graphic(godot::Ref<VectorGraphicResource>(p_asset));
}

void VectorGraphicEditorControl::_connect_graphic_signals() {
    if (graphic_.is_valid()) {
        const godot::Callable cb(this, "_on_graphic_changed");
        if (!graphic_->is_connected("changed", cb)) {
            graphic_->connect("changed", cb);
        }
    }
}

void VectorGraphicEditorControl::_disconnect_graphic_signals() {
    if (graphic_.is_valid()) {
        const godot::Callable cb(this, "_on_graphic_changed");
        if (graphic_->is_connected("changed", cb)) {
            graphic_->disconnect("changed", cb);
        }
    }
}

void VectorGraphicEditorControl::_ensure_ui() {
    if (ui_built_) return;
    ui_built_ = true;

    // 1. Top Grid / Snap / Mark / SVG Bar
    auto *top = memnew(godot::HBoxContainer);
    add_child(top);

    grid_opt_ = memnew(godot::OptionButton);
    grid_opt_->add_item("16x16", 16);
    grid_opt_->add_item("24x24", 24);
    grid_opt_->add_item("32x32", 32);
    grid_opt_->add_item("64x64", 64);
    grid_opt_->connect("item_selected", godot::Callable(this, "_on_grid_selected"));
    top->add_child(grid_opt_);

    snap_btn_ = memnew(godot::Button);
    snap_btn_->set_text("Snap");
    snap_btn_->set_toggle_mode(true);
    snap_btn_->set_pressed_no_signal(true);
    snap_btn_->connect("toggled", godot::Callable(this, "_on_snap_toggled"));
    top->add_child(snap_btn_);

    auto *w_lbl = memnew(godot::Label); w_lbl->set_text("W"); top->add_child(w_lbl);
    stroke_w_spin_ = memnew(godot::SpinBox);
    stroke_w_spin_->set_min(0.25); stroke_w_spin_->set_max(8.0); stroke_w_spin_->set_step(0.25); stroke_w_spin_->set_value(1.0);
    stroke_w_spin_->connect("value_changed", godot::Callable(this, "_on_stroke_width_changed"));
    top->add_child(stroke_w_spin_);

    top->add_child(memnew(godot::VSeparator));

    auto *mark_btn = memnew(godot::Button);
    mark_btn->set_text("+Mark");
    mark_btn->set_tooltip_text("Append a splash surface-mark overlay.");
    mark_btn->connect("pressed", godot::Callable(this, "_on_add_mark_pressed"));
    top->add_child(mark_btn);

    auto *clr_m_btn = memnew(godot::Button);
    clr_m_btn->set_text("Clr M");
    clr_m_btn->set_tooltip_text("Clear overlay surface marks.");
    clr_m_btn->connect("pressed", godot::Callable(this, "_on_clear_marks_pressed"));
    top->add_child(clr_m_btn);

    auto *clr_btn = memnew(godot::Button);
    clr_btn->set_text("Clear");
    clr_btn->connect("pressed", godot::Callable(this, "_on_clear_all_pressed"));
    top->add_child(clr_btn);

    // I/O Action Row (uses unified IdeamAssetPicker modal for Editor + Runtime)
    auto *io_bar = memnew(godot::HBoxContainer);
    add_child(io_bar);

    auto *imp_btn = memnew(godot::Button);
    imp_btn->set_text("Import SVG...");
    imp_btn->connect("pressed", godot::Callable(this, "_on_import_svg_pressed"));
    io_bar->add_child(imp_btn);

    auto *exp_btn = memnew(godot::Button);
    exp_btn->set_text("Export SVG...");
    exp_btn->connect("pressed", godot::Callable(this, "_on_export_svg_pressed"));
    io_bar->add_child(exp_btn);

    io_bar->add_child(memnew(godot::VSeparator));

    png_res_opt_ = memnew(godot::OptionButton);
    png_res_opt_->add_item("64", 64);
    png_res_opt_->add_item("128", 128);
    png_res_opt_->add_item("256", 256);
    png_res_opt_->add_item("512", 512);
    png_res_opt_->add_item("1024", 1024);
    png_res_opt_->select(2); // Default: 256
    io_bar->add_child(png_res_opt_);

    auto *exp_png_btn = memnew(godot::Button);
    exp_png_btn->set_text("Export PNG...");
    exp_png_btn->connect("pressed", godot::Callable(this, "_on_export_png_pressed"));
    io_bar->add_child(exp_png_btn);

    // Spline2D Object Field Row (drag-drop or pick disk/live Spline2DResource)
    auto *spline_bar = memnew(godot::HBoxContainer);
    add_child(spline_bar);

    spline_link_ctrl_ = memnew(IdeamResourceLinkControl);
    spline_link_ctrl_->set_expected_class(godot::StringName("Spline2DResource"));
    spline_link_ctrl_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    spline_link_ctrl_->connect("link_changed", godot::Callable(this, "_on_spline_link_changed"));
    spline_bar->add_child(spline_link_ctrl_);

    auto *imp_sp_btn = memnew(godot::Button);
    imp_sp_btn->set_text("+ Insert");
    imp_sp_btn->set_tooltip_text("Insert the linked Spline2DResource fitted into the current view box.");
    imp_sp_btn->connect("pressed", godot::Callable(this, "_on_import_spline_2d_pressed"));
    spline_bar->add_child(imp_sp_btn);

    // 2. 3-Column Studio Body
    auto *body = memnew(godot::HBoxContainer);
    body->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    body->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(body);

    // Left Tool Strip
    auto *strip = memnew(godot::VBoxContainer);
    body->add_child(strip);
    struct ToolDef { const char *label; int id; const char *tip; };
    static constexpr ToolDef kTools[7] = {
        { "Sel",  VectorIconEditorControl::TOOL_SELECT,           "Select" },
        { "Rect", VectorIconEditorControl::TOOL_RECT,             "Rectangle" },
        { "Circ", VectorIconEditorControl::TOOL_CIRCLE,           "Circle" },
        { "Poly", VectorIconEditorControl::TOOL_POLYGON,          "Polygon (Triangle)" },
        { "Line", VectorIconEditorControl::TOOL_LINE,             "Line Segment" },
        { "Bez",  VectorIconEditorControl::TOOL_QUADRATIC_BEZIER, "Quadratic Bezier" },
        { "Pick", VectorIconEditorControl::TOOL_EYEDROPPER,       "Eyedropper" }
    };
    for (int i = 0; i < 7; ++i) {
        auto *b = memnew(godot::Button);
        b->set_text(kTools[i].label);
        b->set_tooltip_text(kTools[i].tip);
        b->set_toggle_mode(true);
        b->connect("pressed", godot::Callable(this, "_on_tool_pressed").bind(kTools[i].id));
        strip->add_child(b);
        tool_btns_[static_cast<size_t>(i)] = b;
    }

    // Center Canvas
    canvas_ = memnew(VectorIconEditorControl);
    canvas_->set_custom_minimum_size(godot::Vector2(208.0f, 208.0f));
    canvas_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    canvas_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    canvas_->connect("eyedropper_picked", godot::Callable(this, "_on_eyedropper_picked"));
    body->add_child(canvas_);

    // Right Panel (Swatches + Ops/Layers)
    auto *right = memnew(godot::VBoxContainer);
    right->set_custom_minimum_size(godot::Vector2(148.0f, 0.0f));
    body->add_child(right);

    auto *tgt_row = memnew(godot::HBoxContainer);
    right->add_child(tgt_row);
    fill_target_btn_ = memnew(godot::Button);
    fill_target_btn_->set_text("Fill");
    fill_target_btn_->set_toggle_mode(true);
    fill_target_btn_->set_pressed_no_signal(true);
    fill_target_btn_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    fill_target_btn_->connect("pressed", godot::Callable(this, "_on_target_mode_pressed").bind(false));
    tgt_row->add_child(fill_target_btn_);

    stroke_target_btn_ = memnew(godot::Button);
    stroke_target_btn_->set_text("Strk");
    stroke_target_btn_->set_toggle_mode(true);
    stroke_target_btn_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    stroke_target_btn_->connect("pressed", godot::Callable(this, "_on_target_mode_pressed").bind(true));
    tgt_row->add_child(stroke_target_btn_);

    auto *no_strk_btn = memnew(godot::Button);
    no_strk_btn->set_text("No");
    no_strk_btn->set_tooltip_text("Disable stroke (-1)");
    no_strk_btn->connect("pressed", godot::Callable(this, "_on_no_stroke_pressed"));
    tgt_row->add_child(no_strk_btn);

    auto *sw_grid = memnew(godot::GridContainer);
    sw_grid->set_columns(4);
    right->add_child(sw_grid);
    for (int s = 0; s < 8; ++s) {
        auto *sb = memnew(godot::Button);
        sb->set_text(godot::String::num_int64(s));
        sb->set_custom_minimum_size(godot::Vector2(28.0f, 24.0f));
        sb->set_toggle_mode(true);
        sb->connect("pressed", godot::Callable(this, "_on_swatch_pressed").bind(s));
        sw_grid->add_child(sb);
        swatch_btns_[static_cast<size_t>(s)] = sb;
    }

    ops_header_label_ = memnew(godot::Label);
    ops_header_label_->set_text("Ops (0)");
    right->add_child(ops_header_label_);

    auto *ops_scroll = memnew(godot::ScrollContainer);
    ops_scroll->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    ops_scroll->set_custom_minimum_size(godot::Vector2(0.0f, 96.0f));
    right->add_child(ops_scroll);

    ops_box_ = memnew(godot::VBoxContainer);
    ops_box_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    ops_scroll->add_child(ops_box_);

    status_label_ = memnew(godot::Label);
    status_label_->set_text("Ready");
    add_child(status_label_);

    _sync_tool_buttons();
}

void VectorGraphicEditorControl::set_graphic(const godot::Ref<VectorGraphicResource> &p_graphic) {
    if (graphic_ == p_graphic) return;
    _disconnect_graphic_signals();
    graphic_ = p_graphic;
    _connect_graphic_signals();
    if (canvas_ && graphic_.is_valid()) {
        canvas_->set_vector_graphic(graphic_);
    }
    refresh_view();
}

void VectorGraphicEditorControl::set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette) {
    palette_budget_ = p_palette;
    if (canvas_) {
        canvas_->set_palette_budget(palette_budget_);
    } else if (graphic_.is_valid()) {
        graphic_->set_palette_budget(palette_budget_);
        graphic_->resolve_palette_slots(false);
    }
    _sync_swatch_buttons();
}

void VectorGraphicEditorControl::refresh_view() {
    _ensure_ui();
    if (canvas_ && graphic_.is_valid() && canvas_->get_vector_graphic() != graphic_) {
        canvas_->set_vector_graphic(graphic_);
    }
    _sync_tool_buttons();
    _sync_swatch_buttons();
    _rebuild_ops_list();
}

void VectorGraphicEditorControl::_sync_tool_buttons() {
    if (!canvas_) return;
    static constexpr int kIds[7] = {
        VectorIconEditorControl::TOOL_SELECT,
        VectorIconEditorControl::TOOL_RECT,
        VectorIconEditorControl::TOOL_CIRCLE,
        VectorIconEditorControl::TOOL_POLYGON,
        VectorIconEditorControl::TOOL_LINE,
        VectorIconEditorControl::TOOL_QUADRATIC_BEZIER,
        VectorIconEditorControl::TOOL_EYEDROPPER
    };
    const int cur = canvas_->get_active_tool();
    for (int i = 0; i < 7; ++i) {
        if (tool_btns_[static_cast<size_t>(i)]) {
            tool_btns_[static_cast<size_t>(i)]->set_pressed_no_signal(kIds[i] == cur);
        }
    }
}

void VectorGraphicEditorControl::_sync_swatch_buttons() {
    if (!canvas_) return;
    const int active = stroke_target_mode_ ? canvas_->get_active_stroke_slot() : canvas_->get_active_fill_slot();
    for (int s = 0; s < 8; ++s) {
        godot::Button *b = swatch_btns_[static_cast<size_t>(s)];
        if (!b) continue;
        b->set_pressed_no_signal(s == active);
        if (graphic_.is_valid()) {
            const godot::Color c = graphic_->get_style_slot_color(s);
            b->set_self_modulate(godot::Color(c.r * 0.85f + 0.15f, c.g * 0.85f + 0.15f, c.b * 0.85f + 0.15f, 1.0f));
        }
    }
}

void VectorGraphicEditorControl::_rebuild_ops_list() {
    if (!ops_box_ || !ops_header_label_) return;
    while (ops_box_->get_child_count() > 0) {
        godot::Node *ch = ops_box_->get_child(0);
        ops_box_->remove_child(ch);
        ch->queue_free();
    }
    if (graphic_.is_null()) {
        ops_header_label_->set_text("Ops (0)");
        return;
    }
    const godot::TypedArray<godot::Dictionary> ops = graphic_->get_op_summaries();
    ops_header_label_->set_text(godot::vformat("Ops (%d | Δ:%d)", graphic_->get_base_op_count(), graphic_->get_overlay_op_count()));
    for (int i = 0; i < ops.size(); ++i) {
        const godot::Dictionary d = ops[i];
        const bool is_ov = static_cast<bool>(d.get("is_overlay", false));
        auto *lbl = memnew(godot::Label);
        lbl->set_text(godot::vformat(
            "%s #%d %s",
            is_ov ? "[M]" : "[B]",
            static_cast<int>(d.get("index", i)),
            godot::String(d.get("type_name", "Op"))
        ));
        ops_box_->add_child(lbl);
    }
}

void VectorGraphicEditorControl::_on_graphic_changed() {
    ToolRegistry::get_singleton().mark_external_resource_dirty(graphic_);
    if (canvas_) canvas_->queue_redraw();
    _sync_swatch_buttons();
    _rebuild_ops_list();
}

void VectorGraphicEditorControl::_on_tool_pressed(int p_tool_id) {
    if (canvas_) canvas_->set_active_tool(p_tool_id);
    _sync_tool_buttons();
}

void VectorGraphicEditorControl::_on_grid_selected(int p_idx) {
    if (canvas_ && grid_opt_) {
        canvas_->set_grid_size(grid_opt_->get_item_id(p_idx));
    }
}

void VectorGraphicEditorControl::_on_snap_toggled(bool p_enabled) {
    if (canvas_) canvas_->set_snap_enabled(p_enabled);
}

void VectorGraphicEditorControl::_on_stroke_width_changed(double p_val) {
    if (canvas_) canvas_->set_stroke_width(static_cast<float>(p_val));
}

void VectorGraphicEditorControl::_on_target_mode_pressed(bool p_stroke) {
    stroke_target_mode_ = p_stroke;
    if (fill_target_btn_) fill_target_btn_->set_pressed_no_signal(!p_stroke);
    if (stroke_target_btn_) stroke_target_btn_->set_pressed_no_signal(p_stroke);
    _sync_swatch_buttons();
}

void VectorGraphicEditorControl::_on_swatch_pressed(int p_slot) {
    if (!canvas_) return;
    if (stroke_target_mode_) canvas_->set_active_stroke_slot(p_slot);
    else canvas_->set_active_fill_slot(p_slot);
    _sync_swatch_buttons();
}

void VectorGraphicEditorControl::_on_no_stroke_pressed() {
    if (canvas_) canvas_->set_active_stroke_slot(-1);
    _sync_swatch_buttons();
}

void VectorGraphicEditorControl::_on_eyedropper_picked(int /*p_slot*/) {
    _sync_swatch_buttons();
}

void VectorGraphicEditorControl::_on_add_mark_pressed() {
    if (graphic_.is_null() || !canvas_) return;
    const float g = static_cast<float>(canvas_->get_grid_size());
    graphic_->append_surface_mark_splash(godot::Vector2(g * 0.5f, g * 0.5f), g * 0.16f, 42 + graphic_->get_overlay_op_count(), canvas_->get_active_fill_slot(), 0.9f);
}

void VectorGraphicEditorControl::_on_clear_marks_pressed() {
    if (graphic_.is_valid()) graphic_->clear_surface_marks();
}

void VectorGraphicEditorControl::_on_clear_all_pressed() {
    if (graphic_.is_valid()) graphic_->clear_graphic();
}

void VectorGraphicEditorControl::_on_import_svg_pressed() {
    if (graphic_.is_null()) return;
    IdeamAssetPicker *picker = _get_or_create_picker();
    if (!picker) return;
    picker->set_selection_mode(IdeamAssetPicker::SELECT_SINGLE_ASSET);
    picker->set_allowed_resource_classes(godot::PackedStringArray());
    picker->set_allowed_extensions(godot::PackedStringArray({"svg"}));
    picker->set_enabled_sources(
        IdeamAssetPicker::SOURCE_PROJECT_RES |
        IdeamAssetPicker::SOURCE_USER_DATA |
        IdeamAssetPicker::SOURCE_EXTERNAL_OS
    );
    picker->set_default_source(
        (godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint())
            ? IdeamAssetPicker::SOURCE_KIND_PROJECT_RES
            : IdeamAssetPicker::SOURCE_KIND_USER_DATA
    );
    picker->set_root_directory("res://");
    picker->set_context_tag(godot::StringName("import_svg"));
    picker->set_title("Import SVG");
    picker->open_picker();
}

void VectorGraphicEditorControl::_on_export_svg_pressed() {
    if (graphic_.is_null() || !canvas_) return;
    IdeamAssetPicker *picker = _get_or_create_picker();
    if (!picker) return;
    const godot::String cur_base = graphic_->get_path().get_file().get_basename();
    picker->configure_for_save_file(
        cur_base.is_empty() ? godot::String("vector_icon") : cur_base,
        ".svg",
        ".svg",
        godot::StringName("export_svg"),
        "res://"
    );
    picker->set_title("Export SVG");
    picker->open_picker();
}

void VectorGraphicEditorControl::_on_spline_link_changed(const godot::Ref<IdeamResourceLink> &p_link) {
    if (!status_label_) return;
    if (p_link.is_valid() && !p_link->is_empty()) {
        status_label_->set_text("Linked Spline2D — click + Insert to add");
    } else {
        status_label_->set_text("Spline2D link cleared");
    }
}

void VectorGraphicEditorControl::_on_import_spline_2d_pressed() {
    if (graphic_.is_null() || !spline_link_ctrl_ || !canvas_) return;
    const godot::Ref<IdeamResourceLink> link = spline_link_ctrl_->get_link();
    if (link.is_null() || link->is_empty()) {
        if (status_label_) status_label_->set_text("Pick or drop a Spline2DResource first");
        return;
    }
    const godot::Ref<Spline2DResource> sp = link->resolve_as<Spline2DResource>();
    if (sp.is_null()) {
        if (status_label_) status_label_->set_text("Could not resolve linked Spline2DResource");
        return;
    }
    const bool ok = graphic_->add_spline_2d_fitted(
        sp,
        canvas_->get_active_fill_slot(),
        canvas_->get_active_stroke_slot(),
        canvas_->get_stroke_width(),
        true,
        10,
        true
    );
    if (status_label_) status_label_->set_text(ok ? "Inserted fitted Spline2D" : "Spline2D has fewer than 2 points");
    refresh_view();
}

void VectorGraphicEditorControl::_on_export_png_pressed() {
    if (graphic_.is_null()) return;
    IdeamAssetPicker *picker = _get_or_create_picker();
    if (!picker) return;
    const godot::String cur_base = graphic_->get_path().get_file().get_basename();
    picker->configure_for_save_file(
        cur_base.is_empty() ? godot::String("vector_tex") : cur_base,
        ".png",
        ".png",
        godot::StringName("export_png"),
        "res://"
    );
    picker->set_title("Export PNG");
    picker->open_picker();
}

void VectorGraphicEditorControl::_on_picker_asset_selected(const godot::Dictionary &p_result) {
    if (graphic_.is_null()) return;
    const godot::String path = p_result.get("path", godot::String());
    const godot::StringName tag = p_result.get("context_tag", godot::StringName());
    if (path.is_empty()) return;

    if (tag == godot::StringName("import_svg")) {
        const godot::Dictionary rep = graphic_->load_svg_file(path);
        const bool ok = static_cast<bool>(rep.get("ok", false));
        if (status_label_) {
            status_label_->set_text(ok
                ? godot::vformat("Imported SVG (%d ops): %s", static_cast<int>(rep.get("imported_ops", 0)), path.get_file())
                : ("SVG import failed: " + path.get_file()));
        }
        refresh_view();
    } else if (tag == godot::StringName("export_svg") && canvas_) {
        const bool ok = canvas_->export_icon_svg_file(path);
        if (ok) scan_editor_fs_if_res(path);
        if (status_label_) {
            status_label_->set_text(ok ? ("Exported SVG: " + path.get_file()) : "SVG export failed");
        }
    } else if (tag == godot::StringName("export_png")) {
        const int res = png_res_opt_ ? png_res_opt_->get_selected_id() : 256;
        const bool ok = graphic_->export_png_file(path, godot::Vector2i(res, res));
        if (ok) scan_editor_fs_if_res(path);
        if (status_label_) {
            status_label_->set_text(ok
                ? godot::vformat("Exported %dx%d PNG: %s", res, res, path.get_file())
                : ("PNG export failed: " + path.get_file()));
        }
    }
}

} // namespace ideam::godot_ext

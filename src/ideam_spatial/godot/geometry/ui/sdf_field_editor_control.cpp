#include "godot/geometry/ui/sdf_field_editor_control.h"

#include "godot/geometry/sdf_volume_node_3d.h"
#include "godot/geometry/ui/geometry_composer.h"

#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/text_server.hpp>
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

SDFFieldEditorControl::SDFFieldEditorControl() {
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_v_size_flags(Control::SIZE_EXPAND_FILL);
}

SDFFieldEditorControl::~SDFFieldEditorControl() {
    _disconnect_field_signals();
}

void SDFFieldEditorControl::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("layer_selected", PropertyInfo(Variant::INT, "layer_index")));

    ClassDB::bind_method(D_METHOD("set_sdf_field", "field"), &SDFFieldEditorControl::set_sdf_field);
    ClassDB::bind_method(D_METHOD("get_sdf_field"), &SDFFieldEditorControl::get_sdf_field);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "sdf_field", PROPERTY_HINT_RESOURCE_TYPE, "SDFFieldResource"), "set_sdf_field", "get_sdf_field");

    ClassDB::bind_method(D_METHOD("bind_volume_node", "volume_node"), &SDFFieldEditorControl::bind_volume_node);
    ClassDB::bind_method(D_METHOD("set_selected_layer_index", "index"), &SDFFieldEditorControl::set_selected_layer_index);
    ClassDB::bind_method(D_METHOD("get_selected_layer_index"), &SDFFieldEditorControl::get_selected_layer_index);
    ClassDB::bind_method(D_METHOD("refresh_view"), &SDFFieldEditorControl::refresh_view);

    ClassDB::bind_method(D_METHOD("_rebuild_layer_list"), &SDFFieldEditorControl::_rebuild_layer_list);
    ClassDB::bind_method(D_METHOD("_on_field_changed"), &SDFFieldEditorControl::_on_field_changed);
    ClassDB::bind_method(D_METHOD("_on_volume_layer_changed", "layer_index"), &SDFFieldEditorControl::_on_volume_layer_changed);
    ClassDB::bind_method(D_METHOD("_on_quick_add", "kind"), &SDFFieldEditorControl::_on_quick_add);
    ClassDB::bind_method(D_METHOD("_on_add_more_id_pressed", "id"), &SDFFieldEditorControl::_on_add_more_id_pressed);
    ClassDB::bind_method(D_METHOD("_on_row_visibility_toggled", "pressed", "index"), &SDFFieldEditorControl::_on_row_visibility_toggled);
    ClassDB::bind_method(D_METHOD("_on_row_combine_cycled", "index"), &SDFFieldEditorControl::_on_row_combine_cycled);
    ClassDB::bind_method(D_METHOD("_on_row_selected", "index"), &SDFFieldEditorControl::_on_row_selected);
    ClassDB::bind_method(D_METHOD("_on_row_move", "index", "delta"), &SDFFieldEditorControl::_on_row_move);
    ClassDB::bind_method(D_METHOD("_on_row_duplicate", "index"), &SDFFieldEditorControl::_on_row_duplicate);
    ClassDB::bind_method(D_METHOD("_on_row_delete", "index"), &SDFFieldEditorControl::_on_row_delete);
    ClassDB::bind_method(D_METHOD("_on_inspector_value_changed", "val"), &SDFFieldEditorControl::_on_inspector_value_changed);
    ClassDB::bind_method(D_METHOD("_on_inspector_int_selected", "idx"), &SDFFieldEditorControl::_on_inspector_int_selected);
    ClassDB::bind_method(D_METHOD("_on_inspector_text_submitted", "text"), &SDFFieldEditorControl::_on_inspector_text_submitted);
    ClassDB::bind_method(D_METHOD("_on_inspector_bool_toggled", "pressed"), &SDFFieldEditorControl::_on_inspector_bool_toggled);
    ClassDB::bind_method(D_METHOD("_on_source_link_changed", "link"), &SDFFieldEditorControl::_on_source_link_changed);
    ClassDB::bind_method(D_METHOD("_on_lathe_preset_pressed", "preset_name"), &SDFFieldEditorControl::_on_lathe_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_edit_source_spline_pressed"), &SDFFieldEditorControl::_on_edit_source_spline_pressed);
    ClassDB::bind_method(D_METHOD("_on_deltas_toggle"), &SDFFieldEditorControl::_on_deltas_toggle);
    ClassDB::bind_method(D_METHOD("_on_bake_deltas"), &SDFFieldEditorControl::_on_bake_deltas);
    ClassDB::bind_method(D_METHOD("_on_clear_deltas"), &SDFFieldEditorControl::_on_clear_deltas);
}

void SDFFieldEditorControl::_ready() {
    _ensure_ui();
    refresh_view();
}

void SDFFieldEditorControl::_exit_tree() {
    _disconnect_field_signals();
    if (bound_volume_id_ != 0u) {
        if (auto *old_vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(bound_volume_id_))) {
            const godot::Callable cb(this, "_on_volume_layer_changed");
            if (old_vol->is_connected("selected_layer_changed", cb)) {
                old_vol->disconnect("selected_layer_changed", cb);
            }
        }
        bound_volume_id_ = 0u;
    }
}

godot::PackedStringArray SDFFieldEditorControl::get_domain_semantic_tags() const {
    return godot::PackedStringArray({"geometry", "sdf", "csg", "layers", "sculpt"});
}

void SDFFieldEditorControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    tool_context_ = p_context;
    set_sdf_field(godot::Ref<SDFFieldResource>(p_asset));
}

godot::SpinBox *SDFFieldEditorControl::_make_spin(double p_min, double p_max, double p_step, double p_val) {
    auto *sb = memnew(godot::SpinBox);
    sb->set_min(p_min);
    sb->set_max(p_max);
    sb->set_step(p_step);
    sb->set_allow_greater(true);
    sb->set_allow_lesser(true);
    sb->set_value(p_val);
    sb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    return sb;
}

godot::String SDFFieldEditorControl::_combine_badge(int p_combine) {
    switch (p_combine) {
        case SDFFieldResource::COMBINE_UNION:               return "+";
        case SDFFieldResource::COMBINE_SUBTRACTION:         return "-";
        case SDFFieldResource::COMBINE_INTERSECTION:        return "∩";
        case SDFFieldResource::COMBINE_XOR:                 return "^";
        case SDFFieldResource::COMBINE_SMOOTH_UNION:        return "~+";
        case SDFFieldResource::COMBINE_SMOOTH_SUBTRACTION:  return "~-";
        case SDFFieldResource::COMBINE_SMOOTH_INTERSECTION: return "~∩";
        default:                                            return "+";
    }
}

godot::Color SDFFieldEditorControl::_style_slot_color(int p_slot) {
    static constexpr godot::Color kSlots[8] = {
        godot::Color(0.82f, 0.78f, 0.72f, 1.0f),
        godot::Color(0.45f, 0.56f, 0.64f, 1.0f),
        godot::Color(0.70f, 0.42f, 0.34f, 1.0f),
        godot::Color(0.32f, 0.62f, 0.48f, 1.0f),
        godot::Color(0.62f, 0.54f, 0.68f, 1.0f),
        godot::Color(0.76f, 0.66f, 0.36f, 1.0f),
        godot::Color(0.38f, 0.40f, 0.44f, 1.0f),
        godot::Color(0.86f, 0.48f, 0.52f, 1.0f)
    };
    return kSlots[std::clamp(p_slot, 0, 7)];
}

godot::String SDFFieldEditorControl::_kind_short_label(int p_kind) {
    switch (p_kind) {
        case SDFFieldResource::LAYER_SPHERE:                return "Sph";
        case SDFFieldResource::LAYER_BOX:                   return "Box";
        case SDFFieldResource::LAYER_ROUNDED_BOX:           return "RBox";
        case SDFFieldResource::LAYER_CAPSULE:               return "Cap";
        case SDFFieldResource::LAYER_CYLINDER:              return "Cyl";
        case SDFFieldResource::LAYER_TORUS:                 return "Tor";
        case SDFFieldResource::LAYER_ELLIPSOID:             return "Ell";
        case SDFFieldResource::LAYER_DOMAIN_MIRROR:         return "Mir";
        case SDFFieldResource::LAYER_DOMAIN_REPEAT:         return "Rep";
        case SDFFieldResource::LAYER_UNARY_SHELL:           return "Shl";
        case SDFFieldResource::LAYER_SOURCE_FORM_SCAFFOLD:  return "Frm";
        case SDFFieldResource::LAYER_SOURCE_BLUEPRINT:      return "Blp";
        case SDFFieldResource::LAYER_SOURCE_SPLINE_3D:      return "Spl";
        case SDFFieldResource::LAYER_SOURCE_VECTOR_GRAPHIC: return "Vec";
        case SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE:   return "Lth";
        default:                                            return "Lay";
    }
}

void SDFFieldEditorControl::_ensure_ui() {
    if (ui_built_) {
        return;
    }
    ui_built_ = true;

    // 1. Quick-add & stats bar
    auto *top_bar = memnew(godot::HBoxContainer);
    add_child(top_bar);

    auto *add_sph = memnew(godot::Button);
    add_sph->set_text("+ Sph");
    add_sph->set_tooltip_text("Add Sphere layer");
    add_sph->connect("pressed", godot::Callable(this, "_on_quick_add").bind(static_cast<int>(SDFFieldResource::LAYER_SPHERE)));
    top_bar->add_child(add_sph);

    auto *add_box = memnew(godot::Button);
    add_box->set_text("+ Box");
    add_box->set_tooltip_text("Add Box layer");
    add_box->connect("pressed", godot::Callable(this, "_on_quick_add").bind(static_cast<int>(SDFFieldResource::LAYER_BOX)));
    top_bar->add_child(add_box);

    auto *add_cap = memnew(godot::Button);
    add_cap->set_text("+ Cap");
    add_cap->set_tooltip_text("Add Capsule layer");
    add_cap->connect("pressed", godot::Callable(this, "_on_quick_add").bind(static_cast<int>(SDFFieldResource::LAYER_CAPSULE)));
    top_bar->add_child(add_cap);

    auto *add_lathe = memnew(godot::Button);
    add_lathe->set_text("+ Lathe");
    add_lathe->set_tooltip_text("Add revolved Spline Lathe layer (Flask preset)");
    add_lathe->connect("pressed", godot::Callable(this, "_on_quick_add").bind(static_cast<int>(SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE)));
    top_bar->add_child(add_lathe);

    add_more_btn_ = memnew(godot::MenuButton);
    add_more_btn_->set_text("+ More");
    auto *popup = add_more_btn_->get_popup();
    popup->add_item("Rounded Box", SDFFieldResource::LAYER_ROUNDED_BOX);
    popup->add_item("Cylinder", SDFFieldResource::LAYER_CYLINDER);
    popup->add_item("Torus", SDFFieldResource::LAYER_TORUS);
    popup->add_item("Ellipsoid", SDFFieldResource::LAYER_ELLIPSOID);
    popup->add_separator();
    popup->add_item("Mirror Fold", SDFFieldResource::LAYER_DOMAIN_MIRROR);
    popup->add_item("Repeat 3D", SDFFieldResource::LAYER_DOMAIN_REPEAT);
    popup->add_item("Shell (Onion)", SDFFieldResource::LAYER_UNARY_SHELL);
    popup->add_separator();
    popup->add_item("FormScaffold Emitter", SDFFieldResource::LAYER_SOURCE_FORM_SCAFFOLD);
    popup->add_item("Blueprint Emitter", SDFFieldResource::LAYER_SOURCE_BLUEPRINT);
    popup->add_item("Spline3D Emitter", SDFFieldResource::LAYER_SOURCE_SPLINE_3D);
    popup->add_item("VectorGraphic Emitter", SDFFieldResource::LAYER_SOURCE_VECTOR_GRAPHIC);
    popup->add_item("Spline Lathe", SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE);
    popup->connect("id_pressed", godot::Callable(this, "_on_add_more_id_pressed"));
    top_bar->add_child(add_more_btn_);

    stats_label_ = memnew(godot::Label);
    stats_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    stats_label_->set_horizontal_alignment(godot::HORIZONTAL_ALIGNMENT_RIGHT);
    stats_label_->set_text("Base: 0 | Δ: 0");
    top_bar->add_child(stats_label_);

    // 2. Layer Stack Scroll List
    layer_scroll_ = memnew(godot::ScrollContainer);
    layer_scroll_->set_custom_minimum_size(godot::Vector2(0.0f, 140.0f));
    layer_scroll_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    layer_scroll_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(layer_scroll_);

    layer_list_box_ = memnew(godot::VBoxContainer);
    layer_list_box_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    layer_scroll_->add_child(layer_list_box_);

    // 3. Contextual Mini-Inspector
    inspector_panel_ = memnew(godot::PanelContainer);
    inspector_panel_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    inspector_panel_->set_visible(false);
    add_child(inspector_panel_);

    auto *ins_vb = memnew(godot::VBoxContainer);
    inspector_panel_->add_child(ins_vb);

    auto *name_row = memnew(godot::HBoxContainer);
    ins_vb->add_child(name_row);
    auto *name_lbl = memnew(godot::Label);
    name_lbl->set_text("Layer");
    name_row->add_child(name_lbl);
    name_edit_ = memnew(godot::LineEdit);
    name_edit_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    name_edit_->connect("text_submitted", godot::Callable(this, "_on_inspector_text_submitted"));
    name_row->add_child(name_edit_);

    auto *comb_row = memnew(godot::HBoxContainer);
    ins_vb->add_child(comb_row);
    combine_opt_ = memnew(godot::OptionButton);
    combine_opt_->add_item("Add (Union)", SDFFieldResource::COMBINE_UNION);
    combine_opt_->add_item("Carve (Subtract)", SDFFieldResource::COMBINE_SUBTRACTION);
    combine_opt_->add_item("Intersect", SDFFieldResource::COMBINE_INTERSECTION);
    combine_opt_->add_item("XOR", SDFFieldResource::COMBINE_XOR);
    combine_opt_->add_item("Smooth Add", SDFFieldResource::COMBINE_SMOOTH_UNION);
    combine_opt_->add_item("Smooth Carve", SDFFieldResource::COMBINE_SMOOTH_SUBTRACTION);
    combine_opt_->add_item("Smooth Intersect", SDFFieldResource::COMBINE_SMOOTH_INTERSECTION);
    combine_opt_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    combine_opt_->connect("item_selected", godot::Callable(this, "_on_inspector_int_selected"));
    comb_row->add_child(combine_opt_);

    auto *k_lbl = memnew(godot::Label);
    k_lbl->set_text("k:");
    comb_row->add_child(k_lbl);
    smooth_k_spin_ = _make_spin(0.0, 1.5, 0.01, 0.05);
    smooth_k_spin_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    comb_row->add_child(smooth_k_spin_);

    style_slot_opt_ = memnew(godot::OptionButton);
    for (int s = 0; s < 8; ++s) {
        style_slot_opt_->add_item(godot::vformat("Slot %d", s), s);
    }
    style_slot_opt_->connect("item_selected", godot::Callable(this, "_on_inspector_int_selected"));
    comb_row->add_child(style_slot_opt_);

    auto *pos_row = memnew(godot::HBoxContainer);
    ins_vb->add_child(pos_row);
    auto *pos_lbl = memnew(godot::Label);
    pos_lbl->set_text("Pos");
    pos_lbl->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    pos_row->add_child(pos_lbl);
    pos_x_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    pos_y_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    pos_z_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    pos_x_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    pos_y_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    pos_z_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    pos_row->add_child(pos_x_); pos_row->add_child(pos_y_); pos_row->add_child(pos_z_);

    auto *rot_row = memnew(godot::HBoxContainer);
    ins_vb->add_child(rot_row);
    auto *rot_lbl = memnew(godot::Label);
    rot_lbl->set_text("Rot");
    rot_lbl->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    rot_row->add_child(rot_lbl);
    rot_x_ = _make_spin(-180.0, 180.0, 1.0, 0.0);
    rot_y_ = _make_spin(-180.0, 180.0, 1.0, 0.0);
    rot_z_ = _make_spin(-180.0, 180.0, 1.0, 0.0);
    rot_x_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    rot_y_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    rot_z_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    rot_row->add_child(rot_x_); rot_row->add_child(rot_y_); rot_row->add_child(rot_z_);

    radius_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(radius_row_);
    radius_label_ = memnew(godot::Label);
    radius_label_->set_text("Rad");
    radius_label_->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    radius_row_->add_child(radius_label_);
    radius_spin_ = _make_spin(0.01, 10.0, 0.02, 0.5);
    radius_spin_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    radius_row_->add_child(radius_spin_);

    sec_radius_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(sec_radius_row_);
    sec_radius_label_ = memnew(godot::Label);
    sec_radius_label_->set_text("Rnd");
    sec_radius_label_->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    sec_radius_row_->add_child(sec_radius_label_);
    sec_radius_spin_ = _make_spin(0.0, 2.0, 0.01, 0.05);
    sec_radius_spin_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    sec_radius_row_->add_child(sec_radius_spin_);

    size_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(size_row_);
    size_label_ = memnew(godot::Label);
    size_label_->set_text("Size");
    size_label_->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    size_row_->add_child(size_label_);
    size_x_ = _make_spin(0.01, 20.0, 0.02, 0.5);
    size_y_ = _make_spin(0.01, 20.0, 0.02, 0.5);
    size_z_ = _make_spin(0.01, 20.0, 0.02, 0.5);
    size_x_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    size_y_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    size_z_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    size_row_->add_child(size_x_); size_row_->add_child(size_y_); size_row_->add_child(size_z_);

    cap_a_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(cap_a_row_);
    auto *pa_lbl = memnew(godot::Label); pa_lbl->set_text("Pt A"); pa_lbl->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    cap_a_row_->add_child(pa_lbl);
    cap_ax_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    cap_ay_ = _make_spin(-20.0, 20.0, 0.05, -0.35);
    cap_az_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    cap_ax_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    cap_ay_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    cap_az_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    cap_a_row_->add_child(cap_ax_); cap_a_row_->add_child(cap_ay_); cap_a_row_->add_child(cap_az_);

    cap_b_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(cap_b_row_);
    auto *pb_lbl = memnew(godot::Label); pb_lbl->set_text("Pt B"); pb_lbl->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    cap_b_row_->add_child(pb_lbl);
    cap_bx_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    cap_by_ = _make_spin(-20.0, 20.0, 0.05, 0.35);
    cap_bz_ = _make_spin(-20.0, 20.0, 0.05, 0.0);
    cap_bx_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    cap_by_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    cap_bz_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    cap_b_row_->add_child(cap_bx_); cap_b_row_->add_child(cap_by_); cap_b_row_->add_child(cap_bz_);

    mirror_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(mirror_row_);
    auto *m_lbl = memnew(godot::Label); m_lbl->set_text("Mir"); m_lbl->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    mirror_row_->add_child(m_lbl);
    mirror_x_cb_ = memnew(godot::CheckBox); mirror_x_cb_->set_text("X");
    mirror_y_cb_ = memnew(godot::CheckBox); mirror_y_cb_->set_text("Y");
    mirror_z_cb_ = memnew(godot::CheckBox); mirror_z_cb_->set_text("Z");
    mirror_x_cb_->connect("toggled", godot::Callable(this, "_on_inspector_bool_toggled"));
    mirror_y_cb_->connect("toggled", godot::Callable(this, "_on_inspector_bool_toggled"));
    mirror_z_cb_->connect("toggled", godot::Callable(this, "_on_inspector_bool_toggled"));
    mirror_row_->add_child(mirror_x_cb_); mirror_row_->add_child(mirror_y_cb_); mirror_row_->add_child(mirror_z_cb_);

    source_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(source_row_);
    auto *src_lbl = memnew(godot::Label); src_lbl->set_text("Src"); src_lbl->set_custom_minimum_size(godot::Vector2(36.0f, 0.0f));
    source_row_->add_child(src_lbl);
    source_link_ctrl_ = memnew(IdeamResourceLinkControl);
    source_link_ctrl_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    source_link_ctrl_->connect("link_changed", godot::Callable(this, "_on_source_link_changed"));
    source_row_->add_child(source_link_ctrl_);

    // Lathe controls (shown only for LAYER_SOURCE_SPLINE_LATHE)
    lathe_preset_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(lathe_preset_row_);
    for (const char *preset : {"Flask", "Cauldron", "Chalice", "Bottle"}) {
        auto *pb = memnew(godot::Button);
        pb->set_text(preset);
        pb->connect("pressed", godot::Callable(this, "_on_lathe_preset_pressed").bind(godot::String(preset).to_lower()));
        lathe_preset_row_->add_child(pb);
    }
    auto *edit_sp_btn = memnew(godot::Button);
    edit_sp_btn->set_text("Edit Spline");
    edit_sp_btn->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    edit_sp_btn->connect("pressed", godot::Callable(this, "_on_edit_source_spline_pressed"));
    lathe_preset_row_->add_child(edit_sp_btn);

    lathe_opts_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(lathe_opts_row_);
    lathe_closed_cb_ = memnew(godot::CheckBox);
    lathe_closed_cb_->set_text("Solid");
    lathe_closed_cb_->connect("toggled", godot::Callable(this, "_on_inspector_bool_toggled"));
    lathe_opts_row_->add_child(lathe_closed_cb_);
    auto *ax_lbl = memnew(godot::Label);
    ax_lbl->set_text("Axis");
    lathe_opts_row_->add_child(ax_lbl);
    lathe_axis_opt_ = memnew(godot::OptionButton);
    lathe_axis_opt_->add_item("Y", 0);
    lathe_axis_opt_->add_item("X", 1);
    lathe_axis_opt_->add_item("Z", 2);
    lathe_axis_opt_->connect("item_selected", godot::Callable(this, "_on_inspector_int_selected"));
    lathe_opts_row_->add_child(lathe_axis_opt_);
    auto *sub_lbl = memnew(godot::Label);
    sub_lbl->set_text("Sub");
    lathe_opts_row_->add_child(sub_lbl);
    lathe_subdiv_spin_ = _make_spin(2.0, 16.0, 1.0, 6.0);
    lathe_subdiv_spin_->set_allow_greater(false);
    lathe_subdiv_spin_->set_allow_lesser(false);
    lathe_subdiv_spin_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    lathe_opts_row_->add_child(lathe_subdiv_spin_);

    lathe_flute_row_ = memnew(godot::HBoxContainer);
    ins_vb->add_child(lathe_flute_row_);
    auto *fc_lbl = memnew(godot::Label);
    fc_lbl->set_text("Flutes");
    lathe_flute_row_->add_child(fc_lbl);
    lathe_flute_count_spin_ = _make_spin(0.0, 24.0, 1.0, 0.0);
    lathe_flute_count_spin_->set_allow_greater(false);
    lathe_flute_count_spin_->set_allow_lesser(false);
    lathe_flute_count_spin_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    lathe_flute_row_->add_child(lathe_flute_count_spin_);
    auto *fd_lbl = memnew(godot::Label);
    fd_lbl->set_text("Depth");
    lathe_flute_row_->add_child(fd_lbl);
    lathe_flute_depth_spin_ = _make_spin(0.0, 0.15, 0.005, 0.0);
    lathe_flute_depth_spin_->set_allow_greater(true);
    lathe_flute_depth_spin_->set_allow_lesser(true);
    lathe_flute_depth_spin_->connect("value_changed", godot::Callable(this, "_on_inspector_value_changed"));
    lathe_flute_row_->add_child(lathe_flute_depth_spin_);

    // 4. Live Runtime Deltas Drawer
    deltas_toggle_btn_ = memnew(godot::Button);
    deltas_toggle_btn_->set_text("▾ Live Runtime Deltas");
    deltas_toggle_btn_->set_text_alignment(godot::HORIZONTAL_ALIGNMENT_LEFT);
    deltas_toggle_btn_->connect("pressed", godot::Callable(this, "_on_deltas_toggle"));
    add_child(deltas_toggle_btn_);

    deltas_body_ = memnew(godot::HBoxContainer);
    add_child(deltas_body_);
    deltas_info_label_ = memnew(godot::Label);
    deltas_info_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    deltas_info_label_->set_text("0 delta ops");
    deltas_body_->add_child(deltas_info_label_);

    auto *bake_deltas_btn = memnew(godot::Button);
    bake_deltas_btn->set_text("Bake to Base");
    bake_deltas_btn->connect("pressed", godot::Callable(this, "_on_bake_deltas"));
    deltas_body_->add_child(bake_deltas_btn);

    auto *clear_deltas_btn = memnew(godot::Button);
    clear_deltas_btn->set_text("Clear Δ");
    clear_deltas_btn->connect("pressed", godot::Callable(this, "_on_clear_deltas"));
    deltas_body_->add_child(clear_deltas_btn);
}

void SDFFieldEditorControl::_connect_field_signals() {
    if (sdf_field_.is_valid()) {
        const godot::Callable cb(this, "_on_field_changed");
        if (!sdf_field_->is_connected("changed", cb)) {
            sdf_field_->connect("changed", cb);
        }
    }
}

void SDFFieldEditorControl::_disconnect_field_signals() {
    if (sdf_field_.is_valid()) {
        const godot::Callable cb(this, "_on_field_changed");
        if (sdf_field_->is_connected("changed", cb)) {
            sdf_field_->disconnect("changed", cb);
        }
    }
}

void SDFFieldEditorControl::set_sdf_field(const godot::Ref<SDFFieldResource> &p_field) {
    if (sdf_field_ == p_field) {
        return;
    }
    _disconnect_field_signals();
    sdf_field_ = p_field;
    _connect_field_signals();
    selected_layer_index_ = (sdf_field_.is_valid() && sdf_field_->get_layer_count() > 0) ? 0 : -1;
    refresh_view();
}

void SDFFieldEditorControl::bind_volume_node(godot::Object *p_volume_node) {
    if (bound_volume_id_ != 0u) {
        if (auto *old_vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(bound_volume_id_))) {
            const godot::Callable cb(this, "_on_volume_layer_changed");
            if (old_vol->is_connected("selected_layer_changed", cb)) {
                old_vol->disconnect("selected_layer_changed", cb);
            }
        }
    }
    bound_volume_id_ = 0u;
    if (auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_volume_node)) {
        bound_volume_id_ = vol->get_instance_id();
        const godot::Callable cb(this, "_on_volume_layer_changed");
        if (!vol->is_connected("selected_layer_changed", cb)) {
            vol->connect("selected_layer_changed", cb);
        }
        set_sdf_field(vol->get_sdf_field());
        selected_layer_index_ = vol->get_selected_layer_index();
        refresh_view();
    }
}

void SDFFieldEditorControl::set_selected_layer_index(int p_index) {
    const int max_idx = sdf_field_.is_valid() ? (sdf_field_->get_layer_count() - 1) : -1;
    const int clamped = (p_index < 0 || max_idx < 0) ? -1 : std::clamp(p_index, 0, max_idx);
    if (selected_layer_index_ == clamped) {
        return;
    }
    selected_layer_index_ = clamped;
    if (bound_volume_id_ != 0u) {
        if (auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(bound_volume_id_))) {
            if (vol->get_selected_layer_index() != clamped) {
                vol->set_selected_layer_index(clamped);
            }
        }
    }
    emit_signal("layer_selected", selected_layer_index_);
    _queue_rebuild();
    _sync_mini_inspector();
}

void SDFFieldEditorControl::refresh_view() {
    _ensure_ui();
    _rebuild_layer_list();
    _sync_mini_inspector();
    _sync_stats_and_deltas();
}

void SDFFieldEditorControl::_queue_rebuild() {
    if (!rebuild_queued_) {
        rebuild_queued_ = true;
        call_deferred("_rebuild_layer_list");
    }
}

void SDFFieldEditorControl::_on_field_changed() {
    if (syncing_ui_) {
        _sync_stats_and_deltas();
        return;
    }
    _queue_rebuild();
    _sync_mini_inspector();
    _sync_stats_and_deltas();
}

void SDFFieldEditorControl::_on_volume_layer_changed(int p_layer_index) {
    if (selected_layer_index_ != p_layer_index) {
        selected_layer_index_ = p_layer_index;
        _queue_rebuild();
        _sync_mini_inspector();
    }
}

void SDFFieldEditorControl::_rebuild_layer_list() {
    rebuild_queued_ = false;
    _ensure_ui();
    if (!layer_list_box_) {
        return;
    }
    while (layer_list_box_->get_child_count() > 0) {
        godot::Node *child = layer_list_box_->get_child(0);
        layer_list_box_->remove_child(child);
        child->queue_free();
    }

    if (sdf_field_.is_null()) {
        auto *lbl = memnew(godot::Label);
        lbl->set_text("No SDFFieldResource assigned.");
        layer_list_box_->add_child(lbl);
        return;
    }

    const int count = sdf_field_->get_layer_count();
    if (count == 0) {
        auto *lbl = memnew(godot::Label);
        lbl->set_text("No layers yet. Click + Sph / + Box / + Cap above to build visually.");
        lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
        layer_list_box_->add_child(lbl);
        return;
    }

    if (selected_layer_index_ >= count) {
        selected_layer_index_ = count - 1;
    }

    for (int i = 0; i < count; ++i) {
        const godot::Dictionary layer = sdf_field_->get_layer(i);
        const bool vis     = static_cast<bool>(layer["visible"]);
        const int kind     = static_cast<int>(layer["kind"]);
        const int combine  = static_cast<int>(layer["combine"]);
        const float sk     = static_cast<float>(layer["smooth_k"]);
        const int slot     = static_cast<int>(layer["style_slot"]);
        const godot::String name(layer["name"]);

        auto *row = memnew(godot::HBoxContainer);
        row->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        layer_list_box_->add_child(row);

        auto *eye_btn = memnew(godot::Button);
        eye_btn->set_toggle_mode(true);
        eye_btn->set_pressed_no_signal(vis);
        eye_btn->set_text(vis ? "V" : "H");
        eye_btn->set_tooltip_text("Toggle layer visibility");
        eye_btn->connect("toggled", godot::Callable(this, "_on_row_visibility_toggled").bind(i));
        row->add_child(eye_btn);

        auto *comb_btn = memnew(godot::Button);
        comb_btn->set_text(_combine_badge(combine));
        comb_btn->set_custom_minimum_size(godot::Vector2(28.0f, 0.0f));
        comb_btn->set_tooltip_text("Cycle CSG combine mode");
        comb_btn->connect("pressed", godot::Callable(this, "_on_row_combine_cycled").bind(i));
        row->add_child(comb_btn);

        auto *swatch = memnew(godot::ColorRect);
        swatch->set_custom_minimum_size(godot::Vector2(12.0f, 12.0f));
        swatch->set_color(_style_slot_color(slot));
        swatch->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
        row->add_child(swatch);

        auto *sel_btn = memnew(godot::Button);
        sel_btn->set_toggle_mode(true);
        sel_btn->set_pressed_no_signal(i == selected_layer_index_);
        sel_btn->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        sel_btn->set_text_alignment(godot::HORIZONTAL_ALIGNMENT_LEFT);
        const bool is_smooth = (combine >= SDFFieldResource::COMBINE_SMOOTH_UNION);
        sel_btn->set_text(is_smooth
            ? godot::vformat("[%s] %s  [k=%.2f]", _kind_short_label(kind), name, sk)
            : godot::vformat("[%s] %s", _kind_short_label(kind), name));
        sel_btn->connect("pressed", godot::Callable(this, "_on_row_selected").bind(i));
        row->add_child(sel_btn);

        auto *up_btn = memnew(godot::Button);
        up_btn->set_text("▲");
        up_btn->set_disabled(i == 0);
        up_btn->connect("pressed", godot::Callable(this, "_on_row_move").bind(i, -1));
        row->add_child(up_btn);

        auto *dn_btn = memnew(godot::Button);
        dn_btn->set_text("▼");
        dn_btn->set_disabled(i == count - 1);
        dn_btn->connect("pressed", godot::Callable(this, "_on_row_move").bind(i, 1));
        row->add_child(dn_btn);

        auto *dup_btn = memnew(godot::Button);
        dup_btn->set_text("D");
        dup_btn->set_tooltip_text("Duplicate layer");
        dup_btn->connect("pressed", godot::Callable(this, "_on_row_duplicate").bind(i));
        row->add_child(dup_btn);

        auto *del_btn = memnew(godot::Button);
        del_btn->set_text("×");
        del_btn->set_tooltip_text("Delete layer");
        del_btn->connect("pressed", godot::Callable(this, "_on_row_delete").bind(i));
        row->add_child(del_btn);
    }
}

void SDFFieldEditorControl::_sync_mini_inspector() {
    if (!inspector_panel_) {
        return;
    }
    if (sdf_field_.is_null() || selected_layer_index_ < 0 || selected_layer_index_ >= sdf_field_->get_layer_count()) {
        inspector_panel_->set_visible(false);
        return;
    }
    inspector_panel_->set_visible(true);
    const godot::Dictionary layer = sdf_field_->get_layer(selected_layer_index_);
    const int kind = static_cast<int>(layer["kind"]);

    syncing_ui_ = true;
    name_edit_->set_text(godot::String(layer["name"]));
    combine_opt_->select(std::clamp(static_cast<int>(layer["combine"]), 0, combine_opt_->get_item_count() - 1));
    smooth_k_spin_->set_value(static_cast<double>(layer["smooth_k"]));
    style_slot_opt_->select(std::clamp(static_cast<int>(layer["style_slot"]), 0, 7));

    const godot::Vector3 pos(layer["position"]);
    pos_x_->set_value(pos.x); pos_y_->set_value(pos.y); pos_z_->set_value(pos.z);

    const godot::Vector3 rot(layer["rotation_deg"]);
    rot_x_->set_value(rot.x); rot_y_->set_value(rot.y); rot_z_->set_value(rot.z);

    const godot::Vector3 sz(layer["size"]);
    size_x_->set_value(sz.x); size_y_->set_value(sz.y); size_z_->set_value(sz.z);

    radius_spin_->set_value(static_cast<double>(layer["radius"]));
    sec_radius_spin_->set_value(static_cast<double>(layer["secondary_radius"]));

    const godot::Vector3 pa(layer["point_a"]);
    const godot::Vector3 pb(layer["point_b"]);
    cap_ax_->set_value(pa.x); cap_ay_->set_value(pa.y); cap_az_->set_value(pa.z);
    cap_bx_->set_value(pb.x); cap_by_->set_value(pb.y); cap_bz_->set_value(pb.z);

    const godot::Vector3i mir(layer["mirror_axes"]);
    mirror_x_cb_->set_pressed_no_signal(mir.x != 0);
    mirror_y_cb_->set_pressed_no_signal(mir.y != 0);
    mirror_z_cb_->set_pressed_no_signal(mir.z != 0);

    if (source_link_ctrl_) {
        godot::StringName expected_cls;
        godot::PackedStringArray allowed_cls;
        switch (kind) {
            case SDFFieldResource::LAYER_SOURCE_FORM_SCAFFOLD:
                expected_cls = godot::StringName("FormScaffoldResource");
                break;
            case SDFFieldResource::LAYER_SOURCE_BLUEPRINT:
                expected_cls = godot::StringName("BlueprintResource");
                break;
            case SDFFieldResource::LAYER_SOURCE_SPLINE_3D:
                expected_cls = godot::StringName("Spline3DResource");
                break;
            case SDFFieldResource::LAYER_SOURCE_VECTOR_GRAPHIC:
                expected_cls = godot::StringName("VectorGraphicResource");
                break;
            case SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE:
                expected_cls = godot::StringName("SplineResource");
                allowed_cls.push_back("Spline2DResource");
                allowed_cls.push_back("Spline3DResource");
                allowed_cls.push_back("Spline4DResource");
                break;
            default:
                expected_cls = godot::StringName("Resource");
                break;
        }
        source_link_ctrl_->set_expected_class(expected_cls);
        source_link_ctrl_->set_allowed_classes(allowed_cls);
        godot::Ref<godot::Resource> src_res;
        const godot::Variant src_var = layer["source_resource"];
        if (src_var.get_type() == godot::Variant::OBJECT) {
            src_res = godot::Ref<godot::Resource>(godot::Object::cast_to<godot::Resource>(static_cast<godot::Object *>(src_var)));
        }
        source_link_ctrl_->set_link(src_res.is_valid() ? IdeamResourceLink::from_resource(src_res, expected_cls) : godot::Ref<IdeamResourceLink>());
    }

    const bool is_lathe = (kind == SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE);
    const bool lathe_closed = static_cast<bool>(layer.get("lathe_closed", false));
    if (lathe_closed_cb_) lathe_closed_cb_->set_pressed_no_signal(lathe_closed);
    if (lathe_axis_opt_) lathe_axis_opt_->select(std::clamp(static_cast<int>(layer.get("lathe_axis", 0)), 0, 2));
    if (lathe_subdiv_spin_) lathe_subdiv_spin_->set_value(static_cast<double>(layer.get("lathe_subdivisions", 6)));
    if (lathe_flute_count_spin_) lathe_flute_count_spin_->set_value(static_cast<double>(layer.get("lathe_flute_count", 0)));
    if (lathe_flute_depth_spin_) lathe_flute_depth_spin_->set_value(static_cast<double>(layer.get("lathe_flute_depth", 0.0)));

    // Dynamic field visibility per layer kind
    radius_row_->set_visible(
        kind == SDFFieldResource::LAYER_SPHERE || kind == SDFFieldResource::LAYER_CAPSULE ||
        kind == SDFFieldResource::LAYER_CYLINDER || kind == SDFFieldResource::LAYER_TORUS ||
        kind == SDFFieldResource::LAYER_SOURCE_SPLINE_3D || is_lathe
    );
    radius_label_->set_text(
        is_lathe ? (lathe_closed ? "Rnd" : "Wall") : (kind == SDFFieldResource::LAYER_TORUS ? "MajR" : "Rad")
    );

    sec_radius_row_->set_visible(
        kind == SDFFieldResource::LAYER_ROUNDED_BOX || kind == SDFFieldResource::LAYER_CYLINDER ||
        kind == SDFFieldResource::LAYER_TORUS || kind == SDFFieldResource::LAYER_UNARY_SHELL || is_lathe
    );
    sec_radius_label_->set_text(
        is_lathe ? "OffR" : (kind == SDFFieldResource::LAYER_TORUS ? "MinR" : (kind == SDFFieldResource::LAYER_UNARY_SHELL ? "Thck" : "Rnd"))
    );

    size_row_->set_visible(
        kind == SDFFieldResource::LAYER_BOX || kind == SDFFieldResource::LAYER_ROUNDED_BOX ||
        kind == SDFFieldResource::LAYER_CYLINDER || kind == SDFFieldResource::LAYER_ELLIPSOID ||
        kind == SDFFieldResource::LAYER_DOMAIN_REPEAT
    );
    size_label_->set_text(kind == SDFFieldResource::LAYER_DOMAIN_REPEAT ? "Per" : "Size");

    cap_a_row_->set_visible(kind == SDFFieldResource::LAYER_CAPSULE);
    cap_b_row_->set_visible(kind == SDFFieldResource::LAYER_CAPSULE);
    mirror_row_->set_visible(kind == SDFFieldResource::LAYER_DOMAIN_MIRROR);
    source_row_->set_visible(kind >= SDFFieldResource::LAYER_SOURCE_FORM_SCAFFOLD);
    if (lathe_preset_row_) lathe_preset_row_->set_visible(is_lathe);
    if (lathe_opts_row_) lathe_opts_row_->set_visible(is_lathe);
    if (lathe_flute_row_) lathe_flute_row_->set_visible(is_lathe);

    syncing_ui_ = false;
}

void SDFFieldEditorControl::_sync_stats_and_deltas() {
    if (!stats_label_ || !deltas_info_label_) {
        return;
    }
    if (sdf_field_.is_null()) {
        stats_label_->set_text("No Field");
        deltas_info_label_->set_text("0 delta ops");
        return;
    }
    const int base_ops  = sdf_field_->get_base_op_count();
    const int delta_ops = sdf_field_->get_delta_op_count();
    stats_label_->set_text(godot::vformat("Base: %d | Δ: %d", base_ops, delta_ops));
    deltas_info_label_->set_text(godot::vformat("%d live delta ops", delta_ops));
}

void SDFFieldEditorControl::_apply_mini_inspector_to_layer() {
    if (syncing_ui_ || sdf_field_.is_null() || selected_layer_index_ < 0 || selected_layer_index_ >= sdf_field_->get_layer_count()) {
        return;
    }
    godot::Dictionary d = sdf_field_->get_layer(selected_layer_index_);
    d["name"]             = name_edit_->get_text();
    d["combine"]          = combine_opt_->get_selected_id();
    d["smooth_k"]         = static_cast<float>(smooth_k_spin_->get_value());
    d["style_slot"]       = style_slot_opt_->get_selected_id();
    d["position"]         = godot::Vector3(pos_x_->get_value(), pos_y_->get_value(), pos_z_->get_value());
    d["rotation_deg"]     = godot::Vector3(rot_x_->get_value(), rot_y_->get_value(), rot_z_->get_value());
    d["size"]             = godot::Vector3(size_x_->get_value(), size_y_->get_value(), size_z_->get_value());
    d["radius"]           = static_cast<float>(radius_spin_->get_value());
    d["secondary_radius"] = static_cast<float>(sec_radius_spin_->get_value());
    d["point_a"]          = godot::Vector3(cap_ax_->get_value(), cap_ay_->get_value(), cap_az_->get_value());
    d["point_b"]          = godot::Vector3(cap_bx_->get_value(), cap_by_->get_value(), cap_bz_->get_value());
    d["mirror_axes"]      = godot::Vector3i(
        mirror_x_cb_->is_pressed() ? 1 : 0,
        mirror_y_cb_->is_pressed() ? 1 : 0,
        mirror_z_cb_->is_pressed() ? 1 : 0
    );
    if (lathe_closed_cb_) d["lathe_closed"] = lathe_closed_cb_->is_pressed();
    if (lathe_axis_opt_) d["lathe_axis"] = lathe_axis_opt_->get_selected_id();
    if (lathe_subdiv_spin_) d["lathe_subdivisions"] = static_cast<int>(lathe_subdiv_spin_->get_value());
    if (lathe_flute_count_spin_) d["lathe_flute_count"] = static_cast<int>(lathe_flute_count_spin_->get_value());
    if (lathe_flute_depth_spin_) d["lathe_flute_depth"] = static_cast<float>(lathe_flute_depth_spin_->get_value());

    syncing_ui_ = true;
    sdf_field_->update_layer(selected_layer_index_, d);
    syncing_ui_ = false;
    _queue_rebuild();
}

void SDFFieldEditorControl::_on_quick_add(int p_kind) {
    if (sdf_field_.is_null()) {
        return;
    }
    const int new_idx = sdf_field_->add_primitive_layer(p_kind);
    set_selected_layer_index(new_idx);
}

void SDFFieldEditorControl::_on_add_more_id_pressed(int p_id) {
    _on_quick_add(p_id);
}

void SDFFieldEditorControl::_on_row_visibility_toggled(bool p_pressed, int p_index) {
    if (sdf_field_.is_null() || p_index < 0 || p_index >= sdf_field_->get_layer_count()) return;
    godot::Dictionary d = sdf_field_->get_layer(p_index);
    d["visible"] = p_pressed;
    sdf_field_->update_layer(p_index, d);
}

void SDFFieldEditorControl::_on_row_combine_cycled(int p_index) {
    if (sdf_field_.is_null() || p_index < 0 || p_index >= sdf_field_->get_layer_count()) return;
    static constexpr int kCycle[] = {
        SDFFieldResource::COMBINE_UNION,
        SDFFieldResource::COMBINE_SMOOTH_UNION,
        SDFFieldResource::COMBINE_SUBTRACTION,
        SDFFieldResource::COMBINE_SMOOTH_SUBTRACTION,
        SDFFieldResource::COMBINE_INTERSECTION,
        SDFFieldResource::COMBINE_SMOOTH_INTERSECTION
    };
    godot::Dictionary d = sdf_field_->get_layer(p_index);
    const int cur = static_cast<int>(d["combine"]);
    int next = kCycle[0];
    for (size_t i = 0; i < 6; ++i) {
        if (kCycle[i] == cur) {
            next = kCycle[(i + 1) % 6];
            break;
        }
    }
    d["combine"] = next;
    sdf_field_->update_layer(p_index, d);
}

void SDFFieldEditorControl::_on_row_selected(int p_index) {
    set_selected_layer_index(p_index);
}

void SDFFieldEditorControl::_on_row_move(int p_index, int p_delta) {
    if (sdf_field_.is_null()) return;
    const int dst = p_index + p_delta;
    if (sdf_field_->move_layer(p_index, dst)) {
        if (selected_layer_index_ == p_index) {
            set_selected_layer_index(dst);
        }
    }
}

void SDFFieldEditorControl::_on_row_duplicate(int p_index) {
    if (sdf_field_.is_null()) return;
    const int new_idx = sdf_field_->duplicate_layer(p_index);
    if (new_idx >= 0) {
        set_selected_layer_index(new_idx);
    }
}

void SDFFieldEditorControl::_on_row_delete(int p_index) {
    if (sdf_field_.is_null()) return;
    if (sdf_field_->remove_layer(p_index)) {
        const int count = sdf_field_->get_layer_count();
        if (selected_layer_index_ >= count) {
            set_selected_layer_index(count - 1);
        }
    }
}

void SDFFieldEditorControl::_on_inspector_value_changed(double /*p_val*/) { _apply_mini_inspector_to_layer(); }
void SDFFieldEditorControl::_on_inspector_int_selected(int /*p_idx*/) { _apply_mini_inspector_to_layer(); }
void SDFFieldEditorControl::_on_inspector_text_submitted(const godot::String &/*p_text*/) { _apply_mini_inspector_to_layer(); }
void SDFFieldEditorControl::_on_inspector_bool_toggled(bool /*p_pressed*/) { _apply_mini_inspector_to_layer(); }

void SDFFieldEditorControl::_on_source_link_changed(const godot::Ref<IdeamResourceLink> &p_link) {
    if (syncing_ui_ || sdf_field_.is_null() || selected_layer_index_ < 0 || selected_layer_index_ >= sdf_field_->get_layer_count()) return;
    godot::Dictionary d = sdf_field_->get_layer(selected_layer_index_);
    godot::Ref<godot::Resource> res = p_link.is_valid() ? p_link->resolve() : godot::Ref<godot::Resource>();
    d["source_resource"] = res.is_valid() ? godot::Variant(res) : godot::Variant();
    sdf_field_->update_layer(selected_layer_index_, d);
}

void SDFFieldEditorControl::_on_lathe_preset_pressed(const godot::String &p_preset_name) {
    if (sdf_field_.is_null() || selected_layer_index_ < 0 || selected_layer_index_ >= sdf_field_->get_layer_count()) return;
    godot::Dictionary d = sdf_field_->get_layer(selected_layer_index_);
    d["source_resource"] = SDFFieldResource::make_lathe_profile_preset(p_preset_name);
    d["name"] = godot::vformat("Lathe %s", p_preset_name.capitalize());
    sdf_field_->update_layer(selected_layer_index_, d);
    _sync_mini_inspector();
    _queue_rebuild();
}

void SDFFieldEditorControl::_on_edit_source_spline_pressed() {
    if (sdf_field_.is_null() || selected_layer_index_ < 0 || selected_layer_index_ >= sdf_field_->get_layer_count()) return;
    const godot::Dictionary d = sdf_field_->get_layer(selected_layer_index_);
    const godot::Variant src_var = d.get("source_resource", godot::Variant());
    if (src_var.get_type() == godot::Variant::OBJECT) {
        godot::Ref<godot::Resource> res(godot::Object::cast_to<godot::Resource>(static_cast<godot::Object *>(src_var)));
        if (res.is_valid()) {
            GeometryComposer::open_geometry_resource(res);
        }
    }
}

void SDFFieldEditorControl::_on_deltas_toggle() {
    deltas_expanded_ = !deltas_expanded_;
    deltas_body_->set_visible(deltas_expanded_);
    deltas_toggle_btn_->set_text(deltas_expanded_ ? "▾ Live Runtime Deltas" : "▸ Live Runtime Deltas");
}

void SDFFieldEditorControl::_on_bake_deltas() {
    if (sdf_field_.is_valid()) {
        sdf_field_->bake_deltas_into_base();
    }
}

void SDFFieldEditorControl::_on_clear_deltas() {
    if (sdf_field_.is_valid()) {
        sdf_field_->clear_deltas();
    }
}

} // namespace ideam::godot_ext

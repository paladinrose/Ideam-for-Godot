#include "godot/characters/ui/scaffold_tree_editor.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void ScaffoldTreeEditor::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_body_plan", "body_plan"), &ScaffoldTreeEditor::set_body_plan);
    ClassDB::bind_method(D_METHOD("get_body_plan"), &ScaffoldTreeEditor::get_body_plan);
    ClassDB::bind_method(D_METHOD("get_selected_node_id"), &ScaffoldTreeEditor::get_selected_node_id);
    ClassDB::bind_method(D_METHOD("refresh_ui"), &ScaffoldTreeEditor::refresh_ui);

    ClassDB::bind_method(D_METHOD("_on_tree_selected"), &ScaffoldTreeEditor::_on_tree_selected);
    ClassDB::bind_method(D_METHOD("_on_add_volume_pressed"), &ScaffoldTreeEditor::_on_add_volume_pressed);
    ClassDB::bind_method(D_METHOD("_on_add_cage_pressed"), &ScaffoldTreeEditor::_on_add_cage_pressed);
    ClassDB::bind_method(D_METHOD("_on_convert_to_cage_pressed"), &ScaffoldTreeEditor::_on_convert_to_cage_pressed);
    ClassDB::bind_method(D_METHOD("_on_mirror_x_pressed"), &ScaffoldTreeEditor::_on_mirror_x_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_volume_pressed"), &ScaffoldTreeEditor::_on_remove_volume_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_blank_pressed"), &ScaffoldTreeEditor::_on_clear_blank_pressed);
    ClassDB::bind_method(D_METHOD("_on_property_edited"), &ScaffoldTreeEditor::_on_property_edited);
    ClassDB::bind_method(D_METHOD("_on_primitive_selected", "idx"), &ScaffoldTreeEditor::_on_primitive_selected);
    ClassDB::bind_method(D_METHOD("_on_spin_changed", "val"), &ScaffoldTreeEditor::_on_spin_changed);
    ClassDB::bind_method(D_METHOD("_on_support_toggled", "pressed"), &ScaffoldTreeEditor::_on_support_toggled);
    ClassDB::bind_method(D_METHOD("_on_plan_changed"), &ScaffoldTreeEditor::_on_plan_changed);
}

ScaffoldTreeEditor::ScaffoldTreeEditor() {
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
    add_theme_constant_override("separation", 6);
}

void ScaffoldTreeEditor::_ready() {
    if (!ui_built_) {
        ui_built_ = true;
        _build_ui();
    }
    refresh_ui();
}

void ScaffoldTreeEditor::_build_ui() {
    auto *bar = memnew(godot::HBoxContainer);
    bar->add_theme_constant_override("separation", 4);
    add_child(bar);

    auto add_btn = [&](const char *lbl, const char *method) {
        auto *b = memnew(godot::Button);
        b->set_text(lbl);
        b->connect("pressed", godot::Callable(this, method));
        bar->add_child(b);
    };
    add_btn("+ Volume",     "_on_add_volume_pressed");
    add_btn("+ SplineCage", "_on_add_cage_pressed");
    add_btn("To Cage",      "_on_convert_to_cage_pressed");
    add_btn("Mirror X",     "_on_mirror_x_pressed");
    add_btn("Remove",       "_on_remove_volume_pressed");
    add_btn("Blank Plan",   "_on_clear_blank_pressed");

    tree_ = memnew(godot::Tree);
    tree_->set_columns(3);
    tree_->set_column_titles_visible(true);
    tree_->set_column_title(0, "Volume");
    tree_->set_column_title(1, "Primitive");
    tree_->set_column_title(2, "Mass");
    tree_->set_custom_minimum_size(godot::Vector2(280.0f, 150.0f));
    tree_->set_v_size_flags(SIZE_EXPAND_FILL);
    tree_->connect("item_selected", godot::Callable(this, "_on_tree_selected"));
    add_child(tree_);

    auto *grid = memnew(godot::GridContainer);
    grid->set_columns(4);
    grid->add_theme_constant_override("h_separation", 6);
    grid->add_theme_constant_override("v_separation", 4);
    add_child(grid);

    auto make_spin = [&](double mn, double mx, double step) -> godot::SpinBox * {
        auto *s = memnew(godot::SpinBox);
        s->set_min(mn);
        s->set_max(mx);
        s->set_step(step);
        s->set_h_size_flags(SIZE_EXPAND_FILL);
        s->connect("value_changed", godot::Callable(this, "_on_spin_changed"));
        return s;
    };

    auto *n_lbl = memnew(godot::Label); n_lbl->set_text("Name:"); grid->add_child(n_lbl);
    name_edit_ = memnew(godot::LineEdit);
    name_edit_->set_h_size_flags(SIZE_EXPAND_FILL);
    name_edit_->connect("text_submitted", godot::Callable(this, "_on_property_edited").unbind(1));
    grid->add_child(name_edit_);

    auto *p_lbl = memnew(godot::Label); p_lbl->set_text("Shape:"); grid->add_child(p_lbl);
    prim_opt_ = memnew(godot::OptionButton);
    prim_opt_->add_item("Sphere", 0);
    prim_opt_->add_item("Sliced Sphere (Cranium)", 1);
    prim_opt_->add_item("Egg Ellipsoid (Thorax)", 2);
    prim_opt_->add_item("Tapered Capsule (Limb)", 3);
    prim_opt_->add_item("Wedge Box (Pelvis/Foot)", 4);
    prim_opt_->add_item("Disc (Joint/Scapula)", 5);
    prim_opt_->add_item("Gesture Spine", 6);
    prim_opt_->add_item("Spline Cage", 7);
    prim_opt_->connect("item_selected", godot::Callable(this, "_on_primitive_selected"));
    grid->add_child(prim_opt_);

    auto *o_lbl = memnew(godot::Label); o_lbl->set_text("Offset XYZ:"); grid->add_child(o_lbl);
    off_x_ = make_spin(-5.0, 5.0, 0.01); grid->add_child(off_x_);
    off_y_ = make_spin(-5.0, 5.0, 0.01); grid->add_child(off_y_);
    off_z_ = make_spin(-5.0, 5.0, 0.01); grid->add_child(off_z_);

    auto *e_lbl = memnew(godot::Label); e_lbl->set_text("Extents XYZ:"); grid->add_child(e_lbl);
    ext_x_ = make_spin(0.01, 5.0, 0.01); grid->add_child(ext_x_);
    ext_y_ = make_spin(0.01, 5.0, 0.01); grid->add_child(ext_y_);
    ext_z_ = make_spin(0.01, 5.0, 0.01); grid->add_child(ext_z_);

    auto *m_lbl = memnew(godot::Label); m_lbl->set_text("Mass Weight:"); grid->add_child(m_lbl);
    mass_spin_ = make_spin(0.05, 50.0, 0.1); grid->add_child(mass_spin_);

    support_chk_ = memnew(godot::CheckBox);
    support_chk_->set_text("Ground Support");
    support_chk_->connect("toggled", godot::Callable(this, "_on_support_toggled"));
    grid->add_child(support_chk_);
}

godot::Ref<FormScaffoldResource> ScaffoldTreeEditor::_resolve_scaffold() const {
    if (body_plan_.is_null()) return godot::Ref<FormScaffoldResource>();
    return body_plan_->get_base_scaffold();
}

godot::String ScaffoldTreeEditor::_primitive_label(int p_type) {
    switch (p_type) {
        case 0: return "Sphere";
        case 1: return "Sliced Sphere";
        case 2: return "Egg Ellipsoid";
        case 3: return "Tapered Capsule";
        case 4: return "Wedge Box";
        case 5: return "Disc";
        case 6: return "Gesture Spine";
        case 7: return "Spline Cage";
        default: return "Custom";
    }
}

void ScaffoldTreeEditor::set_body_plan(const godot::Ref<BodyPlanResource> &p_plan) {
    const godot::Callable cb(this, "_on_plan_changed");
    if (body_plan_.is_valid() && body_plan_->is_connected("changed", cb)) body_plan_->disconnect("changed", cb);
    body_plan_ = p_plan;
    if (body_plan_.is_valid() && !body_plan_->is_connected("changed", cb)) body_plan_->connect("changed", cb);
    selected_node_id_ = 0;
    refresh_ui();
}

void ScaffoldTreeEditor::refresh_ui() {
    if (!tree_) return;
    tree_->clear();

    auto sc = _resolve_scaffold();
    if (sc.is_null()) return;

    const godot::TypedArray<godot::Dictionary> nodes = sc->get_all_nodes_info();
    godot::HashMap<int, godot::TreeItem *> items;
    godot::TreeItem *root = tree_->create_item();
    tree_->set_hide_root(true);

    for (int64_t i = 0; i < nodes.size(); ++i) {
        const godot::Dictionary d = nodes[i];
        const int id  = static_cast<int>(static_cast<int64_t>(d.get("node_id", i)));
        const int pid = static_cast<int>(static_cast<int64_t>(d.get("parent_id", -1)));
        godot::TreeItem *parent_item = (pid >= 0 && items.has(pid)) ? items[pid] : root;
        godot::TreeItem *item = tree_->create_item(parent_item);
        item->set_text(0, godot::String(d.get("name", "Volume")));
        item->set_text(1, _primitive_label(static_cast<int>(static_cast<int64_t>(d.get("primitive_type", 2)))));
        item->set_text(2, godot::String::num(static_cast<double>(d.get("mass_weight", 1.0)), 2));
        item->set_metadata(0, id);
        items[id] = item;
        if (id == selected_node_id_) {
            item->select(0);
        }
    }
    _sync_inspector_from_selection();
}

void ScaffoldTreeEditor::_sync_inspector_from_selection() {
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0 || selected_node_id_ >= sc->get_node_count()) return;

    const godot::Dictionary d = sc->get_node_info(selected_node_id_);
    if (d.is_empty()) return;

    updating_ui_ = true;
    if (name_edit_) name_edit_->set_text(godot::String(d.get("name", "")));
    if (prim_opt_) prim_opt_->select(static_cast<int>(static_cast<int64_t>(d.get("primitive_type", 2))));
    const godot::Vector3 off = d.get("local_offset", godot::Vector3());
    const godot::Vector3 ext = d.get("half_extents", godot::Vector3(0.15f, 0.2f, 0.15f));
    if (off_x_) off_x_->set_value(off.x);
    if (off_y_) off_y_->set_value(off.y);
    if (off_z_) off_z_->set_value(off.z);
    if (ext_x_) ext_x_->set_value(ext.x);
    if (ext_y_) ext_y_->set_value(ext.y);
    if (ext_z_) ext_z_->set_value(ext.z);
    if (mass_spin_) mass_spin_->set_value(static_cast<double>(d.get("mass_weight", 1.0)));
    if (support_chk_) support_chk_->set_pressed(static_cast<bool>(d.get("is_ground_support", false)));
    updating_ui_ = false;
}

void ScaffoldTreeEditor::_on_tree_selected() {
    if (!tree_) return;
    if (godot::TreeItem *it = tree_->get_selected()) {
        selected_node_id_ = static_cast<int>(static_cast<int64_t>(it->get_metadata(0)));
        _sync_inspector_from_selection();
    }
}

void ScaffoldTreeEditor::_on_add_volume_pressed() {
    auto sc = _resolve_scaffold();
    if (sc.is_null()) return;
    const int pid = (selected_node_id_ >= 0 && selected_node_id_ < sc->get_node_count()) ? selected_node_id_ : -1;
    const godot::String nm = godot::String("Volume_") + godot::String::num_int64(sc->get_node_count());
    selected_node_id_ = sc->add_scaffold_node(nm, pid, 2, godot::Vector3(0.0f, 0.25f, 0.0f), godot::Vector3(0.14f, 0.18f, 0.14f));
    refresh_ui();
}

void ScaffoldTreeEditor::_on_add_cage_pressed() {
    auto sc = _resolve_scaffold();
    if (sc.is_null()) return;
    const int pid = (selected_node_id_ >= 0 && selected_node_id_ < sc->get_node_count()) ? selected_node_id_ : -1;
    const godot::String nm = godot::String("SplineCage_") + godot::String::num_int64(sc->get_node_count());
    const int nid = sc->add_scaffold_node(nm, pid, 2, godot::Vector3(0.0f, 0.25f, 0.0f), godot::Vector3(0.16f, 0.22f, 0.14f));
    sc->convert_node_to_spline_cage(nid, 4, 1);
    selected_node_id_ = nid;
    refresh_ui();
}

void ScaffoldTreeEditor::_on_convert_to_cage_pressed() {
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0) return;
    sc->convert_node_to_spline_cage(selected_node_id_, 4, 1);
    refresh_ui();
}

void ScaffoldTreeEditor::_on_mirror_x_pressed() {
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0) return;
    const int mirrored = sc->duplicate_node_mirrored_x(selected_node_id_);
    if (mirrored >= 0) selected_node_id_ = mirrored;
    refresh_ui();
}

void ScaffoldTreeEditor::_on_remove_volume_pressed() {
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0) return;
    if (sc->remove_scaffold_node(selected_node_id_)) {
        selected_node_id_ = std::max(0, selected_node_id_ - 1);
        refresh_ui();
    }
}

void ScaffoldTreeEditor::_on_clear_blank_pressed() {
    auto sc = _resolve_scaffold();
    if (sc.is_null()) return;
    sc->clear_scaffold();
    selected_node_id_ = sc->add_scaffold_node("Root_Pelvis", -1, 4, godot::Vector3(0.0f, 0.90f, 0.0f), godot::Vector3(0.16f, 0.12f, 0.12f));
    refresh_ui();
}

void ScaffoldTreeEditor::_on_property_edited() {
    if (updating_ui_) return;
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0 || !name_edit_) return;
    sc->set_node_name(selected_node_id_, name_edit_->get_text());
    refresh_ui();
}

void ScaffoldTreeEditor::_on_primitive_selected(int p_idx) {
    if (updating_ui_) return;
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0) return;
    if (p_idx == 7) {
        sc->convert_node_to_spline_cage(selected_node_id_, 4, 1);
    } else {
        sc->set_node_primitive_type(selected_node_id_, p_idx);
    }
    refresh_ui();
}

void ScaffoldTreeEditor::_on_spin_changed(double p_val) {
    (void)p_val;
    if (updating_ui_) return;
    if (!off_x_ || !off_y_ || !off_z_ || !ext_x_ || !ext_y_ || !ext_z_ || !mass_spin_) return;
    auto sc = _resolve_scaffold();
    if (sc.is_null() || selected_node_id_ < 0) return;
    sc->set_node_local_offset(selected_node_id_, godot::Vector3(
        static_cast<float>(off_x_->get_value()),
        static_cast<float>(off_y_->get_value()),
        static_cast<float>(off_z_->get_value())
    ));
    sc->set_node_half_extents(selected_node_id_, godot::Vector3(
        static_cast<float>(ext_x_->get_value()),
        static_cast<float>(ext_y_->get_value()),
        static_cast<float>(ext_z_->get_value())
    ));
    sc->set_node_mass_and_support(
        selected_node_id_,
        static_cast<real_t>(mass_spin_->get_value()),
        support_chk_ ? support_chk_->is_pressed() : false
    );
}

void ScaffoldTreeEditor::_on_support_toggled(bool p_pressed) {
    (void)p_pressed;
    _on_spin_changed(0.0);
}

void ScaffoldTreeEditor::_on_plan_changed() {
    refresh_ui();
}

} // namespace ideam::godot_ext

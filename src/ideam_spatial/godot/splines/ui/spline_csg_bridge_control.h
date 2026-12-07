#pragma once

#include "export.h"

/**
 * spline_csg_bridge_control.h
 * 3D Spline CSG Hierarchy Workbench (`SplineCSGBridgeControl`, `godot::VBoxContainer`)
 * in `src/godot/splines/ui/`.
 *
 * Mirrors `GeometryCSGBridgeControl` (`src/godot/geometry/ui/geometry_csg_bridge_control.h`)
 * for 3D `CSGSplineNode3D` hierarchies:
 *   - Interactive `Tree` listing the full `CSGSplineNode3D` parent/child hierarchy with
 *     operand kind, boolean operation, and enabled state.
 *   - Quick-add buttons (`+ Cage Union`, `+ Cage Subtract`, `+ Tube Union`, `Remove`)
 *     for assembling complex multi-volume spline CSG trees.
 *   - Live operation / smooth-blend / enabled / invert controls for the selected CSG node.
 *   - Telemetry summary (leaf count, compiled postfix ops, evaluated AABB) & `Rebuild CSG`.
 */

#include "godot/splines/spline_3d/csg_spline_node_3d.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API SplineCSGBridgeControl : public godot::VBoxContainer {
    GDCLASS(SplineCSGBridgeControl, godot::VBoxContainer)

private:
    uint64_t root_node_id_     = 0u;
    uint64_t selected_node_id_ = 0u;
    bool updating_ui_          = false;

    godot::Tree *hierarchy_tree_     = nullptr;
    godot::OptionButton *op_opt_     = nullptr;
    godot::SpinBox *blend_spin_      = nullptr;
    godot::CheckBox *enabled_chk_    = nullptr;
    godot::CheckBox *invert_chk_     = nullptr;
    godot::Label *telemetry_lbl_     = nullptr;

    void _build_ui();
    void _populate_tree_recursive(CSGSplineNode3D *p_node, godot::TreeItem *p_parent_item);
    void _sync_inspector_from_selected();
    void _update_telemetry();

    [[nodiscard]] CSGSplineNode3D *_resolve_root() const;
    [[nodiscard]] CSGSplineNode3D *_resolve_selected() const;
    [[nodiscard]] static godot::String _op_to_label(CSGSplineOperation p_op);

    void _on_tree_item_selected();
    void _on_op_selected(int p_index);
    void _on_blend_changed(double p_val);
    void _on_enabled_toggled(bool p_enabled);
    void _on_invert_toggled(bool p_invert);
    void _on_add_cage_union_pressed();
    void _on_add_cage_subtract_pressed();
    void _on_add_tube_union_pressed();
    void _on_remove_selected_pressed();
    void _on_rebuild_pressed();
    void _on_csg_rebuilt();

protected:
    static void _bind_methods();

public:
    SplineCSGBridgeControl();
    ~SplineCSGBridgeControl() override = default;

    void set_root_csg_node(CSGSplineNode3D *p_root);
    [[nodiscard]] CSGSplineNode3D *get_root_csg_node() const { return _resolve_root(); }

    void refresh_ui();
};

} // namespace ideam::godot_ext

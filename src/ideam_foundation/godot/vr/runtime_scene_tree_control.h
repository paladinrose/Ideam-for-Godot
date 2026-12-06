#pragma once

/**
 * @file runtime_scene_tree_control.h
 * @brief 2D scene-tree hierarchy list control for diegetic VR panels and runtime debugging.
 *
 * Designed to sit inside a `Control3D` panel (sharing `UIAtlasSubViewport`) alongside
 * `RuntimeInspector`, providing node search, selection, and visibility toggles for
 * `SpatialSceneTreeVisualizer3D` across all node types (including non-`Node3D` nodes).
 *
 * @note Thread-safety: Scene-tree Control; must be mutated on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Searchable runtime scene hierarchy widget pairing with `SpatialSceneTreeVisualizer3D`.
 */
class IDEAM_FOUNDATION_API RuntimeSceneTreeControl : public godot::VBoxContainer {
    GDCLASS(RuntimeSceneTreeControl, godot::VBoxContainer)

private:
    godot::ObjectID target_root_id_;
    godot::String search_filter_;

    godot::LineEdit *search_edit_ = nullptr;
    godot::Button *refresh_btn_ = nullptr;
    godot::CheckBox *lines_toggle_ = nullptr;
    godot::CheckBox *xray_toggle_ = nullptr;
    godot::Tree *tree_ = nullptr;

    void _ensure_ui();
    [[nodiscard]] bool _node_matches_filter_recursive(godot::Node *p_node, const godot::String &p_lower_filter) const;
    void _populate_branch(godot::Node *p_node, godot::TreeItem *p_parent_item, const godot::String &p_lower_filter);

    void _on_search_changed(const godot::String &p_text);
    void _on_refresh_pressed();
    void _on_lines_toggled(bool p_enabled);
    void _on_xray_toggled(bool p_xray);
    void _on_tree_item_selected();

protected:
    static void _bind_methods();

public:
    RuntimeSceneTreeControl();
    ~RuntimeSceneTreeControl() override = default;

    void _ready() override;

    /** @brief Assigns the root `Node` displayed in the hierarchy tree and rebuilds it. */
    void set_target_root(godot::Node *p_root);
    /** @brief Returns the active target root `Node`, or `nullptr` if unset or freed. */
    [[nodiscard]] godot::Node *get_target_root() const;

    /** @brief Rebuilds the `Tree` items from the current `target_root` and search filter. */
    void rebuild_tree();
};

} // namespace ideam::godot_ext

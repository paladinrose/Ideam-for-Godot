#include "godot/vr/spatial_scene_tree_visualizer_3d.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/collision_object3d.hpp>
#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/visual_instance3d.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cmath>

using namespace godot;

namespace ideam::godot_ext {

void SpatialSceneTreeVisualizer3D::_bind_methods() {
    BIND_ENUM_CONSTANT(TREE_COLOR_BY_NODE_TYPE);
    BIND_ENUM_CONSTANT(TREE_COLOR_BY_DEPTH);

    ClassDB::bind_method(D_METHOD("set_target_root", "root"), &SpatialSceneTreeVisualizer3D::set_target_root);
    ClassDB::bind_method(D_METHOD("get_target_root"), &SpatialSceneTreeVisualizer3D::get_target_root);

    ClassDB::bind_method(D_METHOD("set_selected_node", "node"), &SpatialSceneTreeVisualizer3D::set_selected_node);
    ClassDB::bind_method(D_METHOD("get_selected_node"), &SpatialSceneTreeVisualizer3D::get_selected_node);

    ClassDB::bind_method(D_METHOD("set_visualizer_enabled", "enabled"), &SpatialSceneTreeVisualizer3D::set_visualizer_enabled);
    ClassDB::bind_method(D_METHOD("is_visualizer_enabled"), &SpatialSceneTreeVisualizer3D::is_visualizer_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "visualizer_enabled"), "set_visualizer_enabled", "is_visualizer_enabled");

    ClassDB::bind_method(D_METHOD("set_xray_no_depth_test", "xray"), &SpatialSceneTreeVisualizer3D::set_xray_no_depth_test);
    ClassDB::bind_method(D_METHOD("get_xray_no_depth_test"), &SpatialSceneTreeVisualizer3D::get_xray_no_depth_test);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "xray_no_depth_test"), "set_xray_no_depth_test", "get_xray_no_depth_test");

    ClassDB::bind_method(D_METHOD("set_color_mode", "mode"), &SpatialSceneTreeVisualizer3D::set_color_mode);
    ClassDB::bind_method(D_METHOD("get_color_mode"), &SpatialSceneTreeVisualizer3D::get_color_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "color_mode", PROPERTY_HINT_ENUM, "By Node Type,By Hierarchy Depth"),
        "set_color_mode",
        "get_color_mode"
    );

    ClassDB::bind_method(D_METHOD("set_arrow_spacing", "spacing"), &SpatialSceneTreeVisualizer3D::set_arrow_spacing);
    ClassDB::bind_method(D_METHOD("get_arrow_spacing"), &SpatialSceneTreeVisualizer3D::get_arrow_spacing);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "arrow_spacing", PROPERTY_HINT_RANGE, "0.1,5.0,0.05,suffix:m"),
        "set_arrow_spacing",
        "get_arrow_spacing"
    );

    ClassDB::bind_method(D_METHOD("set_arrow_size", "size"), &SpatialSceneTreeVisualizer3D::set_arrow_size);
    ClassDB::bind_method(D_METHOD("get_arrow_size"), &SpatialSceneTreeVisualizer3D::get_arrow_size);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "arrow_size", PROPERTY_HINT_RANGE, "0.01,0.5,0.01,suffix:m"),
        "set_arrow_size",
        "get_arrow_size"
    );

    ClassDB::bind_method(D_METHOD("set_animate_arrow_flow", "animate"), &SpatialSceneTreeVisualizer3D::set_animate_arrow_flow);
    ClassDB::bind_method(D_METHOD("get_animate_arrow_flow"), &SpatialSceneTreeVisualizer3D::get_animate_arrow_flow);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "animate_arrow_flow"), "set_animate_arrow_flow", "get_animate_arrow_flow");

    ClassDB::bind_method(D_METHOD("set_refresh_interval_sec", "seconds"), &SpatialSceneTreeVisualizer3D::set_refresh_interval_sec);
    ClassDB::bind_method(D_METHOD("get_refresh_interval_sec"), &SpatialSceneTreeVisualizer3D::get_refresh_interval_sec);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "refresh_interval_sec", PROPERTY_HINT_RANGE, "0.0,1.0,0.01,suffix:s"),
        "set_refresh_interval_sec",
        "get_refresh_interval_sec"
    );

    ClassDB::bind_method(D_METHOD("refresh_now"), &SpatialSceneTreeVisualizer3D::refresh_now);
}

void SpatialSceneTreeVisualizer3D::_ready() {
    set_meta("ideam_vr_internal", true);
    _ensure_mesh_resources();
    set_process(true);
    refresh_now();
}

void SpatialSceneTreeVisualizer3D::_ensure_mesh_resources() {
    if (immediate_mesh_.is_null()) {
        immediate_mesh_.instantiate();
    }
    if (line_material_.is_null()) {
        line_material_.instantiate();
        line_material_->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
        line_material_->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
        line_material_->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
        _update_material_flags();
    }
    if (!mesh_instance_) {
        mesh_instance_ = memnew(MeshInstance3D);
        mesh_instance_->set_name("SceneTreeLinesMesh");
        mesh_instance_->set_meta("ideam_vr_internal", true);
        mesh_instance_->set_mesh(immediate_mesh_);
        mesh_instance_->set_material_override(line_material_);
        mesh_instance_->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        add_child(mesh_instance_);
    }
}

void SpatialSceneTreeVisualizer3D::_update_material_flags() {
    if (line_material_.is_valid()) {
        line_material_->set_flag(BaseMaterial3D::FLAG_DISABLE_DEPTH_TEST, xray_no_depth_test_);
    }
}

Color SpatialSceneTreeVisualizer3D::_resolve_edge_color(
    Node3D *p_child,
    int32_t p_depth,
    bool p_in_selected_lineage,
    bool p_has_selection
) const {
    if (p_in_selected_lineage) {
        return selected_lineage_color_;
    }

    Color col(0.28f, 0.82f, 0.96f, 0.90f); // Default Node3D cyan
    if (color_mode_ == TREE_COLOR_BY_DEPTH) {
        const float hue = std::fmod(0.55f + static_cast<float>(p_depth) * 0.13f, 1.0f);
        col = Color::from_hsv(hue, 0.72f, 0.95f, 0.88f);
    } else if (p_child) {
        if (Object::cast_to<Light3D>(p_child) || Object::cast_to<Camera3D>(p_child)) {
            col = Color(1.0f, 0.76f, 0.28f, 0.90f);  // Warm amber for lights & cameras
        } else if (Object::cast_to<CollisionObject3D>(p_child)) {
            col = Color(0.92f, 0.38f, 0.78f, 0.90f); // Magenta for physics bodies & areas
        } else if (Object::cast_to<VisualInstance3D>(p_child)) {
            col = Color(0.26f, 0.88f, 0.56f, 0.90f); // Emerald for meshes & visual instances
        }
    }

    if (p_has_selection) {
        col.a *= unselected_alpha_scale_;
    }
    return col;
}

void SpatialSceneTreeVisualizer3D::_emit_directed_edge(
    const Vector3 &p_from,
    const Vector3 &p_to,
    const Color &p_color,
    bool &r_surface_started
) {
    const Vector3 delta = p_to - p_from;
    const float len = delta.length();
    if (len < min_edge_length_) {
        return;
    }

    if (!r_surface_started) {
        immediate_mesh_->surface_begin(Mesh::PRIMITIVE_LINES);
        r_surface_started = true;
    }

    const Vector3 dir = delta / len;

    // 1. Primary parent -> child line segment
    immediate_mesh_->surface_set_color(p_color);
    immediate_mesh_->surface_add_vertex(p_from);
    immediate_mesh_->surface_set_color(p_color);
    immediate_mesh_->surface_add_vertex(p_to);

    // 2. Orthonormal basis perpendicular to the edge for crisp 3D chevron arrowheads
    const Vector3 up_ref = (std::abs(dir.y) < 0.95f) ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);
    const Vector3 side = dir.cross(up_ref).normalized();
    const Vector3 ortho = side.cross(dir).normalized();

    const float spacing = std::max(0.1f, arrow_spacing_);
    const float a_len = std::min(arrow_size_, len * 0.35f);
    const float a_wid = a_len * 0.55f;

    auto emit_chevron = [&](float p_dist) {
        const Vector3 tip = p_from + dir * p_dist;
        const Vector3 back = tip - dir * a_len;
        const Vector3 wing_l = back + side * a_wid;
        const Vector3 wing_r = back - side * a_wid;
        const Vector3 wing_u = back + ortho * a_wid;
        const Vector3 wing_d = back - ortho * a_wid;

        // Crossed 3D chevron fins so the arrowhead reads clearly from any VR viewing angle.
        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(tip);
        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(wing_l);

        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(tip);
        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(wing_r);

        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(tip);
        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(wing_u);

        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(tip);
        immediate_mesh_->surface_set_color(p_color);
        immediate_mesh_->surface_add_vertex(wing_d);
    };

    if (len < spacing * 1.25f) {
        // Short edge: place a single centered directional arrow.
        emit_chevron(len * 0.55f);
    } else {
        const float start_d = std::fmod(arrow_flow_phase_, spacing);
        for (float d = std::max(a_len * 1.2f, start_d); d < len - a_len * 0.5f; d += spacing) {
            emit_chevron(d);
        }
    }
}

void SpatialSceneTreeVisualizer3D::_collect_selected_lineage(Node *p_selected) {
    lineage_ids_scratch_.clear();
    if (!p_selected) {
        return;
    }

    const uint64_t target_root_raw = static_cast<uint64_t>(target_root_id_);

    // Ancestors up to target root
    Node *cur = p_selected;
    while (cur) {
        const uint64_t id = cur->get_instance_id();
        lineage_ids_scratch_.push_back(id);
        if (id == target_root_raw) {
            break;
        }
        cur = cur->get_parent();
    }

    // Direct descendants of selected node
    auto mark_descendants = [&](auto &&self, Node *p_n) -> void {
        if (!p_n) {
            return;
        }
        lineage_ids_scratch_.push_back(p_n->get_instance_id());
        const int cnt = p_n->get_child_count();
        for (int i = 0; i < cnt; ++i) {
            self(self, p_n->get_child(i));
        }
    };
    mark_descendants(mark_descendants, p_selected);

    std::sort(lineage_ids_scratch_.begin(), lineage_ids_scratch_.end());
    lineage_ids_scratch_.erase(
        std::unique(lineage_ids_scratch_.begin(), lineage_ids_scratch_.end()),
        lineage_ids_scratch_.end()
    );
}

bool SpatialSceneTreeVisualizer3D::_is_in_selected_lineage(uint64_t p_instance_id) const {
    return std::binary_search(lineage_ids_scratch_.begin(), lineage_ids_scratch_.end(), p_instance_id);
}

void SpatialSceneTreeVisualizer3D::_traverse_and_draw(
    Node *p_node,
    Node3D *p_nearest_parent_3d,
    int32_t p_depth,
    bool p_has_selection,
    bool &r_surface_started
) {
    if (!p_node || p_node == this) {
        return;
    }
    if (p_node->has_meta("ideam_vr_internal")) {
        return;
    }

    Node3D *as_3d = Object::cast_to<Node3D>(p_node);
    if (as_3d && p_nearest_parent_3d && as_3d->is_inside_tree() && p_nearest_parent_3d->is_inside_tree()) {
        const bool in_lineage =
            p_has_selection &&
            _is_in_selected_lineage(as_3d->get_instance_id()) &&
            _is_in_selected_lineage(p_nearest_parent_3d->get_instance_id());

        const Color col = _resolve_edge_color(as_3d, p_depth, in_lineage, p_has_selection);
        _emit_directed_edge(
            to_local(p_nearest_parent_3d->get_global_position()),
            to_local(as_3d->get_global_position()),
            col,
            r_surface_started
        );
    }

    Node3D *next_parent = as_3d ? as_3d : p_nearest_parent_3d;
    const int count = p_node->get_child_count();
    for (int i = 0; i < count; ++i) {
        _traverse_and_draw(p_node->get_child(i), next_parent, p_depth + 1, p_has_selection, r_surface_started);
    }
}

void SpatialSceneTreeVisualizer3D::refresh_now() {
    _ensure_mesh_resources();
    immediate_mesh_->clear_surfaces();

    if (!visualizer_enabled_ || !mesh_instance_ || !is_inside_tree()) {
        return;
    }
    Node *root = get_target_root();
    if (!root) {
        return;
    }

    Node *sel = get_selected_node();
    const bool has_selection = (sel != nullptr);
    if (has_selection) {
        _collect_selected_lineage(sel);
    } else {
        lineage_ids_scratch_.clear();
    }

    bool surface_started = false;
    _traverse_and_draw(root, nullptr, 0, has_selection, surface_started);
    if (surface_started) {
        immediate_mesh_->surface_end();
    }
}

void SpatialSceneTreeVisualizer3D::_process(double p_delta) {
    if (!visualizer_enabled_ || !is_inside_tree()) {
        return;
    }

    if (animate_arrow_flow_) {
        arrow_flow_phase_ += static_cast<float>(p_delta) * arrow_flow_speed_;
    }

    refresh_accum_ += static_cast<float>(p_delta);
    if (refresh_accum_ >= refresh_interval_sec_) {
        refresh_accum_ = 0.0f;
        refresh_now();
    }
}

void SpatialSceneTreeVisualizer3D::set_target_root(Node *p_root) {
    target_root_id_ = p_root ? ObjectID(p_root->get_instance_id()) : ObjectID();
    refresh_now();
}

Node *SpatialSceneTreeVisualizer3D::get_target_root() const {
    if (target_root_id_.is_valid()) {
        return Object::cast_to<Node>(ObjectDB::get_instance(target_root_id_));
    }
    return nullptr;
}

void SpatialSceneTreeVisualizer3D::set_selected_node(Node *p_node) {
    selected_node_id_ = p_node ? ObjectID(p_node->get_instance_id()) : ObjectID();
    refresh_now();
}

Node *SpatialSceneTreeVisualizer3D::get_selected_node() const {
    if (selected_node_id_.is_valid()) {
        return Object::cast_to<Node>(ObjectDB::get_instance(selected_node_id_));
    }
    return nullptr;
}

void SpatialSceneTreeVisualizer3D::set_visualizer_enabled(bool p_enabled) {
    visualizer_enabled_ = p_enabled;
    if (mesh_instance_) {
        mesh_instance_->set_visible(p_enabled);
    }
    if (p_enabled) {
        refresh_now();
    }
}

void SpatialSceneTreeVisualizer3D::set_xray_no_depth_test(bool p_xray) {
    xray_no_depth_test_ = p_xray;
    _update_material_flags();
}

void SpatialSceneTreeVisualizer3D::set_color_mode(SceneTreeColorMode p_mode) {
    color_mode_ = p_mode;
    refresh_now();
}

void SpatialSceneTreeVisualizer3D::set_arrow_spacing(float p_spacing) {
    arrow_spacing_ = std::clamp(p_spacing, 0.1f, 5.0f);
    refresh_now();
}

void SpatialSceneTreeVisualizer3D::set_arrow_size(float p_size) {
    arrow_size_ = std::clamp(p_size, 0.01f, 0.5f);
    refresh_now();
}

void SpatialSceneTreeVisualizer3D::set_animate_arrow_flow(bool p_animate) {
    animate_arrow_flow_ = p_animate;
}

void SpatialSceneTreeVisualizer3D::set_refresh_interval_sec(float p_interval) {
    refresh_interval_sec_ = std::clamp(p_interval, 0.0f, 1.0f);
}

} // namespace ideam::godot_ext

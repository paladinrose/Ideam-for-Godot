#ifdef TOOLS_ENABLED

#include "godot/memory/memory_graph_edit.h"

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace ideam::godot_ext {

void MemoryGraphEdit::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_telemetry_mapping", "map"), &MemoryGraphEdit::set_telemetry_mapping);
    ClassDB::bind_method(D_METHOD("push_telemetry", "core_id", "inspector"), &MemoryGraphEdit::push_telemetry);

    ClassDB::bind_method(D_METHOD("_on_buffer_names_requested", "node", "buffer_ids"), &MemoryGraphEdit::_on_buffer_names_requested);
    ClassDB::bind_method(D_METHOD("_memory_request_connect", "from_node", "from_port", "to_node", "to_port"), &MemoryGraphEdit::_memory_request_connect);
    ClassDB::bind_method(D_METHOD("_on_connection_to_empty", "from_node", "from_port", "release_position"), &MemoryGraphEdit::_on_connection_to_empty);
    ClassDB::bind_method(D_METHOD("_on_node_memory_grant_requested", "node"), &MemoryGraphEdit::_on_node_memory_grant_requested);
    ClassDB::bind_method(D_METHOD("_on_grant_window_payload_submitted", "node_name", "buffer_ids"), &MemoryGraphEdit::_on_grant_window_payload_submitted);
    ClassDB::bind_method(D_METHOD("_on_active_grants_requested", "node"), &MemoryGraphEdit::_on_active_grants_requested);
}

void MemoryGraphEdit::_ready() {
    IdeamGraphEdit::_ready();

    if (is_connected("connection_request", Callable(this, "_request_connect"))) {
        disconnect("connection_request", Callable(this, "_request_connect"));
    }
    if (!is_connected("connection_request", Callable(this, "_memory_request_connect"))) {
        connect("connection_request", Callable(this, "_memory_request_connect"));
    }

    if (is_connected("connection_to_empty", Callable(this, "_on_connection_to_empty"))) {
        disconnect("connection_to_empty", Callable(this, "_on_connection_to_empty"));
    }
    connect("connection_to_empty", Callable(this, "_on_connection_to_empty"));
}

void MemoryGraphEdit::_pre_connect_edges() {
    if (current_blueprint.is_null()) {
        return;
    }

    const TypedArray<Dictionary> dod_edges = current_blueprint->get_edges();
    for (int i = 0; i < dod_edges.size(); ++i) {
        const Dictionary e = dod_edges[i];
        if (!e.has("from") || !e.has("to")) {
            continue;
        }

        MemoryGraphNode* from_mn = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(e["from"])));
        MemoryGraphNode* to_mn = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(e["to"])));
        if (!from_mn || !to_mn) {
            continue;
        }

        const Ref<MemoryGraphNodeResource> from_res = from_mn->get_memory_node_resource();
        const Ref<MemoryGraphNodeResource> to_res = to_mn->get_memory_node_resource();
        if (from_res.is_valid() && to_res.is_valid() &&
            to_res->get_derivation_mode() == MemoryGraphNodeResource::MODE_FORKED) {
            const Ref<MemoryGrantResource> parent_grant = from_res->get_memory_grant();
            const Ref<MemoryGrantResource> child_grant = to_res->get_memory_grant();
            if (parent_grant.is_valid() && parent_grant->get_configured_parts().size() > 0 &&
                (child_grant.is_null() || child_grant->get_configured_parts().is_empty())) {
                to_mn->receive_memory_grant(parent_grant);
            }
        }
    }

    _refresh_edge_cache();
}

void MemoryGraphEdit::_notification(int p_what) {
    IdeamGraphEdit::_notification(p_what);

    switch (p_what) {
        case NOTIFICATION_THEME_CHANGED: {
            _update_theme_properties();
        } break;
        case NOTIFICATION_DRAW: {
            _draw_custom_edges();
        } break;
        default:
            break;
    }
}

void MemoryGraphEdit::_update_theme_properties() {
    IdeamGraphEdit::_update_theme_properties();

    if (filtered_popup) {
        const Ref<StyleBox> panel_style = get_theme_stylebox("popup_menu_panel", "PopupMenu");
        if (panel_style.is_valid()) {
            filtered_popup->add_theme_stylebox_override("panel", panel_style);
        }
        const Ref<StyleBox> hover_style = get_theme_stylebox("popup_menu_hover", "PopupMenu");
        if (hover_style.is_valid()) {
            filtered_popup->add_theme_stylebox_override("hover", hover_style);
        }
    }

    _refresh_edge_cache();
    queue_redraw();
}

void MemoryGraphEdit::_on_buffer_names_requested(Object* p_node, const Array& p_buffer_ids) {
    MemoryGraphNode* requesting_node = Object::cast_to<MemoryGraphNode>(p_node);
    const Ref<MemoryGraphResource> mem_blueprint = current_blueprint;
    if (!requesting_node || mem_blueprint.is_null()) {
        return;
    }

    const Ref<MemoryManagerResource> manager = mem_blueprint->get_memory_manager();
    if (manager.is_null()) {
        return;
    }

    TypedArray<StringName> names;
    if (p_buffer_ids.is_empty()) {
        names = manager->get_buffer_names();
    } else {
        PackedInt32Array packed_ids;
        packed_ids.resize(p_buffer_ids.size());
        for (int i = 0; i < p_buffer_ids.size(); ++i) {
            packed_ids.set(i, p_buffer_ids[i]);
        }
        names = manager->get_selected_buffer_names(packed_ids);
    }

    requesting_node->receive_buffer_names_list(names);
}

void MemoryGraphEdit::_memory_request_connect(const StringName& p_from_node, int p_from_port, const StringName& p_to_node, int p_to_port) {
    if (current_blueprint.is_null()) {
        return;
    }

    MemoryGraphNode* from_ign = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(p_from_node)));
    MemoryGraphNode* to_ign = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(p_to_node)));

    if ((from_ign && from_ign->get_locked()) || (to_ign && to_ign->get_locked())) {
        return;
    }

    core::BufferAccessMode incoming_mode = core::BufferAccessMode::READ;
    if (to_ign && (to_ign->get_port_signature(p_to_port, false) & TRAIT_LINEAR_ACCESS)) {
        incoming_mode = core::BufferAccessMode::WRITE;
    }

    if (!_validate_write_collision(p_to_node, p_to_port, incoming_mode)) {
        if (from_ign) {
            from_ign->update_port_state(p_from_port, false, IdeamGraphNode::PORT_ERROR);
        }
        if (to_ign) {
            to_ign->update_port_state(p_to_port, true, IdeamGraphNode::PORT_ERROR);
        }
        UtilityFunctions::print_rich("[color=red]Memory Error: Mutative Write Collision detected. Requires ATOMIC declaration.[/color]");
        return;
    }

    if (!_validate_fork_grant(p_from_node, p_from_port, p_to_node, p_to_port)) {
        if (from_ign) {
            from_ign->update_port_state(p_from_port, false, IdeamGraphNode::PORT_ERROR);
        }
        if (to_ign) {
            to_ign->update_port_state(p_to_port, true, IdeamGraphNode::PORT_ERROR);
        }
        UtilityFunctions::print_rich("[color=red]Memory Error: Illegal Fork Grant. Cannot map SPARSE subset to RANGE requirement without gather task.[/color]");
        return;
    }

    Dictionary edge;
    edge["from"] = p_from_node;
    edge["from_port"] = p_from_port;
    edge["to"] = p_to_node;
    edge["to_port"] = p_to_port;
    edge["access_mode"] = static_cast<int>(incoming_mode);

    current_blueprint->action_add_edge(edge);

    if (from_ign) {
        _on_node_connections_requested(from_ign);
    }
    if (to_ign) {
        _on_node_connections_requested(to_ign);
    }

    _refresh_edge_cache();
    queue_redraw();
}

bool MemoryGraphEdit::_validate_write_collision(const StringName& p_to_node, int p_to_port, core::BufferAccessMode p_incoming_mode) {
    if (p_incoming_mode != core::BufferAccessMode::WRITE && p_incoming_mode != core::BufferAccessMode::READ_WRITE) {
        return true;
    }

    const TypedArray<Dictionary> edges = current_blueprint->get_edges();
    for (int i = 0; i < edges.size(); ++i) {
        const Dictionary e = edges[i];
        if (e["to"] == Variant(p_to_node) && static_cast<int>(e["to_port"]) == p_to_port) {
            const auto existing_mode = static_cast<core::BufferAccessMode>(static_cast<int>(e.get("access_mode", 0)));
            if (existing_mode == core::BufferAccessMode::WRITE || p_incoming_mode == core::BufferAccessMode::WRITE) {
                if (existing_mode != core::BufferAccessMode::READ_WRITE || p_incoming_mode != core::BufferAccessMode::READ_WRITE) {
                    return false;
                }
            }
        }
    }
    return true;
}

bool MemoryGraphEdit::_validate_fork_grant(const StringName& p_from_node, int p_from_port, const StringName& p_to_node, int p_to_port) {
    MemoryGraphNode* from_n = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(p_from_node)));
    MemoryGraphNode* to_n = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(p_to_node)));
    if (!from_n || !to_n) {
        return true;
    }

    const uint32_t out_sig = from_n->get_port_signature(p_from_port, true);
    const uint32_t in_sig = to_n->get_port_signature(p_to_port, false);

    if ((out_sig & TRAIT_RANDOM_ACCESS) && !(in_sig & TRAIT_RANDOM_ACCESS) && (in_sig & TRAIT_LINEAR_ACCESS)) {
        return false;
    }
    return true;
}

uint64_t MemoryGraphEdit::_hash_edge(const StringName& p_from, int p_from_port, const StringName& p_to, int p_to_port) const {
    return p_from.hash() ^ (static_cast<uint64_t>(p_from_port) << 8) ^
           (static_cast<uint64_t>(p_to.hash()) << 16) ^ (static_cast<uint64_t>(p_to_port) << 24);
}

void MemoryGraphEdit::_refresh_edge_cache() {
    if (current_blueprint.is_null()) {
        return;
    }

    edge_meta_cache.clear();
    const TypedArray<Dictionary> edges = current_blueprint->get_edges();
    for (int i = 0; i < edges.size(); ++i) {
        const Dictionary e = edges[i];
        const uint64_t h = _hash_edge(e["from"], e["from_port"], e["to"], e["to_port"]);

        EdgeMetadata meta;
        meta.access_mode = static_cast<core::BufferAccessMode>(static_cast<int>(e.get("access_mode", 0)));
        meta.is_atomic = (meta.access_mode == core::BufferAccessMode::READ_WRITE);
        meta.is_error = static_cast<bool>(e.get("is_error", false));
        edge_meta_cache[h] = meta;
    }
}

Vector2 MemoryGraphEdit::_evaluate_bezier(const Vector2& p0, const Vector2& p1, const Vector2& p2, const Vector2& p3, float t) const {
    const float u = 1.0f - t;
    const float tt = t * t;
    const float uu = u * u;
    const float uuu = uu * u;
    const float ttt = tt * t;

    Vector2 p = uuu * p0;
    p += 3.0f * uu * t * p1;
    p += 3.0f * u * tt * p2;
    p += ttt * p3;
    return p;
}

void MemoryGraphEdit::_draw_custom_edges() {
    if (current_blueprint.is_null()) {
        return;
    }
    if (edge_meta_cache.empty()) {
        _refresh_edge_cache();
    }

    const TypedArray<Dictionary> edges = current_blueprint->get_edges();
    const float zoom = get_zoom();

    for (int i = 0; i < edges.size(); ++i) {
        const Dictionary e = edges[i];
        const StringName from_name = e["from"];
        const int from_port = e["from_port"];
        const StringName to_name = e["to"];
        const int to_port = e["to_port"];

        MemoryGraphNode* from_n = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(from_name)));
        MemoryGraphNode* to_n = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(to_name)));
        if (!from_n || !to_n) {
            continue;
        }
        if (from_port < 0 || from_port >= from_n->get_output_port_count() ||
            to_port < 0 || to_port >= to_n->get_input_port_count()) {
            continue;
        }

        const Vector2 from_pos = from_n->get_position() + (from_n->get_output_port_position(from_port) * zoom);
        const Vector2 to_pos = to_n->get_position() + (to_n->get_input_port_position(to_port) * zoom);

        const float distance = Math::abs(to_pos.x - from_pos.x);
        const Vector2 cp_offset(Math::max(distance * 0.4f, 50.0f * zoom), 0.0f);
        const Vector2 p1 = from_pos + cp_offset;
        const Vector2 p2 = to_pos - cp_offset;

        const uint64_t h = _hash_edge(from_name, from_port, to_name, to_port);
        const EdgeMetadata meta = edge_meta_cache[h];

        if (meta.is_error) {
            const Vector2 mid = _evaluate_bezier(from_pos, p1, p2, to_pos, 0.5f);
            const Color error_color = get_theme_color("error_indicator_color", "GraphEdit");
            const int error_radius = get_theme_constant("error_indicator_radius", "GraphEdit");
            draw_circle(mid, error_radius * zoom, error_color);
            const Ref<Font> f = get_theme_font("title_font", "GraphEdit");
            const int f_size = get_theme_constant("error_text_size", "GraphEdit");
            const Color error_text_color = get_theme_color("error_text_color", "GraphEdit");
            if (f.is_valid()) {
                draw_string(f, mid + Vector2(-4.0f * zoom, 4.0f * zoom), "!", HORIZONTAL_ALIGNMENT_CENTER, -1, static_cast<int>(f_size * zoom), error_text_color);
            }
        } else if (meta.access_mode == core::BufferAccessMode::WRITE) {
            constexpr int segments = 20;
            Vector2 last_pt = from_pos;
            const Color line_color = get_theme_color("write_edge_color", "GraphEdit");
            const int line_width = get_theme_constant("write_edge_thickness", "GraphEdit");
            for (int s = 1; s <= segments; ++s) {
                const float t = static_cast<float>(s) / segments;
                const Vector2 next_pt = _evaluate_bezier(from_pos, p1, p2, to_pos, t);
                if (s % 2 != 0) {
                    draw_line(last_pt, next_pt, line_color, line_width * zoom, true);
                }
                last_pt = next_pt;
            }
        } else if (meta.is_atomic) {
            constexpr int segments = 15;
            const int pt_radius = get_theme_constant("atomic_edge_dot_radius", "GraphEdit");
            const Color atomic_color = get_theme_color("atomic_edge_color", "GraphEdit");
            for (int s = 1; s <= segments; ++s) {
                const float t = static_cast<float>(s) / segments;
                const Vector2 pt = _evaluate_bezier(from_pos, p1, p2, to_pos, t);
                draw_circle(pt, pt_radius * zoom, atomic_color);
            }
        }
    }
}

void MemoryGraphEdit::set_telemetry_mapping(const Dictionary& p_map) {
    dod_to_ui_map.clear();
    const Array keys = p_map.keys();
    for (int i = 0; i < keys.size(); ++i) {
        const Variant key = keys[i];
        const Variant value = p_map[key];
        if (key.get_type() == Variant::INT && (value.get_type() == Variant::STRING || value.get_type() == Variant::STRING_NAME)) {
            dod_to_ui_map[static_cast<uint32_t>(static_cast<int>(key))] = value;
        }
    }
}

void MemoryGraphEdit::push_telemetry(int p_core_id, const Ref<MemoryGrantInspector>& p_inspector) {
    const auto it = dod_to_ui_map.find(static_cast<uint32_t>(p_core_id));
    if (it == dod_to_ui_map.end()) {
        return;
    }

    if (MemoryGraphNode* memory_node = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(it->second)))) {
        memory_node->update_telemetry(p_inspector);
    }
}

void MemoryGraphEdit::_spawn_node_by_type(int p_type_id) {
    if (current_blueprint.is_null()) {
        return;
    }

    Ref<MemoryGraphNodeResource> new_mem_res;
    new_mem_res.instantiate();

    const float zoom = get_zoom() > 0.0f ? get_zoom() : 1.0f;
    new_mem_res->set_position_offset((popup_position + get_scroll_offset()) / zoom);
    new_mem_res->set_type_id(static_cast<uint32_t>(p_type_id));

    const String unique_name = "MemoryNode_" + String::num_int64(UtilityFunctions::randi() % 10000);
    new_mem_res->set_node_name(unique_name);

    if (!drag_source_node.is_empty()) {
        if (MemoryGraphNode* parent_ui = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(drag_source_node)))) {
            if (const Ref<MemoryGraphNodeResource> parent_res = parent_ui->get_memory_node_resource(); parent_res.is_valid()) {
                new_mem_res->set_derivation_mode(MemoryGraphNodeResource::MODE_FORKED);
                if (parent_res->get_memory_grant().is_valid()) {
                    new_mem_res->set_memory_grant(parent_res->get_memory_grant());
                }

                Dictionary edge;
                edge["from"] = drag_source_node;
                edge["from_port"] = drag_source_port;
                edge["to"] = unique_name;
                edge["to_port"] = 0;
                edge["access_mode"] = static_cast<int>(core::BufferAccessMode::READ);

                current_blueprint->action_add_node(new_mem_res);
                current_blueprint->action_add_edge(edge);

                drag_source_node = StringName();
                drag_source_port = -1;

                _refresh_edge_cache();
                queue_redraw();
                return;
            }
        }
    }

    current_blueprint->action_add_node(new_mem_res);
    drag_source_node = StringName();
    drag_source_port = -1;
}

void MemoryGraphEdit::_on_node_memory_grant_requested(Object* p_node) {
    MemoryGraphNode* requesting_node = Object::cast_to<MemoryGraphNode>(p_node);
    const Ref<MemoryGraphResource> mem_blueprint = current_blueprint;
    if (!requesting_node || mem_blueprint.is_null()) {
        return;
    }

    const Ref<MemoryManagerResource> manager = mem_blueprint->get_memory_manager();
    if (manager.is_null()) {
        return;
    }

    if (!grant_request_window) {
        grant_request_window = memnew(GrantRequestWindow);
        add_child(grant_request_window);
        grant_request_window->connect("grant_payload_submitted", Callable(this, "_on_grant_window_payload_submitted"));
    }

    grant_request_window->clear_and_popup(requesting_node->get_name(), manager->get_buffer_names());
}

void MemoryGraphEdit::_on_grant_window_payload_submitted(const StringName& p_node_name, const PackedInt32Array& p_buffer_ids) {
    MemoryGraphNode* memory_node = Object::cast_to<MemoryGraphNode>(get_node_or_null(NodePath(p_node_name)));
    const Ref<MemoryGraphResource> mem_blueprint = current_blueprint;
    if (!memory_node || mem_blueprint.is_null()) {
        return;
    }

    const Ref<MemoryManagerResource> manager = mem_blueprint->get_memory_manager();
    if (manager.is_null()) {
        return;
    }

    const Ref<MemoryGrantResource> compiled_grant = manager->request_emulated_grant(p_buffer_ids);
    if (compiled_grant.is_valid()) {
        memory_node->receive_memory_grant(compiled_grant);
        memory_node->queue_redraw();
    } else {
        memory_node->set_header_state(MemoryGraphNode::HEADER_ERROR);
        memory_node->queue_redraw();
        UtilityFunctions::print_rich("[color=red]Failed to assign Grant to node " + String(p_node_name) + ": Validation Constraint Violation.[/color]");
    }
}

void MemoryGraphEdit::_on_active_grants_requested(Object* p_node) {
    MemoryGraphNode* requesting_node = Object::cast_to<MemoryGraphNode>(p_node);
    if (!requesting_node || current_blueprint.is_null()) {
        return;
    }

    if (const Ref<MemoryManagerResource> manager = current_blueprint->get_memory_manager(); manager.is_valid()) {
        requesting_node->populate_grant_dropdown(manager->get_active_emulated_grants());
    }
}

void MemoryGraphEdit::_on_connection_to_empty(const StringName& p_from_node, int p_from_port, const Vector2& p_release_position) {
    drag_source_node = p_from_node;
    drag_source_port = p_from_port;
    memory_popup_position = p_release_position;
    _show_popup(p_release_position, true);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

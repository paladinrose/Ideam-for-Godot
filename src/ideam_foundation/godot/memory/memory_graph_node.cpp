#ifdef TOOLS_ENABLED

#include "godot/memory/memory_graph_node.h"

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/style_box.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/style_box_line.hpp>
#include <godot_cpp/classes/style_box_texture.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

void MemoryGraphNode::_bind_methods() {
    ClassDB::bind_method(D_METHOD("get_memory_node_resource"), &MemoryGraphNode::get_memory_node_resource);
    ClassDB::bind_method(D_METHOD("update_telemetry", "inspector"), &MemoryGraphNode::update_telemetry);
    ClassDB::bind_method(D_METHOD("_on_inspect_memory_pressed"), &MemoryGraphNode::_on_inspect_memory_pressed);
    ClassDB::bind_method(D_METHOD("get_port_signature", "port_idx", "is_output"), &MemoryGraphNode::get_port_signature);
    ClassDB::bind_method(D_METHOD("receive_buffer_names_list", "names"), &MemoryGraphNode::receive_buffer_names_list);
    ClassDB::bind_method(D_METHOD("update_memory_port", "slot_index", "is_left", "layout"), &MemoryGraphNode::update_memory_port);
    ClassDB::bind_method(D_METHOD("set_header_state", "state"), &MemoryGraphNode::set_header_state);

    ClassDB::bind_method(D_METHOD("receive_memory_grant", "grant"), &MemoryGraphNode::receive_memory_grant);
    ClassDB::bind_method(D_METHOD("_on_request_grant_pressed"), &MemoryGraphNode::_on_request_grant_pressed);
    ClassDB::bind_method(D_METHOD("_on_grant_dropdown_about_to_popup"), &MemoryGraphNode::_on_grant_dropdown_about_to_popup);
    ClassDB::bind_method(D_METHOD("_on_grant_selected", "index"), &MemoryGraphNode::_on_grant_selected);

    ADD_SIGNAL(MethodInfo("inspect_memory_requested", PropertyInfo(Variant::OBJECT, "inspector", PROPERTY_HINT_RESOURCE_TYPE, "MemoryGrantInspector")));
    ADD_SIGNAL(MethodInfo("buffer_names_requested",
        PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_RESOURCE_TYPE, "MemoryGraphNode"),
        PropertyInfo(Variant::ARRAY, "buffer_ids", PROPERTY_HINT_ARRAY_TYPE, "int")));
    ADD_SIGNAL(MethodInfo("memory_grant_requested",
        PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_RESOURCE_TYPE, "MemoryGraphNode")));
    ADD_SIGNAL(MethodInfo("active_grants_requested",
        PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_RESOURCE_TYPE, "MemoryGraphNode")));

    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("NONE"), static_cast<int64_t>(core::BufferLayoutType::NONE));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("FLAT"), static_cast<int64_t>(core::BufferLayoutType::FLAT));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("AOS"), static_cast<int64_t>(core::BufferLayoutType::AOS));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("SOA"), static_cast<int64_t>(core::BufferLayoutType::SOA));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("SPARSE_SET"), static_cast<int64_t>(core::BufferLayoutType::SPARSE_SET));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("TILED_SOA"), static_cast<int64_t>(core::BufferLayoutType::TILED_SOA));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("RING"), static_cast<int64_t>(core::BufferLayoutType::RING));
    ClassDB::bind_integer_constant(get_class_static(), StringName(), StringName("PAGED"), static_cast<int64_t>(core::BufferLayoutType::PAGED));

    BIND_ENUM_CONSTANT(HEADER_VALID);
    BIND_ENUM_CONSTANT(HEADER_ERROR);

    BIND_ENUM_CONSTANT(TELEMETRY_INACTIVE);
    BIND_ENUM_CONSTANT(TELEMETRY_ACTIVE);
    BIND_ENUM_CONSTANT(TELEMETRY_DIRTY);
    BIND_ENUM_CONSTANT(TELEMETRY_ERROR);
}

Ref<MemoryGraphNodeResource> MemoryGraphNode::get_memory_node_resource() const {
    return Object::cast_to<MemoryGraphNodeResource>(get_node_resource().ptr());
}

void MemoryGraphNode::receive_buffer_names_list(const TypedArray<StringName>& /*p_names*/) {}

void MemoryGraphNode::_notification(int p_what) {
    IdeamGraphNode::_notification(p_what);

    if (p_what == NOTIFICATION_DRAW) {
        if (latest_grant_snapshot.is_valid() && (telemetry_state == TELEMETRY_ACTIVE || telemetry_state == TELEMETRY_DIRTY)) {
            const Ref<Font> font = get_theme_font("title_font", "GraphNode");
            const int font_size = get_theme_font_size("title_font_size", "GraphNode") - 2;

            if (font.is_valid() && latest_grant_snapshot->get_part_count() > 0) {
                const Dictionary primary_part = latest_grant_snapshot->get_part_snapshot(0);
                const String telemetry_str = String("Cap: ") + String::num_int64(primary_part.get("capacity", 0)) +
                        String(" | Elem: ") + String::num_int64(primary_part.get("element_count", 0));

                const Vector2 text_pos(10.0f, get_size().height - 15.0f);
                draw_string(font, text_pos, telemetry_str, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, get_theme_color("title_font_color", "GraphNode"));
            }
        }
    }
}

void MemoryGraphNode::_build_ui() {
    IdeamGraphNode::_build_ui();

    telemetry_badge = memnew(TextureRect);
    telemetry_badge->set_name("TelemetryBadge");
    add_badge(telemetry_badge);

    memory_controls_hb = memnew(HBoxContainer);
    add_child(memory_controls_hb);

    inspect_memory_btn = memnew(Button);
    inspect_memory_btn->set_text("No Memory Grant");
    inspect_memory_btn->set_disabled(true);
    inspect_memory_btn->set_h_size_flags(SIZE_EXPAND_FILL);
    inspect_memory_btn->connect("pressed", Callable(this, "_on_inspect_memory_pressed"));
    memory_controls_hb->add_child(inspect_memory_btn);

    request_grant_btn = memnew(Button);
    request_grant_btn->set_text("+");
    request_grant_btn->set_tooltip_text("Request New Memory Grant from Manager");
    request_grant_btn->connect("pressed", Callable(this, "_on_request_grant_pressed"));
    memory_controls_hb->add_child(request_grant_btn);

    grant_selector_btn = memnew(OptionButton);
    grant_selector_btn->set_text("Assign Grant...");
    grant_selector_btn->set_h_size_flags(SIZE_EXPAND_FILL);
    grant_selector_btn->get_popup()->connect("about_to_popup", Callable(this, "_on_grant_dropdown_about_to_popup"));
    grant_selector_btn->connect("item_selected", Callable(this, "_on_grant_selected"));
    memory_controls_hb->add_child(grant_selector_btn);
}

void MemoryGraphNode::_on_request_grant_pressed() {
    emit_signal("memory_grant_requested", this);
}

void MemoryGraphNode::_on_grant_dropdown_about_to_popup() {
    emit_signal("active_grants_requested", this);
}

void MemoryGraphNode::populate_grant_dropdown(const TypedArray<MemoryGrantResource>& p_grants) {
    if (!grant_selector_btn) {
        return;
    }

    grant_selector_btn->clear();
    cached_dropdown_grants = p_grants;

    if (p_grants.is_empty()) {
        grant_selector_btn->add_item("No Grants Available");
        grant_selector_btn->set_item_disabled(0, true);
        return;
    }

    for (int i = 0; i < p_grants.size(); ++i) {
        const Ref<MemoryGrantResource> grant = p_grants[i];
        if (grant.is_valid()) {
            const String name = grant->get_grant_name().is_empty() ? String("Unnamed Grant") : String(grant->get_grant_name());
            grant_selector_btn->add_item(name, i);
        }
    }
}

void MemoryGraphNode::_on_grant_selected(int p_index) {
    if (p_index >= 0 && p_index < cached_dropdown_grants.size()) {
        const Ref<MemoryGrantResource> selected_grant = cached_dropdown_grants[p_index];
        receive_memory_grant(selected_grant);
    }
}

void MemoryGraphNode::receive_connection_info(const Dictionary& p_info) {
    IdeamGraphNode::receive_connection_info(p_info);

    bool has_connections = false;
    if (p_info.has("inputs")) {
        const TypedArray<Dictionary> inputs = p_info["inputs"];
        if (inputs.size() > 0) {
            has_connections = true;
        }
    }
    if (p_info.has("outputs")) {
        const TypedArray<Dictionary> outputs = p_info["outputs"];
        if (outputs.size() > 0) {
            has_connections = true;
        }
    }

    if (request_grant_btn) {
        request_grant_btn->set_disabled(has_connections);
    }
}

void MemoryGraphNode::receive_memory_grant(const Ref<MemoryGrantResource>& p_grant) {
    const Ref<MemoryGraphNodeResource> res = get_memory_node_resource();
    if (res.is_null()) {
        return;
    }

    res->set_memory_grant(p_grant);

    if (p_grant.is_valid()) {
        if (inspect_memory_btn) {
            inspect_memory_btn->set_disabled(false);
            const String grant_name = p_grant->get_grant_name().is_empty() ? String("Unnamed Grant") : String(p_grant->get_grant_name());
            inspect_memory_btn->set_text(String("Grant: ") + grant_name);
        }

        const TypedArray<GrantPartResource> parts = p_grant->get_configured_parts();
        for (int i = 0; i < parts.size(); ++i) {
            const Ref<GrantPartResource> part = parts[i];
            if (part.is_valid()) {
                const auto layout_val = static_cast<core::BufferLayoutType>(part->get_buffer_type());
                const BitField<core::BufferLayoutType> bf_layout(static_cast<int64_t>(layout_val));

                set_slot_enabled_left(i, true);
                set_slot_enabled_right(i, true);
                update_memory_port(i, true, bf_layout);
                update_memory_port(i, false, bf_layout);
            }
        }
    } else if (inspect_memory_btn) {
        inspect_memory_btn->set_disabled(true);
    }
}

void MemoryGraphNode::_update_theme_properties() {
    IdeamGraphNode::_update_theme_properties();

    for (const auto& pair : input_port_layouts) {
        update_memory_port(pair.first, true, BitField<core::BufferLayoutType>(static_cast<int64_t>(pair.second)));
    }
    for (const auto& pair : output_port_layouts) {
        update_memory_port(pair.first, false, BitField<core::BufferLayoutType>(static_cast<int64_t>(pair.second)));
    }

    const StringName type_context("GraphNode");

    const StringName title_style_name = (header_state == HEADER_ERROR) ? StringName("layout_header_error") : StringName("layout_header_valid");
    const Ref<StyleBox> tb_style = get_theme_stylebox(title_style_name, type_context);
    if (tb_style.is_valid()) {
        add_theme_stylebox_override("titlebar", tb_style);
        add_theme_stylebox_override("titlebar_selected", tb_style);
    }

    if (!get_locked()) {
        Color modulation_tint(1.0f, 1.0f, 1.0f, 1.0f);
        switch (telemetry_state) {
            case TELEMETRY_ERROR:   modulation_tint = get_theme_color("telemetry_error_color", type_context); break;
            case TELEMETRY_DIRTY:   modulation_tint = get_theme_color("telemetry_dirty_color", type_context); break;
            case TELEMETRY_ACTIVE:  modulation_tint = get_theme_color("telemetry_active_color", type_context); break;
            case TELEMETRY_INACTIVE:
            default:                modulation_tint = get_theme_color("telemetry_inactive_color", type_context); break;
        }

        const Ref<StyleBox> panel_sb = get_theme_stylebox("panel", type_context);
        if (panel_sb.is_valid()) {
            const Ref<StyleBox> tinted_panel = panel_sb->duplicate();
            if (auto* flat = Object::cast_to<StyleBoxFlat>(tinted_panel.ptr())) {
                flat->set_bg_color(modulation_tint);
            } else if (auto* tex = Object::cast_to<StyleBoxTexture>(tinted_panel.ptr())) {
                tex->set_modulate(modulation_tint);
            } else if (auto* line = Object::cast_to<StyleBoxLine>(tinted_panel.ptr())) {
                line->set_color(modulation_tint);
            }
            add_theme_stylebox_override("panel", tinted_panel);
        }
    }

    if (telemetry_badge) {
        telemetry_badge->set_texture(_get_telemetry_badge_icon(telemetry_state));
    }
}

void MemoryGraphNode::update_from_resource(const Ref<IdeamGraphNodeResource>& p_node_res) {
    IdeamGraphNode::update_from_resource(p_node_res);

    const Ref<MemoryGraphNodeResource> mem_res = p_node_res;
    if (mem_res.is_valid()) {
        const Ref<MemoryGrantResource> grant = mem_res->get_memory_grant();
        if (grant.is_valid()) {
            receive_memory_grant(grant);
        }
    }
}

Ref<Texture2D> MemoryGraphNode::_get_icon_for_layout(core::BufferLayoutType p_layout) const {
    const auto bits = static_cast<uint16_t>(p_layout);
    if (bits & static_cast<uint16_t>(core::BufferLayoutType::FLAT | core::BufferLayoutType::AOS | core::BufferLayoutType::SOA)) {
        return get_theme_icon("port_shape_contiguous", "GraphNode");
    }
    if (bits & static_cast<uint16_t>(core::BufferLayoutType::SPARSE_SET | core::BufferLayoutType::TILED_SOA)) {
        return get_theme_icon("port_shape_fragmented", "GraphNode");
    }
    if (bits & static_cast<uint16_t>(core::BufferLayoutType::RING | core::BufferLayoutType::PAGED)) {
        return get_theme_icon("port_shape_virtual", "GraphNode");
    }
    return get_theme_icon("port_shape_error", "GraphNode");
}

Ref<Texture2D> MemoryGraphNode::_get_telemetry_badge_icon(TelemetryBadgeState p_state) const {
    switch (p_state) {
        case TELEMETRY_ACTIVE:   return get_theme_icon("telemetry_badge_active", "GraphNode");
        case TELEMETRY_DIRTY:    return get_theme_icon("telemetry_badge_dirty", "GraphNode");
        case TELEMETRY_ERROR:    return get_theme_icon("telemetry_badge_error", "GraphNode");
        case TELEMETRY_INACTIVE:
        default:                 return get_theme_icon("telemetry_badge_inactive", "GraphNode");
    }
}

void MemoryGraphNode::update_memory_port(int p_slot_index, bool p_is_left, BitField<core::BufferLayoutType> p_layout) {
    const auto layout_val = static_cast<core::BufferLayoutType>(static_cast<int64_t>(p_layout));
    if (p_is_left) {
        input_port_layouts[p_slot_index] = layout_val;
    } else {
        output_port_layouts[p_slot_index] = layout_val;
    }

    const Ref<Texture2D> shape_icon = _get_icon_for_layout(layout_val);

    const bool enable_left = is_slot_enabled_left(p_slot_index);
    const int type_left = get_slot_type_left(p_slot_index);
    const Color color_left = get_slot_color_left(p_slot_index);
    const Ref<Texture2D> icon_left = p_is_left ? shape_icon : get_slot_custom_icon_left(p_slot_index);

    const bool enable_right = is_slot_enabled_right(p_slot_index);
    const int type_right = get_slot_type_right(p_slot_index);
    const Color color_right = get_slot_color_right(p_slot_index);
    const Ref<Texture2D> icon_right = !p_is_left ? shape_icon : get_slot_custom_icon_right(p_slot_index);

    set_slot(p_slot_index,
             enable_left, type_left, color_left,
             enable_right, type_right, color_right,
             icon_left, icon_right);
}

void MemoryGraphNode::set_header_state(LayoutHeaderState p_state) {
    if (header_state == p_state) {
        return;
    }
    header_state = p_state;
    notification(NOTIFICATION_THEME_CHANGED);
}

void MemoryGraphNode::update_telemetry(const Ref<MemoryGrantInspector>& p_inspector) {
    latest_grant_snapshot = p_inspector;

    if (latest_grant_snapshot.is_valid()) {
        if (latest_grant_snapshot->has_error()) {
            telemetry_state = TELEMETRY_ERROR;
            if (inspect_memory_btn) {
                inspect_memory_btn->set_disabled(true);
                inspect_memory_btn->set_text("Grant Error (Dangling Pointer)");
            }
        } else if (latest_grant_snapshot->is_dirty()) {
            telemetry_state = TELEMETRY_DIRTY;
            if (inspect_memory_btn) {
                inspect_memory_btn->set_disabled(false);
                inspect_memory_btn->set_text("Inspect Grant (Stale Data)");
            }
        } else if (latest_grant_snapshot->is_active()) {
            telemetry_state = TELEMETRY_ACTIVE;
            if (inspect_memory_btn) {
                inspect_memory_btn->set_disabled(false);
                inspect_memory_btn->set_text(String("Inspect Grant (") + String::num_int64(latest_grant_snapshot->get_part_count()) + " parts)");
            }
        } else {
            telemetry_state = TELEMETRY_INACTIVE;
            if (inspect_memory_btn) {
                inspect_memory_btn->set_disabled(true);
                inspect_memory_btn->set_text("Grant Inactive");
            }
        }
    } else {
        telemetry_state = TELEMETRY_INACTIVE;
        if (inspect_memory_btn) {
            inspect_memory_btn->set_disabled(true);
            inspect_memory_btn->set_text("No Memory Grant");
        }
    }

    notification(NOTIFICATION_THEME_CHANGED);
}

void MemoryGraphNode::_on_inspect_memory_pressed() {
    if (latest_grant_snapshot.is_valid()) {
        emit_signal("inspect_memory_requested", latest_grant_snapshot);
    }
}

void MemoryGraphNode::register_port_signature(int p_port_idx, bool p_is_output, uint32_t p_trait_mask) {
    if (p_is_output) {
        output_port_signatures[p_port_idx] = p_trait_mask;
    } else {
        input_port_signatures[p_port_idx] = p_trait_mask;
    }
}

uint32_t MemoryGraphNode::get_port_signature(int p_port_idx, bool p_is_output) const {
    const auto& map = p_is_output ? output_port_signatures : input_port_signatures;
    const auto it = map.find(p_port_idx);
    return it != map.end() ? it->second : TRAIT_NONE;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

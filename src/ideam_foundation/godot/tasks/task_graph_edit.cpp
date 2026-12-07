#ifdef TOOLS_ENABLED

#include "godot/tasks/task_graph_edit.h"

#include "core/tasks/task_graph_dod.h"
#include "godot/memory/memory_buffer_resource.h"
#include "godot/tasks/entry_fill_task_graph_node.h"
#include "godot/tasks/entry_fill_task_resource.h"
#include "godot/tasks/metadata_task_graph_node.h"
#include "godot/tasks/metadata_task_resource.h"
#include "godot/tasks/query_task_graph_node.h"
#include "godot/tasks/query_task_resource.h"
#include "godot/tasks/sub_graph_task_graph_node.h"
#include "godot/tasks/sub_graph_task_resource.h"
#include "godot/tasks/task_graph_resource.h"
#include "godot/tasks/transform_task_graph_node.h"
#include "godot/tasks/transform_task_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace ideam::godot_ext {

void TaskGraphEdit::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_node_duplicate_requested", "node_name"), &TaskGraphEdit::_on_node_duplicate_requested);
    ClassDB::bind_method(D_METHOD("_on_node_delete_requested", "node_name"), &TaskGraphEdit::_on_node_delete_requested);

    ClassDB::bind_method(D_METHOD("set_menu_hierarchy_mode", "mode"), &TaskGraphEdit::set_menu_hierarchy_mode);
    ClassDB::bind_method(D_METHOD("get_menu_hierarchy_mode"), &TaskGraphEdit::get_menu_hierarchy_mode);

    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "menu_hierarchy_mode", PROPERTY_HINT_ENUM, "Axis First,Domain First,Hybrid Auto"),
        "set_menu_hierarchy_mode",
        "get_menu_hierarchy_mode");

    BIND_ENUM_CONSTANT(MENU_AXIS_FIRST);
    BIND_ENUM_CONSTANT(MENU_DOMAIN_FIRST);
    BIND_ENUM_CONSTANT(MENU_HYBRID_AUTO);

    ClassDB::bind_method(D_METHOD("run_static_lints"), &TaskGraphEdit::run_static_lints);
    ClassDB::bind_method(D_METHOD("clear_lint_highlights"), &TaskGraphEdit::clear_lint_highlights);
    ClassDB::bind_method(D_METHOD("request_help"), &TaskGraphEdit::request_help);

    ADD_SIGNAL(MethodInfo("graph_lints_updated", PropertyInfo(Variant::ARRAY, "lints")));
}

void TaskGraphEdit::_ready() {
    MemoryGraphEdit::_ready();
    domain_tool::stamp_ui_selector(this, "tasks.graph_edit.canvas");
    domain_tool::attach_help_topic(this, "TaskGraphEditor");
}

void TaskGraphEdit::set_menu_hierarchy_mode(int p_mode) {
    if (p_mode < MENU_AXIS_FIRST || p_mode > MENU_HYBRID_AUTO) {
        return;
    }
    menu_hierarchy_mode = static_cast<MenuHierarchyMode>(p_mode);
}

int TaskGraphEdit::get_menu_hierarchy_mode() const {
    return static_cast<int>(menu_hierarchy_mode);
}

void TaskGraphEdit::_notification(int p_what) {
    MemoryGraphEdit::_notification(p_what);

    if (p_what == NOTIFICATION_THEME_CHANGED) {
        _update_theme_properties();
    }
}

void TaskGraphEdit::_style_popup_menu_recursive(
        PopupMenu* p_menu,
        const Ref<StyleBox>& p_panel_style,
        const Ref<StyleBox>& p_hover_style) {
    if (!p_menu) {
        return;
    }

    if (p_panel_style.is_valid()) {
        p_menu->add_theme_stylebox_override("panel", p_panel_style);
    }
    if (p_hover_style.is_valid()) {
        p_menu->add_theme_stylebox_override("hover", p_hover_style);
    }

    for (int i = 0; i < p_menu->get_child_count(); ++i) {
        if (PopupMenu* sub = Object::cast_to<PopupMenu>(p_menu->get_child(i))) {
            _style_popup_menu_recursive(sub, p_panel_style, p_hover_style);
        }
    }
}

void TaskGraphEdit::_update_theme_properties() {
    MemoryGraphEdit::_update_theme_properties();

    if (context_popup) {
        const Ref<StyleBox> panel_style = get_theme_stylebox("popup_menu_panel", "PopupMenu");
        const Ref<StyleBox> hover_style = get_theme_stylebox("popup_menu_hover", "PopupMenu");

        for (int i = 0; i < context_popup->get_child_count(); ++i) {
            if (PopupMenu* sub = Object::cast_to<PopupMenu>(context_popup->get_child(i))) {
                _style_popup_menu_recursive(sub, panel_style, hover_style);
            }
        }
    }
}

bool TaskGraphEdit::_strategy_supports_layout(core::MemoryStrategy p_strategy, core::BufferLayoutType p_layout) const {
    using namespace core;
    BufferLayoutType strategy_layout_mask = BufferLayoutType::NONE;

    switch (p_strategy) {
        case MemoryStrategy::FlatStrategy:      strategy_layout_mask = BufferLayoutType::FLAT; break;
        case MemoryStrategy::SoAStrategy:       strategy_layout_mask = BufferLayoutType::SOA; break;
        case MemoryStrategy::AoSStrategy:       strategy_layout_mask = BufferLayoutType::AOS; break;
        case MemoryStrategy::Spatial2DStrategy:
        case MemoryStrategy::Spatial3DStrategy:
        case MemoryStrategy::Spatial4DStrategy: strategy_layout_mask = BufferLayoutType::ANY_SPATIAL; break;
        case MemoryStrategy::TiledSoAStrategy:  strategy_layout_mask = BufferLayoutType::TILED_SOA; break;
        case MemoryStrategy::RingStrategy:      strategy_layout_mask = BufferLayoutType::RING; break;
        case MemoryStrategy::PagedStrategy:     strategy_layout_mask = BufferLayoutType::PAGED; break;
        default: break;
    }

    return core::has_layout(p_layout, strategy_layout_mask);
}

String TaskGraphEdit::_resolve_task_menu_path(
        const String& p_axis_name,
        const String& p_raw_category,
        const String& p_domain_prefix,
        bool& r_is_direct_axis_item) const {
    const String raw_cat = p_raw_category.strip_edges();
    const bool is_promoted = raw_cat.begins_with("@");
    String clean_cat = is_promoted ? raw_cat.substr(1).strip_edges() : raw_cat;

    if (!p_domain_prefix.is_empty() && !clean_cat.is_empty()) {
        const String prefix_slash = p_domain_prefix + String("/");
        if (clean_cat.nocasecmp_to(p_domain_prefix) == 0) {
            clean_cat = String();
        } else if (clean_cat.begins_with(prefix_slash)) {
            clean_cat = clean_cat.substr(prefix_slash.length()).strip_edges();
        }
    }

    const bool is_general = clean_cat.is_empty() || clean_cat == "General";
    r_is_direct_axis_item = false;

    if (p_domain_prefix.is_empty()) {
        if (menu_hierarchy_mode == MENU_HYBRID_AUTO && is_promoted && !is_general) {
            return clean_cat + String("/") + p_axis_name;
        }
        if (menu_hierarchy_mode == MENU_DOMAIN_FIRST) {
            if (is_general) {
                r_is_direct_axis_item = true;
                return p_axis_name;
            }
            return clean_cat + String("/") + p_axis_name;
        }
        if (is_general) {
            r_is_direct_axis_item = true;
            return p_axis_name;
        }
        return p_axis_name + String("/") + clean_cat;
    }

    if (menu_hierarchy_mode == MENU_AXIS_FIRST) {
        if (is_general) {
            return p_axis_name + String("/") + p_domain_prefix;
        }
        return p_axis_name + String("/") + p_domain_prefix + String("/") + clean_cat;
    }

    if (is_general) {
        r_is_direct_axis_item = true;
        return p_domain_prefix + String("/") + p_axis_name;
    }
    return p_domain_prefix + String("/") + p_axis_name + String("/") + clean_cat;
}

TypedArray<String> TaskGraphEdit::_get_new_node_types() const {
    auto* mutable_this = const_cast<TaskGraphEdit*>(this);
    mutable_this->spawn_options_cache.clear();

    if (!mutable_this->context_popup) {
        return TypedArray<String>();
    }

    for (int i = mutable_this->context_popup->get_child_count() - 1; i >= 0; --i) {
        Node* child = mutable_this->context_popup->get_child(i);
        if (Object::cast_to<PopupMenu>(child)) {
            mutable_this->context_popup->remove_child(child);
            child->queue_free();
        }
    }

    const Ref<StyleBox> panel_style = mutable_this->get_theme_stylebox("popup_menu_panel", "PopupMenu");
    const Ref<StyleBox> hover_style = mutable_this->get_theme_stylebox("popup_menu_hover", "PopupMenu");

    auto get_or_create_submenu_path = [&](PopupMenu* p_root, const String& p_path) -> PopupMenu* {
        if (!p_root || p_path.is_empty()) {
            return p_root;
        }

        const PackedStringArray segments = p_path.split("/", false);
        PopupMenu* current_menu = p_root;

        for (int s = 0; s < segments.size(); ++s) {
            const String segment = segments[s].strip_edges();
            if (segment.is_empty()) {
                continue;
            }

            PopupMenu* existing_sub = nullptr;
            for (int c = 0; c < current_menu->get_child_count(); ++c) {
                if (PopupMenu* candidate = Object::cast_to<PopupMenu>(current_menu->get_child(c))) {
                    if (candidate->get_name() == StringName(segment)) {
                        existing_sub = candidate;
                        break;
                    }
                }
            }

            if (!existing_sub) {
                existing_sub = memnew(PopupMenu);
                existing_sub->set_name(segment);
                current_menu->add_child(existing_sub);
                current_menu->add_submenu_node_item(segment, existing_sub);

                if (panel_style.is_valid()) {
                    existing_sub->add_theme_stylebox_override("panel", panel_style);
                }
                if (hover_style.is_valid()) {
                    existing_sub->add_theme_stylebox_override("hover", hover_style);
                }

                existing_sub->connect("id_pressed", Callable(mutable_this, "_popup_select"));
            }

            current_menu = existing_sub;
        }

        return current_menu;
    };

    mutable_this->active_filter_mask = 0;
    if (drag_source_port != -1 && !drag_source_node.is_empty()) {
        if (TaskGraphNode* source_task_node = Object::cast_to<TaskGraphNode>(get_node_or_null(NodePath(drag_source_node)))) {
            if (const Ref<TaskResource> task_res = source_task_node->get_task_node_resource(); task_res.is_valid()) {
                if (const Ref<MemoryGrantResource> grant_res = task_res->get_memory_grant(); grant_res.is_valid()) {
                    const TypedArray<GrantPartResource> parts = grant_res->get_configured_parts();
                    if (drag_source_port >= 0 && drag_source_port < parts.size()) {
                        if (const Ref<GrantPartResource> target_part = parts[drag_source_port]; target_part.is_valid()) {
                            mutable_this->active_filter_mask = static_cast<uint32_t>(target_part->get_buffer_type());
                        }
                    }
                }
            }
        }
    }

    const auto layout_requirement = static_cast<core::BufferLayoutType>(mutable_this->active_filter_mask);
    const bool check_layout = layout_requirement != core::BufferLayoutType::NONE && layout_requirement != core::BufferLayoutType::ANY;

    int current_global_id = MENU_SPAWN_NODE_START;

    struct PendingMenuEntry {
        String menu_path;
        String display_name;
        uint32_t logic_id;
        bool is_direct_axis_item;
    };

    auto process_matrix = [&](
            const Dictionary& p_matrix,
            TaskCategory p_category,
            const String& p_axis_name,
            const StringName& p_plugin_domain,
            const String& p_domain_prefix) {
        const Array keys = p_matrix.keys();
        std::vector<PendingMenuEntry> valid_entries;
        valid_entries.reserve(static_cast<size_t>(keys.size()));

        for (int i = 0; i < keys.size(); ++i) {
            const String logic_str = keys[i];
            const uint32_t logic_id = (p_category == CATEGORY_MANUAL) ? UINT32_MAX : static_cast<uint32_t>(logic_str.to_int());
            const Dictionary logic_def = p_matrix[keys[i]];

            if (check_layout && logic_def.has("valid_combinations")) {
                const PackedInt64Array valid_hashes = logic_def["valid_combinations"];
                bool has_compatible_strategy = false;

                for (int h = 0; h < valid_hashes.size(); ++h) {
                    const uint64_t hash = static_cast<uint64_t>(valid_hashes[h]);
                    const uint32_t s_index = (p_category == CATEGORY_QUERY)
                            ? core::TaskMatrixStrides::extract_strategy_4d(hash)
                            : core::TaskMatrixStrides::extract_strategy_3d(hash);

                    if (_strategy_supports_layout(static_cast<core::MemoryStrategy>(s_index), layout_requirement)) {
                        has_compatible_strategy = true;
                        break;
                    }
                }

                if (!has_compatible_strategy) {
                    continue;
                }
            }

            const String display_name = (p_category == CATEGORY_MANUAL)
                    ? logic_str
                    : String(logic_def.get("name", logic_str));
            const String raw_category = String(logic_def.get("category", "General"));

            bool is_direct_axis_item = false;
            const String menu_path = _resolve_task_menu_path(
                    p_axis_name,
                    raw_category,
                    p_domain_prefix,
                    is_direct_axis_item);

            valid_entries.push_back({menu_path, display_name, logic_id, is_direct_axis_item});
        }

        auto register_entry = [&](const PendingMenuEntry& p_entry, bool p_insert_separator_if_has_submenus) {
            PopupMenu* target_menu = get_or_create_submenu_path(mutable_this->context_popup, p_entry.menu_path);
            if (!target_menu) {
                return;
            }

            if (p_insert_separator_if_has_submenus && target_menu->get_child_count() > 0) {
                target_menu->add_separator();
            }

            SpawnDescriptor desc;
            desc.plugin_domain = p_plugin_domain;
            desc.category = p_category;
            desc.logic_id = p_entry.logic_id;
            desc.task_name = StringName(p_entry.display_name);
            mutable_this->spawn_options_cache.push_back(desc);

            if (!_menu_has_option(target_menu, p_entry.display_name)) {
                target_menu->add_item(p_entry.display_name, current_global_id);
            }
            ++current_global_id;
        };

        for (const PendingMenuEntry& entry : valid_entries) {
            if (!entry.is_direct_axis_item) {
                register_entry(entry, false);
            }
        }

        bool separator_checked = false;
        for (const PendingMenuEntry& entry : valid_entries) {
            if (entry.is_direct_axis_item) {
                register_entry(entry, !separator_checked);
                separator_checked = true;
            }
        }
    };

    const StringName core_domain("Core");
    process_matrix(core::IdeamTaskRegistry::get_ui_transform_matrix(core_domain), CATEGORY_TRANSFORM, "Transform", core_domain, "");
    process_matrix(core::IdeamTaskRegistry::get_ui_metadata_matrix(core_domain), CATEGORY_METADATA, "Metadata", core_domain, "");
    process_matrix(core::IdeamTaskRegistry::get_ui_query_matrix(core_domain), CATEGORY_QUERY, "Query", core_domain, "");
    process_matrix(core::IdeamTaskRegistry::get_ui_utility_matrix(), CATEGORY_MANUAL, "Utility", core_domain, "");

    if (core::IdeamTaskRegistry* registry = core::IdeamTaskRegistry::get_singleton()) {
        const PackedStringArray active_domains = registry->get_active_domains();
        for (int d = 0; d < active_domains.size(); ++d) {
            const StringName domain_name(active_domains[d]);
            if (domain_name == core_domain) {
                continue;
            }

            String domain_prefix = registry->get_domain_ui_prefix(domain_name);
            if (domain_prefix.is_empty()) {
                domain_prefix = String(domain_name);
            }

            process_matrix(registry->get_domain_transform_matrix(domain_name), CATEGORY_TRANSFORM, "Transform", domain_name, domain_prefix);
            process_matrix(registry->get_domain_metadata_matrix(domain_name), CATEGORY_METADATA, "Metadata", domain_name, domain_prefix);
            process_matrix(registry->get_domain_query_matrix(domain_name), CATEGORY_QUERY, "Query", domain_name, domain_prefix);
        }
    }

    return TypedArray<String>();
}

bool TaskGraphEdit::_menu_has_option(PopupMenu* p_menu, const String& p_option) const {
    if (!p_menu) {
        return false;
    }
    const int32_t count = p_menu->get_item_count();
    for (int32_t i = 0; i < count; ++i) {
        if (p_menu->get_item_text(i) == p_option) {
            return true;
        }
    }
    return false;
}

void TaskGraphEdit::_spawn_node_by_type(int p_type_id) {
    if (current_blueprint.is_null()) {
        return;
    }
    if (p_type_id < 0 || p_type_id >= static_cast<int>(spawn_options_cache.size())) {
        return;
    }

    const SpawnDescriptor& desc = spawn_options_cache[static_cast<size_t>(p_type_id)];
    const StringName unique_name = String("TaskNode_") + String::num_int64(UtilityFunctions::randi());

    Ref<TaskResource> new_res;

    switch (desc.category) {
        case CATEGORY_TRANSFORM: {
            Ref<TransformTaskResource> res;
            res.instantiate();
            res->set_task_type(TASK_NATIVE_CPU);
            res->set_logic_id(desc.logic_id);
            new_res = res;
            break;
        }
        case CATEGORY_METADATA: {
            Ref<MetadataTaskResource> res;
            res.instantiate();
            res->set_task_type(TASK_NATIVE_CPU);
            res->set_logic_id(desc.logic_id);
            new_res = res;
            break;
        }
        case CATEGORY_QUERY: {
            Ref<QueryTaskResource> res;
            res.instantiate();
            res->set_task_type(TASK_QUERY_CULLER);
            res->set_logic_id(desc.logic_id);
            new_res = res;
            break;
        }
        case CATEGORY_MANUAL: {
            const Dictionary utility_matrix = core::IdeamTaskRegistry::get_ui_utility_matrix();
            if (utility_matrix.has(desc.task_name)) {
                const Dictionary task_def = utility_matrix[desc.task_name];
                const StringName res_class = task_def.get("resource_class", StringName());
                if (res_class == StringName("EntryFillTaskResource")) {
                    Ref<EntryFillTaskResource> r;
                    r.instantiate();
                    new_res = r;
                } else if (res_class == StringName("SubGraphTaskResource")) {
                    Ref<SubGraphTaskResource> r;
                    r.instantiate();
                    new_res = r;
                } else if (!String(res_class).is_empty() && ClassDB::can_instantiate(res_class)) {
                    new_res = ClassDB::instantiate(res_class);
                }
            }
            if (new_res.is_valid()) {
                new_res->set_task_type(TASK_NATIVE_CPU);
            } else {
                UtilityFunctions::printerr("TaskGraphEdit: Manual task resource factory not found for ", desc.task_name);
                return;
            }
            break;
        }
        default:
            return;
    }

    new_res->set_node_name(unique_name);
    new_res->set_task_name(desc.task_name);
    new_res->set_base_logic_id(desc.logic_id);
    new_res->set_plugin_domain(desc.plugin_domain);

    Vector2 spawn_pos = popup_position;
    if (get_zoom() > 0.0f) {
        spawn_pos = (spawn_pos + get_scroll_offset()) / get_zoom();
    }
    new_res->set_position_offset(spawn_pos);

    Dictionary matrix;
    if (desc.category == CATEGORY_METADATA) {
        matrix = core::IdeamTaskRegistry::get_ui_metadata_matrix(desc.plugin_domain);
    } else if (desc.category == CATEGORY_TRANSFORM) {
        matrix = core::IdeamTaskRegistry::get_ui_transform_matrix(desc.plugin_domain);
    } else if (desc.category == CATEGORY_QUERY) {
        matrix = core::IdeamTaskRegistry::get_ui_query_matrix(desc.plugin_domain);
    }

    const String logic_str = String::num_int64(desc.logic_id);
    if (matrix.has(logic_str)) {
        const Dictionary logic_def = matrix[logic_str];
        if (logic_def.has("variant_labels")) {
            const PackedStringArray labels = logic_def["variant_labels"];
            new_res->set_logic_variant_labels(labels);
        }
    }

    if (!drag_source_node.is_empty()) {
        if (TaskGraphNode* source_task_node = Object::cast_to<TaskGraphNode>(get_node_or_null(NodePath(drag_source_node)))) {
            if (const Ref<TaskResource> task_res = source_task_node->get_task_node_resource(); task_res.is_valid()) {
                if (const Ref<MemoryGrantResource> grant_res = task_res->get_memory_grant(); grant_res.is_valid()) {
                    new_res->set_memory_grant(grant_res);
                }
            }
        }

        Dictionary edge;
        edge["from"] = drag_source_node;
        edge["from_port"] = drag_source_port;
        edge["to"] = unique_name;
        edge["to_port"] = 0;
        edge["access_mode"] = static_cast<int>(core::BufferAccessMode::READ);

        current_blueprint->action_add_edge(edge);

        drag_source_node = StringName();
        drag_source_port = -1;

        if (current_blueprint.is_valid()) {
            _refresh_edge_cache();
            queue_redraw();
        }
    }

    current_blueprint->action_add_node(new_res);
}

IdeamGraphNode* TaskGraphEdit::_create_graph_node(const Ref<IdeamGraphNodeResource>& p_node_res) {
    const Ref<TaskResource> task_res = p_node_res;
    if (task_res.is_null()) {
        return nullptr;
    }

    IdeamGraphNode* new_node = nullptr;
    const StringName res_class = task_res->get_class();

    if (Object::cast_to<TransformTaskResource>(task_res.ptr())) {
        new_node = memnew(TransformTaskGraphNode);
    } else if (Object::cast_to<QueryTaskResource>(task_res.ptr())) {
        new_node = memnew(QueryTaskGraphNode);
    } else if (Object::cast_to<MetadataTaskResource>(task_res.ptr())) {
        new_node = memnew(MetadataTaskGraphNode);
    } else if (Object::cast_to<EntryFillTaskResource>(task_res.ptr())) {
        new_node = memnew(EntryFillTaskGraphNode);
    } else if (Object::cast_to<SubGraphTaskResource>(task_res.ptr())) {
        new_node = memnew(SubGraphTaskGraphNode);
    } else {
        const StringName task_name = task_res->get_task_name();
        const Dictionary utility_matrix = core::IdeamTaskRegistry::get_ui_utility_matrix();
        if (utility_matrix.has(task_name)) {
            const Dictionary task_def = utility_matrix[task_name];
            const StringName node_class = task_def.get("node_class", StringName());
            if (!String(node_class).is_empty() && ClassDB::can_instantiate(node_class)) {
                new_node = Object::cast_to<IdeamGraphNode>(ClassDB::instantiate(node_class).operator Object*());
            }
        }
    }

    if (new_node) {
        new_node->connect("memory_grant_requested", Callable(this, "_on_node_memory_grant_requested"));
        new_node->connect("active_grants_requested", Callable(this, "_on_active_grants_requested"));
        new_node->connect("buffer_names_requested", Callable(this, "_on_buffer_names_requested"));
        new_node->connect("connections_requested", Callable(this, "_on_node_connections_requested"));
        new_node->connect("duplicate_requested", Callable(this, "_on_node_duplicate_requested"));
        new_node->connect("delete_requested", Callable(this, "_on_node_delete_requested"));
    } else {
        UtilityFunctions::printerr("TaskGraphEdit: Failed to resolve UI GraphNode class for data payload: ", res_class);
    }

    return new_node;
}

void TaskGraphEdit::_on_node_duplicate_requested(const StringName& p_node_name) {
    if (current_blueprint.is_null()) {
        return;
    }

    TaskGraphNode* task_node = Object::cast_to<TaskGraphNode>(get_node_or_null(NodePath(p_node_name)));
    if (!task_node) {
        return;
    }

    const Ref<TaskResource> source_res = task_node->get_task_node_resource();
    if (source_res.is_null()) {
        return;
    }

    const Ref<TaskResource> duplicated_res = source_res->duplicate(true);
    const StringName unique_name = String("TaskNode_") + String::num_int64(UtilityFunctions::randi());
    duplicated_res->set_node_name(unique_name);
    duplicated_res->set_position_offset(duplicated_res->get_position_offset() + Vector2(30.0f, 30.0f));

    current_blueprint->action_add_node(duplicated_res);
}

void TaskGraphEdit::_on_node_delete_requested(const StringName& p_node_name) {
    if (current_blueprint.is_null()) {
        return;
    }
    current_blueprint->action_remove_node(p_node_name);
}

void TaskGraphEdit::clear_lint_highlights() {
    for (int i = 0; i < get_child_count(); ++i) {
        if (GraphNode* gnode = Object::cast_to<GraphNode>(get_child(i))) {
            gnode->set_self_modulate(Color(1.0f, 1.0f, 1.0f, 1.0f));
        }
    }
}

Array TaskGraphEdit::run_static_lints() {
    Array lints;
    clear_lint_highlights();
    if (current_blueprint.is_null()) {
        emit_signal("graph_lints_updated", lints);
        return lints;
    }

    auto flag_node = [&](const StringName& p_node_name, const String& p_code, const String& p_severity, const String& p_message) {
        Dictionary item;
        item["node_name"] = p_node_name;
        item["code"] = p_code;
        item["severity"] = p_severity;
        item["message"] = p_message;
        lints.push_back(item);

        if (GraphNode* gnode = Object::cast_to<GraphNode>(get_node_or_null(NodePath(p_node_name)))) {
            gnode->set_self_modulate(Color(1.0f, 0.82f, 0.45f, 1.0f));
            const String existing = gnode->get_tooltip_text();
            const String tag = String("[Lint: ") + p_code + String("] ") + p_message;
            gnode->set_tooltip_text(existing.is_empty() ? tag : (existing + String("\n") + tag));
        }
    };

    HashMap<StringName, Ref<TaskResource>> task_map;
    const TypedArray<Ref<IdeamGraphNodeResource>> nodes = current_blueprint->get_nodes();
    for (int i = 0; i < nodes.size(); ++i) {
        if (const Ref<TaskResource> tr = nodes[i]; tr.is_valid()) {
            task_map[tr->get_node_name()] = tr;
        }
    }

    const Array waves = current_blueprint->get_execution_waves();
    int consecutive_single_waves = 0;
    Array single_chain_nodes;

    for (int w = 0; w < waves.size(); ++w) {
        const Array wave_nodes = waves[w];
        if (wave_nodes.size() == 1) {
            ++consecutive_single_waves;
            single_chain_nodes.push_back(wave_nodes[0]);
        } else {
            if (consecutive_single_waves >= 4) {
                for (int k = 0; k < single_chain_nodes.size(); ++k) {
                    flag_node(
                        StringName(single_chain_nodes[k]),
                        "underutilized_cores",
                        "warning",
                        "Part of a long sequential chain of 1-node waves; break unneeded edges so WorkerThreadPool can parallelize.");
                }
            }
            consecutive_single_waves = 0;
            single_chain_nodes.clear();
        }

        if (wave_nodes.size() > 1) {
            for (int j = 0; j < wave_nodes.size(); ++j) {
                const StringName nname = wave_nodes[j];
                if (task_map.has(nname) && task_map[nname]->get_task_type() == static_cast<int>(core::TaskTypeDOD::GODOT_REFLECTION)) {
                    flag_node(
                        nname,
                        "main_thread_bottleneck",
                        "warning",
                        "GODOT_REFLECTION node sits in a multi-node parallel wave; SceneTree calls run on the calling thread and can stall wave completion.");
                }
            }
        }
    }

    if (consecutive_single_waves >= 4) {
        for (int k = 0; k < single_chain_nodes.size(); ++k) {
            flag_node(
                StringName(single_chain_nodes[k]),
                "underutilized_cores",
                "warning",
                "Part of a long sequential chain of 1-node waves; break unneeded edges so WorkerThreadPool can parallelize.");
        }
    }

    const Ref<MemoryManagerResource> mgr = current_blueprint->get_memory_manager();
    const TypedArray<MemoryBufferResource> schemas = mgr.is_valid() ? mgr->get_buffer_schemas() : TypedArray<MemoryBufferResource>();

    for (int i = 0; i < nodes.size(); ++i) {
        const Ref<TransformTaskResource> ttr = nodes[i];
        if (ttr.is_null()) {
            continue;
        }

        const Dictionary props = ttr->get_task_properties();
        int target_buf = -1;
        if (props.has("target_buffer_id")) {
            target_buf = static_cast<int>(props["target_buffer_id"]);
        } else if (props.has("position_buffer_id")) {
            target_buf = static_cast<int>(props["position_buffer_id"]);
        } else if (props.has("buffer_id")) {
            target_buf = static_cast<int>(props["buffer_id"]);
        }

        if (target_buf >= 0 && target_buf < schemas.size()) {
            if (const Ref<MemoryBufferResource> buf_res = schemas[target_buf]; buf_res.is_valid()) {
                const bool is_aos = (buf_res->get_layout_type() == static_cast<int>(core::BufferLayoutType::AOS));
                const bool is_sparse = (buf_res->get_enable_shadowing() && buf_res->get_selection_mode() == static_cast<int>(core::SelectionMode::SPARSE));
                if (is_aos || is_sparse) {
                    flag_node(
                        ttr->get_node_name(),
                        "simd_mismatch",
                        "info",
                        "Transform kernel reads an AOS layout or SPARSE selection; switch to SOA/TILED_SOA with RANGE/DENSE selection for 256-bit AVX2/FMA vectorization.");
                }
            }
        }
    }

    emit_signal("graph_lints_updated", lints);
    return lints;
}

void TaskGraphEdit::request_help() {
    Dictionary ctx;
    if (current_blueprint.is_valid()) {
        ctx["resource_path"] = current_blueprint->get_path();
    }
    ToolRegistry::get_singleton().dispatch_help_request("TaskGraphEditor", "tasks.graph_edit.canvas", ctx);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

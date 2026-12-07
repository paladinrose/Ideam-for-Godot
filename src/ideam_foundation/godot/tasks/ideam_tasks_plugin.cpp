#ifdef TOOLS_ENABLED

#include "godot/tasks/ideam_tasks_plugin.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "godot/tasks/task_graph_edit.h"
#include "godot/tasks/task_graph_inspector.h"
#include "godot/tasks/task_graph_resource.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <initializer_list>

using namespace godot;

namespace ideam::godot_ext {

IdeamTasksPlugin* IdeamTasksPlugin::singleton = nullptr;

void IdeamTasksPlugin::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_manifest_updated"), &IdeamTasksPlugin::_on_manifest_updated);
    ClassDB::bind_method(D_METHOD("_on_tree_node_added", "node"), &IdeamTasksPlugin::_on_tree_node_added);
    ClassDB::bind_method(D_METHOD("_on_tree_node_removed", "node"), &IdeamTasksPlugin::_on_tree_node_removed);
    ClassDB::bind_static_method("IdeamTasksPlugin", D_METHOD("undo_redo"), &IdeamTasksPlugin::undo_redo);
}

IdeamTasksPlugin::IdeamTasksPlugin() {
    singleton = this;
}

IdeamTasksPlugin::~IdeamTasksPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamTasksPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamTasks", true);
    register_to_ecosystem("WizardSettings", "IdeamTasks", String(TASKS_SETTINGS_PATH.data()));

    if (core::IdeamTaskRegistry* registry = core::IdeamTaskRegistry::get_singleton()) {
        registry->sync_active_domains_from_config();

        if (!registry->is_connected("manifest_updated", Callable(this, "_on_manifest_updated"))) {
            registry->connect("manifest_updated", Callable(this, "_on_manifest_updated"));
        }

        add_tool_menu_item("Update Task Manifest", Callable(registry, "bake_manifest"));
    }

    if (SceneTree* tree = get_tree()) {
        if (tree->get_root()) {
            _discover_active_companion_plugins(tree->get_root());
        }
        if (!tree->is_connected("node_added", Callable(this, "_on_tree_node_added"))) {
            tree->connect("node_added", Callable(this, "_on_tree_node_added"));
        }
        if (!tree->is_connected("node_removed", Callable(this, "_on_tree_node_removed"))) {
            tree->connect("node_removed", Callable(this, "_on_tree_node_removed"));
        }
    }

    _check_manifest_and_setup();

    auto& reg = ToolRegistry::get_singleton();
    const StringName ws_id("TaskGraphEditor");

    reg.register_control({
        ws_id,
        "TaskGraphResource",
        "Tasks",
        "Task Graph Editor",
        UPDATE_ON_COMMIT,
        [](const Ref<Resource>& p_asset, const Ref<ToolContext>& p_ctx) -> Control* {
            (void)p_ctx;
            auto* edit = memnew(TaskGraphEdit);
            const Ref<TaskGraphResource> tgr = p_asset;
            if (tgr.is_valid()) {
                edit->set_blueprint(tgr);
            }
            return edit;
        },
        [](Control* p_ctrl, const Ref<Resource>& p_asset, const Ref<ToolContext>& p_ctx) {
            (void)p_ctx;
            if (auto* edit = Object::cast_to<TaskGraphEdit>(p_ctrl)) {
                const Ref<TaskGraphResource> tgr = p_asset;
                if (tgr.is_valid()) {
                    edit->set_blueprint(tgr);
                }
            }
        },
        PackedStringArray({"tasks", "dod", "graph", "worker_thread_pool", "lints", "simd"}),
        StringName("TaskGraphEditor"),
        PackedStringArray({"ideam_task_graph_basics"}),
        StringName("IdeamTasks")
    });

    auto add_desc = [&](const char* p_id, ToolTier p_tier, const char* p_name, const char* p_desc,
                        std::initializer_list<const char*> p_classes, std::initializer_list<const char*> p_tags) {
        Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id(StringName("IdeamTasks"));
        d->set_display_name(p_name);
        d->set_description(p_desc);
        PackedStringArray cls;
        for (const char* c : p_classes) {
            cls.append(c);
        }
        d->set_handled_classes(cls);
        PackedStringArray tgs;
        for (const char* t : p_tags) {
            tgs.append(t);
        }
        d->set_semantic_tags(tgs);
        d->set_help_topic_id(StringName(p_id));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "TaskGraphEditor", TOOL_TIER_BRIDGE, "DOD Task Graph Editor",
        "Visual execution-wave editor with static performance lints (Main-Thread Bottleneck, Underutilized Cores, SIMD Mismatch) and WorkerThreadPool wave dispatch.",
        {"TaskGraphResource", "TaskResource"},
        {"tasks", "dod", "waves", "worker_thread_pool", "lints", "simd"});
    add_desc(
        "TaskGraphHost", TOOL_TIER_DOMAIN, "Task Graph Host",
        "Runtime Godot Node executing compiled TaskGraphDOD waves with WorkerThreadPool dispatch, intra-task range slicing, and live per-wave CPU/GPU telemetry.",
        {"TaskGraphHost"},
        {"tasks", "runtime", "telemetry", "worker_thread_pool"});
}

void IdeamTasksPlugin::_exit_tree() {
    remove_tool_menu_item("Update Task Manifest");

    if (SceneTree* tree = get_tree()) {
        if (tree->is_connected("node_added", Callable(this, "_on_tree_node_added"))) {
            tree->disconnect("node_added", Callable(this, "_on_tree_node_added"));
        }
        if (tree->is_connected("node_removed", Callable(this, "_on_tree_node_removed"))) {
            tree->disconnect("node_removed", Callable(this, "_on_tree_node_removed"));
        }
    }

    if (core::IdeamTaskRegistry* registry = core::IdeamTaskRegistry::get_singleton()) {
        if (registry->is_connected("manifest_updated", Callable(this, "_on_manifest_updated"))) {
            registry->disconnect("manifest_updated", Callable(this, "_on_manifest_updated"));
        }
    }

    if (task_inspector.is_valid()) {
        if (manifest_valid) {
            remove_inspector_plugin(task_inspector);
        }
        task_inspector.unref();
    }
    manifest_valid = false;

    auto& reg = ToolRegistry::get_singleton();
    reg.unregister_workspace_controls("TaskGraphEditor");
    reg.unregister_plugin_tools("IdeamTasks");

    set_plugin_active("IdeamTasks", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamTasksPlugin::_discover_active_companion_plugins(Node* p_root) {
    if (!p_root) {
        return;
    }

    _try_mount_companion_plugin(p_root);

    Node* root_window = get_tree() ? static_cast<Node*>(get_tree()->get_root()) : nullptr;
    const int child_count = p_root->get_child_count();
    for (int i = 0; i < child_count; ++i) {
        Node* child = p_root->get_child(i);
        if (Object::cast_to<EditorPlugin>(child) || child->get_class() == "EditorNode" || p_root == root_window) {
            _discover_active_companion_plugins(child);
        }
    }
}

void IdeamTasksPlugin::_try_mount_companion_plugin(Node* p_node) {
    if (!p_node || p_node == this) {
        return;
    }
    if (p_node->has_method("register_task_domain_pack")) {
        p_node->call("register_task_domain_pack");
    }
}

void IdeamTasksPlugin::_try_unmount_companion_plugin(Node* p_node) {
    if (!p_node || p_node == this) {
        return;
    }
    if (p_node->has_method("get_task_domain_name")) {
        const StringName domain_name = p_node->call("get_task_domain_name");
        if (!String(domain_name).is_empty()) {
            if (auto* registry = core::IdeamTaskRegistry::get_singleton()) {
                registry->set_domain_pack_active(domain_name, false);
            }
        }
    }
}

void IdeamTasksPlugin::_on_tree_node_added(Node* p_node) {
    _try_mount_companion_plugin(p_node);
}

void IdeamTasksPlugin::_on_tree_node_removed(Node* p_node) {
    _try_unmount_companion_plugin(p_node);
}

void IdeamTasksPlugin::_on_manifest_updated() {
    _check_manifest_and_setup();
}

void IdeamTasksPlugin::_check_manifest_and_setup() {
    core::IdeamTaskRegistry* registry = core::IdeamTaskRegistry::get_singleton();

    if (registry && registry->are_active_manifests_valid()) {
        if (!manifest_valid) {
            manifest_valid = true;
            Ref<TaskGraphInspector> insp;
            insp.instantiate();
            insp->set_tool_context(get_or_create_plugin_tool_context());
            insp->set_editor_undo_redo(get_undo_redo());
            task_inspector = insp;
            add_inspector_plugin(task_inspector);
        }
    } else {
        if (manifest_valid && task_inspector.is_valid()) {
            remove_inspector_plugin(task_inspector);
            task_inspector.unref();
        }
        manifest_valid = false;

        String outdated_list = "Core";
        if (registry) {
            const PackedStringArray outdated = registry->get_outdated_active_domains();
            if (!outdated.is_empty()) {
                outdated_list = String(", ").join(outdated);
            }
        }

        UtilityFunctions::push_warning(
            "IdeamTasks: Task Manifest version mismatch or missing for domain(s): [",
            outdated_list,
            "]. Please go to Project > Tools > Update Task Manifest. Task Graph Editing is currently disabled.");
    }
}

EditorUndoRedoManager* IdeamTasksPlugin::undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

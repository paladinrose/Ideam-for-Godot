#ifdef TOOLS_ENABLED

#include "godot/project_tools/ideam_project_plugin.h"

#include "godot/project_tools/ideam_project_contribution_registry.h"
#include "godot/project_tools/project_blueprint_resource.h"
#include "godot/project_tools/ui/project_blueprint_editor.h"
#include "godot/project_tools/ui/project_workspace.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/confirmation_dialog.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <string>
#include <unordered_set>

using namespace godot;

namespace ideam::godot_ext {

IdeamProjectPlugin *IdeamProjectPlugin::singleton_ = nullptr;

void IdeamProjectPlugin::_bind_methods() {
    ADD_SIGNAL(MethodInfo(
            "plugin_enable_cascade_warning",
            PropertyInfo(Variant::STRING_NAME, "plugin_id"),
            PropertyInfo(Variant::PACKED_STRING_ARRAY, "missing_dependencies"),
            PropertyInfo(Variant::DICTIONARY, "plan")));
    ADD_SIGNAL(MethodInfo(
            "plugin_disable_cascade_warning",
            PropertyInfo(Variant::STRING_NAME, "plugin_id"),
            PropertyInfo(Variant::PACKED_STRING_ARRAY, "affected_dependents"),
            PropertyInfo(Variant::DICTIONARY, "plan")));
    ADD_SIGNAL(MethodInfo("plugin_ecosystem_changed"));

    ClassDB::bind_method(D_METHOD("open_project_workspace"), &IdeamProjectPlugin::open_project_workspace);
    ClassDB::bind_method(
            D_METHOD("open_dependency_audit_dialog"),
            &IdeamProjectPlugin::open_dependency_audit_dialog);
    ClassDB::bind_method(D_METHOD("get_dependency_manifest"), &IdeamProjectPlugin::get_dependency_manifest);
    ClassDB::bind_method(
            D_METHOD("check_enable_cascade", "plugin_id"),
            &IdeamProjectPlugin::check_enable_cascade);
    ClassDB::bind_method(
            D_METHOD("check_disable_cascade", "plugin_id"),
            &IdeamProjectPlugin::check_disable_cascade);
    ClassDB::bind_method(
            D_METHOD("audit_ecosystem_dependencies"),
            &IdeamProjectPlugin::audit_ecosystem_dependencies);
    ClassDB::bind_method(
            D_METHOD("request_enable_plugin_with_cascade", "plugin_id", "auto_enable_dependencies"),
            &IdeamProjectPlugin::request_enable_plugin_with_cascade,
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("request_disable_plugin_with_cascade", "plugin_id", "auto_disable_dependents"),
            &IdeamProjectPlugin::request_disable_plugin_with_cascade,
            DEFVAL(false));

    ClassDB::bind_method(D_METHOD("_on_tree_node_added", "node"), &IdeamProjectPlugin::_on_tree_node_added);
    ClassDB::bind_method(D_METHOD("_on_tree_node_removed", "node"), &IdeamProjectPlugin::_on_tree_node_removed);
    ClassDB::bind_method(D_METHOD("_on_cascade_dialog_confirmed"), &IdeamProjectPlugin::_on_cascade_dialog_confirmed);

    ClassDB::bind_static_method(
            "IdeamProjectPlugin",
            D_METHOD("undo_redo"),
            &IdeamProjectPlugin::get_static_undo_redo);
    ClassDB::bind_static_method(
            "IdeamProjectPlugin",
            D_METHOD("create_undo_redo_wrapper"),
            &IdeamProjectPlugin::create_undo_redo_wrapper);
}

IdeamProjectPlugin::IdeamProjectPlugin() {
    if (singleton_ == nullptr) {
        singleton_ = this;
    }
}

IdeamProjectPlugin::~IdeamProjectPlugin() {
    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

void IdeamProjectPlugin::_enter_tree() {
    if (singleton_ == nullptr) {
        singleton_ = this;
    }

    validate_script_templates();
    set_plugin_active("IdeamProjectTools", true);

    auto &reg = ToolRegistry::get_singleton();
    const StringName ws_id(ProjectWorkspace::WORKSPACE_ID);

    reg.register_control({
            ws_id,
            "ProjectBlueprintResource",
            "Blueprints",
            "Project Blueprint",
            UPDATE_EXPLICIT_TRIGGER,
            [](const Ref<Resource> &p_asset, const Ref<ToolContext> &p_ctx) -> Control * {
                Ref<ProjectBlueprintResource> bp = p_asset;
                if (bp.is_null()) return nullptr;
                auto *ed = memnew(ProjectBlueprintEditor);
                ed->set_tool_context(p_ctx);
                ed->set_blueprint(bp);
                return ed;
            },
            [](Control *p_ctrl, const Ref<Resource> &p_asset, const Ref<ToolContext> &p_ctx) {
                if (auto *ed = Object::cast_to<ProjectBlueprintEditor>(p_ctrl)) {
                    ed->set_tool_context(p_ctx);
                    ed->set_blueprint(p_asset);
                }
            } });

    reg.register_control({
            ws_id,
            "ProjectModuleManifest",
            "Modules",
            "Module Manifest",
            UPDATE_ON_COMMIT,
            [](const Ref<Resource> &p_asset, const Ref<ToolContext> &p_ctx) -> Control * {
                Ref<ProjectModuleManifest> mod = p_asset;
                if (mod.is_null()) return nullptr;
                auto *ed = memnew(ProjectBlueprintEditor);
                ed->set_tool_context(p_ctx);
                ed->set_manifest(mod);
                return ed;
            },
            [](Control *p_ctrl, const Ref<Resource> &p_asset, const Ref<ToolContext> &p_ctx) {
                if (auto *ed = Object::cast_to<ProjectBlueprintEditor>(p_ctrl)) {
                    ed->set_tool_context(p_ctx);
                    ed->set_manifest(p_asset);
                }
            } });

    Ref<ToolDescriptor> desc;
    desc.instantiate();
    desc->set_tool_id("IdeamProjectTools");
    desc->set_tier(TOOL_TIER_BRIDGE);
    desc->set_plugin_id("IdeamProjectTools");
    desc->set_display_name("Ideam Project Workspace & Dependency Auditor");
    desc->set_description(
            "New Project Blueprint wizard, module manifest authoring, cross-workspace handoff, "
            "and plugin dependency cascade validation.");
    PackedStringArray handled_classes;
    handled_classes.push_back("ProjectBlueprintResource");
    handled_classes.push_back("ProjectModuleManifest");
    handled_classes.push_back("PluginDependencyManifest");
    desc->set_handled_classes(handled_classes);
    PackedStringArray tags;
    tags.push_back("project");
    tags.push_back("blueprint");
    tags.push_back("scaffold");
    tags.push_back("dependencies");
    desc->set_semantic_tags(tags);
    reg.register_tool_descriptor(desc);

    add_tool_menu_item("Ideam/Project Workspace", Callable(this, "open_project_workspace"));
    add_tool_menu_item("Ideam/Audit Plugin Dependencies", Callable(this, "open_dependency_audit_dialog"));

    if (link_inspector_plugin_.is_null()) {
        link_inspector_plugin_.instantiate();
        add_inspector_plugin(link_inspector_plugin_);
    }
    if (palette_budget_inspector_plugin_.is_null()) {
        palette_budget_inspector_plugin_.instantiate();
        palette_budget_inspector_plugin_->set_tool_context(get_or_create_plugin_tool_context());
        add_inspector_plugin(palette_budget_inspector_plugin_);
    }

    if (SceneTree *tree = get_tree()) {
        if (!tree->is_connected("node_added", Callable(this, "_on_tree_node_added"))) {
            tree->connect("node_added", Callable(this, "_on_tree_node_added"));
        }
        if (!tree->is_connected("node_removed", Callable(this, "_on_tree_node_removed"))) {
            tree->connect("node_removed", Callable(this, "_on_tree_node_removed"));
        }
    }
}

void IdeamProjectPlugin::_exit_tree() {
    remove_tool_menu_item("Ideam/Project Workspace");
    remove_tool_menu_item("Ideam/Audit Plugin Dependencies");

    if (palette_budget_inspector_plugin_.is_valid()) {
        remove_inspector_plugin(palette_budget_inspector_plugin_);
        palette_budget_inspector_plugin_.unref();
    }
    if (link_inspector_plugin_.is_valid()) {
        remove_inspector_plugin(link_inspector_plugin_);
        link_inspector_plugin_.unref();
    }

    if (SceneTree *tree = get_tree()) {
        if (tree->is_connected("node_added", Callable(this, "_on_tree_node_added"))) {
            tree->disconnect("node_added", Callable(this, "_on_tree_node_added"));
        }
        if (tree->is_connected("node_removed", Callable(this, "_on_tree_node_removed"))) {
            tree->disconnect("node_removed", Callable(this, "_on_tree_node_removed"));
        }
    }

    if (auto *dlg = Object::cast_to<ConfirmationDialog>(ObjectDB::get_instance(ObjectID(cascade_dialog_id_)))) {
        dlg->hide();
        dlg->queue_free();
    }
    cascade_dialog_id_     = 0u;
    pending_action_        = PendingCascadeAction::NONE;
    pending_target_plugin_ = StringName();

    auto &reg = ToolRegistry::get_singleton();
    const StringName ws_id(ProjectWorkspace::WORKSPACE_ID);
    reg.unregister_class(ws_id, "ProjectBlueprintResource");
    reg.unregister_class(ws_id, "ProjectModuleManifest");
    reg.unregister_tool_descriptor("IdeamProjectTools");

    ProjectWorkspace::close_shared_window();
    set_plugin_active("IdeamProjectTools", false);
    IdeamEditorPlugin::_exit_tree();

    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

void IdeamProjectPlugin::open_project_workspace() {
    if (ProjectWorkspace *ws = ProjectWorkspace::get_or_create_shared_workspace()) {
        if (ws->get_active_asset().is_null()) {
            ws->discover_and_open_active_blueprint();
        }
    }
}

void IdeamProjectPlugin::open_dependency_audit_dialog() {
    const Dictionary report = audit_ecosystem_dependencies();
    const bool valid        = bool(report.get("valid", true));
    const PackedStringArray warnings = report.get("warnings", PackedStringArray());

    String text;
    if (valid) {
        text = "All currently active Ideam plugins satisfy their required dependencies.";
    } else {
        text = "Unsatisfied Ideam plugin dependencies detected:\n\n";
        for (int64_t i = 0; i < warnings.size(); ++i) {
            text += String("- ") + warnings[i] + String("\n");
        }
    }

    _show_cascade_dialog(
            "Ideam Plugin Dependency Audit",
            text,
            "OK",
            PendingCascadeAction::NONE,
            StringName());
}

Ref<PluginDependencyManifest> IdeamProjectPlugin::get_dependency_manifest() const {
    return IdeamProjectContributionRegistry::get_singleton().get_dependency_manifest();
}

StringName IdeamProjectPlugin::_resolve_plugin_id_for_node(Node *p_node) const {
    if (!p_node) {
        return StringName();
    }
    if (p_node->has_meta("ideam_plugin_id")) {
        const String meta_id = p_node->get_meta("ideam_plugin_id");
        if (!meta_id.is_empty()) {
            return StringName(meta_id);
        }
    }

    const Ref<PluginDependencyManifest> manifest = get_dependency_manifest();
    const String cls = p_node->get_class();
    if (manifest.is_valid()) {
        if (Ref<PluginDependencyEntry> entry = manifest->find_entry_by_editor_class(StringName(cls));
            entry.is_valid()) {
            return entry->get_plugin_id();
        }
    }

    if (cls.begins_with("Ideam") && cls.ends_with("Plugin") && cls.length() > 6) {
        return StringName(cls.substr(0, cls.length() - 6));
    }
    return StringName(cls);
}

PackedStringArray IdeamProjectPlugin::_collect_active_plugin_ids(const StringName &p_exclude_plugin) const {
    PackedStringArray out;
    std::unordered_set<std::string> seen;

    auto append_unique = [&](const String &p_id) {
        if (p_id.is_empty() || StringName(p_id) == p_exclude_plugin) {
            return;
        }
        const std::string key(p_id.utf8().get_data());
        if (seen.insert(key).second) {
            out.push_back(p_id);
        }
    };

    const TypedArray<String> persisted = get_active_plugins();
    for (int64_t i = 0; i < persisted.size(); ++i) {
        append_unique(String(persisted[i]));
    }

    if (SceneTree *tree = get_tree()) {
        if (Window *root = tree->get_root()) {
            for (int32_t i = 0; i < root->get_child_count(); ++i) {
                if (auto *plugin = Object::cast_to<IdeamEditorPlugin>(root->get_child(i))) {
                    append_unique(String(_resolve_plugin_id_for_node(plugin)));
                }
            }
        }
    }
    if (Node *parent = get_parent()) {
        for (int32_t i = 0; i < parent->get_child_count(); ++i) {
            if (auto *plugin = Object::cast_to<IdeamEditorPlugin>(parent->get_child(i))) {
                append_unique(String(_resolve_plugin_id_for_node(plugin)));
            }
        }
    }

    // Godot activates enabled editor plugins alphabetically on startup, so a dependent
    // plugin can enter the tree before its enabled prerequisite has finished _enter_tree().
    // EditorInterface::is_plugin_enabled() only reflects plugins already loaded into the editor,
    // so read ProjectSettings' "editor_plugins/enabled" list directly.
    if (const Ref<PluginDependencyManifest> manifest = get_dependency_manifest(); manifest.is_valid()) {
        std::unordered_set<std::string> enabled_cfgs;
        if (ProjectSettings *ps = ProjectSettings::get_singleton()) {
            const PackedStringArray enabled = ps->get_setting("editor_plugins/enabled", PackedStringArray());
            for (int64_t i = 0; i < enabled.size(); ++i) {
                const String cfg = enabled[i];
                if (!cfg.is_empty()) {
                    enabled_cfgs.insert(std::string(cfg.utf8().get_data()));
                }
            }
        }
        EditorInterface *ei = EditorInterface::get_singleton();
        const TypedArray<PluginDependencyEntry> entries = manifest->get_entries();
        for (int64_t i = 0; i < entries.size(); ++i) {
            Ref<PluginDependencyEntry> entry = entries[i];
            if (entry.is_null()) {
                continue;
            }
            const String cfg = entry->get_addon_cfg_path();
            if (cfg.is_empty()) {
                continue;
            }
            const std::string cfg_key(cfg.utf8().get_data());
            if (enabled_cfgs.contains(cfg_key) || (ei && ei->is_plugin_enabled(cfg))) {
                append_unique(String(entry->get_plugin_id()));
            }
        }
    }
    return out;
}

Dictionary IdeamProjectPlugin::check_enable_cascade(const StringName &p_plugin_id) const {
    const Ref<PluginDependencyManifest> manifest = get_dependency_manifest();
    if (manifest.is_null()) {
        return Dictionary();
    }
    return manifest->plan_enable_cascade(p_plugin_id, _collect_active_plugin_ids());
}

Dictionary IdeamProjectPlugin::check_disable_cascade(const StringName &p_plugin_id) const {
    const Ref<PluginDependencyManifest> manifest = get_dependency_manifest();
    if (manifest.is_null()) {
        return Dictionary();
    }
    return manifest->plan_disable_cascade(p_plugin_id, _collect_active_plugin_ids(p_plugin_id));
}

Dictionary IdeamProjectPlugin::audit_ecosystem_dependencies() const {
    const Ref<PluginDependencyManifest> manifest = get_dependency_manifest();
    if (manifest.is_null()) {
        return Dictionary();
    }
    return manifest->audit_active_plugins(_collect_active_plugin_ids());
}

Dictionary IdeamProjectPlugin::request_enable_plugin_with_cascade(
        const StringName &p_plugin_id,
        bool p_auto_enable_dependencies) {
    const Dictionary plan = check_enable_cascade(p_plugin_id);
    const Ref<PluginDependencyManifest> manifest = get_dependency_manifest();
    const PackedStringArray missing = plan.get("missing_required", PackedStringArray());

    if (bool(plan.get("has_warnings", false))) {
        UtilityFunctions::push_warning(String("IdeamProjectPlugin: ") + String(plan.get("warning_message", "")));
        emit_signal("plugin_enable_cascade_warning", p_plugin_id, missing, plan);
    }

    if (p_auto_enable_dependencies && manifest.is_valid() && !missing.is_empty()) {
        handling_cascade_ = true;
        EditorInterface *ei = EditorInterface::get_singleton();
        for (int64_t i = 0; i < missing.size(); ++i) {
            const String dep_id = missing[i];
            if (Ref<PluginDependencyEntry> entry = manifest->find_entry(StringName(dep_id)); entry.is_valid()) {
                const String cfg = entry->get_addon_cfg_path();
                if (ei && !cfg.is_empty() && FileAccess::file_exists(cfg) && !ei->is_plugin_enabled(cfg)) {
                    ei->set_plugin_enabled(cfg, true);
                }
                set_plugin_active(dep_id, true);
            }
        }
        handling_cascade_ = false;
        emit_signal("plugin_ecosystem_changed");
    }

    return plan;
}

Dictionary IdeamProjectPlugin::request_disable_plugin_with_cascade(
        const StringName &p_plugin_id,
        bool p_auto_disable_dependents) {
    const Dictionary plan = check_disable_cascade(p_plugin_id);
    const Ref<PluginDependencyManifest> manifest = get_dependency_manifest();
    const PackedStringArray affected = plan.get("affected_dependents", PackedStringArray());

    if (bool(plan.get("has_warnings", false))) {
        UtilityFunctions::push_warning(String("IdeamProjectPlugin: ") + String(plan.get("warning_message", "")));
        emit_signal("plugin_disable_cascade_warning", p_plugin_id, affected, plan);
    }

    if (p_auto_disable_dependents && manifest.is_valid() && !affected.is_empty()) {
        handling_cascade_ = true;
        EditorInterface *ei = EditorInterface::get_singleton();
        for (int64_t i = 0; i < affected.size(); ++i) {
            const String dep_id = affected[i];
            if (Ref<PluginDependencyEntry> entry = manifest->find_entry(StringName(dep_id)); entry.is_valid()) {
                const String cfg = entry->get_addon_cfg_path();
                if (ei && !cfg.is_empty() && FileAccess::file_exists(cfg) && ei->is_plugin_enabled(cfg)) {
                    ei->set_plugin_enabled(cfg, false);
                }
                set_plugin_active(dep_id, false);
            }
        }
        handling_cascade_ = false;
        emit_signal("plugin_ecosystem_changed");
    }

    return plan;
}

void IdeamProjectPlugin::_show_cascade_dialog(
        const String &p_title,
        const String &p_message,
        const String &p_ok_text,
        PendingCascadeAction p_action,
        const StringName &p_target_plugin) {
    auto *dlg = Object::cast_to<ConfirmationDialog>(ObjectDB::get_instance(ObjectID(cascade_dialog_id_)));
    if (!dlg) {
        dlg = memnew(ConfirmationDialog);
        dlg->set_min_size(Vector2i(460, 220));
        // Non-exclusive + non-transient so popping while Project Settings
        // (an exclusive modal child of /root) is open never triggers Godot Windows'
        // transient/on-top clash or duplicate transient_parent error.
        dlg->set_exclusive(false);
        dlg->set_transient(false);
        dlg->set_transient_to_focused(false);
        dlg->connect("confirmed", Callable(this, "_on_cascade_dialog_confirmed"));
        add_child(dlg);
        cascade_dialog_id_ = dlg->get_instance_id();
    }

    pending_action_        = p_action;
    pending_target_plugin_ = p_target_plugin;

    dlg->set_title(p_title);
    dlg->set_text(p_message);
    dlg->set_ok_button_text(p_ok_text);
    dlg->popup_centered();
}

void IdeamProjectPlugin::_on_cascade_dialog_confirmed() {
    const PendingCascadeAction action = pending_action_;
    const StringName target           = pending_target_plugin_;
    pending_action_                   = PendingCascadeAction::NONE;
    pending_target_plugin_            = StringName();

    if (action == PendingCascadeAction::ENABLE && !String(target).is_empty()) {
        (void)request_enable_plugin_with_cascade(target, true);
    } else if (action == PendingCascadeAction::DISABLE && !String(target).is_empty()) {
        (void)request_disable_plugin_with_cascade(target, true);
    }
}

void IdeamProjectPlugin::_on_tree_node_added(Node *p_node) {
    if (!p_node || p_node == this || handling_cascade_) {
        return;
    }
    if (!Object::cast_to<IdeamEditorPlugin>(p_node)) {
        return;
    }

    const StringName plugin_id = _resolve_plugin_id_for_node(p_node);
    const Dictionary plan      = check_enable_cascade(plugin_id);
    emit_signal("plugin_ecosystem_changed");

    if (bool(plan.get("has_warnings", false))) {
        const PackedStringArray missing = plan.get("missing_required", PackedStringArray());
        const String msg                = plan.get("warning_message", "");
        UtilityFunctions::push_warning(String("IdeamProjectPlugin: ") + msg);
        emit_signal("plugin_enable_cascade_warning", plugin_id, missing, plan);
        _show_cascade_dialog(
                "Missing Plugin Prerequisites",
                msg + String("\n\nEnable missing prerequisite plugin(s) now?"),
                "Enable Prerequisites",
                PendingCascadeAction::ENABLE,
                plugin_id);
    }
}

void IdeamProjectPlugin::_on_tree_node_removed(Node *p_node) {
    if (!p_node || p_node == this || handling_cascade_) {
        return;
    }
    if (!Object::cast_to<IdeamEditorPlugin>(p_node)) {
        return;
    }

    const StringName plugin_id = _resolve_plugin_id_for_node(p_node);

    // During editor shutdown or reload, Godot tears down addons alphabetically while
    // leaving them enabled in ProjectSettings ("editor_plugins/enabled"). Skip cascade
    // warnings and dialogs unless the plugin was actually disabled in settings.
    if (const Ref<PluginDependencyManifest> manifest = get_dependency_manifest(); manifest.is_valid()) {
        if (const Ref<PluginDependencyEntry> entry = manifest->find_entry(plugin_id); entry.is_valid()) {
            const String cfg = entry->get_addon_cfg_path();
            if (!cfg.is_empty()) {
                if (ProjectSettings *ps = ProjectSettings::get_singleton()) {
                    const PackedStringArray enabled = ps->get_setting("editor_plugins/enabled", PackedStringArray());
                    if (enabled.has(cfg)) {
                        return;
                    }
                }
            }
        }
    }

    const Dictionary plan      = check_disable_cascade(plugin_id);
    emit_signal("plugin_ecosystem_changed");

    if (bool(plan.get("has_warnings", false))) {
        const PackedStringArray affected = plan.get("affected_dependents", PackedStringArray());
        const String msg                 = plan.get("warning_message", "");
        UtilityFunctions::push_warning(String("IdeamProjectPlugin: ") + msg);
        emit_signal("plugin_disable_cascade_warning", plugin_id, affected, plan);
        _show_cascade_dialog(
                "Dependent Plugins Impacted",
                msg + String("\n\nDisable dependent plugin(s) in safe reverse order?"),
                "Disable Dependents",
                PendingCascadeAction::DISABLE,
                plugin_id);
    }
}

EditorUndoRedoManager *IdeamProjectPlugin::get_static_undo_redo() {
    return singleton_ ? singleton_->get_undo_redo() : nullptr;
}

Ref<IdeamUndoRedo> IdeamProjectPlugin::create_undo_redo_wrapper() {
    Ref<IdeamUndoRedo> ur;
    ur.instantiate();
    if (EditorUndoRedoManager *ed_ur = get_static_undo_redo()) {
        ur->set_editor_undo_redo(ed_ur);
    }
    return ur;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

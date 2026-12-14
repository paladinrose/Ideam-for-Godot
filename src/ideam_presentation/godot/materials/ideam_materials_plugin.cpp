#ifdef TOOLS_ENABLED

#include "godot/materials/ideam_materials_plugin.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/materials/materializer.h"
#include "godot/materials/materials_task_registration.h"
#include "godot/materials/ui/materializer_workspace.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamMaterialsPlugin *IdeamMaterialsPlugin::singleton = nullptr;

void IdeamMaterialsPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("open_materializer_workspace"), &IdeamMaterialsPlugin::open_materializer_workspace);
    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamMaterialsPlugin::get_plugin_domain_name);
    ClassDB::bind_method(
        D_METHOD("is_images_handshake_available"),
        &IdeamMaterialsPlugin::is_images_handshake_available
    );
    ClassDB::bind_method(
        D_METHOD("is_tasks_handshake_available"),
        &IdeamMaterialsPlugin::is_tasks_handshake_available
    );
}

IdeamMaterialsPlugin::IdeamMaterialsPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamMaterialsPlugin::~IdeamMaterialsPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamMaterialsPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamMaterials", true);
    register_to_ecosystem("WizardSettings", "IdeamMaterials", godot::String(MATERIALS_SETTINGS_PATH.data()));
    register_to_ecosystem("TaskManifests", "IdeamMaterials", godot::String(MATERIALS_TASK_MANIFEST_PATH));

    if (!materials_inspector_.is_valid()) {
        materials_inspector_.instantiate();
    }
    materials_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(materials_inspector_);

    _register_tools_and_services();

    add_tool_menu_item(TOOLS_MENU_WORKSPACE_ITEM, godot::Callable(this, "open_materializer_workspace"));
}

void IdeamMaterialsPlugin::_exit_tree() {
    remove_tool_menu_item(TOOLS_MENU_WORKSPACE_ITEM);

    _unregister_tools_and_services();

    if (materials_inspector_.is_valid()) {
        remove_inspector_plugin(materials_inspector_);
        materials_inspector_.unref();
    }

    set_plugin_active("IdeamMaterials", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamMaterialsPlugin::open_materializer_workspace() {
    MaterializerWorkspace::get_or_create_shared_workspace();
}

void IdeamMaterialsPlugin::_register_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(MaterializerWorkspace::WORKSPACE_ID);
    const godot::StringName plugin_id("IdeamMaterials");

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = plugin_id;
        ur_hook.priority    = 20;
        ur_hook.service_ptr = ed_ur;
        reg.register_service(std::move(ur_hook));
    }

    reg.register_workspace_launcher({
        ws_id,
        "Materializer Workspace",
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
            if (MaterializerWorkspace *ws = MaterializerWorkspace::get_or_create_shared_workspace()) {
                if (p_ctx.is_valid()) ws->set_tool_context(p_ctx);
                if (p_asset.is_valid()) ws->open_asset(p_asset, "Materials");
            }
        }
    });

    auto add_desc = [&](const char *p_id, ToolTier p_tier, const char *p_name, const char *p_desc,
                        std::initializer_list<const char *> p_classes, std::initializer_list<const char *> p_tags) {
        godot::Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(godot::StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id(plugin_id);
        d->set_display_name(p_name);
        d->set_description(p_desc);
        godot::PackedStringArray cls;
        for (const char *c : p_classes) cls.append(c);
        d->set_handled_classes(cls);
        godot::PackedStringArray tgs;
        for (const char *t : p_tags) tgs.append(t);
        d->set_semantic_tags(tgs);
        d->set_help_topic_id(godot::StringName("IdeamMaterials"));
        reg.register_tool_descriptor(d);
    };

    add_desc(
        "MaterializerWorkspace",
        TOOL_TIER_BRIDGE,
        "Materializer Workspace",
        "Batch PBR directory scanner, ORM channel packer, IdeamImages manifest ingestor, and material_override migration utility.",
        {"Material", "StandardMaterial3D", "ORMMaterial3D", "ShaderMaterial"},
        {"materials", "pbr", "orm", "materializer"}
    );
    add_desc(
        "MaterialFX",
        TOOL_TIER_DOMAIN,
        "MaterialFX Dynamic Property Mixer",
        "DOD-backed multi-effect priority/blend tween controller for ShaderMaterial, BaseMaterial3D, and per-instance uniforms.",
        {"MaterialEffectResource", "Material"},
        {"materials", "fx", "tween", "shader_uniforms"}
    );
    add_desc(
        "MaterialThemeResource",
        TOOL_TIER_DOMAIN,
        "Material Theme Cascade",
        "Cascaded Theme3DResource specialization resolving MaterialStyle3DResource overrides by semantic role and tags.",
        {"MaterialThemeResource", "MaterialStyle3DResource"},
        {"materials", "theme", "cascade"}
    );

    ToolServiceHook ingest_hook;
    ingest_hook.service_id  = godot::StringName(MATERIALIZER_INGEST_SERVICE);
    ingest_hook.provider_id = plugin_id;
    ingest_hook.priority    = 10;
    ingest_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
        if (p_action == godot::StringName("ingest_manifest")) {
            godot::Ref<Materializer> mat;
            mat.instantiate();
            const godot::Dictionary result = mat->ingest_manifest(p_args);
            if (static_cast<bool>(result.get("success", false))) {
                if (godot::EditorInterface *ei = godot::EditorInterface::get_singleton()) {
                    if (godot::EditorFileSystem *efs = ei->get_resource_filesystem()) {
                        efs->scan();
                    }
                }
            }
            return result;
        }
        return godot::Variant();
    };
    reg.register_service(std::move(ingest_hook));

    ToolServiceHook coord_hook;
    coord_hook.service_id  = godot::StringName(MATERIALS_COORDINATOR_SERVICE);
    coord_hook.provider_id = plugin_id;
    coord_hook.priority    = 10;
    coord_hook.service_ptr = this;
    reg.register_service(std::move(coord_hook));
}

void IdeamMaterialsPlugin::_unregister_tools_and_services() {
    auto &reg = ToolRegistry::get_singleton();
    reg.unregister_workspace_launcher(godot::StringName(MaterializerWorkspace::WORKSPACE_ID));
    reg.unregister_all_for_plugin(godot::StringName("IdeamMaterials"));
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

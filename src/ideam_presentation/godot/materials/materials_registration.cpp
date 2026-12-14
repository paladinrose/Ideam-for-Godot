#include "godot/materials/materials_registration.h"

#include "godot/materials/data_oriented_materials.h"
#include "godot/materials/material_effect_resource.h"
#include "godot/materials/material_fx.h"
#include "godot/materials/material_style_3d_resource.h"
#include "godot/materials/material_theme_resource.h"
#include "godot/materials/materializer.h"
#include "godot/materials/materials_task_registration.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include "godot/materials/editor/materials_inspector.h"
#include "godot/materials/ideam_materials_plugin.h"
#include "godot/materials/ui/materializer_workspace.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {
constexpr const char *RUNTIME_INGEST_PROVIDER = "IdeamMaterialsRuntime";
constexpr const char *MATERIALIZER_INGEST_ID  = "ideam.materials.materializer_ingest";
} // namespace

void register_materials_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(MaterialEffectResource);
        GDREGISTER_CLASS(MaterialFX);
        GDREGISTER_CLASS(MaterialStyle3DResource);
        GDREGISTER_CLASS(MaterialThemeResource);
        GDREGISTER_CLASS(Materializer);
        GDREGISTER_CLASS(DataOrientedMaterials);
        register_materials_task_domain();

        ToolServiceHook runtime_ingest;
        runtime_ingest.service_id  = godot::StringName(MATERIALIZER_INGEST_ID);
        runtime_ingest.provider_id = godot::StringName(RUNTIME_INGEST_PROVIDER);
        runtime_ingest.priority    = 50;
        runtime_ingest.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("ingest_manifest")) {
                godot::Ref<Materializer> mat;
                mat.instantiate();
                return mat->ingest_manifest(p_args);
            }
            return godot::Variant();
        };
        ToolRegistry::get_singleton().register_service(std::move(runtime_ingest));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(MaterializerWorkspace);
        GDREGISTER_CLASS(MaterialsInspector);
        GDREGISTER_CLASS(IdeamMaterialsPlugin);
        godot::EditorPlugins::add_by_type<IdeamMaterialsPlugin>();
    }
#endif
}

void unregister_materials_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_INGEST_PROVIDER));
        unregister_materials_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamMaterialsPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext

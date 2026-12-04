#include "godot/tasks/tasks_registration.h"

#include "core/tasks/registration/ideam_task_registry.h"
#include "core/tasks/registration/task_manifest.h"
#include "godot/tasks/entry_fill_task_resource.h"
#include "godot/tasks/metadata_task_resource.h"
#include "godot/tasks/query_task_resource.h"
#include "godot/tasks/sub_graph_task_resource.h"
#include "godot/tasks/task_graph_host.h"
#include "godot/tasks/task_graph_resource.h"
#include "godot/tasks/task_resource.h"
#include "godot/tasks/transform_task_resource.h"

namespace ideam::godot_ext {

void register_tasks_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ideam::core::TaskManifest);
        GDREGISTER_CLASS(ideam::core::IdeamTaskRegistry);
        GDREGISTER_CLASS(TaskResource);
        GDREGISTER_CLASS(EntryFillTaskResource);
        GDREGISTER_CLASS(MetadataTaskResource);
        GDREGISTER_CLASS(QueryTaskResource);
        GDREGISTER_CLASS(SubGraphTaskResource);
        GDREGISTER_CLASS(TransformTaskResource);
        GDREGISTER_CLASS(TaskGraphResource);
        GDREGISTER_CLASS(TaskGraphHost);
    }
}

void unregister_tasks_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ideam::core::IdeamTaskRegistry::cleanup();
    }
}

} // namespace ideam::godot_ext

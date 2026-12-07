#include "godot/images/images_registration.h"

#include "godot/images/image_buffer_bridge.h"
#include "godot/images/image_pipeline_step_resource.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/images/image_processor_smart_tool.h"
#include "godot/images/images_task_registration.h"
#include "godot/images/ui/image_filter_stack_control.h"
#include "godot/images/ui/image_preview_canvas_control.h"
#include "godot/images/ui/image_processor_workspace.h"

#ifdef TOOLS_ENABLED
#include "godot/images/editor/images_inspector.h"
#include "godot/images/ideam_images_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_images_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ImageBufferBridge);
        GDREGISTER_CLASS(ImagePipelineStepResource);
        GDREGISTER_CLASS(ImageProcessingAssetResource);
        GDREGISTER_CLASS(ImageProcessorSmartTool);
        GDREGISTER_CLASS(ImagePreviewCanvasControl);
        GDREGISTER_CLASS(ImageFilterStackControl);
        GDREGISTER_CLASS(ImageProcessorWorkspace);
        register_images_task_domain();
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(ImagesInspector);
        GDREGISTER_CLASS(IdeamImagesPlugin);
        godot::EditorPlugins::add_by_type<IdeamImagesPlugin>();
    }
#endif
}

void unregister_images_types(godot::ModuleInitializationLevel p_level) {
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamImagesPlugin>();
    }
#endif
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_images_task_domain();
    }
}

} // namespace ideam::godot_ext

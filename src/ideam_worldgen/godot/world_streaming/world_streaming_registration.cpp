#include "godot/world_streaming/world_streaming_registration.h"

#include "godot/world_streaming/data_oriented_world_streaming.h"
#include "godot/world_streaming/instance_pool_resource.h"
#include "godot/world_streaming/particle_stream_pool_resource.h"
#include "godot/world_streaming/streaming_channel_schema.h"
#include "godot/world_streaming/streaming_target.h"
#include "godot/world_streaming/ui/streaming_residency_map_canvas.h"
#include "godot/world_streaming/world_streaming_gizmo.h"
#include "godot/world_streaming/world_streaming_node.h"
#include "godot/world_streaming/world_streaming_settings_resource.h"
#include "godot/world_streaming/world_streaming_task_host.h"
#include "godot/world_streaming/world_streaming_task_registration.h"

#ifdef TOOLS_ENABLED
#include "godot/world_streaming/editor/world_streaming_inspector.h"
#include "godot/world_streaming/ideam_world_streaming_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_world_streaming_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(StreamingChannelSchema);
        GDREGISTER_CLASS(WorldStreamingSettingsResource);
        GDREGISTER_CLASS(InstancePoolResource);
        GDREGISTER_CLASS(ParticleStreamPoolResource);
        GDREGISTER_CLASS(StreamingTarget);
        GDREGISTER_CLASS(DataOrientedWorldStreaming);
        GDREGISTER_CLASS(WorldStreamingNode);
        GDREGISTER_CLASS(WorldStreamingTaskHost);
        GDREGISTER_CLASS(WorldStreamingGizmo);
        GDREGISTER_CLASS(StreamingResidencyMapCanvas);

        register_world_streaming_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(WorldStreamingInspector);
        GDREGISTER_CLASS(IdeamWorldStreamingPlugin);
    }
#endif
}

void unregister_world_streaming_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_world_streaming_task_domain();
    }
}

} // namespace ideam::godot_ext

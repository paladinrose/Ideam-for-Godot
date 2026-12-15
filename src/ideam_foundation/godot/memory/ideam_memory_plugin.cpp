#ifdef TOOLS_ENABLED

#include "godot/memory/ideam_memory_plugin.h"
#include "godot/memory/memory_graph_inspector.h"
#include "godot/memory/memory_manager_inspector.h"
#include "godot/memory/memory_manager_resource.h"
#include "godot/memory/memory_profiler.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <initializer_list>

using namespace godot;

namespace ideam::godot_ext {

IdeamMemoryPlugin* IdeamMemoryPlugin::singleton = nullptr;

void IdeamMemoryPlugin::_bind_methods() {
    ClassDB::bind_static_method("IdeamMemoryPlugin", D_METHOD("undo_redo"), &IdeamMemoryPlugin::undo_redo);
}

IdeamMemoryPlugin::IdeamMemoryPlugin() {
    singleton = this;
}

IdeamMemoryPlugin::~IdeamMemoryPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamMemoryPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamMemory", true);
    register_to_ecosystem("WizardSettings", "IdeamMemory", String(MEMORY_SETTINGS_PATH.data()));

    const Ref<ToolContext> shared_ctx = get_or_create_plugin_tool_context();

    Ref<MemoryGraphInspector> graph_insp;
    graph_insp.instantiate();
    graph_insp->set_tool_context(shared_ctx);
    graph_insp->set_editor_undo_redo(get_undo_redo());
    memory_graph_inspector = graph_insp;
    add_inspector_plugin(memory_graph_inspector);

    Ref<MemoryManagerInspector> manager_insp;
    manager_insp.instantiate();
    manager_insp->set_tool_context(shared_ctx);
    manager_insp->set_editor_undo_redo(get_undo_redo());
    memory_manager_inspector = manager_insp;
    add_inspector_plugin(memory_manager_inspector);

    auto& reg = ToolRegistry::get_singleton();
    const StringName ws_id("MemoryProfiler");

    reg.register_workspace_launcher({
        ws_id,
        "Memory Profiler",
        [](const Ref<Resource>& p_asset, const Ref<ToolContext>& p_ctx) {
            EditorUndoRedoManager* ur = IdeamMemoryPlugin::undo_redo();
            if (!ur && p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) {
                ur = p_ctx->get_undo_redo()->get_editor_undo_redo();
            }
            Ref<MemoryManagerResource> mmr = p_asset;
            if (mmr.is_valid()) {
                MemoryProfiler::profile_memory_manager(mmr, nullptr, ur);
            }
        },
        PackedStringArray({"memory", "dod", "profiler", "suballocator", "vr_scaling"}),
        StringName("MemoryProfiler")
    });

    reg.register_control({
        ws_id,
        "MemoryManagerResource",
        "Memory",
        "Memory Manager Profiler",
        UPDATE_ON_COMMIT,
        [](const Ref<Resource>& p_asset, const Ref<ToolContext>& p_ctx) -> Control* {
            auto* profiler = memnew(MemoryProfiler);
            if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) {
                profiler->set_editor_undo_redo(p_ctx->get_undo_redo()->get_editor_undo_redo());
            } else if (EditorUndoRedoManager* ur = IdeamMemoryPlugin::undo_redo()) {
                profiler->set_editor_undo_redo(ur);
            }
            Ref<MemoryManagerResource> mmr = p_asset;
            if (mmr.is_valid()) {
                profiler->open_resource(mmr);
            }
            return profiler;
        },
        [](Control* p_ctrl, const Ref<Resource>& p_asset, const Ref<ToolContext>& p_ctx) {
            if (auto* profiler = Object::cast_to<MemoryProfiler>(p_ctrl)) {
                if (p_ctx.is_valid() && p_ctx->get_undo_redo().is_valid()) {
                    profiler->set_editor_undo_redo(p_ctx->get_undo_redo()->get_editor_undo_redo());
                }
                Ref<MemoryManagerResource> mmr = p_asset;
                if (mmr.is_valid()) {
                    profiler->open_resource(mmr);
                }
            }
        },
        PackedStringArray({"memory", "dod", "free_blocks", "fragmentation", "vr_scaling"}),
        StringName("MemoryProfiler"),
        PackedStringArray({"ideam_memory_profiler_basics"}),
        StringName("IdeamMemory")
    });

    auto add_desc = [&](const char* p_id, ToolTier p_tier, const char* p_name, const char* p_desc,
                        std::initializer_list<const char*> p_classes, std::initializer_list<const char*> p_tags) {
        Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id("IdeamMemory");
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
        "MemoryProfiler",
        TOOL_TIER_BRIDGE,
        "DOD Memory Profiler",
        "Visualizes Master Block buffers, reclaimed free-block gaps, live fragmentation %, rebase counts, incremental compaction, and VR/adaptive memory budget scaling.",
        {"MemoryManagerResource", "MemoryBufferResource"},
        {"memory", "dod", "profiler", "fragmentation", "suballocator", "vr_scaling"}
    );
    add_desc(
        "MemoryRibbon",
        TOOL_TIER_DOMAIN,
        "Memory Ribbon",
        "Proportional bar visualization of active buffers, managed buffers, transient arena, reclaimed free-block gaps, and tail slack headroom.",
        {"MemoryManagerResource"},
        {"memory", "ribbon", "free_blocks", "headroom"}
    );
}

void IdeamMemoryPlugin::_exit_tree() {
    if (memory_graph_inspector.is_valid()) {
        remove_inspector_plugin(memory_graph_inspector);
        memory_graph_inspector.unref();
    }

    if (memory_manager_inspector.is_valid()) {
        remove_inspector_plugin(memory_manager_inspector);
        memory_manager_inspector.unref();
    }

    auto& reg = ToolRegistry::get_singleton();
    reg.unregister_workspace_controls("MemoryProfiler");
    reg.unregister_workspace_launcher("MemoryProfiler");
    reg.unregister_plugin_tools("IdeamMemory");

    MemoryProfiler::close_shared_window();
    set_plugin_active("IdeamMemory", false);
    IdeamEditorPlugin::_exit_tree();
}

EditorUndoRedoManager* IdeamMemoryPlugin::undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

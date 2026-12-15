#pragma once

#include "export.h"

#include "godot/memory/memory_graph_resource.h"
#include "core/tasks/task_graph_dod.h"
#include "task_resource.h"
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <memory>

namespace ideam::godot_ext {

/**
 * @class TaskGraphResource
 * @brief Serialized authoring blueprint for a Data-Oriented TaskGraphDOD execution pipeline.
 * Manages Command Arena and Selection Queue footprints on the attached MemoryManagerResource
 * and compiles TaskResource nodes (Transform, Query, Metadata, EntryFill, SubGraph)
 * along with Independent and Forked MemoryGrantResources into a runtime TaskGraphDOD.
 */
class IDEAM_FOUNDATION_API TaskGraphResource : public MemoryGraphResource {
    GDCLASS(TaskGraphResource, MemoryGraphResource)

private:
    // --- Command Arena Capacities ---
    int command_arena_capacity_bytes = 1024 * 1024; // 1 MB default (Tier 1 Graph Commands)
    int selection_queue_capacity_elements = 250000; // Default element count (Tier 2 Wave Commands)
    mutable std::shared_ptr<core::TaskGraphDOD> cached_dod_graph_;

protected:
    static void _bind_methods();
    
    godot::Ref<ManagedBufferResource> exec_buffer;
    godot::Ref<ManagedBufferResource> cmd_arena_buffer;
    godot::Ref<ManagedBufferResource> sel_arena_buffer;
    
    // Virtual pipeline overrides
    virtual bool _ensure_managed_buffers() override;
    virtual void _gather_managed_buffers(godot::TypedArray<ManagedBufferResource>& r_managed_buffers) const override;
    virtual void _apply_migrated_buffers(const godot::Dictionary& p_by_purpose) override;

public:
    TaskGraphResource() = default;
    virtual ~TaskGraphResource() override = default;

    void set_command_arena_capacity_bytes(int p_bytes);
    int get_command_arena_capacity_bytes() const;

    void set_selection_queue_capacity_elements(int p_elements);
    int get_selection_queue_capacity_elements() const;

    // --- Explicit Profile Getters/Setters ---
    void set_exec_buffer(const godot::Ref<ManagedBufferResource>& p_buffer);
    godot::Ref<ManagedBufferResource> get_exec_buffer() const;

    void set_cmd_arena_buffer(const godot::Ref<ManagedBufferResource>& p_buffer);
    godot::Ref<ManagedBufferResource> get_cmd_arena_buffer() const;

    void set_sel_arena_buffer(const godot::Ref<ManagedBufferResource>& p_buffer);
    godot::Ref<ManagedBufferResource> get_sel_arena_buffer() const;

    void sync_execution_snapshots(
        const std::shared_ptr<core::TaskGraphDOD>& p_graph,
        const godot::HashMap<godot::StringName, core::NodeID>& p_ui_to_dod_map);
        
    void compile_to_task_graph(
        core::TaskGraphDOD& r_target_graph,
        godot::HashMap<godot::StringName, core::NodeID>& r_ui_to_dod_map) const;

    std::shared_ptr<core::TaskGraphDOD> compile_to_task_graph(
        core::MemoryManagerDOD* p_manager, 
        godot::HashMap<godot::StringName, core::NodeID>& r_ui_to_dod_map) const;

    void bake_to_dod(
        core::TaskGraphDOD& r_target_graph,
        core::MemoryManagerDOD* p_manager,
        godot::HashMap<godot::StringName, core::NodeID>& r_ui_to_dod_map) const {
        (void)p_manager;
        compile_to_task_graph(r_target_graph, r_ui_to_dod_map);
    }

    core::TaskGraphDOD* get_dod_graph() const {
        if (!cached_dod_graph_ && get_memory_manager().is_valid()) {
            godot::HashMap<godot::StringName, core::NodeID> dummy_map;
            cached_dod_graph_ = compile_to_task_graph(get_memory_manager()->get_dod_manager(), dummy_map);
        }
        return cached_dod_graph_.get();
    }
};

} // namespace ideam::godot_ext
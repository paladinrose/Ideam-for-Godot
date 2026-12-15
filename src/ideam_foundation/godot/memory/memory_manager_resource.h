#pragma once

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <memory>

#include "memory_buffer_resource.h"
#include "managed_buffer_resource.h" 
#include "memory_grant_resource.h"
#include "memory_buffer_selection_resource.h"
#include "memory_inspectors.h"

#include "core/memory/memory_manager_dod.h"
#include "core/memory/memory_buffer_pod.h"
#include "godot/utilities/ideam_undo_redo.h"

namespace ideam::godot_ext {

class IDEAM_FOUNDATION_API MemoryManagerResource : public godot::Resource {
    GDCLASS(MemoryManagerResource, godot::Resource)

public:
    enum ScalabilityStrategy {
        STRATEGY_FIXED,
        STRATEGY_SCALE_BY_RAM
    };

private:
    godot::Ref<IdeamUndoRedo> undo_redo;

    godot::TypedArray<MemoryBufferResource> buffer_schemas;
    godot::TypedArray<ManagedBufferResource> managed_buffer_schemas;
    godot::TypedArray<MemoryGrantResource> active_emulated_grants;

    ScalabilityStrategy scaling_strategy = STRATEGY_FIXED;
    int transient_capacity_mb = 16;
    float headroom_ratio = 0.20f;      // Default 20% slack headroom for zero-rebase localized relocations
    float memory_scale_factor = 1.0f;  // Runtime adaptive memory scale (e.g., 0.5 for VR, 1.0 Desktop)

    std::shared_ptr<core::MemoryManagerDOD> backend_manager;
    bool persist_manager_queued_ = false;

    void _set_buffer_schemas(const godot::TypedArray<MemoryBufferResource>& p_schemas);
    void _insert_buffer(int p_index, const godot::Ref<MemoryBufferResource>& p_buffer);
    void _remove_buffer(int p_index);
    void _move_buffer(int p_from_index, int p_to_index);
    void _on_buffer_changed();

    void _set_scaling_strategy(int p_strategy);
    void _set_transient_capacity_mb(int p_mb);
    
    void _set_managed_buffers(const godot::TypedArray<ManagedBufferResource>& p_buffers);
    void _register_consumer_buffers(const godot::StringName& p_consumer, const godot::TypedArray<ManagedBufferResource>& p_buffers);
    void _clear_consumer_buffers(const godot::StringName& p_consumer);
    void _move_managed_buffer(int p_from_index, int p_to_index);

    void _set_active_emulated_grants(const godot::TypedArray<MemoryGrantResource>& p_grants);
    void _add_emulated_grant(const godot::Ref<MemoryGrantResource>& p_grant);
    void _insert_emulated_grant(int p_index, const godot::Ref<MemoryGrantResource>& p_grant);
    void _release_emulated_grant(const godot::Ref<MemoryGrantResource>& p_grant);
    void _clear_all_emulated_grants();

    void _queue_persist_to_disk();
    void _persist_to_disk_deferred();
    
    
protected:
    static void _bind_methods();

public:
    MemoryManagerResource();
    ~MemoryManagerResource();

    void initialize_backend();
    bool is_initialized() const { return backend_manager != nullptr; }
    
    void set_undo_redo(const godot::Ref<IdeamUndoRedo>& p_undo_redo) { undo_redo = p_undo_redo; }
#ifdef TOOLS_ENABLED
    void set_editor_undo_redo(godot::EditorUndoRedoManager* p_manager);
#endif
    godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo; }

    void hook_buffer_signals();

    godot::TypedArray<godot::StringName> get_buffer_names() const;
    godot::TypedArray<godot::StringName> get_selected_buffer_names(const godot::PackedInt32Array& p_buffer_ids) const;
    
    std::shared_ptr<core::MemoryManagerDOD> get_backend() const;
    core::MemoryManagerDOD* get_dod_manager() const {
        if (!backend_manager) {
            const_cast<MemoryManagerResource*>(this)->initialize_backend();
        }
        return backend_manager.get();
    }

    void set_buffer_schemas(const godot::TypedArray<MemoryBufferResource>& p_schemas);
    godot::TypedArray<MemoryBufferResource> get_buffer_schemas() const;
    
    void move_buffer(int p_from_index, int p_to_index);
    void move_buffers_bulk(const godot::PackedInt32Array& p_buffer_ids, int p_target_index);
    void create_new_buffer(int p_index);
    void insert_buffer(int p_index, const godot::Ref<MemoryBufferResource>& p_buffer);
    void duplicate_buffer(int p_index);
    void duplicate_buffers_bulk(const godot::PackedInt32Array& p_buffer_ids, int p_target_index);
    void remove_buffer(int p_index);
    void remove_buffers_bulk(const godot::PackedInt32Array& p_buffer_ids);

    godot::PackedInt32Array _select_buffers_by_type(int p_type) const;

    void set_scaling_strategy(int p_strategy);
    int get_scaling_strategy() const;

    void set_transient_capacity_mb(int p_mb);
    int get_transient_capacity_mb() const;

    // --- Adaptive Memory-Budget Scaling & Sub-Allocator Controls (Phase 3) ---
    void set_headroom_ratio(float p_ratio);
    float get_headroom_ratio() const;

    void set_memory_scale_factor(float p_scale);
    float get_memory_scale_factor() const;

    int apply_memory_scale(float p_scale, bool p_shrink_master_block = false);
    int apply_memory_budget_mb(float p_target_mb, bool p_shrink_master_block = true);
    int compact_memory_step(int p_max_bytes_budget);
    bool shrink_master_block_to_fit();
    godot::Dictionary get_memory_budget_stats() const;

    void clear_consumer_buffers(const godot::StringName& p_consumer);
    void register_consumer_buffers(const godot::StringName& p_consumer, const godot::TypedArray<ManagedBufferResource>& p_buffers);
    
    void set_managed_buffers(const godot::TypedArray<ManagedBufferResource>& p_buffers);
    godot::TypedArray<ManagedBufferResource> get_managed_buffers() const;
    void move_managed_buffer(int p_from_index, int p_to_index);

    godot::Ref<ManagedBufferResource> request_managed_buffer(
        const godot::StringName& p_consumer,
        const godot::StringName& p_purpose,
        int p_layout_type,
        int p_byte_footprint,
        int p_alignment = 64,
        const godot::Ref<ManagedBufferResource>& p_existing_buffer = godot::Ref<ManagedBufferResource>()
    );

    bool update_managed_buffer_layout(
        const godot::Ref<ManagedBufferResource>& p_buffer,
        int p_layout_type,
        int p_byte_footprint,
        int p_alignment
    );
    bool remove_managed_buffer_instance(const godot::Ref<ManagedBufferResource>& p_buffer);
    godot::Ref<ManagedBufferResource> adopt_managed_buffer(
        const godot::Ref<ManagedBufferResource>& p_buffer,
        const godot::Ref<MemoryManagerResource>& p_from_manager = godot::Ref<MemoryManagerResource>()
    );
    godot::Ref<ManagedBufferResource> duplicate_managed_buffer_from(
        const godot::Ref<ManagedBufferResource>& p_source,
        const godot::StringName& p_consumer
    );

    godot::String compute_managed_buffer_path(const godot::StringName& p_consumer, const godot::StringName& p_purpose) const;
    godot::String get_subresources_directory() const;
    void save_managed_buffer_to_disk(const godot::Ref<ManagedBufferResource>& p_buffer);
    
    void set_active_emulated_grants(const godot::TypedArray<MemoryGrantResource>& p_grants);
    godot::TypedArray<MemoryGrantResource> get_active_emulated_grants() const;

    int get_total_projected_footprint_bytes() const;

    godot::String get_projected_footprint_string() const;

    bool buffer_contains_id(int p_buffer_id, int p_entity_id) const;
    int get_dense_index(int p_buffer_id, int p_entity_id) const;

    godot::Ref<MemoryGrantResource> request_emulated_grant(const godot::PackedInt32Array& p_buffer_ids);
    void release_emulated_grant(const godot::Ref<MemoryGrantResource>& p_grant);
    void clear_all_emulated_grants();
    void recalculate_emulated_grants();

    godot::Ref<MemoryGrantInspector> get_grant_inspector(int p_grant_index) const;
    
    void serialize_subresources_to_disk();

    godot::Dictionary to_dictionary() const;
    void from_dictionary(const godot::Dictionary& p_dict);

    godot::Error save_to_json_file(const godot::String& p_path) const;
    godot::Error load_from_json_file(const godot::String& p_path);

};

} // namespace ideam::godot_ext

#include "godot/world_streaming/data_oriented_world_streaming.h"

#include "core/world_streaming/streaming_pager_backends.h"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/variant/char_string.hpp>

#include <algorithm>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace ideam::godot_ext {

DataOrientedWorldStreaming::DataOrientedWorldStreaming()
    : dod_engine_(std::make_unique<core::WorldStreamingDOD>()) {
}

void DataOrientedWorldStreaming::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_memory_manager_resource", "memory_manager"), &DataOrientedWorldStreaming::set_memory_manager_resource);
    ClassDB::bind_method(D_METHOD("get_memory_manager_resource"), &DataOrientedWorldStreaming::get_memory_manager_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "memory_manager_resource", PROPERTY_HINT_RESOURCE_TYPE, "MemoryManagerResource"), "set_memory_manager_resource", "get_memory_manager_resource");

    ClassDB::bind_method(D_METHOD("set_task_graph_resource", "task_graph"), &DataOrientedWorldStreaming::set_task_graph_resource);
    ClassDB::bind_method(D_METHOD("get_task_graph_resource"), &DataOrientedWorldStreaming::get_task_graph_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "task_graph_resource", PROPERTY_HINT_RESOURCE_TYPE, "TaskGraphResource"), "set_task_graph_resource", "get_task_graph_resource");

    ClassDB::bind_method(D_METHOD("set_settings", "settings"), &DataOrientedWorldStreaming::set_settings);
    ClassDB::bind_method(D_METHOD("get_settings"), &DataOrientedWorldStreaming::get_settings);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "settings", PROPERTY_HINT_RESOURCE_TYPE, "WorldStreamingSettingsResource"), "set_settings", "get_settings");

    ClassDB::bind_method(D_METHOD("initialize_streaming"), &DataOrientedWorldStreaming::initialize_streaming);
    ClassDB::bind_method(D_METHOD("rebuild_from_settings"), &DataOrientedWorldStreaming::rebuild_from_settings);
    ClassDB::bind_method(D_METHOD("build_spatial_grid", "radius"), &DataOrientedWorldStreaming::build_spatial_grid);
    ClassDB::bind_method(D_METHOD("build_scalar_cells", "min_val", "max_val", "step"), &DataOrientedWorldStreaming::build_scalar_cells);
    ClassDB::bind_method(D_METHOD("register_cell", "cell_id", "coord", "scalar_coord"), &DataOrientedWorldStreaming::register_cell, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("set_graph_edges", "from_slots", "to_slots"), &DataOrientedWorldStreaming::set_graph_edges);

    ClassDB::bind_method(D_METHOD("set_target_spatial", "index", "pos", "vel", "radius", "weight"), &DataOrientedWorldStreaming::set_target_spatial);
    ClassDB::bind_method(D_METHOD("set_target_scalar", "index", "value", "rate", "radius", "weight"), &DataOrientedWorldStreaming::set_target_scalar);
    ClassDB::bind_method(D_METHOD("set_target_graph_node", "index", "node_id", "weight"), &DataOrientedWorldStreaming::set_target_graph_node);
    ClassDB::bind_method(D_METHOD("set_custom_relevance", "cell_slot", "score"), &DataOrientedWorldStreaming::set_custom_relevance);

    ClassDB::bind_method(D_METHOD("add_instance", "cell_slot", "pool_id", "xform", "bounding_radius", "lod_mask", "is_hlod_proxy"), &DataOrientedWorldStreaming::add_instance, DEFVAL(1.0f), DEFVAL(15), DEFVAL(false));
    ClassDB::bind_method(D_METHOD("clear_instances"), &DataOrientedWorldStreaming::clear_instances);
    ClassDB::bind_method(D_METHOD("add_hlod_cluster", "pool_id", "coord", "aabb", "activation_dist", "child_begin", "child_count", "level"), &DataOrientedWorldStreaming::add_hlod_cluster, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("clear_hlod_clusters"), &DataOrientedWorldStreaming::clear_hlod_clusters);
    ClassDB::bind_method(D_METHOD("add_particle_emitter", "cell_slot", "pool_id", "xform"), &DataOrientedWorldStreaming::add_particle_emitter);
    ClassDB::bind_method(D_METHOD("clear_particle_emitters"), &DataOrientedWorldStreaming::clear_particle_emitters);
    ClassDB::bind_method(D_METHOD("set_camera_frustum", "planes", "camera_pos"), &DataOrientedWorldStreaming::set_camera_frustum);
    ClassDB::bind_method(D_METHOD("get_render_stats"), &DataOrientedWorldStreaming::get_render_stats);

    ClassDB::bind_method(D_METHOD("execute_pipeline_direct", "stage_mask"), &DataOrientedWorldStreaming::execute_pipeline_direct, DEFVAL(static_cast<int>(core::WS_STAGE_KERNEL_PIPELINE_MASK)));
    ClassDB::bind_method(D_METHOD("pump_async_pager"), &DataOrientedWorldStreaming::pump_async_pager);

    ClassDB::bind_method(D_METHOD("pop_streaming_requests"), &DataOrientedWorldStreaming::pop_streaming_requests);
    ClassDB::bind_method(D_METHOD("push_streaming_completion", "channel_id", "cell_slot", "cell_id", "op_kind", "achieved_tier", "status_code"), &DataOrientedWorldStreaming::push_streaming_completion);

    ClassDB::bind_method(D_METHOD("read_channel_page_bytes", "channel_id", "page_index"), &DataOrientedWorldStreaming::read_channel_page_bytes);
    ClassDB::bind_method(D_METHOD("write_channel_page_bytes", "channel_id", "page_index", "data", "mark_dirty"), &DataOrientedWorldStreaming::write_channel_page_bytes, DEFVAL(true));
    ClassDB::bind_method(D_METHOD("get_channel_paged_stats", "channel_id"), &DataOrientedWorldStreaming::get_channel_paged_stats);

    ClassDB::bind_method(D_METHOD("read_cells_as_dicts"), &DataOrientedWorldStreaming::read_cells_as_dicts);
    ClassDB::bind_method(D_METHOD("read_channel_states_as_dicts", "channel_id"), &DataOrientedWorldStreaming::read_channel_states_as_dicts);
}

void DataOrientedWorldStreaming::set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem) {
    memory_manager_resource_ = p_mem;
    emit_changed();
}

void DataOrientedWorldStreaming::set_task_graph_resource(const godot::Ref<TaskGraphResource> &p_graph) {
    task_graph_resource_ = p_graph;
    emit_changed();
}

void DataOrientedWorldStreaming::set_settings(const godot::Ref<WorldStreamingSettingsResource> &p_settings) {
    settings_ = p_settings;
    emit_changed();
}

bool DataOrientedWorldStreaming::initialize_streaming() {
    if (memory_manager_resource_.is_null()) {
        memory_manager_resource_.instantiate();
    }
    core::MemoryManagerDOD *mem = memory_manager_resource_->get_dod_manager();
    if (!mem || !dod_engine_) return false;

    core::TaskGraphDOD *graph = task_graph_resource_.is_valid() ? task_graph_resource_->get_dod_graph() : nullptr;
    dod_engine_->bind_execution_context(mem, graph);

    const core::WorldStreamingBufferCapacities caps = settings_.is_valid()
        ? settings_->to_buffer_capacities()
        : core::WorldStreamingBufferCapacities{};

    return dod_engine_->initialize_dod_buffers(mem, caps);
}

bool DataOrientedWorldStreaming::rebuild_from_settings() {
    if (!initialize_streaming()) return false;
    if (settings_.is_null()) {
        settings_.instantiate();
    }

    auto &kernel = dod_engine_->kernel();
    kernel.configure(settings_->to_kernel_config_pod());
    kernel.clear_channels();

    const godot::TypedArray<StreamingChannelSchema> ch_array = settings_->get_channels();
    if (ch_array.is_empty()) {
        godot::Ref<StreamingChannelSchema> fallback_schema;
        fallback_schema.instantiate();
        const uint32_t ch_id = kernel.register_channel(
            fallback_schema->to_channel_desc_pod(0u),
            fallback_schema->to_tier_band_pods()
        );
        (void)ch_id;
    } else {
        for (int i = 0; i < ch_array.size(); ++i) {
            godot::Ref<StreamingChannelSchema> schema = ch_array[i];
            if (schema.is_null()) continue;
            const uint32_t ch_id = kernel.register_channel(
                schema->to_channel_desc_pod(static_cast<uint32_t>(i)),
                schema->to_tier_band_pods()
            );
            if (ch_id == core::INVALID_ID) continue;

            const int mode = schema->get_pager_backend_mode();
            if (mode == StreamingChannelSchema::PAGER_DISK) {
                godot::String path = schema->get_disk_cache_path();
                if (path.is_empty()) {
                    path = godot::String("user://world_streaming_ch_") + godot::String::num_int64(ch_id) + ".bin";
                }
                if (auto *ps = godot::ProjectSettings::get_singleton()) {
                    path = ps->globalize_path(path);
                }
                const godot::CharString utf8 = path.utf8();
                dod_engine_->attach_channel_backend(
                    ch_id,
                    std::make_shared<core::DiskStreamingPagerBackend>(
                        std::string(utf8.get_data()),
                        static_cast<uint32_t>(schema->get_page_size_bytes())
                    )
                );
            } else if (mode == StreamingChannelSchema::PAGER_PROCEDURAL) {
                dod_engine_->attach_channel_backend(
                    ch_id,
                    std::make_shared<core::ProceduralStreamingPagerBackend>(
                        static_cast<uint64_t>(schema->get_procedural_seed())
                    )
                );
            } else if (mode == StreamingChannelSchema::PAGER_MEMORY_CACHE) {
                dod_engine_->attach_channel_backend(
                    ch_id,
                    std::make_shared<core::MemoryCacheStreamingPagerBackend>(
                        static_cast<size_t>(std::max(1, schema->get_max_cells_resident())) * 2u
                    )
                );
            }
        }
    }

    const int ks = settings_->get_key_space_mode();
    if (ks == WorldStreamingSettingsResource::KEY_SPACE_SPATIAL_2D ||
        ks == WorldStreamingSettingsResource::KEY_SPACE_SPATIAL_3D) {
        const godot::Vector3i rad = settings_->get_grid_radius();
        kernel.build_spatial_grid(rad.x, rad.y, rad.z);
    }

    dod_engine_->allocate_channel_buffers();
    return dod_engine_->stage_all_to_dod();
}

void DataOrientedWorldStreaming::build_spatial_grid(const godot::Vector3i &p_radius) {
    if (!dod_engine_) return;
    dod_engine_->kernel().build_spatial_grid(p_radius.x, p_radius.y, p_radius.z);
    dod_engine_->stage_all_to_dod();
}

void DataOrientedWorldStreaming::build_scalar_cells(float p_min_val, float p_max_val, float p_step) {
    if (!dod_engine_) return;
    dod_engine_->kernel().build_scalar_cells(p_min_val, p_max_val, p_step);
    dod_engine_->stage_all_to_dod();
}

int DataOrientedWorldStreaming::register_cell(int64_t p_cell_id, const godot::Vector3i &p_coord, float p_scalar_coord) {
    if (!dod_engine_) return -1;
    core::StreamingKeyPOD key{};
    key.cell_id = static_cast<uint64_t>(p_cell_id);
    key.coord[0] = p_coord.x;
    key.coord[1] = p_coord.y;
    key.coord[2] = p_coord.z;
    key.scalar_coord = p_scalar_coord;
    key.key_space = dod_engine_->kernel().config().key_space;
    const uint32_t slot = dod_engine_->kernel().register_cell(key);
    return (slot == core::INVALID_ID) ? -1 : static_cast<int>(slot);
}

void DataOrientedWorldStreaming::set_graph_edges(
    const godot::PackedInt32Array &p_from_slots,
    const godot::PackedInt32Array &p_to_slots
) {
    if (!dod_engine_) return;
    const int64_t count = std::min(p_from_slots.size(), p_to_slots.size());
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    edges.reserve(static_cast<size_t>(std::max<int64_t>(0, count)));
    for (int64_t i = 0; i < count; ++i) {
        if (p_from_slots[i] >= 0 && p_to_slots[i] >= 0) {
            edges.emplace_back(static_cast<uint32_t>(p_from_slots[i]), static_cast<uint32_t>(p_to_slots[i]));
        }
    }
    dod_engine_->kernel().set_graph_edges(edges);
    dod_engine_->stage_all_to_dod();
}

void DataOrientedWorldStreaming::set_target_spatial(
    int p_index,
    const godot::Vector3 &p_pos,
    const godot::Vector3 &p_vel,
    float p_radius,
    float p_weight
) {
    if (!dod_engine_ || p_index < 0) return;
    core::StreamingTargetPOD tgt{};
    tgt.value[0] = p_pos.x;
    tgt.value[1] = p_pos.y;
    tgt.value[2] = p_pos.z;
    tgt.value[3] = std::max(0.0f, p_radius);
    tgt.velocity[0] = p_vel.x;
    tgt.velocity[1] = p_vel.y;
    tgt.velocity[2] = p_vel.z;
    tgt.weight = std::max(0.001f, p_weight);
    tgt.target_id = static_cast<uint32_t>(p_index);
    dod_engine_->kernel().set_target(static_cast<uint32_t>(p_index), tgt);
}

void DataOrientedWorldStreaming::set_target_scalar(
    int p_index,
    float p_value,
    float p_rate,
    float p_radius,
    float p_weight
) {
    if (!dod_engine_ || p_index < 0) return;
    core::StreamingTargetPOD tgt{};
    tgt.value[0] = p_value;
    tgt.value[3] = std::max(0.0f, p_radius);
    tgt.velocity[0] = p_rate;
    tgt.weight = std::max(0.001f, p_weight);
    tgt.target_id = static_cast<uint32_t>(p_index);
    dod_engine_->kernel().set_target(static_cast<uint32_t>(p_index), tgt);
}

void DataOrientedWorldStreaming::set_target_graph_node(int p_index, int64_t p_node_id, float p_weight) {
    if (!dod_engine_ || p_index < 0) return;
    core::StreamingTargetPOD tgt{};
    tgt.graph_node_id = static_cast<uint64_t>(std::max<int64_t>(0, p_node_id));
    tgt.weight = std::max(0.001f, p_weight);
    tgt.target_id = static_cast<uint32_t>(p_index);
    dod_engine_->kernel().set_target(static_cast<uint32_t>(p_index), tgt);
}

void DataOrientedWorldStreaming::set_custom_relevance(int p_cell_slot, float p_score) {
    if (!dod_engine_ || p_cell_slot < 0) return;
    dod_engine_->kernel().set_custom_relevance(static_cast<uint32_t>(p_cell_slot), p_score);
}

bool DataOrientedWorldStreaming::execute_pipeline_direct(int p_stage_mask) {
    if (!dod_engine_) return false;
    if (!dod_engine_->memory_manager()) {
        if (!rebuild_from_settings()) return false;
    } else {
        dod_engine_->stage_targets_to_dod();
        dod_engine_->stage_custom_relevance_to_dod();
    }
    if (render_staging_dirty_) {
        core::WorldStreamingRenderCapacities rcaps{};
        rcaps.max_instances         = std::max<int64_t>(rcaps.max_instances, static_cast<int64_t>(staged_instances_.size()));
        rcaps.max_hlod_clusters     = std::max<int64_t>(rcaps.max_hlod_clusters, static_cast<int64_t>(staged_hlod_clusters_.size()));
        rcaps.max_particle_emitters = std::max<int64_t>(rcaps.max_particle_emitters, static_cast<int64_t>(staged_emitters_.size()));
        if (dod_engine_->initialize_render_buffers(rcaps)) {
            dod_engine_->stage_instances(staged_instances_);
            dod_engine_->stage_hlod_clusters(staged_hlod_clusters_);
            dod_engine_->stage_particle_emitters(staged_emitters_);
            render_staging_dirty_ = false;
        }
    }
    return dod_engine_->execute_pipeline_direct(static_cast<uint32_t>(p_stage_mask));
}

void DataOrientedWorldStreaming::pump_async_pager() {
    if (!dod_engine_) return;
    dod_engine_->dispatch_pending_requests(nullptr);
    dod_engine_->pump_async_pager(nullptr);
}

godot::Array DataOrientedWorldStreaming::pop_streaming_requests() {
    godot::Array out;
    if (!dod_engine_) return out;

    std::vector<core::StreamingRequestPOD> reqs;
    dod_engine_->pop_all_requests(reqs);
    for (const core::StreamingRequestPOD &r : reqs) {
        godot::Dictionary d;
        d["cell_id"] = static_cast<int64_t>(r.cell_id);
        d["cell_slot"] = static_cast<int>(r.cell_slot);
        d["channel_id"] = static_cast<int>(r.channel_id);
        d["priority_score"] = r.priority_score;
        d["sequence"] = static_cast<int64_t>(r.sequence);
        d["page_or_tile_index"] = static_cast<int>(r.page_or_tile_index);
        d["op_kind"] = static_cast<int>(r.op_kind);
        d["from_tier"] = static_cast<int>(r.from_tier);
        d["to_tier"] = static_cast<int>(r.to_tier);
        out.push_back(d);
    }
    return out;
}

bool DataOrientedWorldStreaming::push_streaming_completion(
    int p_channel_id,
    int p_cell_slot,
    int64_t p_cell_id,
    int p_op_kind,
    int p_achieved_tier,
    int p_status_code
) {
    if (!dod_engine_ || p_channel_id < 0 || p_cell_slot < 0) return false;
    core::StreamingCompletionPOD comp{};
    comp.cell_id = static_cast<uint64_t>(p_cell_id);
    comp.cell_slot = static_cast<uint32_t>(p_cell_slot);
    comp.channel_id = static_cast<uint32_t>(p_channel_id);
    comp.page_or_tile_index = static_cast<uint32_t>(p_cell_slot);
    comp.op_kind = static_cast<uint8_t>(p_op_kind);
    comp.achieved_tier = static_cast<uint8_t>(p_achieved_tier);
    comp.status_code = static_cast<uint8_t>(p_status_code);
    return dod_engine_->push_completion(comp);
}

godot::PackedByteArray DataOrientedWorldStreaming::read_channel_page_bytes(int p_channel_id, int p_page_index) {
    godot::PackedByteArray out;
    if (!dod_engine_ || p_channel_id < 0 || p_page_index < 0) return out;

    std::vector<uint8_t> bytes;
    if (!dod_engine_->read_channel_page(static_cast<uint32_t>(p_channel_id), static_cast<uint32_t>(p_page_index), bytes)) {
        return out;
    }
    out.resize(static_cast<int64_t>(bytes.size()));
    if (!bytes.empty()) {
        std::memcpy(out.ptrw(), bytes.data(), bytes.size());
    }
    return out;
}

bool DataOrientedWorldStreaming::write_channel_page_bytes(
    int p_channel_id,
    int p_page_index,
    const godot::PackedByteArray &p_data,
    bool p_mark_dirty
) {
    if (!dod_engine_ || p_channel_id < 0 || p_page_index < 0) return false;
    const std::span<const uint8_t> span(p_data.ptr(), static_cast<size_t>(p_data.size()));
    return dod_engine_->write_channel_page(static_cast<uint32_t>(p_channel_id), static_cast<uint32_t>(p_page_index), span, p_mark_dirty);
}

godot::Dictionary DataOrientedWorldStreaming::get_channel_paged_stats(int p_channel_id) const {
    godot::Dictionary d;
    if (!dod_engine_ || p_channel_id < 0) return d;
    const core::PagedBufferStats s = dod_engine_->get_channel_paged_stats(static_cast<uint32_t>(p_channel_id));
    d["total_virtual_pages"] = static_cast<int64_t>(s.total_virtual_pages);
    d["resident_pages"] = static_cast<int64_t>(s.resident_pages);
    d["pinned_pages"] = static_cast<int64_t>(s.pinned_pages);
    d["dirty_pages"] = static_cast<int64_t>(s.dirty_pages);
    d["pooled_free_pages"] = static_cast<int64_t>(s.pooled_free_pages);
    d["page_size_bytes"] = static_cast<int64_t>(s.page_size_bytes);
    d["max_resident_pages"] = static_cast<int64_t>(s.max_resident_pages);
    d["commit_count"] = static_cast<int64_t>(s.commit_count);
    d["evict_count"] = static_cast<int64_t>(s.evict_count);
    return d;
}

godot::Array DataOrientedWorldStreaming::read_cells_as_dicts() const {
    godot::Array out;
    if (!dod_engine_) return out;

    std::vector<core::StreamingCellRecordPOD> cells;
    dod_engine_->read_cell_records(cells);
    for (size_t i = 0u; i < cells.size(); ++i) {
        const core::StreamingCellRecordPOD &c = cells[i];
        if ((c.cell_flags & core::WS_CELL_FLAG_ACTIVE) == 0u) continue;
        godot::Dictionary d;
        d["slot"] = static_cast<int>(i);
        d["cell_id"] = static_cast<int64_t>(c.key.cell_id);
        d["coord"] = godot::Vector3i(c.key.coord[0], c.key.coord[1], c.key.coord[2]);
        d["scalar_coord"] = c.key.scalar_coord;
        d["relevance_score"] = c.best_relevance_score;
        out.push_back(d);
    }
    return out;
}

godot::Array DataOrientedWorldStreaming::read_channel_states_as_dicts(int p_channel_id) const {
    godot::Array out;
    if (!dod_engine_ || p_channel_id < 0) return out;

    std::vector<core::StreamingCellChannelStatePOD> states;
    dod_engine_->read_channel_states(static_cast<uint32_t>(p_channel_id), states);
    for (size_t i = 0u; i < states.size(); ++i) {
        const core::StreamingCellChannelStatePOD &s = states[i];
        godot::Dictionary d;
        d["cell_slot"] = static_cast<int>(i);
        d["cell_id"] = static_cast<int64_t>(s.cell_id);
        d["state"] = static_cast<int>(s.state);
        d["current_tier"] = static_cast<int>(s.current_tier);
        d["target_tier"] = static_cast<int>(s.target_tier);
        d["page_or_tile_slot"] = static_cast<int>(s.page_or_tile_slot);
        d["relevance_score"] = s.relevance_score;
        d["flags"] = static_cast<int>(s.flags);
        out.push_back(d);
    }
    return out;
}

int DataOrientedWorldStreaming::add_instance(
    int p_cell_slot,
    int p_pool_id,
    const godot::Transform3D &p_xform,
    float p_bounding_radius,
    int p_lod_mask,
    bool p_is_hlod_proxy
) {
    core::InstanceTransformPOD pod{};
    pod.xform[0]  = p_xform.basis.rows[0].x; pod.xform[1]  = p_xform.basis.rows[0].y; pod.xform[2]  = p_xform.basis.rows[0].z; pod.xform[3]  = p_xform.origin.x;
    pod.xform[4]  = p_xform.basis.rows[1].x; pod.xform[5]  = p_xform.basis.rows[1].y; pod.xform[6]  = p_xform.basis.rows[1].z; pod.xform[7]  = p_xform.origin.y;
    pod.xform[8]  = p_xform.basis.rows[2].x; pod.xform[9]  = p_xform.basis.rows[2].y; pod.xform[10] = p_xform.basis.rows[2].z; pod.xform[11] = p_xform.origin.z;
    pod.cell_slot       = (p_cell_slot >= 0) ? static_cast<uint32_t>(p_cell_slot) : core::INVALID_ID;
    pod.pool_id         = static_cast<uint16_t>(std::max(0, p_pool_id));
    pod.lod_mask        = static_cast<uint8_t>(p_lod_mask & 0x0F);
    pod.flags           = core::WS_INSTANCE_FLAG_ACTIVE | (p_is_hlod_proxy ? core::WS_INSTANCE_FLAG_HLOD_PROXY : 0u);
    pod.bounding_radius = std::max(0.01f, p_bounding_radius);

    const int idx = static_cast<int>(staged_instances_.size());
    staged_instances_.push_back(pod);
    render_staging_dirty_ = true;
    return idx;
}

void DataOrientedWorldStreaming::clear_instances() {
    staged_instances_.clear();
    render_staging_dirty_ = true;
    if (dod_engine_ && dod_engine_->has_render_buffers()) {
        dod_engine_->stage_instances(staged_instances_);
    }
}

int DataOrientedWorldStreaming::add_hlod_cluster(
    int p_pool_id,
    const godot::Vector3i &p_coord,
    const godot::AABB &p_aabb,
    float p_activation_dist,
    int p_child_begin,
    int p_child_count,
    int p_level
) {
    core::HLODClusterPOD pod{};
    pod.coord[0]            = p_coord.x;
    pod.coord[1]            = p_coord.y;
    pod.coord[2]            = p_coord.z;
    pod.morton_key          = core::ws_morton_encode3(p_coord.x, p_coord.y, p_coord.z);
    pod.aabb_min[0]         = p_aabb.position.x;
    pod.aabb_min[1]         = p_aabb.position.y;
    pod.aabb_min[2]         = p_aabb.position.z;
    pod.aabb_max[0]         = p_aabb.position.x + p_aabb.size.x;
    pod.aabb_max[1]         = p_aabb.position.y + p_aabb.size.y;
    pod.aabb_max[2]         = p_aabb.position.z + p_aabb.size.z;
    pod.activation_distance = std::max(0.0f, p_activation_dist);
    pod.child_cell_begin    = static_cast<uint32_t>(std::max(0, p_child_begin));
    pod.child_cell_count    = static_cast<uint16_t>(std::max(0, p_child_count));
    pod.pool_id             = static_cast<uint16_t>(std::max(0, p_pool_id));
    pod.level               = static_cast<uint8_t>(std::clamp(p_level, 0, 255));

    const int idx = static_cast<int>(staged_hlod_clusters_.size());
    staged_hlod_clusters_.push_back(pod);
    render_staging_dirty_ = true;
    return idx;
}

void DataOrientedWorldStreaming::clear_hlod_clusters() {
    staged_hlod_clusters_.clear();
    render_staging_dirty_ = true;
    if (dod_engine_ && dod_engine_->has_render_buffers()) {
        dod_engine_->stage_hlod_clusters(staged_hlod_clusters_);
    }
}

int DataOrientedWorldStreaming::add_particle_emitter(
    int p_cell_slot,
    int p_pool_id,
    const godot::Transform3D &p_xform
) {
    core::ParticleEmitterPOD pod{};
    pod.xform[0]  = p_xform.basis.rows[0].x; pod.xform[1]  = p_xform.basis.rows[0].y; pod.xform[2]  = p_xform.basis.rows[0].z; pod.xform[3]  = p_xform.origin.x;
    pod.xform[4]  = p_xform.basis.rows[1].x; pod.xform[5]  = p_xform.basis.rows[1].y; pod.xform[6]  = p_xform.basis.rows[1].z; pod.xform[7]  = p_xform.origin.y;
    pod.xform[8]  = p_xform.basis.rows[2].x; pod.xform[9]  = p_xform.basis.rows[2].y; pod.xform[10] = p_xform.basis.rows[2].z; pod.xform[11] = p_xform.origin.z;
    pod.cell_slot = (p_cell_slot >= 0) ? static_cast<uint32_t>(p_cell_slot) : core::INVALID_ID;
    pod.pool_id   = static_cast<uint16_t>(std::max(0, p_pool_id));
    pod.flags     = core::WS_PARTICLE_FLAG_ACTIVE;

    const int idx = static_cast<int>(staged_emitters_.size());
    staged_emitters_.push_back(pod);
    render_staging_dirty_ = true;
    return idx;
}

void DataOrientedWorldStreaming::clear_particle_emitters() {
    staged_emitters_.clear();
    render_staging_dirty_ = true;
    if (dod_engine_ && dod_engine_->has_render_buffers()) {
        dod_engine_->stage_particle_emitters(staged_emitters_);
    }
}

void DataOrientedWorldStreaming::set_camera_frustum(
    const godot::TypedArray<godot::Plane> &p_planes,
    const godot::Vector3 &p_camera_pos
) {
    if (!dod_engine_) return;
    core::StreamingFrustumPOD frustum{};
    frustum.camera_pos[0] = p_camera_pos.x;
    frustum.camera_pos[1] = p_camera_pos.y;
    frustum.camera_pos[2] = p_camera_pos.z;
    if (p_planes.size() >= 6) {
        for (int i = 0; i < 6; ++i) {
            const godot::Plane pl = p_planes[i];
            frustum.planes[i][0] = pl.normal.x;
            frustum.planes[i][1] = pl.normal.y;
            frustum.planes[i][2] = pl.normal.z;
            frustum.planes[i][3] = pl.d;
        }
        frustum.flags = core::WS_FRUSTUM_FLAG_VALID;
    }
    dod_engine_->stage_frustum(frustum);
}

godot::Dictionary DataOrientedWorldStreaming::get_render_stats() const {
    godot::Dictionary d;
    if (!dod_engine_ || !dod_engine_->has_render_buffers()) {
        d["total_instances"] = static_cast<int>(staged_instances_.size());
        d["visible_instances"] = 0;
        d["active_hlod_proxies"] = 0;
        d["active_particle_emitters"] = 0;
        return d;
    }

    std::vector<core::InstanceTransformPOD> insts;
    std::vector<core::HLODClusterPOD> clusters;
    std::vector<core::ParticleEmitterPOD> emitters;
    dod_engine_->read_instances(insts);
    dod_engine_->read_hlod_clusters(clusters);
    dod_engine_->read_particle_emitters(emitters);

    int vis_inst = 0;
    for (const auto &it : insts) {
        if ((it.flags & core::WS_INSTANCE_FLAG_VISIBLE) != 0u) ++vis_inst;
    }
    int active_hlod = 0;
    for (const auto &cl : clusters) {
        if (cl.state == core::WS_HLOD_STATE_ACTIVE_PROXY) ++active_hlod;
    }
    int active_em = 0;
    for (const auto &em : emitters) {
        if ((em.flags & core::WS_PARTICLE_FLAG_EMITTING) != 0u) ++active_em;
    }

    d["total_instances"] = static_cast<int>(insts.size());
    d["visible_instances"] = vis_inst;
    d["active_hlod_proxies"] = active_hlod;
    d["active_particle_emitters"] = active_em;
    return d;
}

} // namespace ideam::godot_ext

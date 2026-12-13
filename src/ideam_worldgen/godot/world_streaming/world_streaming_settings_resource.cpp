#include "godot/world_streaming/world_streaming_settings_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

void WorldStreamingSettingsResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_key_space_mode", "mode"), &WorldStreamingSettingsResource::set_key_space_mode);
    ClassDB::bind_method(D_METHOD("get_key_space_mode"), &WorldStreamingSettingsResource::get_key_space_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "key_space_mode", PROPERTY_HINT_ENUM, "Spatial2D,Spatial3D,Graph,Scalar1D,Custom"), "set_key_space_mode", "get_key_space_mode");

    ClassDB::bind_method(D_METHOD("set_cell_size", "size"), &WorldStreamingSettingsResource::set_cell_size);
    ClassDB::bind_method(D_METHOD("get_cell_size"), &WorldStreamingSettingsResource::get_cell_size);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "cell_size"), "set_cell_size", "get_cell_size");

    ClassDB::bind_method(D_METHOD("set_world_origin", "origin"), &WorldStreamingSettingsResource::set_world_origin);
    ClassDB::bind_method(D_METHOD("get_world_origin"), &WorldStreamingSettingsResource::get_world_origin);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "world_origin"), "set_world_origin", "get_world_origin");

    ClassDB::bind_method(D_METHOD("set_grid_radius", "radius"), &WorldStreamingSettingsResource::set_grid_radius);
    ClassDB::bind_method(D_METHOD("get_grid_radius"), &WorldStreamingSettingsResource::get_grid_radius);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3I, "grid_radius"), "set_grid_radius", "get_grid_radius");

    ClassDB::bind_method(D_METHOD("set_prefetch_seconds", "seconds"), &WorldStreamingSettingsResource::set_prefetch_seconds);
    ClassDB::bind_method(D_METHOD("get_prefetch_seconds"), &WorldStreamingSettingsResource::get_prefetch_seconds);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "prefetch_seconds", PROPERTY_HINT_RANGE, "0.0,10.0,0.05"), "set_prefetch_seconds", "get_prefetch_seconds");

    ClassDB::bind_method(D_METHOD("set_default_unload_hysteresis", "hysteresis"), &WorldStreamingSettingsResource::set_default_unload_hysteresis);
    ClassDB::bind_method(D_METHOD("get_default_unload_hysteresis"), &WorldStreamingSettingsResource::get_default_unload_hysteresis);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "default_unload_hysteresis", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_default_unload_hysteresis", "get_default_unload_hysteresis");

    ClassDB::bind_method(D_METHOD("set_max_total_loads_per_tick", "count"), &WorldStreamingSettingsResource::set_max_total_loads_per_tick);
    ClassDB::bind_method(D_METHOD("get_max_total_loads_per_tick"), &WorldStreamingSettingsResource::get_max_total_loads_per_tick);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_total_loads_per_tick", PROPERTY_HINT_RANGE, "1,512,1"), "set_max_total_loads_per_tick", "get_max_total_loads_per_tick");

    ClassDB::bind_method(D_METHOD("set_max_total_unloads_per_tick", "count"), &WorldStreamingSettingsResource::set_max_total_unloads_per_tick);
    ClassDB::bind_method(D_METHOD("get_max_total_unloads_per_tick"), &WorldStreamingSettingsResource::get_max_total_unloads_per_tick);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_total_unloads_per_tick", PROPERTY_HINT_RANGE, "1,512,1"), "set_max_total_unloads_per_tick", "get_max_total_unloads_per_tick");

    ClassDB::bind_method(D_METHOD("set_max_total_tier_changes_per_tick", "count"), &WorldStreamingSettingsResource::set_max_total_tier_changes_per_tick);
    ClassDB::bind_method(D_METHOD("get_max_total_tier_changes_per_tick"), &WorldStreamingSettingsResource::get_max_total_tier_changes_per_tick);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_total_tier_changes_per_tick", PROPERTY_HINT_RANGE, "1,512,1"), "set_max_total_tier_changes_per_tick", "get_max_total_tier_changes_per_tick");

    ClassDB::bind_method(D_METHOD("set_max_cells", "count"), &WorldStreamingSettingsResource::set_max_cells);
    ClassDB::bind_method(D_METHOD("get_max_cells"), &WorldStreamingSettingsResource::get_max_cells);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_cells", PROPERTY_HINT_RANGE, "16,262144,16"), "set_max_cells", "get_max_cells");

    ClassDB::bind_method(D_METHOD("set_max_targets", "count"), &WorldStreamingSettingsResource::set_max_targets);
    ClassDB::bind_method(D_METHOD("get_max_targets"), &WorldStreamingSettingsResource::get_max_targets);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_targets", PROPERTY_HINT_RANGE, "1,64,1"), "set_max_targets", "get_max_targets");

    ClassDB::bind_method(D_METHOD("set_max_channels", "count"), &WorldStreamingSettingsResource::set_max_channels);
    ClassDB::bind_method(D_METHOD("get_max_channels"), &WorldStreamingSettingsResource::get_max_channels);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_channels", PROPERTY_HINT_RANGE, "1,16,1"), "set_max_channels", "get_max_channels");

    ClassDB::bind_method(D_METHOD("set_max_graph_edges", "count"), &WorldStreamingSettingsResource::set_max_graph_edges);
    ClassDB::bind_method(D_METHOD("get_max_graph_edges"), &WorldStreamingSettingsResource::get_max_graph_edges);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_graph_edges", PROPERTY_HINT_RANGE, "16,262144,16"), "set_max_graph_edges", "get_max_graph_edges");

    ClassDB::bind_method(D_METHOD("set_max_ring_entries", "count"), &WorldStreamingSettingsResource::set_max_ring_entries);
    ClassDB::bind_method(D_METHOD("get_max_ring_entries"), &WorldStreamingSettingsResource::get_max_ring_entries);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_ring_entries", PROPERTY_HINT_RANGE, "16,8192,16"), "set_max_ring_entries", "get_max_ring_entries");

    ClassDB::bind_method(D_METHOD("set_channels", "channels"), &WorldStreamingSettingsResource::set_channels);
    ClassDB::bind_method(D_METHOD("get_channels"), &WorldStreamingSettingsResource::get_channels);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "channels", PROPERTY_HINT_TYPE_STRING, "24/17:StreamingChannelSchema"), "set_channels", "get_channels");

    BIND_ENUM_CONSTANT(KEY_SPACE_SPATIAL_2D);
    BIND_ENUM_CONSTANT(KEY_SPACE_SPATIAL_3D);
    BIND_ENUM_CONSTANT(KEY_SPACE_GRAPH);
    BIND_ENUM_CONSTANT(KEY_SPACE_SCALAR_1D);
    BIND_ENUM_CONSTANT(KEY_SPACE_CUSTOM);
}

void WorldStreamingSettingsResource::set_key_space_mode(int p_mode) {
    key_space_mode_ = std::clamp(p_mode, static_cast<int>(KEY_SPACE_SPATIAL_2D), static_cast<int>(KEY_SPACE_CUSTOM));
    emit_changed();
}

void WorldStreamingSettingsResource::set_cell_size(const godot::Vector3 &p_size) {
    cell_size_ = godot::Vector3(
        std::max(0.25f, p_size.x),
        std::max(0.25f, p_size.y),
        std::max(0.25f, p_size.z)
    );
    emit_changed();
}

void WorldStreamingSettingsResource::set_world_origin(const godot::Vector3 &p_origin) {
    world_origin_ = p_origin;
    emit_changed();
}

void WorldStreamingSettingsResource::set_grid_radius(const godot::Vector3i &p_radius) {
    grid_radius_ = godot::Vector3i(
        std::max(0, p_radius.x),
        std::max(0, p_radius.y),
        std::max(0, p_radius.z)
    );
    emit_changed();
}

void WorldStreamingSettingsResource::set_prefetch_seconds(float p_seconds) {
    prefetch_seconds_ = std::max(0.0f, p_seconds);
    emit_changed();
}

void WorldStreamingSettingsResource::set_default_unload_hysteresis(float p_hysteresis) {
    default_unload_hysteresis_ = std::clamp(p_hysteresis, 0.0f, 1.0f);
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_total_loads_per_tick(int p_count) {
    max_total_loads_per_tick_ = std::max(1, p_count);
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_total_unloads_per_tick(int p_count) {
    max_total_unloads_per_tick_ = std::max(1, p_count);
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_total_tier_changes_per_tick(int p_count) {
    max_total_tier_changes_per_tick_ = std::max(1, p_count);
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_cells(int p_count) {
    max_cells_ = std::max(16, p_count);
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_targets(int p_count) {
    max_targets_ = std::clamp(p_count, 1, static_cast<int>(core::WS_MAX_TARGETS));
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_channels(int p_count) {
    max_channels_ = std::clamp(p_count, 1, static_cast<int>(core::WS_MAX_CHANNELS));
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_graph_edges(int p_count) {
    max_graph_edges_ = std::max(16, p_count);
    emit_changed();
}

void WorldStreamingSettingsResource::set_max_ring_entries(int p_count) {
    max_ring_entries_ = std::max(16, p_count);
    emit_changed();
}

void WorldStreamingSettingsResource::set_channels(const godot::TypedArray<StreamingChannelSchema> &p_channels) {
    channels_ = p_channels;
    emit_changed();
}

core::WorldStreamingKernelConfigPOD WorldStreamingSettingsResource::to_kernel_config_pod() const noexcept {
    core::WorldStreamingKernelConfigPOD cfg{};
    cfg.cell_size[0] = cell_size_.x;
    cfg.cell_size[1] = cell_size_.y;
    cfg.cell_size[2] = cell_size_.z;
    cfg.world_origin[0] = world_origin_.x;
    cfg.world_origin[1] = world_origin_.y;
    cfg.world_origin[2] = world_origin_.z;
    cfg.prefetch_seconds = prefetch_seconds_;
    cfg.default_unload_hysteresis = default_unload_hysteresis_;
    cfg.max_total_loads_per_tick = static_cast<uint32_t>(std::max(1, max_total_loads_per_tick_));
    cfg.max_total_unloads_per_tick = static_cast<uint32_t>(std::max(1, max_total_unloads_per_tick_));
    cfg.max_total_tier_changes_per_tick = static_cast<uint32_t>(std::max(1, max_total_tier_changes_per_tick_));
    cfg.key_space = static_cast<uint8_t>(key_space_mode_);
    cfg.partition_dims = (key_space_mode_ == KEY_SPACE_SPATIAL_2D) ? 2u : 3u;
    return cfg;
}

core::WorldStreamingBufferCapacities WorldStreamingSettingsResource::to_buffer_capacities() const noexcept {
    core::WorldStreamingBufferCapacities caps{};
    caps.max_cells = max_cells_;
    caps.max_targets = max_targets_;
    caps.max_channels = max_channels_;
    caps.max_tier_bands = max_channels_ * static_cast<int>(core::STREAMING_MAX_TIERS);

    int64_t pow2_buckets = 16;
    while (pow2_buckets < static_cast<int64_t>(max_cells_) * 2) {
        pow2_buckets <<= 1;
    }
    caps.max_hash_buckets = pow2_buckets;
    caps.max_graph_edges  = max_graph_edges_;
    caps.max_ring_entries = max_ring_entries_;
    return caps;
}

} // namespace ideam::godot_ext

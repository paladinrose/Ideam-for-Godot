#include "godot/world_streaming/streaming_channel_schema.h"

#include <godot_cpp/variant/char_string.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

StreamingChannelSchema::StreamingChannelSchema() {
    tier_enter_scores_.push_back(128.0f);
    tier_enter_scores_.push_back(256.0f);
    tier_enter_scores_.push_back(512.0f);

    tier_exit_scores_.push_back(144.0f);
    tier_exit_scores_.push_back(288.0f);
    tier_exit_scores_.push_back(560.0f);
}

void StreamingChannelSchema::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_channel_name", "name"), &StreamingChannelSchema::set_channel_name);
    ClassDB::bind_method(D_METHOD("get_channel_name"), &StreamingChannelSchema::get_channel_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "channel_name"), "set_channel_name", "get_channel_name");

    ClassDB::bind_method(D_METHOD("set_channel_type", "type"), &StreamingChannelSchema::set_channel_type);
    ClassDB::bind_method(D_METHOD("get_channel_type"), &StreamingChannelSchema::get_channel_type);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "channel_type", PROPERTY_HINT_ENUM, "Instancing,Particles,Agents,Custom"), "set_channel_type", "get_channel_type");

    ClassDB::bind_method(D_METHOD("set_custom_type_name", "name"), &StreamingChannelSchema::set_custom_type_name);
    ClassDB::bind_method(D_METHOD("get_custom_type_name"), &StreamingChannelSchema::get_custom_type_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "custom_type_name"), "set_custom_type_name", "get_custom_type_name");

    ClassDB::bind_method(D_METHOD("set_buffer_layout", "layout"), &StreamingChannelSchema::set_buffer_layout);
    ClassDB::bind_method(D_METHOD("get_buffer_layout"), &StreamingChannelSchema::get_buffer_layout);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "buffer_layout", PROPERTY_HINT_ENUM, "FLAT:1,AOS:2,SOA:4,TILED_SOA:16,PAGED:64"), "set_buffer_layout", "get_buffer_layout");

    ClassDB::bind_method(D_METHOD("set_elements_per_cell", "count"), &StreamingChannelSchema::set_elements_per_cell);
    ClassDB::bind_method(D_METHOD("get_elements_per_cell"), &StreamingChannelSchema::get_elements_per_cell);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "elements_per_cell", PROPERTY_HINT_RANGE, "1,65536,1"), "set_elements_per_cell", "get_elements_per_cell");

    ClassDB::bind_method(D_METHOD("set_element_stride", "stride"), &StreamingChannelSchema::set_element_stride);
    ClassDB::bind_method(D_METHOD("get_element_stride"), &StreamingChannelSchema::get_element_stride);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "element_stride", PROPERTY_HINT_RANGE, "1,4096,1"), "set_element_stride", "get_element_stride");

    ClassDB::bind_method(D_METHOD("set_page_size_bytes", "bytes"), &StreamingChannelSchema::set_page_size_bytes);
    ClassDB::bind_method(D_METHOD("get_page_size_bytes"), &StreamingChannelSchema::get_page_size_bytes);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "page_size_bytes", PROPERTY_HINT_RANGE, "4096,1048576,4096"), "set_page_size_bytes", "get_page_size_bytes");

    ClassDB::bind_method(D_METHOD("set_max_cells_resident", "count"), &StreamingChannelSchema::set_max_cells_resident);
    ClassDB::bind_method(D_METHOD("get_max_cells_resident"), &StreamingChannelSchema::get_max_cells_resident);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_cells_resident", PROPERTY_HINT_RANGE, "1,65536,1"), "set_max_cells_resident", "get_max_cells_resident");

    ClassDB::bind_method(D_METHOD("set_tier_enter_scores", "scores"), &StreamingChannelSchema::set_tier_enter_scores);
    ClassDB::bind_method(D_METHOD("get_tier_enter_scores"), &StreamingChannelSchema::get_tier_enter_scores);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "tier_enter_scores"), "set_tier_enter_scores", "get_tier_enter_scores");

    ClassDB::bind_method(D_METHOD("set_tier_exit_scores", "scores"), &StreamingChannelSchema::set_tier_exit_scores);
    ClassDB::bind_method(D_METHOD("get_tier_exit_scores"), &StreamingChannelSchema::get_tier_exit_scores);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "tier_exit_scores"), "set_tier_exit_scores", "get_tier_exit_scores");

    ClassDB::bind_method(D_METHOD("set_unload_hysteresis", "hysteresis"), &StreamingChannelSchema::set_unload_hysteresis);
    ClassDB::bind_method(D_METHOD("get_unload_hysteresis"), &StreamingChannelSchema::get_unload_hysteresis);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "unload_hysteresis", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_unload_hysteresis", "get_unload_hysteresis");

    ClassDB::bind_method(D_METHOD("set_max_loads_per_tick", "count"), &StreamingChannelSchema::set_max_loads_per_tick);
    ClassDB::bind_method(D_METHOD("get_max_loads_per_tick"), &StreamingChannelSchema::get_max_loads_per_tick);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_loads_per_tick", PROPERTY_HINT_RANGE, "1,256,1"), "set_max_loads_per_tick", "get_max_loads_per_tick");

    ClassDB::bind_method(D_METHOD("set_max_unloads_per_tick", "count"), &StreamingChannelSchema::set_max_unloads_per_tick);
    ClassDB::bind_method(D_METHOD("get_max_unloads_per_tick"), &StreamingChannelSchema::get_max_unloads_per_tick);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_unloads_per_tick", PROPERTY_HINT_RANGE, "1,256,1"), "set_max_unloads_per_tick", "get_max_unloads_per_tick");

    ClassDB::bind_method(D_METHOD("set_max_tier_changes_per_tick", "count"), &StreamingChannelSchema::set_max_tier_changes_per_tick);
    ClassDB::bind_method(D_METHOD("get_max_tier_changes_per_tick"), &StreamingChannelSchema::get_max_tier_changes_per_tick);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_tier_changes_per_tick", PROPERTY_HINT_RANGE, "1,256,1"), "set_max_tier_changes_per_tick", "get_max_tier_changes_per_tick");

    ClassDB::bind_method(D_METHOD("set_priority", "priority"), &StreamingChannelSchema::set_priority);
    ClassDB::bind_method(D_METHOD("get_priority"), &StreamingChannelSchema::get_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "priority", PROPERTY_HINT_RANGE, "0,1000,1"), "set_priority", "get_priority");

    ClassDB::bind_method(D_METHOD("set_persistent_dirty", "enabled"), &StreamingChannelSchema::set_persistent_dirty);
    ClassDB::bind_method(D_METHOD("get_persistent_dirty"), &StreamingChannelSchema::get_persistent_dirty);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "persistent_dirty"), "set_persistent_dirty", "get_persistent_dirty");

    ClassDB::bind_method(D_METHOD("set_allow_proxy", "enabled"), &StreamingChannelSchema::set_allow_proxy);
    ClassDB::bind_method(D_METHOD("get_allow_proxy"), &StreamingChannelSchema::get_allow_proxy);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "allow_proxy"), "set_allow_proxy", "get_allow_proxy");

    ClassDB::bind_method(D_METHOD("set_editor_mirror", "enabled"), &StreamingChannelSchema::set_editor_mirror);
    ClassDB::bind_method(D_METHOD("get_editor_mirror"), &StreamingChannelSchema::get_editor_mirror);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "editor_mirror"), "set_editor_mirror", "get_editor_mirror");

    ClassDB::bind_method(D_METHOD("set_critical_no_evict", "enabled"), &StreamingChannelSchema::set_critical_no_evict);
    ClassDB::bind_method(D_METHOD("get_critical_no_evict"), &StreamingChannelSchema::get_critical_no_evict);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "critical_no_evict"), "set_critical_no_evict", "get_critical_no_evict");

    ClassDB::bind_method(D_METHOD("set_pager_backend_mode", "mode"), &StreamingChannelSchema::set_pager_backend_mode);
    ClassDB::bind_method(D_METHOD("get_pager_backend_mode"), &StreamingChannelSchema::get_pager_backend_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "pager_backend_mode", PROPERTY_HINT_ENUM, "None,Disk,Procedural,MemoryCache"), "set_pager_backend_mode", "get_pager_backend_mode");

    ClassDB::bind_method(D_METHOD("set_disk_cache_path", "path"), &StreamingChannelSchema::set_disk_cache_path);
    ClassDB::bind_method(D_METHOD("get_disk_cache_path"), &StreamingChannelSchema::get_disk_cache_path);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "disk_cache_path", PROPERTY_HINT_SAVE_FILE), "set_disk_cache_path", "get_disk_cache_path");

    ClassDB::bind_method(D_METHOD("set_procedural_seed", "seed"), &StreamingChannelSchema::set_procedural_seed);
    ClassDB::bind_method(D_METHOD("get_procedural_seed"), &StreamingChannelSchema::get_procedural_seed);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "procedural_seed"), "set_procedural_seed", "get_procedural_seed");

    BIND_ENUM_CONSTANT(CHANNEL_INSTANCING);
    BIND_ENUM_CONSTANT(CHANNEL_PARTICLES);
    BIND_ENUM_CONSTANT(CHANNEL_AGENTS);
    BIND_ENUM_CONSTANT(CHANNEL_CUSTOM);

    BIND_ENUM_CONSTANT(PAGER_NONE);
    BIND_ENUM_CONSTANT(PAGER_DISK);
    BIND_ENUM_CONSTANT(PAGER_PROCEDURAL);
    BIND_ENUM_CONSTANT(PAGER_MEMORY_CACHE);
}

void StreamingChannelSchema::set_channel_name(const godot::String &p_name) {
    channel_name_ = p_name;
    emit_changed();
}

void StreamingChannelSchema::set_channel_type(int p_type) {
    channel_type_ = std::clamp(p_type, static_cast<int>(CHANNEL_INSTANCING), static_cast<int>(CHANNEL_CUSTOM));
    emit_changed();
}

void StreamingChannelSchema::set_custom_type_name(const godot::String &p_name) {
    custom_type_name_ = p_name;
    emit_changed();
}

void StreamingChannelSchema::set_buffer_layout(int p_layout) {
    buffer_layout_ = p_layout;
    emit_changed();
}

void StreamingChannelSchema::set_elements_per_cell(int p_count) {
    elements_per_cell_ = std::max(1, p_count);
    emit_changed();
}

void StreamingChannelSchema::set_element_stride(int p_stride) {
    element_stride_ = std::max(1, p_stride);
    emit_changed();
}

void StreamingChannelSchema::set_page_size_bytes(int p_bytes) {
    page_size_bytes_ = std::max(4096, p_bytes);
    emit_changed();
}

void StreamingChannelSchema::set_max_cells_resident(int p_count) {
    max_cells_resident_ = std::max(1, p_count);
    emit_changed();
}

void StreamingChannelSchema::set_tier_enter_scores(const godot::PackedFloat32Array &p_scores) {
    tier_enter_scores_ = p_scores;
    emit_changed();
}

void StreamingChannelSchema::set_tier_exit_scores(const godot::PackedFloat32Array &p_scores) {
    tier_exit_scores_ = p_scores;
    emit_changed();
}

void StreamingChannelSchema::set_unload_hysteresis(float p_hysteresis) {
    unload_hysteresis_ = std::clamp(p_hysteresis, 0.0f, 1.0f);
    emit_changed();
}

void StreamingChannelSchema::set_max_loads_per_tick(int p_count) {
    max_loads_per_tick_ = std::max(1, p_count);
    emit_changed();
}

void StreamingChannelSchema::set_max_unloads_per_tick(int p_count) {
    max_unloads_per_tick_ = std::max(1, p_count);
    emit_changed();
}

void StreamingChannelSchema::set_max_tier_changes_per_tick(int p_count) {
    max_tier_changes_per_tick_ = std::max(1, p_count);
    emit_changed();
}

void StreamingChannelSchema::set_priority(int p_priority) {
    priority_ = std::max(0, p_priority);
    emit_changed();
}

void StreamingChannelSchema::set_persistent_dirty(bool p_enabled) {
    persistent_dirty_ = p_enabled;
    emit_changed();
}

void StreamingChannelSchema::set_allow_proxy(bool p_enabled) {
    allow_proxy_ = p_enabled;
    emit_changed();
}

void StreamingChannelSchema::set_editor_mirror(bool p_enabled) {
    editor_mirror_ = p_enabled;
    emit_changed();
}

void StreamingChannelSchema::set_critical_no_evict(bool p_enabled) {
    critical_no_evict_ = p_enabled;
    emit_changed();
}

void StreamingChannelSchema::set_pager_backend_mode(int p_mode) {
    pager_backend_mode_ = std::clamp(p_mode, static_cast<int>(PAGER_NONE), static_cast<int>(PAGER_MEMORY_CACHE));
    emit_changed();
}

void StreamingChannelSchema::set_disk_cache_path(const godot::String &p_path) {
    disk_cache_path_ = p_path;
    emit_changed();
}

void StreamingChannelSchema::set_procedural_seed(int64_t p_seed) {
    procedural_seed_ = p_seed;
    emit_changed();
}

uint32_t StreamingChannelSchema::resolve_channel_type_hash() const {
    switch (channel_type_) {
        case CHANNEL_INSTANCING: return core::STREAMING_CHANNEL_TYPE_INSTANCING;
        case CHANNEL_PARTICLES:  return core::STREAMING_CHANNEL_TYPE_PARTICLES;
        case CHANNEL_AGENTS:     return core::STREAMING_CHANNEL_TYPE_AGENTS;
        case CHANNEL_CUSTOM:
        default: {
            if (!custom_type_name_.is_empty()) {
                const godot::CharString utf8 = custom_type_name_.utf8();
                return core::streaming_fnv1a32(utf8.get_data());
            }
            return core::STREAMING_CHANNEL_TYPE_CUSTOM;
        }
    }
}

core::StreamingChannelDescPOD StreamingChannelSchema::to_channel_desc_pod(uint32_t p_channel_id) const {
    core::StreamingChannelDescPOD desc{};
    desc.channel_id = p_channel_id;
    desc.channel_type_hash = resolve_channel_type_hash();

    uint32_t flags = core::STREAMING_CHANNEL_FLAG_NONE;
    if (persistent_dirty_) flags |= core::STREAMING_CHANNEL_FLAG_PERSISTENT_DIRTY;
    if (allow_proxy_) flags |= core::STREAMING_CHANNEL_FLAG_ALLOW_PROXY;
    if (pager_backend_mode_ != PAGER_NONE) flags |= core::STREAMING_CHANNEL_FLAG_ASYNC_PAGER;
    if (editor_mirror_) flags |= core::STREAMING_CHANNEL_FLAG_EDITOR_MIRROR;
    if (critical_no_evict_) flags |= core::STREAMING_CHANNEL_FLAG_CRITICAL_NO_EVICT;
    desc.flags = flags;

    desc.max_cells_resident = static_cast<uint32_t>(std::max(1, max_cells_resident_));
    desc.elements_per_cell  = static_cast<uint32_t>(std::max(1, elements_per_cell_));
    desc.element_stride     = static_cast<uint32_t>(std::max(1, element_stride_));
    desc.page_size_bytes    = static_cast<uint32_t>(std::max(4096, page_size_bytes_));
    desc.layout_type        = static_cast<uint16_t>(buffer_layout_);
    desc.tier_count         = static_cast<uint16_t>(std::clamp<int64_t>(tier_enter_scores_.size(), 1, core::STREAMING_MAX_TIERS));
    desc.max_loads_per_tick = static_cast<uint16_t>(std::max(1, max_loads_per_tick_));
    desc.max_unloads_per_tick = static_cast<uint16_t>(std::max(1, max_unloads_per_tick_));
    desc.max_tier_changes_per_tick = static_cast<uint16_t>(std::max(1, max_tier_changes_per_tick_));
    desc.priority = static_cast<uint16_t>(std::clamp(priority_, 0, 65535));
    desc.unload_hysteresis = unload_hysteresis_;
    return desc;
}

std::vector<core::StreamingTierBandPOD> StreamingChannelSchema::to_tier_band_pods() const {
    const int64_t count = std::min<int64_t>(tier_enter_scores_.size(), core::STREAMING_MAX_TIERS);
    std::vector<core::StreamingTierBandPOD> bands;
    bands.reserve(static_cast<size_t>(std::max<int64_t>(1, count)));

    if (count <= 0) {
        core::StreamingTierBandPOD b{};
        b.enter_score = 128.0f;
        b.exit_score  = 128.0f * (1.0f + unload_hysteresis_);
        b.tier_index  = 0u;
        bands.push_back(b);
        return bands;
    }

    for (int64_t i = 0; i < count; ++i) {
        const float enter_v = tier_enter_scores_[i];
        const float exit_v = (i < tier_exit_scores_.size())
            ? std::max(enter_v, tier_exit_scores_[i])
            : enter_v * (1.0f + unload_hysteresis_);
        core::StreamingTierBandPOD b{};
        b.enter_score = enter_v;
        b.exit_score  = exit_v;
        b.tier_index  = static_cast<uint16_t>(i);
        bands.push_back(b);
    }
    return bands;
}

} // namespace ideam::godot_ext

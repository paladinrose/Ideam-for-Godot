#pragma once

/**
 * @file streaming_channel_schema.h
 * @brief Designer-facing Godot `Resource` declaring a streaming payload channel's layout,
 *        budgets, hysteresis tiers, and virtual pager backend (`ideam_worldgen`).
 */

#include "export.h"
#include "core/memory/memory_buffer_pod.h"
#include "core/streaming/streaming_contract_types.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Designer-editable schema describing a single streaming channel (`PAGED`, `TILED_SOA`, etc.).
 */
class IDEAM_WORLDGEN_API StreamingChannelSchema : public godot::Resource {
    GDCLASS(StreamingChannelSchema, godot::Resource)

public:
    enum ChannelType {
        CHANNEL_INSTANCING = 0,
        CHANNEL_PARTICLES  = 1,
        CHANNEL_AGENTS     = 2,
        CHANNEL_CUSTOM     = 3
    };

    enum PagerBackendMode {
        PAGER_NONE         = 0,
        PAGER_DISK         = 1,
        PAGER_PROCEDURAL   = 2,
        PAGER_MEMORY_CACHE = 3
    };

private:
    godot::String channel_name_ = "default";
    int channel_type_           = CHANNEL_CUSTOM;
    godot::String custom_type_name_ = "custom";
    int buffer_layout_          = static_cast<int>(core::BufferLayoutType::TILED_SOA);
    int elements_per_cell_      = 64;
    int element_stride_         = 64;
    int page_size_bytes_        = 65536;
    int max_cells_resident_     = 256;

    godot::PackedFloat32Array tier_enter_scores_;
    godot::PackedFloat32Array tier_exit_scores_;

    float unload_hysteresis_    = 0.10f;
    int max_loads_per_tick_     = 4;
    int max_unloads_per_tick_   = 4;
    int max_tier_changes_per_tick_ = 8;
    int priority_               = 100;

    bool persistent_dirty_      = false;
    bool allow_proxy_           = false;
    bool editor_mirror_         = true;
    bool critical_no_evict_     = false;

    int pager_backend_mode_     = PAGER_NONE;
    godot::String disk_cache_path_;
    int64_t procedural_seed_    = 1337;

protected:
    static void _bind_methods();

public:
    StreamingChannelSchema();
    ~StreamingChannelSchema() override = default;

    void set_channel_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_channel_name() const { return channel_name_; }

    void set_channel_type(int p_type);
    [[nodiscard]] int get_channel_type() const noexcept { return channel_type_; }

    void set_custom_type_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_custom_type_name() const { return custom_type_name_; }

    void set_buffer_layout(int p_layout);
    [[nodiscard]] int get_buffer_layout() const noexcept { return buffer_layout_; }

    void set_elements_per_cell(int p_count);
    [[nodiscard]] int get_elements_per_cell() const noexcept { return elements_per_cell_; }

    void set_element_stride(int p_stride);
    [[nodiscard]] int get_element_stride() const noexcept { return element_stride_; }

    void set_page_size_bytes(int p_bytes);
    [[nodiscard]] int get_page_size_bytes() const noexcept { return page_size_bytes_; }

    void set_max_cells_resident(int p_count);
    [[nodiscard]] int get_max_cells_resident() const noexcept { return max_cells_resident_; }

    void set_tier_enter_scores(const godot::PackedFloat32Array &p_scores);
    [[nodiscard]] godot::PackedFloat32Array get_tier_enter_scores() const { return tier_enter_scores_; }

    void set_tier_exit_scores(const godot::PackedFloat32Array &p_scores);
    [[nodiscard]] godot::PackedFloat32Array get_tier_exit_scores() const { return tier_exit_scores_; }

    void set_unload_hysteresis(float p_hysteresis);
    [[nodiscard]] float get_unload_hysteresis() const noexcept { return unload_hysteresis_; }

    void set_max_loads_per_tick(int p_count);
    [[nodiscard]] int get_max_loads_per_tick() const noexcept { return max_loads_per_tick_; }

    void set_max_unloads_per_tick(int p_count);
    [[nodiscard]] int get_max_unloads_per_tick() const noexcept { return max_unloads_per_tick_; }

    void set_max_tier_changes_per_tick(int p_count);
    [[nodiscard]] int get_max_tier_changes_per_tick() const noexcept { return max_tier_changes_per_tick_; }

    void set_priority(int p_priority);
    [[nodiscard]] int get_priority() const noexcept { return priority_; }

    void set_persistent_dirty(bool p_enabled);
    [[nodiscard]] bool get_persistent_dirty() const noexcept { return persistent_dirty_; }

    void set_allow_proxy(bool p_enabled);
    [[nodiscard]] bool get_allow_proxy() const noexcept { return allow_proxy_; }

    void set_editor_mirror(bool p_enabled);
    [[nodiscard]] bool get_editor_mirror() const noexcept { return editor_mirror_; }

    void set_critical_no_evict(bool p_enabled);
    [[nodiscard]] bool get_critical_no_evict() const noexcept { return critical_no_evict_; }

    void set_pager_backend_mode(int p_mode);
    [[nodiscard]] int get_pager_backend_mode() const noexcept { return pager_backend_mode_; }

    void set_disk_cache_path(const godot::String &p_path);
    [[nodiscard]] godot::String get_disk_cache_path() const { return disk_cache_path_; }

    void set_procedural_seed(int64_t p_seed);
    [[nodiscard]] int64_t get_procedural_seed() const noexcept { return procedural_seed_; }

    /** @brief Resolves the FNV-1a channel type hash from `channel_type` / `custom_type_name`. */
    [[nodiscard]] uint32_t resolve_channel_type_hash() const;

    /** @brief Converts this schema into a pure-C++26 `StreamingChannelDescPOD`. */
    [[nodiscard]] core::StreamingChannelDescPOD to_channel_desc_pod(uint32_t p_channel_id) const;

    /** @brief Converts `tier_enter_scores` / `tier_exit_scores` into `StreamingTierBandPOD` entries. */
    [[nodiscard]] std::vector<core::StreamingTierBandPOD> to_tier_band_pods() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::StreamingChannelSchema::ChannelType);
VARIANT_ENUM_CAST(ideam::godot_ext::StreamingChannelSchema::PagerBackendMode);

#pragma once

/**
 * @file world_streaming_settings_resource.h
 * @brief Global kernel configuration and channel list `Resource` for `IdeamWorldStreaming` (`ideam_worldgen`).
 */

#include "export.h"
#include "core/world_streaming/world_streaming_dod_common.h"
#include "godot/world_streaming/streaming_channel_schema.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable streaming kernel profile holding key-space settings, budgets, capacities, and channels.
 */
class IDEAM_WORLDGEN_API WorldStreamingSettingsResource : public godot::Resource {
    GDCLASS(WorldStreamingSettingsResource, godot::Resource)

public:
    enum KeySpaceMode {
        KEY_SPACE_SPATIAL_2D = 0,
        KEY_SPACE_SPATIAL_3D = 1,
        KEY_SPACE_GRAPH      = 2,
        KEY_SPACE_SCALAR_1D  = 3,
        KEY_SPACE_CUSTOM     = 4
    };

private:
    int key_space_mode_            = KEY_SPACE_SPATIAL_3D;
    godot::Vector3 cell_size_      = godot::Vector3(64.0f, 64.0f, 64.0f);
    godot::Vector3 world_origin_   = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Vector3i grid_radius_   = godot::Vector3i(4, 0, 4);
    float prefetch_seconds_        = 0.5f;
    float default_unload_hysteresis_ = 0.10f;

    int max_total_loads_per_tick_        = 8;
    int max_total_unloads_per_tick_      = 8;
    int max_total_tier_changes_per_tick_ = 16;

    int max_cells_        = 4096;
    int max_targets_      = 16;
    int max_channels_     = 16;
    int max_graph_edges_  = 16384;
    int max_ring_entries_ = 512;

    godot::TypedArray<StreamingChannelSchema> channels_;

protected:
    static void _bind_methods();

public:
    WorldStreamingSettingsResource() = default;
    ~WorldStreamingSettingsResource() override = default;

    void set_key_space_mode(int p_mode);
    [[nodiscard]] int get_key_space_mode() const noexcept { return key_space_mode_; }

    void set_cell_size(const godot::Vector3 &p_size);
    [[nodiscard]] godot::Vector3 get_cell_size() const noexcept { return cell_size_; }

    void set_world_origin(const godot::Vector3 &p_origin);
    [[nodiscard]] godot::Vector3 get_world_origin() const noexcept { return world_origin_; }

    void set_grid_radius(const godot::Vector3i &p_radius);
    [[nodiscard]] godot::Vector3i get_grid_radius() const noexcept { return grid_radius_; }

    void set_prefetch_seconds(float p_seconds);
    [[nodiscard]] float get_prefetch_seconds() const noexcept { return prefetch_seconds_; }

    void set_default_unload_hysteresis(float p_hysteresis);
    [[nodiscard]] float get_default_unload_hysteresis() const noexcept { return default_unload_hysteresis_; }

    void set_max_total_loads_per_tick(int p_count);
    [[nodiscard]] int get_max_total_loads_per_tick() const noexcept { return max_total_loads_per_tick_; }

    void set_max_total_unloads_per_tick(int p_count);
    [[nodiscard]] int get_max_total_unloads_per_tick() const noexcept { return max_total_unloads_per_tick_; }

    void set_max_total_tier_changes_per_tick(int p_count);
    [[nodiscard]] int get_max_total_tier_changes_per_tick() const noexcept { return max_total_tier_changes_per_tick_; }

    void set_max_cells(int p_count);
    [[nodiscard]] int get_max_cells() const noexcept { return max_cells_; }

    void set_max_targets(int p_count);
    [[nodiscard]] int get_max_targets() const noexcept { return max_targets_; }

    void set_max_channels(int p_count);
    [[nodiscard]] int get_max_channels() const noexcept { return max_channels_; }

    void set_max_graph_edges(int p_count);
    [[nodiscard]] int get_max_graph_edges() const noexcept { return max_graph_edges_; }

    void set_max_ring_entries(int p_count);
    [[nodiscard]] int get_max_ring_entries() const noexcept { return max_ring_entries_; }

    void set_channels(const godot::TypedArray<StreamingChannelSchema> &p_channels);
    [[nodiscard]] godot::TypedArray<StreamingChannelSchema> get_channels() const { return channels_; }

    /** @brief Converts kernel settings into `WorldStreamingKernelConfigPOD`. */
    [[nodiscard]] core::WorldStreamingKernelConfigPOD to_kernel_config_pod() const noexcept;

    /** @brief Converts arena capacities into `WorldStreamingBufferCapacities`. */
    [[nodiscard]] core::WorldStreamingBufferCapacities to_buffer_capacities() const noexcept;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::WorldStreamingSettingsResource::KeySpaceMode);

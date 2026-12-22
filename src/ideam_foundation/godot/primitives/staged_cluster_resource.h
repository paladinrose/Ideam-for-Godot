#pragma once

/**
 * @file staged_cluster_resource.h
 * @brief Tier 0 Godot `Resource` defining ordered causal/temporal phases (e.g.,
 *        `Setup -> Trigger -> Aftermath`) bound to socket names, cycle-safe
 *        `IdeamResourceLink` payloads, an optional `SpatialZone`, and an optional `ElasticCycleResource`.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate on the Godot main thread.
 */

#include "export.h"
#include "godot/primitives/elastic_cycle_resource.h"
#include "godot/primitives/spatial_zone.h"
#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Ordered causal/temporal staging definition consumed by `StagedClusterNode3D` and narrative workflows.
 */
class IDEAM_FOUNDATION_API StagedClusterResource : public godot::Resource {
    GDCLASS(StagedClusterResource, godot::Resource)

private:
    godot::String cluster_name_ = "Default Staged Cluster";
    godot::Array phases_;
    godot::Ref<SpatialZone> spatial_zone_;
    godot::Ref<ElasticCycleResource> elastic_cycle_;

protected:
    static void _bind_methods();

public:
    StagedClusterResource() = default;
    ~StagedClusterResource() override = default;

    void set_cluster_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_cluster_name() const { return cluster_name_; }

    void set_phases(const godot::Array &p_phases);
    [[nodiscard]] godot::Array get_phases() const { return phases_; }

    void set_spatial_zone(const godot::Ref<SpatialZone> &p_zone);
    [[nodiscard]] godot::Ref<SpatialZone> get_spatial_zone() const { return spatial_zone_; }

    void set_elastic_cycle(const godot::Ref<ElasticCycleResource> &p_cycle);
    [[nodiscard]] godot::Ref<ElasticCycleResource> get_elastic_cycle() const { return elastic_cycle_; }

    /** @brief Adds or updates an ordered causal phase entry. */
    void add_phase(
            const godot::StringName &p_name,
            const godot::StringName &p_socket_name = godot::StringName(),
            const godot::Ref<IdeamResourceLink> &p_payload_link = godot::Ref<IdeamResourceLink>(),
            bool p_hide_previous = true,
            float p_min_duration = 0.0f,
            const godot::PackedStringArray &p_tags = godot::PackedStringArray());

    bool remove_phase(const godot::StringName &p_name);
    void clear_phases();
    [[nodiscard]] int get_phase_count() const;
    [[nodiscard]] godot::PackedStringArray get_phase_names() const;
    [[nodiscard]] int get_phase_index(const godot::StringName &p_name) const;
    [[nodiscard]] godot::Dictionary get_phase_data(int p_index) const;

    /** @brief Creates a starter `Setup -> Trigger -> Aftermath` 3-beat preset. */
    static godot::Ref<StagedClusterResource> create_causal_three_beat_preset();
};

} // namespace ideam::godot_ext

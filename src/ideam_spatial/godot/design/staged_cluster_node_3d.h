#pragma once

/**
 * @file staged_cluster_node_3d.h
 * @brief Tier 1 spatial staging node binding a `StagedClusterResource` to child `Socket3D`
 *        anchors, cycle-safe `IdeamResourceLink` payloads, and a world-translated `SpatialZone`.
 *
 * @note Layer: `ideam_spatial/godot/design/`.
 * @note Thread-safety: SceneTree node; invoke methods on the Godot main thread.
 */

#include "export.h"
#include "godot/design/socket_3d.h"
#include "godot/primitives/spatial_zone.h"
#include "godot/primitives/staged_cluster_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Spatial container managing ordered causal/temporal phases bound to `Socket3D` anchors.
 */
class IDEAM_SPATIAL_API StagedClusterNode3D : public godot::Node3D {
    GDCLASS(StagedClusterNode3D, godot::Node3D)

private:
    godot::Ref<StagedClusterResource> cluster_resource_;
    int active_phase_index_ = 0;
    bool auto_sync_sockets_ = true;

protected:
    static void _bind_methods();

public:
    StagedClusterNode3D() = default;
    ~StagedClusterNode3D() override = default;

    /** @brief Assigns the backing `StagedClusterResource`. */
    void set_cluster_resource(const godot::Ref<StagedClusterResource> &p_resource);
    /** @brief Returns the backing `StagedClusterResource`. */
    [[nodiscard]] godot::Ref<StagedClusterResource> get_cluster_resource() const { return cluster_resource_; }

    /** @brief Sets the active phase index, emits `phase_changed`, and optionally syncs socket visibility. */
    void set_active_phase_index(int p_index);
    /** @brief Returns the active phase index. */
    [[nodiscard]] int get_active_phase_index() const { return active_phase_index_; }

    /** @brief Enables automatic toggling of child `Socket3D` visibility on phase transitions. */
    void set_auto_sync_sockets(bool p_sync) { auto_sync_sockets_ = p_sync; }
    /** @brief Returns whether automatic socket visibility sync is enabled. */
    [[nodiscard]] bool is_auto_sync_sockets() const { return auto_sync_sockets_; }

    /** @brief Returns the number of phases in `cluster_resource`. */
    [[nodiscard]] int get_phase_count() const;
    /** @brief Returns the active phase name (or empty `StringName` if invalid). */
    [[nodiscard]] godot::StringName get_active_phase_name() const;

    /** @brief Activates the named phase; returns `true` if found. */
    bool set_active_phase_by_name(const godot::StringName &p_phase_name);
    /** @brief Advances to the next phase (wrapping if `p_wrap` is `true`, otherwise emitting `cluster_completed`). */
    bool advance_phase(bool p_wrap = false);
    /** @brief Resets `active_phase_index` back to `0`. */
    void reset_cluster();

    /** @brief Finds the child `Socket3D` bound to `p_phase_index` (name match or positional fallback). */
    [[nodiscard]] Socket3D *find_phase_socket(int p_phase_index) const;
    /** @brief Resolves the `IdeamResourceLink` payload attached to `p_phase_index`. */
    [[nodiscard]] godot::Ref<godot::Resource> get_phase_payload(int p_phase_index) const;
    /** @brief Returns a copy of `cluster_resource->spatial_zone` offset into world space. */
    [[nodiscard]] godot::Ref<SpatialZone> get_world_spatial_zone() const;
    /** @brief Applies active-phase visibility rules across all matching child `Socket3D` anchors. */
    void apply_phase_visibility();
};

} // namespace ideam::godot_ext

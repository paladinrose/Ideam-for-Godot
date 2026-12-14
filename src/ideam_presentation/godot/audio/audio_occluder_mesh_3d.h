#pragma once

/**
 * @file audio_occluder_mesh_3d.h
 * @brief Acoustic ray-cast mesh occluder (`AudioOccluderMesh3D`) feeding world-space
 *        triangle soup from Godot `Mesh` / `MeshInstance3D` or Tier 1 `ideam_spatial`
 *        `ISurfaceQuadMeshProvider` resources into `DataOrientedAudio`.
 *
 * @note Thread-safety: Geometry extraction and coordinator registration must run on
 *       the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief 3D acoustic mesh occluder supplying world-space triangles to `DataOrientedAudio`.
 */
class IDEAM_PRESENTATION_API AudioOccluderMesh3D : public godot::Node3D {
    GDCLASS(AudioOccluderMesh3D, godot::Node3D)

private:
    bool enabled_                 = true;
    godot::Ref<godot::Mesh> mesh_;
    godot::Ref<godot::Resource> surface_provider_;
    godot::NodePath mesh_instance_path_;
    float transmission_per_hit_   = 0.45f;
    int32_t surface_lod_          = 1;

    std::vector<float> cached_world_verts_xyz3_;
    std::vector<uint32_t> cached_indices_u32_;

    void _sync_to_coordinator();

protected:
    static void _bind_methods();

public:
    AudioOccluderMesh3D() = default;
    ~AudioOccluderMesh3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_mesh(const godot::Ref<godot::Mesh> &p_mesh);
    [[nodiscard]] godot::Ref<godot::Mesh> get_mesh() const { return mesh_; }

    void set_surface_provider(const godot::Ref<godot::Resource> &p_provider);
    [[nodiscard]] godot::Ref<godot::Resource> get_surface_provider() const { return surface_provider_; }

    void set_mesh_instance_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_mesh_instance_path() const { return mesh_instance_path_; }

    void set_transmission_per_hit(float p_tx);
    [[nodiscard]] float get_transmission_per_hit() const noexcept { return transmission_per_hit_; }

    void set_surface_lod(int32_t p_lod);
    [[nodiscard]] int32_t get_surface_lod() const noexcept { return surface_lod_; }

    /** @brief Re-extracts world-space triangles from `mesh`, `mesh_instance_path`, or `surface_provider` and uploads to `DataOrientedAudio`. */
    int32_t rebuild_occluder_geometry();

    /** @brief Returns cached world-space triangle count. */
    [[nodiscard]] int32_t get_triangle_count() const noexcept;
};

} // namespace ideam::godot_ext

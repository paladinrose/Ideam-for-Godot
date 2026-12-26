#pragma once

/**
 * @file sdf_volume_node_3d.h
 * @brief Representation-tier-aware `Node3D` hosting an `SDFFieldResource` with seamless
 *        `Impostor ↔ BakedMesh ↔ BakedMesh+VectorTile ↔ LiveSDF` transitions, Marching
 *        Tetrahedra `ArrayMesh`/collider baking, and append-only live CSG carving.
 *
 * @note Layer isolation: Tier 1 `ideam_spatial` depending strictly on Tier 0 `ideam_foundation`.
 * @note Thread-safety: SceneTree mutations, mesh swaps, and GPU bridge uploads run on the main thread.
 */

#include "export.h"
#include "core/primitives/render_tier_contract.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/geometry/paged_vector_tile_cache_bridge.h"
#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/geometry/sdf_gpu_bridge.h"
#include "godot/mesh/octahedral_impostor_atlas.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/primitives/surface_accumulation_profile.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/shape3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Multi-representation 3D SDF volume node seamlessly switching between
 *        octahedral impostor, baked polygon mesh, vector-textured mesh, and live raymarch.
 */
class IDEAM_SPATIAL_API SDFVolumeNode3D : public godot::Node3D {
    GDCLASS(SDFVolumeNode3D, godot::Node3D)

public:
    enum RenderMode : int32_t {
        MODE_AUTO_TIER  = 0,
        MODE_BAKED_MESH = 1,
        MODE_LIVE_SDF   = 2,
        MODE_IMPOSTOR   = 3
    };

    enum SliceAxis : int32_t {
        SLICE_AXIS_Y = 0,
        SLICE_AXIS_X = 1,
        SLICE_AXIS_Z = 2
    };

private:
    godot::Ref<SDFFieldResource> sdf_field_;
    godot::Ref<OctahedralImpostorAtlas> impostor_atlas_;
    godot::Ref<PagedVectorTileCache> vector_tile_cache_;
    godot::Ref<Theme3DResource> theme_3d_;
    godot::Ref<PaletteBudgetResource> palette_budget_;
    godot::Ref<SurfaceAccumulationProfile> weathering_profile_;

    int render_mode_           = MODE_AUTO_TIER;
    int active_render_tier_    = static_cast<int>(core::RenderTier::TIER_1_LOW_POLY);
    int bake_resolution_       = 24;
    int focus_tier_            = 0;
    int active_vector_tile_    = -1;
    bool auto_sync_collider_   = false;
    bool slice_preview_enabled_ = false;
    int slice_axis_            = SLICE_AXIS_Y;
    float slice_offset_        = 0.0f;
    int selected_layer_index_  = -1;
    uint32_t entity_flags_     = core::render_tier_flags::NONE;

    godot::MeshInstance3D *display_mesh_instance_       = nullptr;
    godot::MeshInstance3D *slice_preview_mesh_instance_ = nullptr;
    godot::StaticBody3D *collider_body_                 = nullptr;
    godot::CollisionShape3D *collider_shape_node_       = nullptr;

    godot::Ref<godot::ArrayMesh> cached_baked_mesh_;
    int64_t cached_baked_revision_ = -1;

    godot::Ref<godot::ShaderMaterial> raymarch_material_;
    godot::Ref<godot::ShaderMaterial> impostor_material_;
    godot::Ref<godot::ShaderMaterial> slice_preview_material_;
    godot::Ref<godot::StandardMaterial3D> baked_mesh_material_;
    godot::Ref<SDFGpuBridge> gpu_bridge_;

    void _ensure_child_nodes();
    void _ensure_materials();
    void _sync_baked_material_tint();
    void _sync_raymarch_material();
    void _sync_impostor_material();
    void _sync_slice_preview();
    void _connect_field_signals(const godot::Ref<SDFFieldResource> &p_field);
    void _disconnect_field_signals(const godot::Ref<SDFFieldResource> &p_field);
    void _on_sdf_field_changed();
    void _apply_collider_shape(const godot::Ref<godot::Shape3D> &p_shape);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SDFVolumeNode3D();
    ~SDFVolumeNode3D() override;

    // --- Properties ---
    void set_sdf_field(const godot::Ref<SDFFieldResource> &p_field);
    [[nodiscard]] godot::Ref<SDFFieldResource> get_sdf_field() const { return sdf_field_; }

    void set_impostor_atlas(const godot::Ref<OctahedralImpostorAtlas> &p_atlas);
    [[nodiscard]] godot::Ref<OctahedralImpostorAtlas> get_impostor_atlas() const { return impostor_atlas_; }

    void set_vector_tile_cache(const godot::Ref<PagedVectorTileCache> &p_cache);
    [[nodiscard]] godot::Ref<PagedVectorTileCache> get_vector_tile_cache() const { return vector_tile_cache_; }

    void set_theme_3d(const godot::Ref<Theme3DResource> &p_theme);
    [[nodiscard]] godot::Ref<Theme3DResource> get_theme_3d() const { return theme_3d_; }

    void set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette_budget() const { return palette_budget_; }

    void set_weathering_profile(const godot::Ref<SurfaceAccumulationProfile> &p_profile);
    [[nodiscard]] godot::Ref<SurfaceAccumulationProfile> get_weathering_profile() const { return weathering_profile_; }

    void set_render_mode(int p_mode);
    [[nodiscard]] int get_render_mode() const noexcept { return render_mode_; }

    void set_active_render_tier(int p_tier);
    [[nodiscard]] int get_active_render_tier() const noexcept { return active_render_tier_; }

    void set_bake_resolution(int p_resolution);
    [[nodiscard]] int get_bake_resolution() const noexcept { return bake_resolution_; }

    void set_focus_tier(int p_focus_tier);
    [[nodiscard]] int get_focus_tier() const noexcept { return focus_tier_; }

    void set_auto_sync_collider(bool p_enable);
    [[nodiscard]] bool get_auto_sync_collider() const noexcept { return auto_sync_collider_; }

    void set_slice_preview_enabled(bool p_enabled);
    [[nodiscard]] bool is_slice_preview_enabled() const noexcept { return slice_preview_enabled_; }

    void set_slice_axis(int p_axis);
    [[nodiscard]] int get_slice_axis() const noexcept { return slice_axis_; }

    void set_slice_offset(float p_offset);
    [[nodiscard]] float get_slice_offset() const noexcept { return slice_offset_; }

    void set_selected_layer_index(int p_index);
    [[nodiscard]] int get_selected_layer_index() const noexcept { return selected_layer_index_; }

    // --- Representation Transitions & Baking ---
    /** @brief Synchronizes child mesh/material to match the active representation tier and mode. */
    void refresh_representation();
    /** @brief Transitions immediately to live Forward+ SDF raymarch preview (Tier 3). */
    void transition_to_live_sdf();
    /** @brief Transitions immediately to baked `ArrayMesh` representation (Tier 1 or 2). */
    void transition_to_baked_mesh();
    /** @brief Extracts a Marching Tetrahedra `ArrayMesh` from `sdf_field`. */
    [[nodiscard]] godot::Ref<godot::ArrayMesh> bake_array_mesh(int p_resolution = 24);
    /** @brief Extracts a `ConcavePolygonShape3D` or `ConvexPolygonShape3D` collider from `sdf_field`. */
    [[nodiscard]] godot::Ref<godot::Shape3D> bake_collision_shape(bool p_convex = false, int p_resolution = 16);
    /** @brief Bakes an `OctahedralImpostorAtlas` from `sdf_field`, assigns it, and returns it. */
    [[nodiscard]] godot::Ref<OctahedralImpostorAtlas> bake_impostor_atlas(
        int p_grid_dim = 8,
        int p_tile_size_px = 32,
        bool p_hemisphere_only = true
    );

    // --- Live Authoring & Paged Vector Surface Sync ---
    /** @brief Appends a live spherical CSG carve delta, flags dirty/rebake, and auto-promotes to LiveSDF. */
    void carve_sphere(
        const godot::Vector3 &p_local_pos,
        float p_radius = 0.25f,
        float p_smooth_k = 0.04f,
        int p_style_slot = 0
    );
    /** @brief Appends a live spherical CSG union delta, flags dirty/rebake, and auto-promotes to LiveSDF. */
    void add_delta_sphere(
        const godot::Vector3 &p_local_pos,
        float p_radius = 0.25f,
        float p_smooth_k = 0.04f,
        int p_style_slot = 0
    );
    /** @brief Binds a paged vector tile's albedo + normal atlas textures onto the baked mesh material. */
    bool apply_paged_vector_tile(int p_tile_id);

    // --- Introspection & Telemetry ---
    [[nodiscard]] int get_entity_flags() const noexcept { return static_cast<int>(entity_flags_); }
    void clear_entity_flags(int p_mask);
    [[nodiscard]] godot::Ref<SDFGpuBridge> get_gpu_bridge() const { return gpu_bridge_; }
    [[nodiscard]] godot::String get_active_representation_name() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SDFVolumeNode3D::RenderMode);
VARIANT_ENUM_CAST(ideam::godot_ext::SDFVolumeNode3D::SliceAxis);

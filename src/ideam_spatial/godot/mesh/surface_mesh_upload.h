#pragma once

/**
 * @file surface_mesh_upload.h
 * @brief Shared Godot `ArrayMesh` / `Transform3D` / `Dictionary` upload bridge for
 *        `core::SurfaceQuadMesh3D<T>`, `core::SurfaceFrame3DPOD<T>`, and
 *        `core::SurfaceMeshBoundsPOD<T>` in `ideam_spatial/godot/mesh/`.
 *
 * Consolidates the surface upload loops previously duplicated across `SurfacePatchResource`,
 * `SurfaceNetworkResource`, `SurfaceMeshNode3D`, `FormScaffoldResource`, and
 * `SplineCageVolumeResource` into one canonical `IDEAM_SPATIAL_API` utility class.
 *
 * @note Thread-safety: C++ `build_surface_arrays` / `export_quad_mesh_dictionary` /
 *       `frame_to_transform` are safe on worker threads as long as the input mesh is
 *       immutable; `upload_to_array_mesh` / `build_array_mesh` mutate Godot `ArrayMesh`
 *       resources and should run on the main thread (or on unshared local `Ref<ArrayMesh>`
 *       instances before scene attachment).
 */

#include "export.h"
#include "core/mesh/surface_common.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Configuration flags and visual defaults for uploading a `SurfaceQuadMesh3D`
 *        into Godot `ArrayMesh` surface arrays.
 */
struct SurfaceMeshUploadConfig {
    godot::Vector2 uv_scale        = godot::Vector2(1.0f, 1.0f);
    godot::Color base_color        = godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
    bool include_normals           = true;
    bool include_tangents          = true;
    bool include_uvs               = true;
    bool include_colors            = true;
    bool use_vertex_colors         = true;
    bool clear_existing_surfaces   = true;
};

/**
 * @brief Shared Godot upload and diagnostic bridge for `core::SurfaceQuadMesh3D` buffers.
 *
 * Provides coarse C++ batch entry points (`IDEAM_SPATIAL_API`) for downstream modules
 * (`splines`, `surfaces`, `design`, `characters`, and Tier 2 packs) as well as static
 * GDScript helpers for quad-mesh dictionary upload, triangulation, and manifold checks.
 */
class IDEAM_SPATIAL_API SurfaceMeshUpload : public godot::RefCounted {
    GDCLASS(SurfaceMeshUpload, godot::RefCounted)

protected:
    static void _bind_methods();

public:
    SurfaceMeshUpload() = default;
    ~SurfaceMeshUpload() override = default;

    // ========================================================================
    // Header-Only Inline GLM <-> Godot Conversion Helpers
    // ========================================================================

    /**
     * @brief Converts a `godot::Vector3` to `glm::vec<3, T>`.
     */
    template <core::FloatingPointScalar T = real_t>
    [[nodiscard]] static inline glm::vec<3, T> to_glm(const godot::Vector3 &p_v) noexcept {
        return glm::vec<3, T>(
            static_cast<T>(p_v.x),
            static_cast<T>(p_v.y),
            static_cast<T>(p_v.z)
        );
    }

    /**
     * @brief Converts a `glm::vec<3, T>` to `godot::Vector3`.
     */
    template <core::FloatingPointScalar T = real_t>
    [[nodiscard]] static inline godot::Vector3 to_godot(const glm::vec<3, T> &p_v) noexcept {
        return godot::Vector3(
            static_cast<real_t>(p_v.x),
            static_cast<real_t>(p_v.y),
            static_cast<real_t>(p_v.z)
        );
    }

    /**
     * @brief Converts a `glm::vec<2, T>` to `godot::Vector2`.
     */
    template <core::FloatingPointScalar T = real_t>
    [[nodiscard]] static inline godot::Vector2 to_godot_vec2(const glm::vec<2, T> &p_v) noexcept {
        return godot::Vector2(
            static_cast<real_t>(p_v.x),
            static_cast<real_t>(p_v.y)
        );
    }

    /**
     * @brief Converts a `glm::vec<4, T>` RGBA vector to `godot::Color`.
     */
    template <core::FloatingPointScalar T = real_t>
    [[nodiscard]] static inline godot::Color to_godot_color(const glm::vec<4, T> &p_v) noexcept {
        return godot::Color(
            static_cast<float>(p_v.x),
            static_cast<float>(p_v.y),
            static_cast<float>(p_v.z),
            static_cast<float>(p_v.w)
        );
    }

    // ========================================================================
    // Coarse C++ Batch Entry Points (`float` & `double` Overloads)
    // ========================================================================

    /**
     * @brief Converts an orthonormal `SurfaceFrame3DPOD` (`X = tangent_u`, `Y = normal`,
     *        `Z = tangent_v`, `origin = position`) to a Godot `Transform3D`.
     */
    [[nodiscard]] static godot::Transform3D frame_to_transform(const core::SurfaceFrame3DPOD<float> &p_frame) noexcept;
    [[nodiscard]] static godot::Transform3D frame_to_transform(const core::SurfaceFrame3DPOD<double> &p_frame) noexcept;

    /**
     * @brief Converts `SurfaceMeshBoundsPOD` to a Godot `AABB` (empty `AABB` if invalid).
     */
    [[nodiscard]] static godot::AABB bounds_to_aabb(const core::SurfaceMeshBoundsPOD<float> &p_bounds) noexcept;
    [[nodiscard]] static godot::AABB bounds_to_aabb(const core::SurfaceMeshBoundsPOD<double> &p_bounds) noexcept;

    /**
     * @brief Serializes `SurfaceManifoldStats` into a Godot `Dictionary`.
     */
    [[nodiscard]] static godot::Dictionary manifold_stats_to_dictionary(const core::SurfaceManifoldStats &p_stats);

    /**
     * @brief Packs a `SurfaceQuadMesh3D` into a Godot `Mesh::ARRAY_MAX`-sized `Array`
     *        ready for `ArrayMesh::add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, ...)`.
     */
    [[nodiscard]] static godot::Array build_surface_arrays(
        const core::SurfaceQuadMesh3D<float> &p_mesh,
        const SurfaceMeshUploadConfig &p_config = SurfaceMeshUploadConfig{}
    );
    [[nodiscard]] static godot::Array build_surface_arrays(
        const core::SurfaceQuadMesh3D<double> &p_mesh,
        const SurfaceMeshUploadConfig &p_config = SurfaceMeshUploadConfig{}
    );

    /**
     * @brief Uploads a `SurfaceQuadMesh3D` into an existing `ArrayMesh` instance.
     * @return `true` if a non-empty triangle surface was added; `false` otherwise.
     */
    static bool upload_to_array_mesh(
        const godot::Ref<godot::ArrayMesh> &p_target_mesh,
        const core::SurfaceQuadMesh3D<float> &p_mesh,
        const SurfaceMeshUploadConfig &p_config = SurfaceMeshUploadConfig{}
    );
    static bool upload_to_array_mesh(
        const godot::Ref<godot::ArrayMesh> &p_target_mesh,
        const core::SurfaceQuadMesh3D<double> &p_mesh,
        const SurfaceMeshUploadConfig &p_config = SurfaceMeshUploadConfig{}
    );

    /**
     * @brief Allocates and populates a new `ArrayMesh` from a `SurfaceQuadMesh3D`.
     */
    [[nodiscard]] static godot::Ref<godot::ArrayMesh> build_array_mesh(
        const core::SurfaceQuadMesh3D<float> &p_mesh,
        const SurfaceMeshUploadConfig &p_config = SurfaceMeshUploadConfig{}
    );
    [[nodiscard]] static godot::Ref<godot::ArrayMesh> build_array_mesh(
        const core::SurfaceQuadMesh3D<double> &p_mesh,
        const SurfaceMeshUploadConfig &p_config = SurfaceMeshUploadConfig{}
    );

    /**
     * @brief Exports a `SurfaceQuadMesh3D` into the canonical Godot quad-mesh `Dictionary`
     *        (`positions`, `normals`, `uvs`, `quad_indices`, `patch_ids`, `ring_indices`,
     *        `vertex_count`, `quad_count`, and optional `manifold_stats`).
     */
    [[nodiscard]] static godot::Dictionary export_quad_mesh_dictionary(
        const core::SurfaceQuadMesh3D<float> &p_mesh,
        bool p_include_manifold_stats = false
    );
    [[nodiscard]] static godot::Dictionary export_quad_mesh_dictionary(
        const core::SurfaceQuadMesh3D<double> &p_mesh,
        bool p_include_manifold_stats = false
    );

    // ========================================================================
    // Godot-Bound Static Script Methods
    // ========================================================================

    /**
     * @brief Builds a new `ArrayMesh` from a quad-mesh `Dictionary` produced by
     *        `export_quad_mesh_dictionary` or compatible tools.
     */
    [[nodiscard]] static godot::Ref<godot::ArrayMesh> build_array_mesh_from_quad_data(
        const godot::Dictionary &p_quad_data,
        const godot::Vector2 &p_uv_scale = godot::Vector2(1.0f, 1.0f),
        const godot::Color &p_base_color = godot::Color(1.0f, 1.0f, 1.0f, 1.0f),
        bool p_include_tangents = true
    );

    /**
     * @brief Uploads a quad-mesh `Dictionary` directly into an existing `ArrayMesh`.
     */
    static bool upload_quad_data_to_array_mesh(
        const godot::Ref<godot::ArrayMesh> &p_target_mesh,
        const godot::Dictionary &p_quad_data,
        const godot::Vector2 &p_uv_scale = godot::Vector2(1.0f, 1.0f),
        const godot::Color &p_base_color = godot::Color(1.0f, 1.0f, 1.0f, 1.0f),
        bool p_clear_existing = true,
        bool p_include_tangents = true
    );

    /**
     * @brief Triangulates a flat `PackedInt32Array` of quad indices `(4 * N)` into CCW
     *        triangle indices, skipping degenerate triangles.
     */
    [[nodiscard]] static godot::PackedInt32Array triangulate_quad_indices(
        const godot::PackedInt32Array &p_quad_indices
    );

    /**
     * @brief Computes edge-valence manifold diagnostics from a vertex count and flat quad indices.
     */
    [[nodiscard]] static godot::Dictionary compute_quad_manifold_stats(
        int64_t p_vertex_count,
        const godot::PackedInt32Array &p_quad_indices
    );

    /**
     * @brief Resolves LOD-scaled even subdivision counts via `core::resolve_surface_lod_divs`.
     */
    [[nodiscard]] static int64_t resolve_lod_subdivisions(int64_t p_base_divs, int64_t p_lod_level);
};

} // namespace ideam::godot_ext

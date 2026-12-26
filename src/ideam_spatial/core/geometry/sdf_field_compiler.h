#pragma once

/**
 * @file sdf_field_compiler.h
 * @brief Unified pure C++26 SDF Field Compiler uniting Geometry, Splines, Tiles, and Design
 *        into a single 32-byte GPU-aligned `SDFBytecodeStream`.
 *
 * @note Layer isolation: Pure C++26 (`ideam_spatial/core/geometry/`), ZERO `godot-cpp` includes.
 * @note Thread-safety: Mutate compiler instances on one thread; finalized `SDFBytecodeStream`
 *       snapshots are immutable-safe for concurrent worker reads.
 */

#include "export.h"
#include "core/design/blueprint_core.h"
#include "core/design/form_scaffold.h"
#include "core/design/metamorphic_core.h"
#include "core/geometry/sdf_ir.h"
#include "core/geometry/vector_ir.h"
#include "core/splines/csg_spline_3d.h"
#include "core/splines/spline_2d.h"
#include "core/splines/spline_3d.h"
#include "core/splines/spline_4d.h"
#include "core/tiles/isohedral_tiling_2d.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Compiles 2D/3D Geometry, Splines, Tiles, and Design inputs into one `SDFBytecodeStream`.
 */
class IDEAM_SPATIAL_API SDFFieldCompiler {
private:
    SDFBytecodeStream stream_;
    uint32_t stack_depth_ = 0u;

    void _emit_primitive_and_combine(
        const SDFInstructionPOD &p_prim,
        SDFOpCode p_combine_op,
        float p_smooth_k,
        uint8_t p_style_slot,
        const glm::vec3 &p_bounds_min,
        const glm::vec3 &p_bounds_max,
        bool p_has_bounds = true
    );

public:
    SDFFieldCompiler() = default;
    ~SDFFieldCompiler() = default;

    /** @brief Clears the compiled stream and resets stack tracking. */
    void clear() noexcept;

    /** @brief Marks the output stream as primarily 2D or 3D. */
    void set_is_2d(bool p_is_2d) noexcept { stream_.set_is_2d(p_is_2d); }

    // ========================================================================
    // Geometry Domain Emitters (2D & 3D)
    // ========================================================================

    void emit_circle_2d(
        const glm::vec2 &p_center,
        float p_radius,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_box_2d(
        const glm::vec2 &p_center,
        const glm::vec2 &p_half_extents,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_rounded_box_2d(
        const glm::vec2 &p_center,
        const glm::vec2 &p_half_extents,
        float p_rounding,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_segment_2d(
        const glm::vec2 &p_a,
        const glm::vec2 &p_b,
        float p_radius,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_polygon_2d(
        std::span<const glm::vec2> p_points,
        float p_rounding = 0.0f,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_chladni_2d(
        float p_mode_n,
        float p_mode_m,
        float p_amp_a = 1.0f,
        float p_amp_b = -1.0f,
        float p_scale = 1.0f,
        uint8_t p_style_slot = 0u
    );

    void emit_sphere_3d(
        const glm::vec3 &p_center,
        float p_radius,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_box_3d(
        const glm::vec3 &p_center,
        const glm::vec3 &p_half_extents,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_rounded_box_3d(
        const glm::vec3 &p_center,
        const glm::vec3 &p_half_extents,
        float p_rounding,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_capsule_3d(
        const glm::vec3 &p_a,
        const glm::vec3 &p_b,
        float p_radius,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_torus_3d(
        const glm::vec3 &p_center,
        float p_major_radius,
        float p_minor_radius,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_cylinder_3d(
        const glm::vec3 &p_center,
        float p_radius,
        float p_half_height,
        float p_rounding = 0.0f,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_round_cone_3d(
        const glm::vec3 &p_a,
        const glm::vec3 &p_b,
        float p_r1,
        float p_r2,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_ellipsoid_3d(
        const glm::vec3 &p_center,
        const glm::vec3 &p_radii,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_half_space_3d(
        const glm::vec3 &p_normal,
        float p_offset,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_INTERSECTION,
        float p_smooth_k = 0.0f
    );

    void emit_combine(SDFOpCode p_op, float p_smooth_k = 0.0f, uint8_t p_style_slot = 0u);
    void emit_onion(float p_thickness, uint8_t p_style_slot = 0u);
    void emit_round(float p_radius, uint8_t p_style_slot = 0u);
    void emit_domain_transform_push(const glm::mat4 &p_local_to_world);
    void emit_domain_repeat_2d(const glm::vec2 &p_period, bool p_xz_plane = false);
    void emit_domain_repeat_3d(const glm::vec3 &p_period);
    void emit_domain_mirror(bool p_x, bool p_y, bool p_z, const glm::vec3 &p_origin = glm::vec3(0.0f));
    void emit_domain_revolve(
        float p_radial_offset = 0.0f,
        uint8_t p_axis = 0u,
        float p_flute_count = 0.0f,
        float p_flute_depth = 0.0f
    );
    void emit_domain_pop();

    void emit_polyline_2d(
        std::span<const glm::vec2> p_points,
        float p_radius = 0.04f,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_variable_polyline_2d(
        std::span<const glm::vec4> p_points_rz,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_lathe_profile_2d(
        std::span<const glm::vec2> p_profile,
        bool p_closed_solid = false,
        float p_wall_thickness = 0.045f,
        float p_radial_offset = 0.0f,
        uint8_t p_axis = 0u,
        float p_flute_count = 0.0f,
        float p_flute_depth = 0.0f,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );
    void emit_lathe_profile_variable(
        std::span<const glm::vec4> p_profile_rz,
        bool p_closed_solid = false,
        float p_fallback_thickness = 0.045f,
        float p_radial_offset = 0.0f,
        uint8_t p_axis = 0u,
        float p_flute_count = 0.0f,
        float p_flute_depth = 0.0f,
        uint8_t p_style_slot = 0u,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    );

    /** @brief Lowers a `VectorGraphicCore` (primitives, Bézier/arc segments, polygons) into 2D SDF bytecode. */
    void emit_vector_graphic(const VectorGraphicCore &p_graphic);

    // ========================================================================
    // Splines Domain Emitters (`Spline2D`, `Spline3D`, `CSGSplineTree3D`)
    // ========================================================================

    /** @brief Emits a `Spline2D<T>` as either a closed polygon SDF or a chain of 2D segment SDFs. */
    template <typename T>
    void emit_spline_2d(
        const Spline2D<T> &p_spline,
        float p_radius = 0.05f,
        bool p_closed_polygon = true,
        uint8_t p_style_slot = 0u,
        int p_subdivisions = 12
    ) {
        const auto raw = p_spline.get_smoothed_points(p_subdivisions);
        if (raw.size() < 2u) {
            return;
        }
        stream_.set_is_2d(true);
        std::vector<glm::vec2> pts;
        pts.reserve(raw.size());
        for (const auto &v : raw) {
            pts.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
        }
        if (p_closed_polygon && pts.size() >= 3u) {
            emit_polygon_2d(pts, 0.0f, p_style_slot, SDFOpCode::OP_UNION, 0.0f);
            return;
        }
        for (size_t i = 0; i + 1u < pts.size(); ++i) {
            emit_segment_2d(pts[i], pts[i + 1u], p_radius, p_style_slot, SDFOpCode::OP_UNION, 0.0f);
        }
    }

    /** @brief Emits a `Spline2D<T>` as a 3D lathed SDF volume via `OP_DOMAIN_REVOLVE`. */
    template <typename T>
    void emit_spline_2d_lathe(
        const Spline2D<T> &p_spline,
        bool p_closed_solid = false,
        float p_wall_thickness = 0.045f,
        float p_radial_offset = 0.0f,
        uint8_t p_axis = 0u,
        float p_flute_count = 0.0f,
        float p_flute_depth = 0.0f,
        uint8_t p_style_slot = 0u,
        int p_subdivisions = 6,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    ) {
        const auto raw = p_spline.get_smoothed_points(std::max(1, p_subdivisions));
        if (raw.size() < 2u) {
            return;
        }
        std::vector<glm::vec2> pts;
        pts.reserve(raw.size());
        for (const auto &v : raw) {
            pts.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
        }
        emit_lathe_profile_2d(
            pts, p_closed_solid, p_wall_thickness, p_radial_offset,
            p_axis, p_flute_count, p_flute_depth, p_style_slot, p_combine, p_smooth_k
        );
    }

    /** @brief Emits a `Spline3D<T>` as a 3D lathed SDF volume using `Z` as variable wall thickness. */
    template <typename T>
    void emit_spline_3d_lathe(
        const Spline3D<T> &p_spline,
        bool p_closed_solid = false,
        float p_fallback_thickness = 0.045f,
        float p_radial_offset = 0.0f,
        uint8_t p_axis = 0u,
        float p_flute_count = 0.0f,
        float p_flute_depth = 0.0f,
        uint8_t p_style_slot = 0u,
        int p_subdivisions = 6,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    ) {
        const auto raw = p_spline.get_smoothed_points(std::max(1, p_subdivisions));
        if (raw.size() < 2u) {
            return;
        }
        std::vector<glm::vec4> pts;
        pts.reserve(raw.size());
        for (const auto &v : raw) {
            const float z = static_cast<float>(v.z);
            pts.emplace_back(
                static_cast<float>(v.x),
                static_cast<float>(v.y),
                (z > 1.0e-4f) ? z : p_fallback_thickness,
                0.0f
            );
        }
        emit_lathe_profile_variable(
            pts, p_closed_solid, p_fallback_thickness, p_radial_offset,
            p_axis, p_flute_count, p_flute_depth, p_style_slot, p_combine, p_smooth_k
        );
    }

    /** @brief Emits a `Spline4D<T>` as a 3D lathed SDF volume using `Z` as wall thickness and `W` as extra metadata. */
    template <typename T>
    void emit_spline_4d_lathe(
        const Spline4D<T> &p_spline,
        bool p_closed_solid = false,
        float p_fallback_thickness = 0.045f,
        float p_radial_offset = 0.0f,
        uint8_t p_axis = 0u,
        float p_flute_count = 0.0f,
        float p_flute_depth = 0.0f,
        uint8_t p_style_slot = 0u,
        int p_subdivisions = 6,
        SDFOpCode p_combine = SDFOpCode::OP_UNION,
        float p_smooth_k = 0.0f
    ) {
        const auto raw = p_spline.get_smoothed_points(std::max(1, p_subdivisions));
        if (raw.size() < 2u) {
            return;
        }
        std::vector<glm::vec4> pts;
        pts.reserve(raw.size());
        for (const auto &v : raw) {
            const float z = static_cast<float>(v.z);
            pts.emplace_back(
                static_cast<float>(v.x),
                static_cast<float>(v.y),
                (z > 1.0e-4f) ? z : p_fallback_thickness,
                static_cast<float>(v.w)
            );
        }
        emit_lathe_profile_variable(
            pts, p_closed_solid, p_fallback_thickness, p_radial_offset,
            p_axis, p_flute_count, p_flute_depth, p_style_slot, p_combine, p_smooth_k
        );
    }

    /** @brief Emits a `Spline3D<T>` swept tube as an analytic capsule chain with smooth union fillets. */
    template <typename T>
    void emit_spline_3d_tube(
        const Spline3D<T> &p_spline,
        float p_radius = 0.1f,
        uint8_t p_style_slot = 0u,
        int p_subdivisions = 12,
        float p_smooth_k = 0.02f
    ) {
        const auto raw = p_spline.get_smoothed_points(p_subdivisions);
        if (raw.size() < 2u) {
            return;
        }
        const SDFOpCode comb = (p_smooth_k > 1.0e-5f) ? SDFOpCode::OP_SMOOTH_UNION : SDFOpCode::OP_UNION;
        for (size_t i = 0; i + 1u < raw.size(); ++i) {
            const glm::vec3 a(static_cast<float>(raw[i].x), static_cast<float>(raw[i].y), static_cast<float>(raw[i].z));
            const glm::vec3 b(static_cast<float>(raw[i + 1u].x), static_cast<float>(raw[i + 1u].y), static_cast<float>(raw[i + 1u].z));
            emit_capsule_3d(a, b, p_radius, p_style_slot, comb, p_smooth_k);
        }
    }

    /**
     * @brief Compiles a `CSGSplineTree3D<T>` postfix tree into unified `SDFInstructionPOD` bytecode.
     *
     * `SWEPT_TUBE` leaves emit analytic capsule chains; `SPLINE_CAGE` and `SURFACE_MESH_PROXY`
     * leaves emit oriented bounding rounded-box/ellipsoid SDF proxies preserving the exact
     * boolean tree structure and world transforms.
     */
    template <typename T>
    void emit_csg_spline_tree(const CSGSplineTree3D<T> &p_tree, uint8_t p_style_slot = 0u) {
        if (!p_tree.is_valid()) {
            return;
        }
        const auto &leaves = p_tree.leaves();
        const auto &ops    = p_tree.ops();
        for (const CSGSplineOpPod &op : ops) {
            if (op.kind == CSGSplineBytecodeKind::PUSH_LEAF) {
                if (op.leaf_index >= leaves.size()) {
                    emit_sphere_3d(glm::vec3(0.0f), 0.1f, p_style_slot, SDFOpCode::NOP, 0.0f);
                    continue;
                }
                const auto &leaf = leaves[op.leaf_index];
                const glm::mat4 l2w(leaf.local_to_root);
                emit_domain_transform_push(l2w);
                if (leaf.kind == CSGSplineLeafKind::SWEPT_TUBE && leaf.tube_points.size() >= 2u) {
                    const float r = static_cast<float>(leaf.tube_radius);
                    const uint32_t before_depth = stack_depth_;
                    for (size_t i = 0; i + 1u < leaf.tube_points.size(); ++i) {
                        const glm::vec3 a(
                            static_cast<float>(leaf.tube_points[i].x),
                            static_cast<float>(leaf.tube_points[i].y),
                            static_cast<float>(leaf.tube_points[i].z)
                        );
                        const glm::vec3 b(
                            static_cast<float>(leaf.tube_points[i + 1u].x),
                            static_cast<float>(leaf.tube_points[i + 1u].y),
                            static_cast<float>(leaf.tube_points[i + 1u].z)
                        );
                        SDFInstructionPOD prim;
                        const std::array<SDFPayloadVec4POD, 2> pts = {{
                            {a.x, a.y, a.z, r},
                            {b.x, b.y, b.z, r}
                        }};
                        prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CAPSULE_3D, 0u, p_style_slot, 0u);
                        prim.payload_index = stream_.append_payloads(pts);
                        stream_.append_base_op(prim);
                        ++stack_depth_;
                        if (stack_depth_ > before_depth + 1u) {
                            emit_combine(SDFOpCode::OP_UNION, 0.0f, p_style_slot);
                        }
                    }
                } else {
                    const glm::vec3 bmin(
                        static_cast<float>(leaf.local_aabb_min.x),
                        static_cast<float>(leaf.local_aabb_min.y),
                        static_cast<float>(leaf.local_aabb_min.z)
                    );
                    const glm::vec3 bmax(
                        static_cast<float>(leaf.local_aabb_max.x),
                        static_cast<float>(leaf.local_aabb_max.y),
                        static_cast<float>(leaf.local_aabb_max.z)
                    );
                    const glm::vec3 center = (bmin + bmax) * 0.5f;
                    const glm::vec3 half   = glm::max((bmax - bmin) * 0.5f, glm::vec3(0.01f));
                    const float rounding   = 0.15f * std::min({half.x, half.y, half.z});
                    SDFInstructionPOD prim;
                    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUNDED_BOX_3D, 0u, p_style_slot, 0u);
                    prim.payload_index = stream_.append_payload({rounding, 0.0f, 0.0f, 0.0f});
                    prim.p0 = center.x; prim.p1 = center.y; prim.p2 = center.z;
                    prim.p3 = half.x;   prim.p4 = half.y;   prim.p5 = half.z;
                    stream_.append_base_op(prim);
                    ++stack_depth_;
                }
                emit_domain_pop();
                if (op.invert_result != 0u || leaf.invert_volume) {
                    SDFInstructionPOD neg;
                    neg.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_NEGATE, 0u, p_style_slot, 0u);
                    stream_.append_base_op(neg);
                }
                stream_.expand_bounds(
                    glm::vec3(
                        static_cast<float>(leaf.root_aabb_min.x),
                        static_cast<float>(leaf.root_aabb_min.y),
                        static_cast<float>(leaf.root_aabb_min.z)
                    ),
                    glm::vec3(
                        static_cast<float>(leaf.root_aabb_max.x),
                        static_cast<float>(leaf.root_aabb_max.y),
                        static_cast<float>(leaf.root_aabb_max.z)
                    )
                );
            } else {
                const SDFInstructionPOD comb = SDFInstructionPOD::from_csg_spline_op(op, p_style_slot);
                stream_.append_base_op(comb);
                if (stack_depth_ >= 2u) {
                    --stack_depth_;
                }
                if (op.invert_result != 0u) {
                    SDFInstructionPOD neg;
                    neg.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_NEGATE, 0u, p_style_slot, 0u);
                    stream_.append_base_op(neg);
                }
            }
        }
    }

    // ========================================================================
    // Tiles Domain Emitters (`IsohedralTiling2D`)
    // ========================================================================

    /** @brief Emits an `OP_DOMAIN_WALLPAPER_FOLD` instruction from `IsohedralTiling2D::lattice_basis`. */
    template <typename T>
    void emit_wallpaper_domain_fold(const IsohedralTiling2D<T> &p_tiling, bool p_xz_plane = false) {
        const auto &baked = p_tiling.get_baked_prototile();
        const auto &b     = baked.lattice_basis;
        const std::array<SDFPayloadVec4POD, 3> rows = {{
            {static_cast<float>(b.t1.x), static_cast<float>(b.t1.y), static_cast<float>(b.t2.x), static_cast<float>(b.t2.y)},
            {static_cast<float>(b.origin.x), static_cast<float>(b.origin.y), static_cast<float>(b.inv_basis[0][0]), static_cast<float>(b.inv_basis[0][1])},
            {static_cast<float>(b.inv_basis[1][0]), static_cast<float>(b.inv_basis[1][1]), static_cast<float>(baked.wallpaper_group), p_xz_plane ? 1.0f : 0.0f}
        }};
        SDFInstructionPOD fold;
        fold.header        = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_WALLPAPER_FOLD, 0u, 0u, p_xz_plane ? 1u : 0u);
        fold.payload_index = stream_.append_payloads(rows);
        stream_.append_base_op(fold);
    }

    /** @brief Emits the deformed fundamental prototile outline from `IsohedralTiling2D` as a 2D polygon SDF. */
    template <typename T>
    void emit_prototile_sdf_2d(
        const IsohedralTiling2D<T> &p_tiling,
        uint8_t p_style_slot = 0u,
        int p_subdivisions = 8,
        bool p_with_wallpaper_fold = true
    ) {
        stream_.set_is_2d(true);
        if (p_with_wallpaper_fold) {
            emit_wallpaper_domain_fold(p_tiling, false);
        }
        const auto outline = p_tiling.get_deformed_prototile_outline(p_subdivisions);
        std::vector<glm::vec2> pts;
        pts.reserve(outline.size());
        for (const auto &v : outline) {
            pts.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
        }
        emit_polygon_2d(pts, 0.0f, p_style_slot, SDFOpCode::OP_UNION, 0.0f);
        if (p_with_wallpaper_fold) {
            emit_domain_pop();
        }
    }

    // ========================================================================
    // Design Domain Emitters (`FormScaffoldCore` & `ArchitecturalBlueprintCore`)
    // ========================================================================

    /**
     * @brief Emits closed-form analytic SDF primitives for every evaluated Loomis volume inside
     *        `FormScaffoldCore`, smooth-unioned with fillet radius `p_smooth_k`.
     */
    void emit_form_scaffold(const FormScaffoldCore &p_scaffold, float p_smooth_k = 0.04f);

    /**
     * @brief Evaluates `MetamorphicCore` phase rules over `p_baseline` and emits both mutated
     *        Loomis volumes and progressive biomass/radial/chain/branch eruptions.
     */
    void emit_metamorphic_scaffold(
        const FormScaffoldCore &p_baseline,
        const MetamorphicCore &p_metamorphic,
        float p_phase = 1.0f,
        float p_smooth_k = 0.04f
    );

    /**
     * @brief Subtracts rectangular or arched `ApertureCutoutPod` cutouts oriented by
     *        `p_wall_world_transform` from the active SDF volume stack.
     */
    void emit_aperture_cutouts(
        std::span<const ApertureCutoutPod> p_cutouts,
        const glm::mat4 &p_wall_world_transform = glm::mat4(1.0f),
        uint8_t p_style_slot = 0u
    );

    /**
     * @brief Extrudes `ArchitecturalBlueprintCore` walls into 3D SDF boxes and subtracts exact
     *        door/window/archway aperture cutouts (`BlueprintFeatureSymbolPOD` / `ApertureCutoutPod`).
     */
    void emit_blueprint_walls(const ArchitecturalBlueprintCore &p_blueprint, uint8_t p_wall_style_slot = 0u);

    // ========================================================================
    // Per-Instance Delta Forwarding & Finalization
    // ========================================================================

    void append_delta_sphere_3d(
        const glm::vec3 &p_center,
        float p_radius,
        SDFOpCode p_combine_op = SDFOpCode::OP_SMOOTH_SUBTRACTION,
        float p_smooth_k = 0.04f,
        uint8_t p_style_slot = 0u
    ) {
        stream_.append_delta_sphere_3d(p_center, p_radius, p_combine_op, p_smooth_k, p_style_slot);
    }

    void append_delta_box_3d(
        const glm::vec3 &p_center,
        const glm::vec3 &p_half_extents,
        float p_rounding = 0.0f,
        SDFOpCode p_combine_op = SDFOpCode::OP_SUBTRACTION,
        float p_smooth_k = 0.0f,
        uint8_t p_style_slot = 0u
    ) {
        stream_.append_delta_box_3d(p_center, p_half_extents, p_rounding, p_combine_op, p_smooth_k, p_style_slot);
    }

    void append_delta_capsule_3d(
        const glm::vec3 &p_a,
        const glm::vec3 &p_b,
        float p_radius,
        SDFOpCode p_combine_op = SDFOpCode::OP_SMOOTH_SUBTRACTION,
        float p_smooth_k = 0.04f,
        uint8_t p_style_slot = 0u
    ) {
        stream_.append_delta_capsule_3d(p_a, p_b, p_radius, p_combine_op, p_smooth_k, p_style_slot);
    }

    void clear_deltas() noexcept { stream_.clear_deltas(); }

    [[nodiscard]] SDFBytecodeStream finalize() const { return stream_; }
    [[nodiscard]] const SDFBytecodeStream &get_stream() const noexcept { return stream_; }
    [[nodiscard]] SDFBytecodeStream &get_stream_mut() noexcept { return stream_; }
};

} // namespace ideam::core

#include "core/splines/csg_spline_3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace ideam::core {

namespace {

template <FloatingPointScalar T>
T point_triangle_distance_sq(
    const glm::vec<3, T> &p_p,
    const glm::vec<3, T> &p_a,
    const glm::vec<3, T> &p_b,
    const glm::vec<3, T> &p_c,
    glm::vec<3, T> &r_closest
) noexcept {
    using Vec3 = glm::vec<3, T>;
    const Vec3 ab = p_b - p_a;
    const Vec3 ac = p_c - p_a;
    const Vec3 ap = p_p - p_a;

    const T d1 = glm::dot(ab, ap);
    const T d2 = glm::dot(ac, ap);
    if (d1 <= static_cast<T>(0) && d2 <= static_cast<T>(0)) {
        r_closest = p_a;
        const Vec3 d = p_p - r_closest;
        return glm::dot(d, d);
    }

    const Vec3 bp = p_p - p_b;
    const T d3 = glm::dot(ab, bp);
    const T d4 = glm::dot(ac, bp);
    if (d3 >= static_cast<T>(0) && d4 <= d3) {
        r_closest = p_b;
        const Vec3 d = p_p - r_closest;
        return glm::dot(d, d);
    }

    const T vc = d1 * d4 - d3 * d2;
    if (vc <= static_cast<T>(0) && d1 >= static_cast<T>(0) && d3 <= static_cast<T>(0)) {
        const T v = d1 / (d1 - d3);
        r_closest = p_a + v * ab;
        const Vec3 d = p_p - r_closest;
        return glm::dot(d, d);
    }

    const Vec3 cp = p_p - p_c;
    const T d5 = glm::dot(ab, cp);
    const T d6 = glm::dot(ac, cp);
    if (d6 >= static_cast<T>(0) && d5 <= d6) {
        r_closest = p_c;
        const Vec3 d = p_p - r_closest;
        return glm::dot(d, d);
    }

    const T vb = d5 * d2 - d1 * d6;
    if (vb <= static_cast<T>(0) && d2 >= static_cast<T>(0) && d6 <= static_cast<T>(0)) {
        const T w = d2 / (d2 - d6);
        r_closest = p_a + w * ac;
        const Vec3 d = p_p - r_closest;
        return glm::dot(d, d);
    }

    const T va = d3 * d6 - d5 * d4;
    if (va <= static_cast<T>(0) && (d4 - d3) >= static_cast<T>(0) && (d5 - d6) >= static_cast<T>(0)) {
        const T w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        r_closest = p_b + w * (p_c - p_b);
        const Vec3 d = p_p - r_closest;
        return glm::dot(d, d);
    }

    const T denom = static_cast<T>(1) / (va + vb + vc);
    const T v = vb * denom;
    const T w = vc * denom;
    r_closest = p_a + ab * v + ac * w;
    const Vec3 d = p_p - r_closest;
    return glm::dot(d, d);
}

template <FloatingPointScalar T>
T sd_aabb_outside_lower_bound(
    const glm::vec<3, T> &p_p,
    const glm::vec<3, T> &p_min,
    const glm::vec<3, T> &p_max
) noexcept {
    const glm::vec<3, T> clamped = glm::clamp(p_p, p_min, p_max);
    return glm::distance(p_p, clamped);
}

template <FloatingPointScalar T>
T apply_csg_op(CSGSplineOperation3D p_op, T p_a, T p_b, T p_k) noexcept {
    switch (p_op) {
        case CSGSplineOperation3D::UNION:
            return SDFMath<T>::op_union(p_a, p_b);
        case CSGSplineOperation3D::INTERSECTION:
            return SDFMath<T>::op_intersection(p_a, p_b);
        case CSGSplineOperation3D::DIFFERENCE:
            return SDFMath<T>::op_subtraction(p_a, p_b);
        case CSGSplineOperation3D::XOR: {
            const T u = SDFMath<T>::op_union(p_a, p_b);
            const T i = SDFMath<T>::op_intersection(p_a, p_b);
            return SDFMath<T>::op_subtraction(u, i);
        }
        case CSGSplineOperation3D::SMOOTH_UNION:
            return SDFMath<T>::op_smooth_union(p_a, p_b, p_k);
        case CSGSplineOperation3D::SMOOTH_DIFFERENCE:
            return SDFMath<T>::op_smooth_subtraction(p_a, p_b, p_k);
    }
    return SDFMath<T>::op_union(p_a, p_b);
}

template <FloatingPointScalar T>
void compute_transformed_aabb(
    const glm::mat<4, 4, T> &p_mat,
    const glm::vec<3, T> &p_local_min,
    const glm::vec<3, T> &p_local_max,
    glm::vec<3, T> &r_out_min,
    glm::vec<3, T> &r_out_max
) noexcept {
    r_out_min = glm::vec<3, T>(std::numeric_limits<T>::max());
    r_out_max = glm::vec<3, T>(std::numeric_limits<T>::lowest());
    for (int ix = 0; ix < 2; ++ix) {
        for (int iy = 0; iy < 2; ++iy) {
            for (int iz = 0; iz < 2; ++iz) {
                const glm::vec<3, T> corner(
                    ix ? p_local_max.x : p_local_min.x,
                    iy ? p_local_max.y : p_local_min.y,
                    iz ? p_local_max.z : p_local_min.z
                );
                const glm::vec<3, T> w = glm::vec<3, T>(p_mat * glm::vec<4, T>(corner, static_cast<T>(1)));
                r_out_min = glm::min(r_out_min, w);
                r_out_max = glm::max(r_out_max, w);
            }
        }
    }
}

} // namespace

template <FloatingPointScalar T>
T CSGSplineLeaf3D<T>::evaluate_sdf_root(const Vec3 &p_root_pos) const noexcept {
    const Vec3 local_p = Vec3(root_to_local * glm::vec<4, T>(p_root_pos, static_cast<T>(1)));

    if (kind == CSGSplineLeafKind::SWEPT_TUBE) {
        if (tube_points.empty()) {
            return static_cast<T>(1e6);
        }
        T best = std::numeric_limits<T>::max();
        if (tube_points.size() == 1u) {
            best = SDFMath<T>::sd_sphere(local_p, tube_points[0], tube_radius);
        } else {
            for (size_t i = 0u; i + 1u < tube_points.size(); ++i) {
                const T d = SDFMath<T>::sd_capsule_3d(local_p, tube_points[i], tube_points[i + 1u], tube_radius);
                if (d < best) best = d;
            }
        }
        const T scaled = best * uniform_scale_approx;
        return invert_volume ? -scaled : scaled;
    }

    // Triangle-shell SDF for SPLINE_CAGE and SURFACE_MESH_PROXY
    if (triangles.empty()) {
        return static_cast<T>(1e6);
    }

    // Fast far-field AABB fallback when well outside local bounds (prevents O(T) scan for distant leaves)
    const T box_out = sd_aabb_outside_lower_bound(local_p, local_aabb_min, local_aabb_max);
    const Vec3 diag = local_aabb_max - local_aabb_min;
    const T far_thresh = glm::length(diag) * static_cast<T>(0.65);
    if (box_out > far_thresh && !invert_volume) {
        return box_out * uniform_scale_approx;
    }

    T best_dist_sq = std::numeric_limits<T>::max();
    Vec3 best_closest(static_cast<T>(0));
    Vec3 best_normal(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));

    // Ray-parity inside/outside count along +X for robust sign even on concave cages
    int crossings = 0;
    const T ray_eps = static_cast<T>(1e-6);

    for (const auto &tri : triangles) {
        Vec3 c_pt;
        const T d2 = point_triangle_distance_sq(local_p, tri.a, tri.b, tri.c, c_pt);
        if (d2 < best_dist_sq) {
            best_dist_sq = d2;
            best_closest = c_pt;
            best_normal  = tri.normal;
        }

        // Fast Möller-Trumbore ray (+X) intersection for exact inside/outside parity
        const Vec3 e1 = tri.b - tri.a;
        const Vec3 e2 = tri.c - tri.a;
        // dir = (1, 0, 0) => h = cross(dir, e2) = (0, -e2.z, e2.y)
        const T det = e1.y * (-e2.z) + e1.z * e2.y;
        if (std::abs(det) > ray_eps) {
            const T inv_det = static_cast<T>(1) / det;
            const Vec3 s = local_p - tri.a;
            const T u = (s.y * (-e2.z) + s.z * e2.y) * inv_det;
            if (u >= static_cast<T>(0) && u <= static_cast<T>(1)) {
                const Vec3 q = glm::cross(s, e1);
                const T v = q.x * inv_det;
                if (v >= static_cast<T>(0) && (u + v) <= static_cast<T>(1)) {
                    const T t = glm::dot(e2, q) * inv_det;
                    if (t > ray_eps) {
                        crossings ^= 1;
                    }
                }
            }
        }
    }

    T dist = std::sqrt(std::max(static_cast<T>(0), best_dist_sq));
    bool inside = (crossings != 0);
    if (box_out > static_cast<T>(0)) {
        inside = false;
    } else if (dist < static_cast<T>(1e-4)) {
        // Near-surface tie-breaker using outward normal
        inside = (glm::dot(local_p - best_closest, best_normal) < static_cast<T>(0));
    }

    const T signed_dist = (inside ? -dist : dist) * uniform_scale_approx;
    return invert_volume ? -signed_dist : signed_dist;
}

template <FloatingPointScalar T>
void CSGSplineTree3D<T>::clear() {
    leaves_.clear();
    ops_.clear();
    root_aabb_min_    = Vec3(static_cast<T>(0));
    root_aabb_max_    = Vec3(static_cast<T>(0));
    has_valid_bounds_ = false;
}

template <FloatingPointScalar T>
void CSGSplineTree3D<T>::_expand_root_bounds(const Vec3 &p_min, const Vec3 &p_max) noexcept {
    if (!has_valid_bounds_) {
        root_aabb_min_    = p_min;
        root_aabb_max_    = p_max;
        has_valid_bounds_ = true;
    } else {
        root_aabb_min_ = glm::min(root_aabb_min_, p_min);
        root_aabb_max_ = glm::max(root_aabb_max_, p_max);
    }
}

template <FloatingPointScalar T>
uint32_t CSGSplineTree3D<T>::_add_leaf_from_desc(const CSGSplineNodeDesc<T> &p_desc) {
    CSGSplineLeaf3D<T> leaf{};
    leaf.kind          = p_desc.leaf_kind;
    leaf.local_to_root = p_desc.local_to_root;
    leaf.root_to_local = glm::inverse(p_desc.local_to_root);
    leaf.invert_volume = p_desc.invert_volume;

    // Approximate uniform scale from column lengths for Lipschitz-safe SDF scaling
    const T sx = glm::length(Vec3(p_desc.local_to_root[0]));
    const T sy = glm::length(Vec3(p_desc.local_to_root[1]));
    const T sz = glm::length(Vec3(p_desc.local_to_root[2]));
    leaf.uniform_scale_approx = std::max(static_cast<T>(1e-4), (sx + sy + sz) / static_cast<T>(3));

    Vec3 lmin(std::numeric_limits<T>::max());
    Vec3 lmax(std::numeric_limits<T>::lowest());

    auto populate_triangles_from_qmesh = [&](const SurfaceQuadMesh3D<T> &qmesh) {
        const auto tris = qmesh.build_triangle_indices();
        leaf.triangles.reserve(tris.size() / 3u);
        for (size_t i = 0u; i + 2u < tris.size(); i += 3u) {
            const Vec3 &a = qmesh.positions[tris[i]];
            const Vec3 &b = qmesh.positions[tris[i + 1u]];
            const Vec3 &c = qmesh.positions[tris[i + 2u]];
            const Vec3 cr = glm::cross(b - a, c - a);
            const T len   = glm::length(cr);
            if (len < static_cast<T>(1e-8)) continue;
            leaf.triangles.push_back(CSGSplineTriangle<T>{a, b, c, cr / len});
            lmin = glm::min(lmin, glm::min(a, glm::min(b, c)));
            lmax = glm::max(lmax, glm::max(a, glm::max(b, c)));
        }
    };

    if (p_desc.leaf_kind == CSGSplineLeafKind::SPLINE_CAGE && p_desc.cage.is_valid()) {
        const uint32_t subs = std::clamp<uint32_t>(p_desc.sample_subdivisions, 6u, 24u);
        const SurfaceQuadMesh3D<T> qmesh = p_desc.cage.tessellate_quad_mesh(subs, std::max<uint32_t>(6u, subs * 3u / 4u), 0u);
        populate_triangles_from_qmesh(qmesh);
    } else if (p_desc.leaf_kind == CSGSplineLeafKind::SWEPT_TUBE && p_desc.tube_spline.get_point_count() >= 2u) {
        leaf.tube_radius = std::max(static_cast<T>(0.005), p_desc.tube_radius);
        const uint32_t samples = std::clamp<uint32_t>(p_desc.sample_subdivisions * 2u, 6u, 96u);
        leaf.tube_points.reserve(samples + 1u);
        for (uint32_t i = 0u; i <= samples; ++i) {
            const T t = static_cast<T>(i) / static_cast<T>(samples);
            const Vec3 pt = p_desc.tube_spline.get_point(t, false);
            leaf.tube_points.push_back(pt);
            lmin = glm::min(lmin, pt - Vec3(leaf.tube_radius));
            lmax = glm::max(lmax, pt + Vec3(leaf.tube_radius));
        }
    } else if (p_desc.leaf_kind == CSGSplineLeafKind::SURFACE_MESH_PROXY && !p_desc.mesh_proxy.positions.empty()) {
        populate_triangles_from_qmesh(p_desc.mesh_proxy);
    }

    if (lmin.x <= lmax.x) {
        leaf.local_aabb_min = lmin;
        leaf.local_aabb_max = lmax;
        compute_transformed_aabb(leaf.local_to_root, lmin, lmax, leaf.root_aabb_min, leaf.root_aabb_max);
        const Vec3 pad(std::max(static_cast<T>(0), p_desc.smooth_blend_radius));
        _expand_root_bounds(leaf.root_aabb_min - pad, leaf.root_aabb_max + pad);
    }

    const uint32_t id = static_cast<uint32_t>(leaves_.size());
    leaves_.push_back(std::move(leaf));
    return id;
}

template <FloatingPointScalar T>
bool CSGSplineTree3D<T>::_compile_node(const CSGSplineNodeDesc<T> &p_desc) {
    if (!p_desc.enabled) {
        return false;
    }

    bool has_acc = false;
    if (p_desc.has_own_operand) {
        const uint32_t leaf_id = _add_leaf_from_desc(p_desc);
        CSGSplineOpPod push_op{};
        push_op.kind       = CSGSplineBytecodeKind::PUSH_LEAF;
        push_op.leaf_index = leaf_id;
        ops_.push_back(push_op);
        has_acc = true;
    }

    for (const auto &child : p_desc.children) {
        if (!child.enabled) continue;
        if (!_compile_node(child)) continue;

        if (!has_acc) {
            has_acc = true;
        } else {
            CSGSplineOpPod combine{};
            combine.kind     = CSGSplineBytecodeKind::COMBINE_OP;
            combine.op       = child.operation;
            combine.smooth_k = static_cast<float>(std::max(static_cast<T>(0), child.smooth_blend_radius));
            ops_.push_back(combine);
        }
    }

    // Apply node-level volume inversion if this node is a pure child combiner with invert_volume=true
    if (has_acc && !p_desc.has_own_operand && p_desc.invert_volume && !ops_.empty()) {
        ops_.back().invert_result ^= 1u;
    }

    return has_acc;
}

template <FloatingPointScalar T>
bool CSGSplineTree3D<T>::compile(const CSGSplineNodeDesc<T> &p_root) {
    clear();
    return _compile_node(p_root);
}

template <FloatingPointScalar T>
T CSGSplineTree3D<T>::evaluate_sdf(const Vec3 &p_root_pos) const noexcept {
    if (ops_.empty()) {
        return static_cast<T>(1e6);
    }

    constexpr size_t kMaxStack = 64u;
    std::array<T, kMaxStack> stack{};
    size_t sp = 0u;

    for (const auto &ins : ops_) {
        if (ins.kind == CSGSplineBytecodeKind::PUSH_LEAF) {
            if (sp < kMaxStack && ins.leaf_index < leaves_.size()) {
                T d = leaves_[ins.leaf_index].evaluate_sdf_root(p_root_pos);
                if (ins.invert_result) d = -d;
                stack[sp++] = d;
            }
        } else if (ins.kind == CSGSplineBytecodeKind::COMBINE_OP) {
            if (sp >= 2u) {
                const T b = stack[--sp];
                const T a = stack[--sp];
                T r = apply_csg_op(ins.op, a, b, static_cast<T>(ins.smooth_k));
                if (ins.invert_result) r = -r;
                stack[sp++] = r;
            }
        }
    }

    return (sp > 0u) ? stack[sp - 1u] : static_cast<T>(1e6);
}

template <FloatingPointScalar T>
typename CSGSplineTree3D<T>::Vec3 CSGSplineTree3D<T>::evaluate_gradient(
    const Vec3 &p_root_pos,
    T p_epsilon
) const noexcept {
    const T e = std::max(static_cast<T>(1e-5), p_epsilon);
    const T dx = evaluate_sdf(p_root_pos + Vec3(e, 0, 0)) - evaluate_sdf(p_root_pos - Vec3(e, 0, 0));
    const T dy = evaluate_sdf(p_root_pos + Vec3(0, e, 0)) - evaluate_sdf(p_root_pos - Vec3(0, e, 0));
    const T dz = evaluate_sdf(p_root_pos + Vec3(0, 0, e)) - evaluate_sdf(p_root_pos - Vec3(0, 0, e));
    const Vec3 g(dx, dy, dz);
    const T len = glm::length(g);
    return (len > static_cast<T>(1e-8)) ? (g / len) : Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
}

template <FloatingPointScalar T>
ClipClassification3D CSGSplineTree3D<T>::classify_aabb(
    const Vec3 &p_box_min,
    const Vec3 &p_box_max
) const noexcept {
    const Vec3 center = (p_box_min + p_box_max) * static_cast<T>(0.5);
    const T half_diag = glm::length(p_box_max - p_box_min) * static_cast<T>(0.5);
    const T d = evaluate_sdf(center);
    if (d > half_diag) {
        return ClipClassification3D::FULLY_OUTSIDE;
    }
    if (d < -half_diag) {
        return ClipClassification3D::FULLY_INSIDE;
    }
    return ClipClassification3D::STRADDLING_BOUNDARY;
}

template <FloatingPointScalar T>
std::vector<std::pair<typename CSGSplineTree3D<T>::Vec3, typename CSGSplineTree3D<T>::Vec3>>
CSGSplineTree3D<T>::extract_intersection_seam_segments(uint32_t p_grid_res) const {
    std::vector<std::pair<Vec3, Vec3>> segments;
    if (leaves_.size() < 2u || !has_valid_bounds_) {
        return segments;
    }

    const uint32_t res = std::clamp<uint32_t>(p_grid_res, 6u, 36u);
    const Vec3 size = root_aabb_max_ - root_aabb_min_;
    if (glm::length(size) < static_cast<T>(1e-5)) {
        return segments;
    }

    const Vec3 step = size / static_cast<T>(res);
    const T cell_r  = glm::length(step) * static_cast<T>(0.65);

    std::vector<Vec3> seam_pts;
    for (uint32_t iz = 0u; iz <= res; ++iz) {
        for (uint32_t iy = 0u; iy <= res; ++iy) {
            for (uint32_t ix = 0u; ix <= res; ++ix) {
                const Vec3 p = root_aabb_min_ + Vec3(
                    static_cast<T>(ix) * step.x,
                    static_cast<T>(iy) * step.y,
                    static_cast<T>(iz) * step.z
                );
                uint32_t near_zero = 0u;
                for (const auto &leaf : leaves_) {
                    if (sd_aabb_outside_lower_bound(p, leaf.root_aabb_min, leaf.root_aabb_max) > cell_r) {
                        continue;
                    }
                    if (std::abs(leaf.evaluate_sdf_root(p)) <= cell_r) {
                        ++near_zero;
                        if (near_zero >= 2u) {
                            seam_pts.push_back(p);
                            break;
                        }
                    }
                }
            }
        }
    }

    // Connect adjacent seam points within 1.5 cell diagonals for clean gizmo preview segments
    const T link_max_sq = (cell_r * static_cast<T>(2.4)) * (cell_r * static_cast<T>(2.4));
    for (size_t i = 0u; i < seam_pts.size(); ++i) {
        size_t best_j = i;
        T best_d2 = link_max_sq;
        for (size_t j = i + 1u; j < seam_pts.size(); ++j) {
            const Vec3 d = seam_pts[j] - seam_pts[i];
            const T d2 = glm::dot(d, d);
            if (d2 > static_cast<T>(1e-8) && d2 < best_d2) {
                best_d2 = d2;
                best_j  = j;
            }
        }
        if (best_j != i) {
            segments.emplace_back(seam_pts[i], seam_pts[best_j]);
        }
    }

    return segments;
}

template struct CSGSplineLeaf3D<float>;
template struct CSGSplineLeaf3D<double>;
template class CSGSplineTree3D<float>;
template class CSGSplineTree3D<double>;

} // namespace ideam::core

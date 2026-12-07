#include "core/surfaces/cad_surfaces_3d.h"

#include <algorithm>
#include <cmath>

namespace ideam::core {

namespace {

template <FloatingPointScalar T, typename EvalFn>
SurfaceFrame3DPOD<T> sample_frame_fd(
    const EvalFn &p_eval,
    T p_u,
    T p_v,
    uint32_t p_patch_id
) {
    const T u = std::clamp(p_u, static_cast<T>(0), static_cast<T>(1));
    const T v = std::clamp(p_v, static_cast<T>(0), static_cast<T>(1));
    constexpr T kH = static_cast<T>(1e-3);

    const auto pos = p_eval(u, v);
    const T u0 = std::max(static_cast<T>(0), u - kH);
    const T u1 = std::min(static_cast<T>(1), u + kH);
    const T v0 = std::max(static_cast<T>(0), v - kH);
    const T v1 = std::min(static_cast<T>(1), v + kH);

    const auto du = (u1 > u0)
        ? (p_eval(u1, v) - p_eval(u0, v)) / (u1 - u0)
        : glm::vec<3, T>(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0));
    const auto dv = (v1 > v0)
        ? (p_eval(u, v1) - p_eval(u, v0)) / (v1 - v0)
        : glm::vec<3, T>(static_cast<T>(0), static_cast<T>(0), static_cast<T>(1));

    return make_surface_frame_from_partials(pos, du, dv, u, v, p_patch_id);
}

template <FloatingPointScalar T, typename FrameFn>
SurfaceQuadMesh3D<T> tessellate_parametric_grid(
    const FrameFn &p_frame_fn,
    uint32_t p_base_u_divs,
    uint32_t p_base_v_divs,
    uint8_t p_lod_level,
    uint32_t p_patch_id
) {
    SurfaceQuadMesh3D<T> mesh;
    const uint32_t u_divs = resolve_surface_lod_divs(p_base_u_divs, p_lod_level);
    const uint32_t v_divs = resolve_surface_lod_divs(p_base_v_divs, p_lod_level);
    const uint32_t cols   = u_divs + 1u;
    const uint32_t rows   = v_divs + 1u;
    const size_t vcount   = static_cast<size_t>(cols) * rows;

    mesh.positions.reserve(vcount);
    mesh.normals.reserve(vcount);
    mesh.tangents.reserve(vcount);
    mesh.uvs.reserve(vcount);
    mesh.vertex_patch_ids.reserve(vcount);
    mesh.vertex_ring_indices.reserve(vcount);
    mesh.vertex_min_lod_levels.reserve(vcount);

    for (uint32_t j = 0u; j < rows; ++j) {
        const T v = static_cast<T>(j) / static_cast<T>(v_divs);
        for (uint32_t i = 0u; i < cols; ++i) {
            const T u = static_cast<T>(i) / static_cast<T>(u_divs);
            const auto f = p_frame_fn(u, v, p_patch_id);
            mesh.positions.push_back(f.position);
            mesh.normals.push_back(f.normal);
            mesh.tangents.emplace_back(f.tangent_u.x, f.tangent_u.y, f.tangent_u.z, static_cast<T>(1));
            mesh.uvs.emplace_back(u, v);
            mesh.vertex_patch_ids.push_back(p_patch_id);
            mesh.vertex_ring_indices.push_back(j);
            mesh.vertex_min_lod_levels.push_back(p_lod_level);
        }
    }

    const size_t qcount = static_cast<size_t>(u_divs) * v_divs;
    mesh.quads.reserve(qcount);
    mesh.quad_patch_ids.reserve(qcount);
    for (uint32_t j = 0u; j < v_divs; ++j) {
        for (uint32_t i = 0u; i < u_divs; ++i) {
            const uint32_t v00 = j * cols + i;
            const uint32_t v10 = j * cols + (i + 1u);
            const uint32_t v11 = (j + 1u) * cols + (i + 1u);
            const uint32_t v01 = (j + 1u) * cols + i;
            mesh.quads.emplace_back(v00, v10, v11, v01);
            mesh.quad_patch_ids.push_back(p_patch_id);
        }
    }
    return mesh;
}

template <FloatingPointScalar T>
glm::vec<3, T> rotate_around_axis(
    const glm::vec<3, T> &p_vec,
    const glm::vec<3, T> &p_axis_unit,
    T p_angle_rad
) noexcept {
    const T c = std::cos(p_angle_rad);
    const T s = std::sin(p_angle_rad);
    return p_vec * c + glm::cross(p_axis_unit, p_vec) * s + p_axis_unit * glm::dot(p_axis_unit, p_vec) * (static_cast<T>(1) - c);
}

} // namespace

// ============================================================================
// LoftSurface3D<T>
// ============================================================================

template <FloatingPointScalar T>
typename LoftSurface3D<T>::Vec3 LoftSurface3D<T>::sample_position(T p_u, T p_v) const {
    const size_t n = sections_.size();
    if (n == 0u) return Vec3(static_cast<T>(0));

    const T u = std::clamp(p_u, static_cast<T>(0), static_cast<T>(1));
    const T v = std::clamp(p_v, static_cast<T>(0), static_cast<T>(1));

    std::vector<Vec3> col;
    col.reserve(n);
    for (const auto &sec : sections_) {
        col.push_back(sec.get_point_count() >= 2u ? sec.get_point(u, false) : Vec3(static_cast<T>(0)));
    }
    if (n == 1u) return col[0];

    const size_t seg_count = closed_v_ ? n : (n - 1u);
    const T scaled = v * static_cast<T>(seg_count);
    size_t idx = static_cast<size_t>(std::floor(scaled));
    if (idx >= seg_count) idx = seg_count - 1u;
    const T t = std::clamp(scaled - static_cast<T>(idx), static_cast<T>(0), static_cast<T>(1));

    const size_t i1 = idx % n;
    const size_t i2 = (idx + 1u) % n;

    if (ruled_linear_ || n == 2u) {
        return glm::mix(col[i1], col[i2], t);
    }

    const size_t i0 = closed_v_ ? ((i1 + n - 1u) % n) : (i1 > 0u ? (i1 - 1u) : 0u);
    const size_t i3 = closed_v_ ? ((i2 + 1u) % n) : (i2 + 1u < n ? (i2 + 1u) : (n - 1u));

    const T t2 = t * t;
    const T t3 = t2 * t;
    return static_cast<T>(0.5) * (
        (static_cast<T>(2) * col[i1]) +
        (-col[i0] + col[i2]) * t +
        (static_cast<T>(2) * col[i0] - static_cast<T>(5) * col[i1] + static_cast<T>(4) * col[i2] - col[i3]) * t2 +
        (-col[i0] + static_cast<T>(3) * col[i1] - static_cast<T>(3) * col[i2] + col[i3]) * t3
    );
}

template <FloatingPointScalar T>
typename LoftSurface3D<T>::Frame LoftSurface3D<T>::sample_frame(T p_u, T p_v, uint32_t p_patch_id) const {
    return sample_frame_fd([this](T u, T v) { return sample_position(u, v); }, p_u, p_v, p_patch_id);
}

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> LoftSurface3D<T>::tessellate_quad_mesh(
    uint32_t p_base_u_divs,
    uint32_t p_base_v_divs,
    uint8_t p_lod_level,
    uint32_t p_patch_id
) const {
    if (!is_valid()) return SurfaceQuadMesh3D<T>{};
    return tessellate_parametric_grid<T>(
        [this](T u, T v, uint32_t pid) { return sample_frame(u, v, pid); },
        p_base_u_divs, p_base_v_divs, p_lod_level, p_patch_id
    );
}

// ============================================================================
// RevolveSurface3D<T>
// ============================================================================

template <FloatingPointScalar T>
void RevolveSurface3D<T>::set_axis(const Vec3 &p_origin, const Vec3 &p_direction) noexcept {
    axis_origin_ = p_origin;
    const T len = glm::length(p_direction);
    axis_direction_ = (len > static_cast<T>(1e-6))
        ? (p_direction / len)
        : Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
}

template <FloatingPointScalar T>
typename RevolveSurface3D<T>::Vec3 RevolveSurface3D<T>::sample_position(T p_u, T p_v) const {
    if (!is_valid()) return Vec3(static_cast<T>(0));
    const T u = std::clamp(p_u, static_cast<T>(0), static_cast<T>(1));
    const T v = std::clamp(p_v, static_cast<T>(0), static_cast<T>(1));

    const Vec3 prof_pt = profile_.get_point(v, false);
    const T angle      = start_angle_rad_ + u * sweep_angle_rad_;
    const Vec3 rel     = prof_pt - axis_origin_;
    const Vec3 rotated = rotate_around_axis(rel, axis_direction_, angle);
    const T turns      = (u * sweep_angle_rad_) / static_cast<T>(6.28318530717958647692);
    return axis_origin_ + rotated + axis_direction_ * (helical_pitch_ * turns);
}

template <FloatingPointScalar T>
typename RevolveSurface3D<T>::Frame RevolveSurface3D<T>::sample_frame(T p_u, T p_v, uint32_t p_patch_id) const {
    return sample_frame_fd([this](T u, T v) { return sample_position(u, v); }, p_u, p_v, p_patch_id);
}

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> RevolveSurface3D<T>::tessellate_quad_mesh(
    uint32_t p_base_u_divs,
    uint32_t p_base_v_divs,
    uint8_t p_lod_level,
    uint32_t p_patch_id
) const {
    if (!is_valid()) return SurfaceQuadMesh3D<T>{};
    return tessellate_parametric_grid<T>(
        [this](T u, T v, uint32_t pid) { return sample_frame(u, v, pid); },
        p_base_u_divs, p_base_v_divs, p_lod_level, p_patch_id
    );
}

// ============================================================================
// BirailSweepSurface3D<T>
// ============================================================================

template <FloatingPointScalar T>
typename BirailSweepSurface3D<T>::Vec3 BirailSweepSurface3D<T>::sample_position(T p_u, T p_v) const {
    if (!is_valid()) return Vec3(static_cast<T>(0));
    const T u = std::clamp(p_u, static_cast<T>(0), static_cast<T>(1));
    const T v = std::clamp(p_v, static_cast<T>(0), static_cast<T>(1));

    const Vec3 pa = rail_a_.get_point(v, false);
    const Vec3 pb = rail_b_.get_point(v, false);
    const Vec3 ta = rail_a_.get_tangent(v, false);
    const Vec3 tb = rail_b_.get_tangent(v, false);

    const Vec3 span_vec = pb - pa;
    const T span_len    = glm::length(span_vec);
    const Vec3 axis_x   = (span_len > static_cast<T>(1e-6)) ? (span_vec / span_len) : Vec3(static_cast<T>(1), static_cast<T>(0), static_cast<T>(0));

    Vec3 avg_tang = ta + tb;
    if (glm::length(avg_tang) < static_cast<T>(1e-6)) {
        avg_tang = Vec3(static_cast<T>(0), static_cast<T>(0), static_cast<T>(1));
    } else {
        avg_tang = glm::normalize(avg_tang);
    }

    Vec3 axis_y = glm::cross(avg_tang, axis_x);
    if (glm::length(axis_y) < static_cast<T>(1e-6)) {
        axis_y = Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));
    } else {
        axis_y = glm::normalize(axis_y);
    }
    const Vec3 axis_z = glm::normalize(glm::cross(axis_x, axis_y));

    const Vec3 prof_p0  = profile_.get_point(static_cast<T>(0), false);
    const Vec3 prof_p1  = profile_.get_point(static_cast<T>(1), false);
    const Vec3 prof_pt  = profile_.get_point(u, false);
    const Vec3 base_lin = glm::mix(prof_p0, prof_p1, u);
    const Vec3 dev      = prof_pt - base_lin;

    const T prof_span   = std::max(static_cast<T>(1e-4), glm::length(prof_p1 - prof_p0));
    const T height_mult = maintain_height_scale_ ? (span_len / prof_span) : static_cast<T>(1);

    return glm::mix(pa, pb, u) +
           axis_y * (dev.y * height_mult) +
           axis_z * (dev.z * height_mult);
}

template <FloatingPointScalar T>
typename BirailSweepSurface3D<T>::Frame BirailSweepSurface3D<T>::sample_frame(T p_u, T p_v, uint32_t p_patch_id) const {
    return sample_frame_fd([this](T u, T v) { return sample_position(u, v); }, p_u, p_v, p_patch_id);
}

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> BirailSweepSurface3D<T>::tessellate_quad_mesh(
    uint32_t p_base_u_divs,
    uint32_t p_base_v_divs,
    uint8_t p_lod_level,
    uint32_t p_patch_id
) const {
    if (!is_valid()) return SurfaceQuadMesh3D<T>{};
    return tessellate_parametric_grid<T>(
        [this](T u, T v, uint32_t pid) { return sample_frame(u, v, pid); },
        p_base_u_divs, p_base_v_divs, p_lod_level, p_patch_id
    );
}

template class LoftSurface3D<float>;
template class LoftSurface3D<double>;
template class RevolveSurface3D<float>;
template class RevolveSurface3D<double>;
template class BirailSweepSurface3D<float>;
template class BirailSweepSurface3D<double>;

} // namespace ideam::core

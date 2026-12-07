#include "core/splines/spline_cage_3d.h"

#include <algorithm>
#include <cmath>

namespace ideam::core {

namespace {

template <FloatingPointScalar T>
constexpr T kCagePi = static_cast<T>(3.14159265358979323846);

template <FloatingPointScalar T>
constexpr T kCageTwoPi = static_cast<T>(6.28318530717958647692);

template <FloatingPointScalar T>
glm::vec<3, T> eval_catmull_rom_periodic(
    const std::vector<glm::vec<3, T>> &p_ring,
    T p_u
) {
    const size_t n = p_ring.size();
    if (n == 0u) return glm::vec<3, T>(static_cast<T>(0));
    if (n == 1u) return p_ring[0];

    T u_wrapped = p_u - std::floor(p_u);
    if (u_wrapped < static_cast<T>(0)) u_wrapped += static_cast<T>(1);

    const T scaled = u_wrapped * static_cast<T>(n);
    const size_t i1 = static_cast<size_t>(std::floor(scaled)) % n;
    const T t = scaled - std::floor(scaled);

    if (n == 2u) {
        // Smooth cosine blend for 2-meridian cages
        const T w = static_cast<T>(0.5) - static_cast<T>(0.5) * std::cos(t * kCagePi<T>);
        return glm::mix(p_ring[i1], p_ring[(i1 + 1u) % 2u], w);
    }

    const size_t i0 = (i1 + n - 1u) % n;
    const size_t i2 = (i1 + 1u) % n;
    const size_t i3 = (i1 + 2u) % n;

    const auto &p0 = p_ring[i0];
    const auto &p1 = p_ring[i1];
    const auto &p2 = p_ring[i2];
    const auto &p3 = p_ring[i3];

    const T t2 = t * t;
    const T t3 = t2 * t;

    return static_cast<T>(0.5) * (
        (static_cast<T>(2) * p1) +
        (-p0 + p2) * t +
        (static_cast<T>(2) * p0 - static_cast<T>(5) * p1 + static_cast<T>(4) * p2 - p3) * t2 +
        (-p0 + static_cast<T>(3) * p1 - static_cast<T>(3) * p2 + p3) * t3
    );
}

} // namespace

template <FloatingPointScalar T>
void SplineCageVolume3D<T>::clear() {
    meridians_.clear();
    latitudes_.clear();
    latitude_v_params_.clear();
    junction_pins_.clear();
}

template <FloatingPointScalar T>
uint32_t SplineCageVolume3D<T>::add_meridian(const Spline3D<T> &p_spline) {
    meridians_.push_back(p_spline);
    return static_cast<uint32_t>(meridians_.size() - 1u);
}

template <FloatingPointScalar T>
uint32_t SplineCageVolume3D<T>::add_latitude(const Spline3D<T> &p_spline, T p_v_param) {
    latitudes_.push_back(p_spline);
    latitude_v_params_.push_back(std::clamp(p_v_param, static_cast<T>(0.02), static_cast<T>(0.98)));
    return static_cast<uint32_t>(latitudes_.size() - 1u);
}

template <FloatingPointScalar T>
void SplineCageVolume3D<T>::rebuild_junction_pins(T p_tolerance) {
    junction_pins_.clear();
    const T tol_sq = std::max(static_cast<T>(1e-10), p_tolerance * p_tolerance);

    struct Entry {
        CageSplinePointRef ref;
        Vec3 pos;
        bool grouped = false;
    };

    std::vector<Entry> all_pts;
    for (uint32_t m = 0u; m < meridians_.size(); ++m) {
        const auto &pts = meridians_[m].get_points();
        for (uint32_t p = 0u; p < pts.size(); ++p) {
            all_pts.push_back(Entry{CageSplinePointRef{CageSplineFamily::MERIDIAN, m, p}, pts[p].point, false});
        }
    }
    for (uint32_t l = 0u; l < latitudes_.size(); ++l) {
        const auto &pts = latitudes_[l].get_points();
        for (uint32_t p = 0u; p < pts.size(); ++p) {
            all_pts.push_back(Entry{CageSplinePointRef{CageSplineFamily::LATITUDE, l, p}, pts[p].point, false});
        }
    }

    for (size_t i = 0u; i < all_pts.size(); ++i) {
        if (all_pts[i].grouped) continue;
        CageJunctionPin pin;
        pin.members.push_back(all_pts[i].ref);
        all_pts[i].grouped = true;

        for (size_t j = i + 1u; j < all_pts.size(); ++j) {
            if (all_pts[j].grouped) continue;
            const Vec3 diff = all_pts[j].pos - all_pts[i].pos;
            if (glm::dot(diff, diff) <= tol_sq) {
                pin.members.push_back(all_pts[j].ref);
                all_pts[j].grouped = true;
            }
        }
        if (pin.members.size() >= 2u) {
            junction_pins_.push_back(std::move(pin));
        }
    }
}

template <FloatingPointScalar T>
bool SplineCageVolume3D<T>::is_canonical_point(const CageSplinePointRef &p_ref) const noexcept {
    for (const auto &pin : junction_pins_) {
        for (size_t i = 0u; i < pin.members.size(); ++i) {
            if (pin.members[i] == p_ref) {
                return i == 0u;
            }
        }
    }
    return true;
}

template <FloatingPointScalar T>
void SplineCageVolume3D<T>::_apply_pin_group(const CageSplinePointRef &p_ref, const Vec3 &p_pos) {
    auto apply_single = [&](const CageSplinePointRef &r) {
        if (r.family == CageSplineFamily::MERIDIAN) {
            if (r.spline_index < meridians_.size() && r.point_index < meridians_[r.spline_index].get_point_count()) {
                meridians_[r.spline_index].set_point_position(r.point_index, p_pos);
            }
        } else {
            if (r.spline_index < latitudes_.size() && r.point_index < latitudes_[r.spline_index].get_point_count()) {
                latitudes_[r.spline_index].set_point_position(r.point_index, p_pos);
            }
        }
    };

    for (const auto &pin : junction_pins_) {
        bool found = false;
        for (const auto &m : pin.members) {
            if (m == p_ref) {
                found = true;
                break;
            }
        }
        if (found) {
            for (const auto &m : pin.members) {
                apply_single(m);
            }
            return;
        }
    }
    apply_single(p_ref);
}

template <FloatingPointScalar T>
bool SplineCageVolume3D<T>::_find_mirror_partner(
    const CageSplinePointRef &p_ref,
    const Vec3 &p_before_pos,
    CageSplinePointRef &r_partner
) const noexcept {
    const Vec3 mirrored_target(-p_before_pos.x, p_before_pos.y, p_before_pos.z);
    T best_dist_sq = static_cast<T>(1e-2); // 10 cm search radius in cage-local space
    bool found = false;

    auto scan_list = [&](CageSplineFamily fam, const std::vector<Spline3D<T>> &list) {
        for (uint32_t s = 0u; s < list.size(); ++s) {
            const auto &pts = list[s].get_points();
            for (uint32_t p = 0u; p < pts.size(); ++p) {
                const CageSplinePointRef cand{fam, s, p};
                if (cand == p_ref) continue;
                const Vec3 d = pts[p].point - mirrored_target;
                const T d2 = glm::dot(d, d);
                if (d2 < best_dist_sq) {
                    best_dist_sq = d2;
                    r_partner = cand;
                    found = true;
                }
            }
        }
    };

    if (p_ref.family == CageSplineFamily::MERIDIAN) {
        scan_list(CageSplineFamily::MERIDIAN, meridians_);
        if (!found) scan_list(CageSplineFamily::LATITUDE, latitudes_);
    } else {
        scan_list(CageSplineFamily::LATITUDE, latitudes_);
        if (!found) scan_list(CageSplineFamily::MERIDIAN, meridians_);
    }
    return found;
}

template <FloatingPointScalar T>
void SplineCageVolume3D<T>::propagate_point_edit(
    const CageSplinePointRef &p_ref,
    const Vec3 &p_new_pos,
    bool p_apply_symmetry
) {
    Vec3 prev_pos = p_new_pos;
    if (p_ref.family == CageSplineFamily::MERIDIAN) {
        if (p_ref.spline_index < meridians_.size() && p_ref.point_index < meridians_[p_ref.spline_index].get_point_count()) {
            prev_pos = meridians_[p_ref.spline_index].get_point_position(p_ref.point_index);
        }
    } else {
        if (p_ref.spline_index < latitudes_.size() && p_ref.point_index < latitudes_[p_ref.spline_index].get_point_count()) {
            prev_pos = latitudes_[p_ref.spline_index].get_point_position(p_ref.point_index);
        }
    }

    Vec3 applied_pos = p_new_pos;
    CageSplinePointRef mirror_partner{};
    bool has_mirror = false;

    if (p_apply_symmetry && bilateral_symmetry_) {
        if (std::abs(prev_pos.x) < static_cast<T>(1e-3)) {
            // Keep midline points (sagittal profile / poles) locked to X = 0
            applied_pos.x = static_cast<T>(0);
        } else {
            has_mirror = _find_mirror_partner(p_ref, prev_pos, mirror_partner);
        }
    }

    _apply_pin_group(p_ref, applied_pos);

    if (has_mirror) {
        const Vec3 mirrored_new(-applied_pos.x, applied_pos.y, applied_pos.z);
        _apply_pin_group(mirror_partner, mirrored_new);
    }
}

template <FloatingPointScalar T>
typename SplineCageVolume3D<T>::Vec3 SplineCageVolume3D<T>::_eval_meridian_loft(T p_u, T p_v) const {
    const size_t m_count = meridians_.size();
    if (m_count == 0u) return Vec3(static_cast<T>(0));

    std::vector<Vec3> ring;
    ring.reserve(m_count);
    for (const auto &m : meridians_) {
        if (m.get_point_count() >= 2u) {
            ring.push_back(m.get_point(p_v, false));
        } else if (m.get_point_count() == 1u) {
            ring.push_back(m.get_point_position(0u));
        } else {
            ring.push_back(Vec3(static_cast<T>(0)));
        }
    }
    return eval_catmull_rom_periodic(ring, p_u);
}

template <FloatingPointScalar T>
typename SplineCageVolume3D<T>::Vec3 SplineCageVolume3D<T>::sample_position(T p_u, T p_v) const {
    if (meridians_.empty()) {
        return Vec3(static_cast<T>(0));
    }

    const T v = std::clamp(p_v, static_cast<T>(0), static_cast<T>(1));
    T u = p_u - std::floor(p_u);
    if (u < static_cast<T>(0)) u += static_cast<T>(1);

    const Vec3 base_pos = _eval_meridian_loft(u, v);
    if (latitudes_.empty()) {
        return base_pos;
    }

    // Gordon-style transfinite correction blending latitude ribs smoothly with zero pole distortion
    const T pole_fade = std::sin(v * kCagePi<T>);
    if (pole_fade <= static_cast<T>(1e-5)) {
        return base_pos;
    }

    Vec3 delta_accum(static_cast<T>(0));
    const size_t lat_count = std::min(latitudes_.size(), latitude_v_params_.size());
    const T sigma = static_cast<T>(0.42) / static_cast<T>(std::max<size_t>(1u, lat_count));

    for (size_t k = 0u; k < lat_count; ++k) {
        if (latitudes_[k].get_point_count() < 2u) continue;
        const T vk = latitude_v_params_[k];
        const T dv = (v - vk) / std::max(static_cast<T>(0.05), sigma);
        const T w = std::exp(static_cast<T>(-0.5) * dv * dv) * pole_fade;
        if (w <= static_cast<T>(1e-5)) continue;

        const Vec3 lat_pt  = latitudes_[k].get_point(u, false);
        const Vec3 loft_vk = _eval_meridian_loft(u, vk);
        delta_accum += (lat_pt - loft_vk) * w;
    }

    return base_pos + delta_accum;
}

template <FloatingPointScalar T>
typename SplineCageVolume3D<T>::Frame SplineCageVolume3D<T>::sample_frame(
    T p_u,
    T p_v,
    uint32_t p_patch_id
) const {
    const T u = std::clamp(p_u, static_cast<T>(0), static_cast<T>(1));
    const T v = std::clamp(p_v, static_cast<T>(0), static_cast<T>(1));
    constexpr T kH = static_cast<T>(1e-3);

    const Vec3 pos = sample_position(u, v);
    const T v0 = std::max(static_cast<T>(0), v - kH);
    const T v1 = std::min(static_cast<T>(1), v + kH);

    const Vec3 du = (sample_position(u + kH, v) - sample_position(u - kH, v)) / (static_cast<T>(2) * kH);
    const Vec3 dv = (v1 > v0)
        ? (sample_position(u, v1) - sample_position(u, v0)) / (v1 - v0)
        : Vec3(static_cast<T>(0), static_cast<T>(1), static_cast<T>(0));

    return make_surface_frame_from_partials(pos, du, dv, u, v, p_patch_id);
}

template <FloatingPointScalar T>
SurfaceQuadMesh3D<T> SplineCageVolume3D<T>::tessellate_quad_mesh(
    uint32_t p_u_subdivs,
    uint32_t p_v_subdivs,
    uint32_t p_patch_id
) const {
    SurfaceQuadMesh3D<T> mesh;
    if (!is_valid()) return mesh;

    const uint32_t u_divs = std::clamp<uint32_t>(p_u_subdivs, 4u, 64u);
    const uint32_t v_divs = std::clamp<uint32_t>(p_v_subdivs, 4u, 64u);
    const uint32_t cols   = u_divs + 1u;
    const uint32_t rows   = v_divs + 1u;

    mesh.positions.reserve(cols * rows);
    mesh.normals.reserve(cols * rows);
    mesh.tangents.reserve(cols * rows);
    mesh.uvs.reserve(cols * rows);
    mesh.vertex_patch_ids.reserve(cols * rows);
    mesh.vertex_ring_indices.reserve(cols * rows);
    mesh.vertex_min_lod_levels.reserve(cols * rows);

    for (uint32_t j = 0u; j < rows; ++j) {
        const T v = static_cast<T>(j) / static_cast<T>(v_divs);
        for (uint32_t i = 0u; i < cols; ++i) {
            const T u = static_cast<T>(i) / static_cast<T>(u_divs);
            const Frame f = sample_frame(u, v, p_patch_id);
            mesh.positions.push_back(f.position);
            mesh.normals.push_back(f.normal);
            mesh.tangents.emplace_back(f.tangent_u.x, f.tangent_u.y, f.tangent_u.z, static_cast<T>(1));
            mesh.uvs.emplace_back(u, v);
            mesh.vertex_patch_ids.push_back(p_patch_id);
            mesh.vertex_ring_indices.push_back(j);
            mesh.vertex_min_lod_levels.push_back(0u);
        }
    }

    mesh.quads.reserve(u_divs * v_divs);
    mesh.quad_patch_ids.reserve(u_divs * v_divs);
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
void SplineCageVolume3D<T>::setup_from_surface_sampler(
    const std::function<Vec3(T p_u, T p_v)> &p_sampler,
    uint32_t p_meridians,
    uint32_t p_latitudes,
    uint32_t p_meridian_points
) {
    clear();
    if (!p_sampler) return;

    const uint32_t m_count = std::clamp<uint32_t>(p_meridians, 2u, 16u);
    const uint32_t l_count = std::clamp<uint32_t>(p_latitudes, 0u, 8u);
    const uint32_t m_pts   = std::clamp<uint32_t>(p_meridian_points, 3u, 16u);

    // 1. Build meridian splines from v = 0 (south pole) to v = 1 (north pole)
    for (uint32_t m = 0u; m < m_count; ++m) {
        const T u = static_cast<T>(m) / static_cast<T>(m_count);
        Spline3D<T> spl;
        spl.set_default_curve_type(CurveType::CATMULL_ROM);
        spl.set_wrap(false);
        for (uint32_t p = 0u; p < m_pts; ++p) {
            const T v = static_cast<T>(p) / static_cast<T>(m_pts - 1u);
            spl.add_point(p_sampler(u, v), CurveType::CATMULL_ROM);
        }
        add_meridian(spl);
    }

    // 2. Build closed latitude rib splines aligned with meridian azimuths
    for (uint32_t l = 0u; l < l_count; ++l) {
        const T v_lat = static_cast<T>(l + 1u) / static_cast<T>(l_count + 1u);
        Spline3D<T> rib;
        rib.set_default_curve_type(CurveType::CATMULL_ROM);
        for (uint32_t m = 0u; m < m_count; ++m) {
            const T u = static_cast<T>(m) / static_cast<T>(m_count);
            rib.add_point(p_sampler(u, v_lat), CurveType::CATMULL_ROM);
        }
        rib.set_wrap(true);
        add_latitude(rib, v_lat);
    }

    rebuild_junction_pins();
}

template <FloatingPointScalar T>
void SplineCageVolume3D<T>::setup_ellipsoid_cage(
    const Vec3 &p_half_extents,
    T p_egg_taper,
    uint32_t p_meridians,
    uint32_t p_latitudes
) {
    const T clamped_taper = std::clamp(p_egg_taper, static_cast<T>(-0.55), static_cast<T>(0.55));
    setup_from_surface_sampler(
        [&](T u, T v) -> Vec3 {
            const T theta = u * kCageTwoPi<T>;
            const T phi   = (v - static_cast<T>(0.5)) * kCagePi<T>;
            const T ct = std::cos(theta);
            const T st = std::sin(theta);
            const T cp = std::cos(phi);
            const T sp = std::sin(phi);
            const T taper = static_cast<T>(1) + clamped_taper * sp;
            return Vec3(
                cp * ct * p_half_extents.x * taper,
                sp * p_half_extents.y,
                cp * st * p_half_extents.z * taper
            );
        },
        p_meridians,
        p_latitudes,
        5u
    );
}

// Explicit template instantiations for float & double
template class SplineCageVolume3D<float>;
template class SplineCageVolume3D<double>;

} // namespace ideam::core

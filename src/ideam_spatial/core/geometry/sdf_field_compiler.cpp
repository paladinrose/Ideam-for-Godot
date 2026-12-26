#include "core/geometry/sdf_field_compiler.h"

#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ideam::core {

namespace {

[[nodiscard]] inline uint8_t semantic_role_to_style_slot(uint32_t p_role_id) noexcept {
    // Map hierarchical category nibble (0x01..0x06) deterministically into compact style slots [0..7]
    const uint32_t cat = (p_role_id >> 24u) & 0xFFu;
    const uint32_t sub = (p_role_id >> 16u) & 0xFFu;
    return static_cast<uint8_t>((cat + sub) & 0x07u);
}

[[nodiscard]] inline float extract_uniform_scale_approx(const glm::mat4 &p_m) noexcept {
    const float sx = glm::length(glm::vec3(p_m[0]));
    const float sy = glm::length(glm::vec3(p_m[1]));
    const float sz = glm::length(glm::vec3(p_m[2]));
    return std::max(1.0e-4f, (sx + sy + sz) * (1.0f / 3.0f));
}

[[nodiscard]] inline glm::mat4 make_oriented_wall_transform(
    const glm::vec2 &p_start,
    const glm::vec2 &p_end,
    float p_base_y,
    float p_height,
    float &r_length
) noexcept {
    const glm::vec2 delta = p_end - p_start;
    r_length = std::max(0.01f, glm::length(delta));
    const glm::vec2 dir = delta / r_length;
    const glm::vec2 mid = (p_start + p_end) * 0.5f;

    glm::mat4 m(1.0f);
    m[0] = glm::vec4(dir.x, 0.0f, dir.y, 0.0f);   // Local X runs along wall segment
    m[1] = glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);     // Local Y runs vertically
    m[2] = glm::vec4(-dir.y, 0.0f, dir.x, 0.0f);  // Local Z runs along wall thickness normal
    m[3] = glm::vec4(mid.x, p_base_y + p_height * 0.5f, mid.y, 1.0f);
    return m;
}

} // namespace

void SDFFieldCompiler::clear() noexcept {
    stream_.clear();
    stack_depth_ = 0u;
}

void SDFFieldCompiler::_emit_primitive_and_combine(
    const SDFInstructionPOD &p_prim,
    SDFOpCode p_combine_op,
    float p_smooth_k,
    uint8_t p_style_slot,
    const glm::vec3 &p_bounds_min,
    const glm::vec3 &p_bounds_max,
    bool p_has_bounds
) {
    stream_.append_base_op(p_prim);
    ++stack_depth_;
    if (p_has_bounds) {
        stream_.expand_bounds(p_bounds_min, p_bounds_max);
    }
    if (stack_depth_ >= 2u && p_combine_op != SDFOpCode::NOP) {
        emit_combine(p_combine_op, p_smooth_k, p_style_slot);
    }
}

void SDFFieldCompiler::emit_circle_2d(
    const glm::vec2 &p_center,
    float p_radius,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    stream_.set_is_2d(true);
    const float r = std::max(0.0f, p_radius);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CIRCLE_2D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = r;
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(p_center.x - r, p_center.y - r, -0.5f),
        glm::vec3(p_center.x + r, p_center.y + r, 0.5f)
    );
}

void SDFFieldCompiler::emit_box_2d(
    const glm::vec2 &p_center,
    const glm::vec2 &p_half_extents,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    stream_.set_is_2d(true);
    const glm::vec2 h = glm::max(p_half_extents, glm::vec2(0.0f));
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_2D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = h.x;
    prim.p3 = h.y;
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(p_center - h, -0.5f),
        glm::vec3(p_center + h, 0.5f)
    );
}

void SDFFieldCompiler::emit_rounded_box_2d(
    const glm::vec2 &p_center,
    const glm::vec2 &p_half_extents,
    float p_rounding,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    stream_.set_is_2d(true);
    const glm::vec2 h = glm::max(p_half_extents, glm::vec2(0.0f));
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUNDED_BOX_2D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = h.x;
    prim.p3 = h.y;
    prim.p4 = std::max(0.0f, p_rounding);
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(p_center - h, -0.5f),
        glm::vec3(p_center + h, 0.5f)
    );
}

void SDFFieldCompiler::emit_segment_2d(
    const glm::vec2 &p_a,
    const glm::vec2 &p_b,
    float p_radius,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    stream_.set_is_2d(true);
    const float r = std::max(0.0f, p_radius);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_SEGMENT_2D, 0u, p_style_slot, 0u);
    prim.p0 = p_a.x;
    prim.p1 = p_a.y;
    prim.p2 = p_b.x;
    prim.p3 = p_b.y;
    prim.p4 = r;
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(glm::min(p_a, p_b) - glm::vec2(r), -0.5f),
        glm::vec3(glm::max(p_a, p_b) + glm::vec2(r), 0.5f)
    );
}

void SDFFieldCompiler::emit_polygon_2d(
    std::span<const glm::vec2> p_points,
    float p_rounding,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    if (p_points.size() < 3u) {
        return;
    }
    stream_.set_is_2d(true);
    glm::vec2 bmin = p_points[0];
    glm::vec2 bmax = p_points[0];
    const uint32_t start_idx = static_cast<uint32_t>(stream_.payload_count());
    for (size_t i = 0; i < p_points.size(); i += 2u) {
        const glm::vec2 a = p_points[i];
        bmin = glm::min(bmin, a);
        bmax = glm::max(bmax, a);
        const glm::vec2 b = (i + 1u < p_points.size()) ? p_points[i + 1u] : glm::vec2(0.0f);
        if (i + 1u < p_points.size()) {
            bmin = glm::min(bmin, b);
            bmax = glm::max(bmax, b);
        }
        stream_.append_payload({a.x, a.y, b.x, b.y});
    }
    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_POLYGON_2D_REF, 0u, p_style_slot, 0u);
    prim.payload_index = start_idx;
    prim.p0            = static_cast<float>(p_points.size());
    prim.p1            = std::max(0.0f, p_rounding);
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(bmin - glm::vec2(p_rounding), -0.5f),
        glm::vec3(bmax + glm::vec2(p_rounding), 0.5f)
    );
}

void SDFFieldCompiler::emit_chladni_2d(
    float p_mode_n,
    float p_mode_m,
    float p_amp_a,
    float p_amp_b,
    float p_scale,
    uint8_t p_style_slot
) {
    stream_.set_is_2d(true);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CHLADNI_2D, 0u, p_style_slot, 0u);
    prim.p0 = p_mode_n;
    prim.p1 = p_mode_m;
    prim.p2 = p_amp_a;
    prim.p3 = p_amp_b;
    prim.p4 = p_scale;
    _emit_primitive_and_combine(prim, SDFOpCode::OP_UNION, 0.0f, p_style_slot, glm::vec3(-1.0f), glm::vec3(1.0f), false);
}

void SDFFieldCompiler::emit_sphere_3d(
    const glm::vec3 &p_center,
    float p_radius,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const float r = std::max(0.0f, p_radius);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_SPHERE_3D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = r;
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        p_center - glm::vec3(r),
        p_center + glm::vec3(r)
    );
}

void SDFFieldCompiler::emit_box_3d(
    const glm::vec3 &p_center,
    const glm::vec3 &p_half_extents,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const glm::vec3 h = glm::max(p_half_extents, glm::vec3(0.0f));
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_3D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = h.x;
    prim.p4 = h.y;
    prim.p5 = h.z;
    _emit_primitive_and_combine(prim, p_combine, p_smooth_k, p_style_slot, p_center - h, p_center + h);
}

void SDFFieldCompiler::emit_rounded_box_3d(
    const glm::vec3 &p_center,
    const glm::vec3 &p_half_extents,
    float p_rounding,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const glm::vec3 h = glm::max(p_half_extents, glm::vec3(0.0f));
    const float r = std::max(0.0f, p_rounding);
    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUNDED_BOX_3D, 0u, p_style_slot, 0u);
    prim.payload_index = stream_.append_payload({r, 0.0f, 0.0f, 0.0f});
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = h.x;
    prim.p4 = h.y;
    prim.p5 = h.z;
    _emit_primitive_and_combine(prim, p_combine, p_smooth_k, p_style_slot, p_center - h, p_center + h);
}

void SDFFieldCompiler::emit_capsule_3d(
    const glm::vec3 &p_a,
    const glm::vec3 &p_b,
    float p_radius,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const float r = std::max(0.0f, p_radius);
    const std::array<SDFPayloadVec4POD, 2> pts = {{
        {p_a.x, p_a.y, p_a.z, r},
        {p_b.x, p_b.y, p_b.z, r}
    }};
    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CAPSULE_3D, 0u, p_style_slot, 0u);
    prim.payload_index = stream_.append_payloads(pts);
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::min(p_a, p_b) - glm::vec3(r),
        glm::max(p_a, p_b) + glm::vec3(r)
    );
}

void SDFFieldCompiler::emit_torus_3d(
    const glm::vec3 &p_center,
    float p_major_radius,
    float p_minor_radius,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const float R = std::max(0.0f, p_major_radius);
    const float r = std::max(0.0f, p_minor_radius);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_TORUS_3D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = R;
    prim.p4 = r;
    const glm::vec3 ext(R + r, r, R + r);
    _emit_primitive_and_combine(prim, p_combine, p_smooth_k, p_style_slot, p_center - ext, p_center + ext);
}

void SDFFieldCompiler::emit_cylinder_3d(
    const glm::vec3 &p_center,
    float p_radius,
    float p_half_height,
    float p_rounding,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const float r = std::max(0.0f, p_radius);
    const float hh = std::max(0.0f, p_half_height);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CYLINDER_3D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = r;
    prim.p4 = hh;
    prim.p5 = std::max(0.0f, p_rounding);
    const glm::vec3 ext(r, hh, r);
    _emit_primitive_and_combine(prim, p_combine, p_smooth_k, p_style_slot, p_center - ext, p_center + ext);
}

void SDFFieldCompiler::emit_round_cone_3d(
    const glm::vec3 &p_a,
    const glm::vec3 &p_b,
    float p_r1,
    float p_r2,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const float r1 = std::max(0.0f, p_r1);
    const float r2 = std::max(0.0f, p_r2);
    const std::array<SDFPayloadVec4POD, 2> pts = {{
        {p_a.x, p_a.y, p_a.z, r1},
        {p_b.x, p_b.y, p_b.z, r2}
    }};
    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUND_CONE_3D, 0u, p_style_slot, 0u);
    prim.payload_index = stream_.append_payloads(pts);
    const float rmax = std::max(r1, r2);
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::min(p_a, p_b) - glm::vec3(rmax),
        glm::max(p_a, p_b) + glm::vec3(rmax)
    );
}

void SDFFieldCompiler::emit_ellipsoid_3d(
    const glm::vec3 &p_center,
    const glm::vec3 &p_radii,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const glm::vec3 r = glm::max(p_radii, glm::vec3(1.0e-4f));
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = r.x;
    prim.p4 = r.y;
    prim.p5 = r.z;
    _emit_primitive_and_combine(prim, p_combine, p_smooth_k, p_style_slot, p_center - r, p_center + r);
}

void SDFFieldCompiler::emit_half_space_3d(
    const glm::vec3 &p_normal,
    float p_offset,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    const float len = glm::length(p_normal);
    const glm::vec3 n = (len > 1.0e-6f) ? (p_normal / len) : glm::vec3(0.0f, 1.0f, 0.0f);
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_HALF_SPACE_3D, 0u, p_style_slot, 0u);
    prim.p0 = n.x;
    prim.p1 = n.y;
    prim.p2 = n.z;
    prim.p3 = p_offset;
    _emit_primitive_and_combine(prim, p_combine, p_smooth_k, p_style_slot, glm::vec3(0.0f), glm::vec3(0.0f), false);
}

void SDFFieldCompiler::emit_combine(SDFOpCode p_op, float p_smooth_k, uint8_t p_style_slot) {
    SDFInstructionPOD comb;
    comb.header = SDFInstructionPOD::pack_header(p_op, 0u, p_style_slot, 0u);
    comb.p0     = std::max(0.0f, p_smooth_k);
    stream_.append_base_op(comb);
    if (stack_depth_ >= 2u) {
        --stack_depth_;
    }
}

void SDFFieldCompiler::emit_onion(float p_thickness, uint8_t p_style_slot) {
    if (stack_depth_ == 0u) {
        return;
    }
    const float t = std::max(0.001f, p_thickness);
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_ONION, 0u, p_style_slot, 0u);
    op.p0     = t;
    stream_.append_base_op(op);
    if (stream_.has_bounds()) {
        stream_.expand_bounds(stream_.bounds_min() - glm::vec3(t), stream_.bounds_max() + glm::vec3(t));
    }
}

void SDFFieldCompiler::emit_round(float p_radius, uint8_t p_style_slot) {
    if (stack_depth_ == 0u) {
        return;
    }
    const float r = std::max(0.0f, p_radius);
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_ROUND, 0u, p_style_slot, 0u);
    op.p0     = r;
    stream_.append_base_op(op);
    if (stream_.has_bounds() && r > 0.0f) {
        stream_.expand_bounds(stream_.bounds_min() - glm::vec3(r), stream_.bounds_max() + glm::vec3(r));
    }
}

void SDFFieldCompiler::emit_domain_transform_push(const glm::mat4 &p_local_to_world) {
    const float det = glm::determinant(p_local_to_world);
    const glm::mat4 inv = (std::abs(det) > 1.0e-8f) ? glm::inverse(p_local_to_world) : glm::mat4(1.0f);
    const float scale = extract_uniform_scale_approx(p_local_to_world);
    // GLM is column-major: row i is (inv[0][i], inv[1][i], inv[2][i], inv[3][i])
    const std::array<SDFPayloadVec4POD, 3> rows = {{
        {inv[0][0], inv[1][0], inv[2][0], inv[3][0]},
        {inv[0][1], inv[1][1], inv[2][1], inv[3][1]},
        {inv[0][2], inv[1][2], inv[2][2], inv[3][2]}
    }};
    SDFInstructionPOD op;
    op.header        = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_PUSH_TRANSFORM, 0u, 0u, 0u);
    op.payload_index = stream_.append_payloads(rows);
    op.p0            = scale;
    stream_.append_base_op(op);
}

void SDFFieldCompiler::emit_domain_repeat_2d(const glm::vec2 &p_period, bool p_xz_plane) {
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_REPEAT_2D, 0u, 0u, p_xz_plane ? 1u : 0u);
    op.p0 = p_period.x;
    op.p1 = p_period.y;
    stream_.append_base_op(op);
}

void SDFFieldCompiler::emit_domain_repeat_3d(const glm::vec3 &p_period) {
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_REPEAT_3D, 0u, 0u, 0u);
    op.p0 = p_period.x;
    op.p1 = p_period.y;
    op.p2 = p_period.z;
    stream_.append_base_op(op);
}

void SDFFieldCompiler::emit_domain_mirror(bool p_x, bool p_y, bool p_z, const glm::vec3 &p_origin) {
    uint8_t mask = 0u;
    if (p_x) mask |= 1u;
    if (p_y) mask |= 2u;
    if (p_z) mask |= 4u;
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_MIRROR, 0u, 0u, mask);
    op.p0 = p_origin.x;
    op.p1 = p_origin.y;
    op.p2 = p_origin.z;
    stream_.append_base_op(op);
}

void SDFFieldCompiler::emit_domain_revolve(
    float p_radial_offset,
    uint8_t p_axis,
    float p_flute_count,
    float p_flute_depth
) {
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_REVOLVE, 0u, 0u, static_cast<uint8_t>(std::min<uint8_t>(p_axis, 2u)));
    op.p0 = p_radial_offset;
    op.p1 = std::max(0.0f, p_flute_count);
    op.p2 = p_flute_depth;
    stream_.append_base_op(op);
}

void SDFFieldCompiler::emit_domain_pop() {
    SDFInstructionPOD op;
    op.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_POP, 0u, 0u, 0u);
    stream_.append_base_op(op);
}

namespace {

template <typename VecT>
[[nodiscard]] std::vector<VecT> resample_profile_capped(std::span<const VecT> p_in, size_t p_max_count) {
    std::vector<VecT> out;
    if (p_in.empty() || p_max_count == 0u) {
        return out;
    }
    if (p_in.size() <= p_max_count) {
        out.assign(p_in.begin(), p_in.end());
        return out;
    }
    out.reserve(p_max_count);
    for (size_t i = 0; i < p_max_count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(p_max_count - 1u);
        const size_t idx = std::min<size_t>(
            p_in.size() - 1u,
            static_cast<size_t>(std::lround(t * static_cast<float>(p_in.size() - 1u)))
        );
        out.push_back(p_in[idx]);
    }
    return out;
}

[[nodiscard]] std::vector<glm::vec2> mirror_profile_for_solid(std::span<const glm::vec2> p_in) {
    const std::vector<glm::vec2> capped = resample_profile_capped(p_in, 32u);
    std::vector<glm::vec2> poly;
    poly.reserve(capped.size() * 2u);
    for (const glm::vec2 &p : capped) {
        poly.emplace_back(std::max(0.0f, p.x), p.y);
    }
    for (size_t i = capped.size(); i-- > 0u;) {
        const float r = std::max(0.0f, capped[i].x);
        if (r > 1.0e-4f) {
            poly.emplace_back(-r, capped[i].y);
        }
    }
    return poly;
}

void expand_revolved_bounds(
    SDFBytecodeStream &r_stream,
    uint8_t p_axis,
    float p_max_r,
    float p_min_h,
    float p_max_h
) noexcept {
    if (p_axis == 1u) {
        r_stream.expand_bounds(glm::vec3(p_min_h, -p_max_r, -p_max_r), glm::vec3(p_max_h, p_max_r, p_max_r));
    } else if (p_axis == 2u) {
        r_stream.expand_bounds(glm::vec3(-p_max_r, -p_max_r, p_min_h), glm::vec3(p_max_r, p_max_r, p_max_h));
    } else {
        r_stream.expand_bounds(glm::vec3(-p_max_r, p_min_h, -p_max_r), glm::vec3(p_max_r, p_max_h, p_max_r));
    }
}

} // namespace

void SDFFieldCompiler::emit_polyline_2d(
    std::span<const glm::vec2> p_points,
    float p_radius,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    if (p_points.size() < 2u) {
        return;
    }
    stream_.set_is_2d(true);
    const std::vector<glm::vec2> pts = resample_profile_capped(p_points, 64u);
    const float r = std::max(0.0f, p_radius);
    glm::vec2 bmin = pts[0];
    glm::vec2 bmax = pts[0];
    const uint32_t start_idx = static_cast<uint32_t>(stream_.payload_count());
    for (size_t i = 0; i < pts.size(); i += 2u) {
        const glm::vec2 a = pts[i];
        bmin = glm::min(bmin, a);
        bmax = glm::max(bmax, a);
        const glm::vec2 b = (i + 1u < pts.size()) ? pts[i + 1u] : glm::vec2(0.0f);
        if (i + 1u < pts.size()) {
            bmin = glm::min(bmin, b);
            bmax = glm::max(bmax, b);
        }
        stream_.append_payload({a.x, a.y, b.x, b.y});
    }
    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_POLYLINE_2D_REF, 0u, p_style_slot, 0u);
    prim.payload_index = start_idx;
    prim.p0            = static_cast<float>(pts.size());
    prim.p1            = r;
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(bmin - glm::vec2(r), -0.5f),
        glm::vec3(bmax + glm::vec2(r), 0.5f)
    );
}

void SDFFieldCompiler::emit_variable_polyline_2d(
    std::span<const glm::vec4> p_points_rz,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    if (p_points_rz.size() < 2u) {
        return;
    }
    stream_.set_is_2d(true);
    const std::vector<glm::vec4> pts = resample_profile_capped(p_points_rz, 64u);
    glm::vec2 bmin(pts[0].x, pts[0].y);
    glm::vec2 bmax = bmin;
    float max_r = 0.0f;
    const uint32_t start_idx = static_cast<uint32_t>(stream_.payload_count());
    for (const glm::vec4 &v : pts) {
        const float rad = std::max(0.0f, v.z);
        bmin = glm::min(bmin, glm::vec2(v.x, v.y));
        bmax = glm::max(bmax, glm::vec2(v.x, v.y));
        max_r = std::max(max_r, rad);
        stream_.append_payload({v.x, v.y, rad, v.w});
    }
    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_POLYLINE_2D_REF, 0u, p_style_slot, 1u);
    prim.payload_index = start_idx;
    prim.p0            = static_cast<float>(pts.size());
    prim.p1            = 0.0f;
    _emit_primitive_and_combine(
        prim, p_combine, p_smooth_k, p_style_slot,
        glm::vec3(bmin - glm::vec2(max_r), -0.5f),
        glm::vec3(bmax + glm::vec2(max_r), 0.5f)
    );
}

void SDFFieldCompiler::emit_lathe_profile_2d(
    std::span<const glm::vec2> p_profile,
    bool p_closed_solid,
    float p_wall_thickness,
    float p_radial_offset,
    uint8_t p_axis,
    float p_flute_count,
    float p_flute_depth,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    if (p_profile.size() < 2u) {
        return;
    }
    stream_.set_is_2d(false);
    const float wall = std::max(0.0f, p_wall_thickness);

    emit_domain_revolve(p_radial_offset, p_axis, p_flute_count, p_flute_depth);

    if (p_closed_solid) {
        const std::vector<glm::vec2> poly = mirror_profile_for_solid(p_profile);
        if (poly.size() >= 3u) {
            const uint32_t start_idx = static_cast<uint32_t>(stream_.payload_count());
            for (size_t i = 0; i < poly.size(); i += 2u) {
                const glm::vec2 a = poly[i];
                const glm::vec2 b = (i + 1u < poly.size()) ? poly[i + 1u] : glm::vec2(0.0f);
                stream_.append_payload({a.x, a.y, b.x, b.y});
            }
            SDFInstructionPOD prim;
            prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_POLYGON_2D_REF, 0u, p_style_slot, 0u);
            prim.payload_index = start_idx;
            prim.p0            = static_cast<float>(poly.size());
            prim.p1            = wall;
            stream_.append_base_op(prim);
            ++stack_depth_;
        }
    } else {
        const std::vector<glm::vec2> pts = resample_profile_capped(p_profile, 64u);
        const uint32_t start_idx = static_cast<uint32_t>(stream_.payload_count());
        for (size_t i = 0; i < pts.size(); i += 2u) {
            const glm::vec2 a = pts[i];
            const glm::vec2 b = (i + 1u < pts.size()) ? pts[i + 1u] : glm::vec2(0.0f);
            stream_.append_payload({a.x, a.y, b.x, b.y});
        }
        SDFInstructionPOD prim;
        prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_POLYLINE_2D_REF, 0u, p_style_slot, 0u);
        prim.payload_index = start_idx;
        prim.p0            = static_cast<float>(pts.size());
        prim.p1            = wall;
        stream_.append_base_op(prim);
        ++stack_depth_;
    }

    emit_domain_pop();

    if (stack_depth_ >= 2u && p_combine != SDFOpCode::NOP) {
        emit_combine(p_combine, p_smooth_k, p_style_slot);
    }

    float max_r = 0.0f;
    float min_h = p_profile[0].y;
    float max_h = p_profile[0].y;
    for (const glm::vec2 &p : p_profile) {
        max_r = std::max(max_r, std::abs(p.x) + p_radial_offset);
        min_h = std::min(min_h, p.y);
        max_h = std::max(max_h, p.y);
    }
    max_r += wall + std::abs(p_flute_depth);
    expand_revolved_bounds(stream_, static_cast<uint8_t>(std::min<uint8_t>(p_axis, 2u)), max_r, min_h - wall, max_h + wall);
}

void SDFFieldCompiler::emit_lathe_profile_variable(
    std::span<const glm::vec4> p_profile_rz,
    bool p_closed_solid,
    float p_fallback_thickness,
    float p_radial_offset,
    uint8_t p_axis,
    float p_flute_count,
    float p_flute_depth,
    uint8_t p_style_slot,
    SDFOpCode p_combine,
    float p_smooth_k
) {
    if (p_profile_rz.size() < 2u) {
        return;
    }
    stream_.set_is_2d(false);

    if (p_closed_solid) {
        std::vector<glm::vec2> prof2;
        prof2.reserve(p_profile_rz.size());
        for (const glm::vec4 &v : p_profile_rz) {
            prof2.emplace_back(v.x, v.y);
        }
        emit_lathe_profile_2d(
            prof2, true, p_fallback_thickness, p_radial_offset,
            p_axis, p_flute_count, p_flute_depth, p_style_slot, p_combine, p_smooth_k
        );
        return;
    }

    const std::vector<glm::vec4> pts = resample_profile_capped(p_profile_rz, 64u);
    emit_domain_revolve(p_radial_offset, p_axis, p_flute_count, p_flute_depth);

    const uint32_t start_idx = static_cast<uint32_t>(stream_.payload_count());
    float max_r = 0.0f;
    float max_w = 0.0f;
    float min_h = pts[0].y;
    float max_h = pts[0].y;
    for (const glm::vec4 &v : pts) {
        const float w = (v.z > 1.0e-4f) ? v.z : std::max(0.0f, p_fallback_thickness);
        stream_.append_payload({v.x, v.y, w, v.w});
        max_r = std::max(max_r, std::abs(v.x) + p_radial_offset);
        max_w = std::max(max_w, w);
        min_h = std::min(min_h, v.y);
        max_h = std::max(max_h, v.y);
    }

    SDFInstructionPOD prim;
    prim.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_POLYLINE_2D_REF, 0u, p_style_slot, 1u);
    prim.payload_index = start_idx;
    prim.p0            = static_cast<float>(pts.size());
    prim.p1            = 0.0f;
    stream_.append_base_op(prim);
    ++stack_depth_;

    emit_domain_pop();

    if (stack_depth_ >= 2u && p_combine != SDFOpCode::NOP) {
        emit_combine(p_combine, p_smooth_k, p_style_slot);
    }

    max_r += max_w + std::abs(p_flute_depth);
    expand_revolved_bounds(stream_, static_cast<uint8_t>(std::min<uint8_t>(p_axis, 2u)), max_r, min_h - max_w, max_h + max_w);
}

void SDFFieldCompiler::emit_vector_graphic(const VectorGraphicCore &p_graphic) {
    stream_.set_is_2d(true);
    const auto &payloads = p_graphic.payload_points();
    auto map_csg = [](VectorCSGMode m) -> SDFOpCode {
        switch (m) {
            case VectorCSGMode::UNION:              return SDFOpCode::OP_UNION;
            case VectorCSGMode::SUBTRACTION:        return SDFOpCode::OP_SUBTRACTION;
            case VectorCSGMode::INTERSECTION:       return SDFOpCode::OP_INTERSECTION;
            case VectorCSGMode::XOR:                return SDFOpCode::OP_XOR;
            case VectorCSGMode::SMOOTH_UNION:       return SDFOpCode::OP_SMOOTH_UNION;
            case VectorCSGMode::SMOOTH_SUBTRACTION: return SDFOpCode::OP_SMOOTH_SUBTRACTION;
            default:                                return SDFOpCode::OP_UNION;
        }
    };

    auto lower_op = [&](const VectorPathOpPod &vop) {
        const uint8_t slot = static_cast<uint8_t>(
            (vop.fill_style_slot() != kVectorStyleNone ? vop.fill_style_slot() : vop.stroke_style_slot()) & 0xFFu
        );
        const SDFOpCode comb = map_csg(vop.csg_mode());
        const float k = vop.smooth_k;
        switch (vop.op_type()) {
            case VectorPathOpType::PRIM_CIRCLE:
                emit_circle_2d(vop.p0, vop.p1.x, slot, comb, k);
                break;
            case VectorPathOpType::PRIM_RECT:
                emit_rounded_box_2d(vop.p0, vop.p1, vop.p2.x, slot, comb, k);
                break;
            case VectorPathOpType::PRIM_ELLIPSE:
                emit_circle_2d(vop.p0, 0.5f * (vop.p1.x + vop.p1.y), slot, comb, k);
                break;
            case VectorPathOpType::PRIM_LINE_SEGMENT:
                emit_segment_2d(vop.p0, vop.p1, std::max(0.005f, vop.stroke_width * 0.5f), slot, comb, k);
                break;
            case VectorPathOpType::PRIM_QUADRATIC_BEZ: {
                constexpr int kSteps = 8;
                glm::vec2 prev = vop.p0;
                const float r = std::max(0.005f, vop.stroke_width * 0.5f);
                for (int i = 1; i <= kSteps; ++i) {
                    const float t = static_cast<float>(i) / static_cast<float>(kSteps);
                    const float it = 1.0f - t;
                    const glm::vec2 cur = (it * it) * vop.p0 + (2.0f * it * t) * vop.p1 + (t * t) * vop.p2;
                    emit_segment_2d(prev, cur, r, slot, SDFOpCode::OP_UNION, 0.0f);
                    prev = cur;
                }
                break;
            }
            case VectorPathOpType::PRIM_CUBIC_BEZ: {
                constexpr int kSteps = 10;
                glm::vec2 prev = vop.p0;
                const float r = std::max(0.005f, vop.stroke_width * 0.5f);
                for (int i = 1; i <= kSteps; ++i) {
                    const float t = static_cast<float>(i) / static_cast<float>(kSteps);
                    const float it = 1.0f - t;
                    const glm::vec2 cur =
                        (it * it * it) * vop.p0 +
                        (3.0f * it * it * t) * vop.p1 +
                        (3.0f * it * t * t) * vop.p2 +
                        (t * t * t) * vop.p3;
                    emit_segment_2d(prev, cur, r, slot, SDFOpCode::OP_UNION, 0.0f);
                    prev = cur;
                }
                break;
            }
            case VectorPathOpType::PRIM_POLYGON_REF:
                if (vop.payload_count >= 3u &&
                    static_cast<size_t>(vop.payload_offset) + vop.payload_count <= payloads.size()) {
                    emit_polygon_2d(
                        std::span<const glm::vec2>(payloads.data() + vop.payload_offset, vop.payload_count),
                        0.0f, slot, comb, k
                    );
                }
                break;
            default:
                break;
        }
    };

    for (const VectorPathOpPod &op : p_graphic.base_ops()) {
        lower_op(op);
    }
    for (const VectorPathOpPod &op : p_graphic.overlay_ops()) {
        lower_op(op);
    }
}

void SDFFieldCompiler::emit_form_scaffold(const FormScaffoldCore &p_scaffold, float p_smooth_k) {
    const float k = std::max(0.0f, p_smooth_k);
    const SDFOpCode comb = (k > 1.0e-5f) ? SDFOpCode::OP_SMOOTH_UNION : SDFOpCode::OP_UNION;
    const auto &nodes = p_scaffold.nodes();

    for (const ScaffoldNodeEntry &node : nodes) {
        const glm::vec3 he = glm::max(node.evaluated_half_extents, glm::vec3(0.01f));
        const uint8_t style = semantic_role_to_style_slot(node.semantic_role_id);

        emit_domain_transform_push(node.world_transform);
        const uint32_t before = stack_depth_;

        switch (node.type) {
            case ScaffoldPrimitiveType::PRIMITIVE_SPHERE: {
                const float r = (he.x + he.y + he.z) * (1.0f / 3.0f);
                SDFInstructionPOD p;
                p.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_SPHERE_3D, 0u, style, 0u);
                p.p3 = r;
                stream_.append_base_op(p);
                ++stack_depth_;
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_SLICED_SPHERE: {
                const float r = std::max({he.x, he.y, he.z});
                SDFInstructionPOD sp;
                sp.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                sp.p3 = he.x; sp.p4 = he.y; sp.p5 = he.z;
                stream_.append_base_op(sp);
                ++stack_depth_;
                const float shave = std::clamp(node.side_shave_ratio, 0.35f, 1.0f) * r;
                SDFInstructionPOD mir;
                mir.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_MIRROR, 0u, style, 1u);
                stream_.append_base_op(mir);
                SDFInstructionPOD hs;
                hs.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_HALF_SPACE_3D, 0u, style, 0u);
                hs.p0 = 1.0f; hs.p3 = shave;
                stream_.append_base_op(hs);
                ++stack_depth_;
                emit_domain_pop();
                emit_combine(SDFOpCode::OP_INTERSECTION, 0.0f, style);
                if (node.jaw_drop_ratio > 0.05f) {
                    const float jaw_h = r * node.jaw_drop_ratio * 0.55f;
                    const float jaw_w = he.x * std::clamp(node.jaw_width_ratio, 0.3f, 1.0f);
                    SDFInstructionPOD jaw;
                    jaw.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_3D, 0u, style, 0u);
                    jaw.p1 = -he.y * 0.55f;
                    jaw.p2 = he.z * (0.35f + node.muzzle_length_ratio * 0.5f);
                    jaw.p3 = jaw_w;
                    jaw.p4 = jaw_h;
                    jaw.p5 = he.z * (0.45f + node.muzzle_length_ratio * 0.5f);
                    stream_.append_base_op(jaw);
                    ++stack_depth_;
                    emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.01f, k), style);
                }
                if (node.muzzle_length_ratio > 0.05f) {
                    const float mz_len = he.z * node.muzzle_length_ratio;
                    SDFInstructionPOD mz;
                    mz.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    mz.p1 = -he.y * 0.25f;
                    mz.p2 = he.z * 0.85f + mz_len * 0.4f;
                    mz.p3 = he.x * std::clamp(node.jaw_width_ratio * 0.7f, 0.2f, 0.85f);
                    mz.p4 = he.y * 0.32f;
                    mz.p5 = std::max(0.02f, mz_len * 0.65f);
                    stream_.append_base_op(mz);
                    ++stack_depth_;
                    emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.01f, k), style);
                }
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_EGG_ELLIPSOID: {
                if (std::abs(node.egg_taper) > 0.02f) {
                    const float t = std::clamp(node.egg_taper, -0.5f, 0.5f);
                    SDFInstructionPOD top_lobe;
                    top_lobe.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    top_lobe.p1 = he.y * 0.16f;
                    top_lobe.p3 = he.x * (1.0f + 0.35f * t);
                    top_lobe.p4 = he.y * 0.72f;
                    top_lobe.p5 = he.z * (1.0f + 0.35f * t);
                    stream_.append_base_op(top_lobe);
                    ++stack_depth_;

                    SDFInstructionPOD bot_lobe;
                    bot_lobe.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    bot_lobe.p1 = -he.y * 0.24f;
                    bot_lobe.p3 = he.x * (1.0f - 0.45f * t);
                    bot_lobe.p4 = he.y * 0.68f;
                    bot_lobe.p5 = he.z * (1.0f - 0.45f * t);
                    stream_.append_base_op(bot_lobe);
                    ++stack_depth_;
                    emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.02f, 0.35f * std::min(he.x, he.z)), style);
                } else {
                    SDFInstructionPOD p;
                    p.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    p.p3 = he.x; p.p4 = he.y; p.p5 = he.z;
                    stream_.append_base_op(p);
                    ++stack_depth_;
                }
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE: {
                const float r_bottom = std::max(0.01f, std::min(he.x, he.z));
                const float r_top    = std::max(0.01f, std::min(he.x * node.top_taper_x, he.z * node.top_taper_z));
                const float hh = std::max(0.01f, he.y - std::max(r_bottom, r_top) * 0.5f);
                const std::array<SDFPayloadVec4POD, 2> pts = {{
                    {0.0f, -hh, 0.0f, r_bottom},
                    {0.0f,  hh, 0.0f, r_top}
                }};
                SDFInstructionPOD p;
                p.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUND_CONE_3D, 0u, style, 0u);
                p.payload_index = stream_.append_payloads(pts);
                stream_.append_base_op(p);
                ++stack_depth_;

                if (std::abs(node.asymmetry_high_amp) > 0.01f) {
                    const float y_hi = glm::mix(-hh, hh, std::clamp(node.asymmetry_high_u, 0.0f, 1.0f));
                    const float amp = std::max(0.01f, std::abs(node.asymmetry_high_amp) * r_bottom);
                    SDFInstructionPOD b;
                    b.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    b.p0 = (node.asymmetry_high_amp >= 0.0f ? 1.0f : -1.0f) * r_bottom * 0.35f;
                    b.p1 = y_hi;
                    b.p3 = amp + r_bottom * 0.55f;
                    b.p4 = std::max(0.02f, hh * 0.35f);
                    b.p5 = r_bottom * 0.72f;
                    stream_.append_base_op(b);
                    ++stack_depth_;
                    emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.015f, k), style);
                }
                if (std::abs(node.asymmetry_low_amp) > 0.01f) {
                    const float y_lo = glm::mix(-hh, hh, std::clamp(node.asymmetry_low_u, 0.0f, 1.0f));
                    const float amp = std::max(0.01f, std::abs(node.asymmetry_low_amp) * r_bottom);
                    SDFInstructionPOD b;
                    b.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    b.p0 = (node.asymmetry_low_amp >= 0.0f ? -1.0f : 1.0f) * r_bottom * 0.30f;
                    b.p1 = y_lo;
                    b.p3 = amp + r_bottom * 0.50f;
                    b.p4 = std::max(0.02f, hh * 0.32f);
                    b.p5 = r_bottom * 0.68f;
                    stream_.append_base_op(b);
                    ++stack_depth_;
                    emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.015f, k), style);
                }
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_WEDGE_BOX: {
                const float r = 0.12f * std::min({he.x, he.y, he.z});
                SDFInstructionPOD p;
                p.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUNDED_BOX_3D, 0u, style, 0u);
                p.payload_index = stream_.append_payload({r, 0.0f, 0.0f, 0.0f});
                p.p3 = he.x; p.p4 = he.y; p.p5 = he.z;
                stream_.append_base_op(p);
                ++stack_depth_;
                if (node.top_taper_x < 0.99f && node.top_taper_x > 0.05f) {
                    const float top_x = he.x * node.top_taper_x;
                    const float slope = (he.x - top_x) / std::max(0.01f, 2.0f * he.y);
                    const glm::vec3 n = glm::normalize(glm::vec3(1.0f, slope, 0.0f));
                    const float offset = glm::dot(n, glm::vec3(0.5f * (he.x + top_x), 0.0f, 0.0f));
                    SDFInstructionPOD mir;
                    mir.header = SDFInstructionPOD::pack_header(SDFOpCode::OP_DOMAIN_MIRROR, 0u, style, 1u);
                    stream_.append_base_op(mir);
                    SDFInstructionPOD hs;
                    hs.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_HALF_SPACE_3D, 0u, style, 0u);
                    hs.p0 = n.x; hs.p1 = n.y; hs.p2 = n.z; hs.p3 = offset;
                    stream_.append_base_op(hs);
                    ++stack_depth_;
                    emit_domain_pop();
                    emit_combine(SDFOpCode::OP_INTERSECTION, 0.0f, style);
                }
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_DISC: {
                const float rad = std::max(he.x, he.z);
                const float r = 0.15f * std::min(rad, he.y);
                SDFInstructionPOD p;
                p.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CYLINDER_3D, 0u, style, 0u);
                p.p3 = rad; p.p4 = he.y; p.p5 = r;
                stream_.append_base_op(p);
                ++stack_depth_;
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_GESTURE_SPINE: {
                const auto pts = node.gesture_spline.get_smoothed_points(6);
                if (pts.size() >= 2u) {
                    const float rad = std::max(0.02f, std::min(he.x, he.z));
                    const uint32_t spine_before = stack_depth_;
                    const size_t seg_limit = std::min<size_t>(pts.size() - 1u, 12u);
                    for (size_t i = 0; i < seg_limit; ++i) {
                        const float t0 = static_cast<float>(i) / static_cast<float>(seg_limit);
                        const float t1 = static_cast<float>(i + 1u) / static_cast<float>(seg_limit);
                        const float r0 = rad * glm::mix(1.0f, std::max(0.2f, node.top_taper_x), t0);
                        const float r1 = rad * glm::mix(1.0f, std::max(0.2f, node.top_taper_x), t1);
                        const std::array<SDFPayloadVec4POD, 2> seg = {{
                            {pts[i].x, pts[i].y, pts[i].z, r0},
                            {pts[i + 1u].x, pts[i + 1u].y, pts[i + 1u].z, r1}
                        }};
                        SDFInstructionPOD rc;
                        rc.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUND_CONE_3D, 0u, style, 0u);
                        rc.payload_index = stream_.append_payloads(seg);
                        stream_.append_base_op(rc);
                        ++stack_depth_;
                        if (stack_depth_ > spine_before + 1u) {
                            emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.01f, k), style);
                        }
                    }
                } else {
                    const float r_base = std::max(0.01f, std::min(he.x, he.z));
                    const float r_tip  = std::max(0.01f, r_base * node.top_taper_x);
                    const std::array<SDFPayloadVec4POD, 2> seg = {{
                        {0.0f, -he.y * 0.7f, 0.0f, r_base},
                        {0.0f,  he.y * 0.7f, 0.0f, r_tip}
                    }};
                    SDFInstructionPOD rc;
                    rc.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUND_CONE_3D, 0u, style, 0u);
                    rc.payload_index = stream_.append_payloads(seg);
                    stream_.append_base_op(rc);
                    ++stack_depth_;
                }
                break;
            }
            case ScaffoldPrimitiveType::PRIMITIVE_SPLINE_CAGE: {
                if (node.spline_cage.is_valid()) {
                    SDFInstructionPOD core_el;
                    core_el.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                    core_el.p3 = he.x; core_el.p4 = he.y; core_el.p5 = he.z;
                    stream_.append_base_op(core_el);
                    ++stack_depth_;
                    const auto &meridians = node.spline_cage.meridians();
                    const size_t max_mer = std::min<size_t>(meridians.size(), 4u);
                    const float rib_r = std::max(0.015f, 0.14f * std::min({he.x, he.y, he.z}));
                    for (size_t mi = 0; mi < max_mer; ++mi) {
                        const auto mpts = meridians[mi].get_smoothed_points(4);
                        if (mpts.size() >= 2u) {
                            for (size_t s = 0; s + 1u < std::min<size_t>(mpts.size(), 4u); ++s) {
                                const std::array<SDFPayloadVec4POD, 2> seg = {{
                                    {mpts[s].x, mpts[s].y, mpts[s].z, rib_r},
                                    {mpts[s + 1u].x, mpts[s + 1u].y, mpts[s + 1u].z, rib_r}
                                }};
                                SDFInstructionPOD cap;
                                cap.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CAPSULE_3D, 0u, style, 0u);
                                cap.payload_index = stream_.append_payloads(seg);
                                stream_.append_base_op(cap);
                                ++stack_depth_;
                                emit_combine(SDFOpCode::OP_SMOOTH_UNION, std::max(0.01f, k), style);
                            }
                        }
                    }
                } else {
                    const float r = 0.15f * std::min({he.x, he.y, he.z});
                    SDFInstructionPOD p;
                    p.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUNDED_BOX_3D, 0u, style, 0u);
                    p.payload_index = stream_.append_payload({r, 0.0f, 0.0f, 0.0f});
                    p.p3 = he.x; p.p4 = he.y; p.p5 = he.z;
                    stream_.append_base_op(p);
                    ++stack_depth_;
                }
                break;
            }
        }

        emit_domain_pop();
        if (before >= 1u && stack_depth_ >= 2u) {
            emit_combine(comb, k, style);
        }

        const glm::vec3 world_pos(node.world_transform[3]);
        const float max_r = std::max({he.x, he.y, he.z}) + k;
        stream_.expand_bounds(world_pos - glm::vec3(max_r), world_pos + glm::vec3(max_r));
    }
}

void SDFFieldCompiler::emit_metamorphic_scaffold(
    const FormScaffoldCore &p_baseline,
    const MetamorphicCore &p_metamorphic,
    float p_phase,
    float p_smooth_k
) {
    const float clamped_phase = std::clamp(p_phase, 0.0f, 1.0f);
    MetamorphicCore eval_meta = p_metamorphic;
    eval_meta.set_mutation_phase(clamped_phase);

    FormScaffoldCore mutated = p_baseline;
    eval_meta.apply_to_scaffold(mutated, p_baseline);
    emit_form_scaffold(mutated, p_smooth_k);

    const auto &nodes = mutated.nodes();
    if (nodes.empty()) {
        return;
    }

    auto find_target_node = [&](const std::string &p_target_name) -> const ScaffoldNodeEntry * {
        if (p_target_name.empty() || p_target_name == "*") {
            return &nodes[0];
        }
        for (const auto &n : nodes) {
            if (n.name == p_target_name) {
                return &n;
            }
        }
        return &nodes[0];
    };

    for (const MetamorphicRule &rule : eval_meta.rules()) {
        const float w = rule.evaluate_weight(clamped_phase);
        if (w <= 1.0e-4f) {
            continue;
        }
        const ScaffoldNodeEntry *target = find_target_node(rule.target_name);
        if (!target) {
            continue;
        }
        const glm::vec3 he = glm::max(target->evaluated_half_extents, glm::vec3(0.05f));
        const uint8_t style = static_cast<uint8_t>((semantic_role_to_style_slot(target->semantic_role_id) + 2u) & 0x07u);
        const float sk = std::max(0.01f, std::max(rule.csg_smooth_k, p_smooth_k));
        const float base_r = std::max(0.03f, 0.35f * std::min({he.x, he.y, he.z}) * std::min(w, 2.0f));
        const glm::vec3 dir = (glm::length(rule.offset_delta) > 1.0e-4f)
            ? glm::normalize(rule.offset_delta)
            : glm::vec3(0.0f, 1.0f, 0.0f);

        emit_domain_transform_push(target->world_transform);
        const uint32_t before = stack_depth_;

        switch (rule.op) {
            case MetamorphicOp::META_OP_CSG_BIOMASS_GRAFT: {
                const glm::vec3 gc = dir * (std::max({he.x, he.y, he.z}) * 0.72f + base_r * 0.3f) + rule.offset_delta * (0.25f * w);
                SDFInstructionPOD graft;
                graft.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ELLIPSOID_3D, 0u, style, 0u);
                graft.p0 = gc.x; graft.p1 = gc.y; graft.p2 = gc.z;
                graft.p3 = base_r * std::max(0.5f, rule.scale_multiplier.x);
                graft.p4 = base_r * std::max(0.5f, rule.scale_multiplier.y);
                graft.p5 = base_r * std::max(0.5f, rule.scale_multiplier.z);
                stream_.append_base_op(graft);
                ++stack_depth_;
                break;
            }
            case MetamorphicOp::META_OP_RADIAL_PROLIFERATION: {
                const int lobe_count = std::clamp<int>(static_cast<int>(rule.branch_generations) + 3, 3, 6);
                const float ring_r = std::max(he.x, he.z) * 0.85f + rule.radial_radius_delta * w;
                constexpr float kTwoPi = 6.28318530717958647692f;
                for (int i = 0; i < lobe_count; ++i) {
                    const float ang = kTwoPi * (static_cast<float>(i) / static_cast<float>(lobe_count));
                    SDFInstructionPOD lobe;
                    lobe.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_SPHERE_3D, 0u, style, 0u);
                    lobe.p0 = std::cos(ang) * ring_r;
                    lobe.p1 = he.y * 0.15f;
                    lobe.p2 = std::sin(ang) * ring_r;
                    lobe.p3 = base_r * 0.75f;
                    stream_.append_base_op(lobe);
                    ++stack_depth_;
                    if (stack_depth_ >= 2u) {
                        emit_combine(SDFOpCode::OP_SMOOTH_UNION, sk, style);
                    }
                }
                break;
            }
            case MetamorphicOp::META_OP_CHAIN_EXTRUSION: {
                const int segs = std::clamp<int>(static_cast<int>(rule.branch_generations) + 1, 2, 5);
                const float seg_len = std::max(0.08f, base_r * 1.6f);
                glm::vec3 cur = dir * (std::max({he.x, he.y, he.z}) * 0.65f);
                for (int i = 0; i < segs; ++i) {
                    const float t0 = static_cast<float>(i) / static_cast<float>(segs);
                    const float t1 = static_cast<float>(i + 1) / static_cast<float>(segs);
                    const glm::vec3 nxt = cur + dir * seg_len;
                    const std::array<SDFPayloadVec4POD, 2> pts = {{
                        {cur.x, cur.y, cur.z, base_r * (1.0f - 0.55f * t0)},
                        {nxt.x, nxt.y, nxt.z, base_r * (1.0f - 0.55f * t1)}
                    }};
                    SDFInstructionPOD rc;
                    rc.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUND_CONE_3D, 0u, style, 0u);
                    rc.payload_index = stream_.append_payloads(pts);
                    stream_.append_base_op(rc);
                    ++stack_depth_;
                    if (stack_depth_ >= 2u) {
                        emit_combine(SDFOpCode::OP_SMOOTH_UNION, sk, style);
                    }
                    cur = nxt;
                }
                break;
            }
            case MetamorphicOp::META_OP_BRANCH_ERUPTION: {
                const glm::vec3 base_pt(0.0f, he.y * 0.55f, 0.0f);
                const float reach = std::max(0.12f, he.y * 0.9f * std::min(w, 1.5f));
                const glm::vec3 tip_l(-reach * 0.55f, base_pt.y + reach * 0.75f, 0.0f);
                const glm::vec3 tip_r( reach * 0.55f, base_pt.y + reach * 0.75f, 0.0f);
                for (const glm::vec3 &tip : {tip_l, tip_r}) {
                    const std::array<SDFPayloadVec4POD, 2> pts = {{
                        {base_pt.x, base_pt.y, base_pt.z, base_r * 0.75f},
                        {tip.x, tip.y, tip.z, base_r * 0.25f}
                    }};
                    SDFInstructionPOD rc;
                    rc.header        = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUND_CONE_3D, 0u, style, 0u);
                    rc.payload_index = stream_.append_payloads(pts);
                    stream_.append_base_op(rc);
                    ++stack_depth_;
                    if (stack_depth_ >= 2u) {
                        emit_combine(SDFOpCode::OP_SMOOTH_UNION, sk, style);
                    }
                }
                break;
            }
            default:
                break;
        }

        emit_domain_pop();
        if (before >= 1u && stack_depth_ >= 2u) {
            emit_combine(SDFOpCode::OP_SMOOTH_UNION, sk, style);
        }

        const glm::vec3 wp(target->world_transform[3]);
        const float expand = std::max({he.x, he.y, he.z}) + base_r * 3.0f + std::abs(rule.radial_radius_delta) * w + glm::length(rule.offset_delta) * w;
        stream_.expand_bounds(wp - glm::vec3(expand), wp + glm::vec3(expand));
    }
}

void SDFFieldCompiler::emit_aperture_cutouts(
    std::span<const ApertureCutoutPod> p_cutouts,
    const glm::mat4 &p_wall_world_transform,
    uint8_t p_style_slot
) {
    for (const ApertureCutoutPod &cut : p_cutouts) {
        const glm::vec3 he = glm::max(cut.cutout_half_extents, glm::vec3(0.05f));
        const float depth_he = std::max(he.z, cut.wall_thickness * 0.5f + 0.12f);

        glm::mat4 cut_xf = p_wall_world_transform;
        cut_xf[3] = p_wall_world_transform * glm::vec4(cut.local_center_on_wall, 1.0f);

        emit_domain_transform_push(cut_xf);
        const float crown_r = std::max(0.0f, cut.arch_crown_radius);
        if (crown_r > 1.0e-4f) {
            const float spring_h = std::max(0.02f, he.y - crown_r * 0.5f);
            // Rectangular lower jamb volume
            SDFInstructionPOD rect;
            rect.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_3D, 0u, p_style_slot, 0u);
            rect.p1 = -crown_r * 0.25f;
            rect.p3 = he.x;
            rect.p4 = spring_h;
            rect.p5 = depth_he;
            stream_.append_base_op(rect);
            ++stack_depth_;

            // Arched crown cylinder rotated 90 degrees around X so its axis aligns with wall depth (local Z).
            glm::mat4 cyl_rot(1.0f);
            cyl_rot[1] = glm::vec4(0.0f, 0.0f, 1.0f, 0.0f);
            cyl_rot[2] = glm::vec4(0.0f, -1.0f, 0.0f, 0.0f);
            cyl_rot[3] = glm::vec4(0.0f, he.y - crown_r, 0.0f, 1.0f);
            emit_domain_transform_push(cyl_rot);
            SDFInstructionPOD cyl;
            cyl.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CYLINDER_3D, 0u, p_style_slot, 0u);
            cyl.p3 = crown_r;
            cyl.p4 = depth_he;
            cyl.p5 = 0.0f;
            stream_.append_base_op(cyl);
            ++stack_depth_;
            emit_domain_pop();
            emit_combine(SDFOpCode::OP_UNION, 0.0f, p_style_slot);
        } else {
            SDFInstructionPOD box;
            box.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_3D, 0u, p_style_slot, 0u);
            box.p3 = he.x;
            box.p4 = he.y;
            box.p5 = depth_he;
            stream_.append_base_op(box);
            ++stack_depth_;
        }
        emit_domain_pop();

        if (stack_depth_ >= 2u) {
            emit_combine(SDFOpCode::OP_SUBTRACTION, 0.0f, p_style_slot);
        }
    }
}

void SDFFieldCompiler::emit_blueprint_walls(const ArchitecturalBlueprintCore &p_blueprint, uint8_t p_wall_style_slot) {
    const auto &walls    = p_blueprint.walls();
    const auto &features = p_blueprint.features();

    for (const BlueprintWallSegmentPOD &wall : walls) {
        float seg_len = 0.0f;
        const float h = std::max(0.1f, wall.height_meters);
        const float t = std::max(0.05f, wall.thickness_meters);
        const glm::mat4 wall_xf = make_oriented_wall_transform(wall.start_2d, wall.end_2d, 0.0f, h, seg_len);

        emit_domain_transform_push(wall_xf);
        SDFInstructionPOD box;
        box.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_3D, 0u, p_wall_style_slot, 0u);
        box.p3 = seg_len * 0.5f;
        box.p4 = h * 0.5f;
        box.p5 = t * 0.5f;
        stream_.append_base_op(box);
        ++stack_depth_;
        emit_domain_pop();

        if (stack_depth_ >= 2u) {
            emit_combine(SDFOpCode::OP_UNION, 0.0f, p_wall_style_slot);
        }

        const glm::vec2 bmin2 = glm::min(wall.start_2d, wall.end_2d) - glm::vec2(t);
        const glm::vec2 bmax2 = glm::max(wall.start_2d, wall.end_2d) + glm::vec2(t);
        stream_.expand_bounds(glm::vec3(bmin2.x, 0.0f, bmin2.y), glm::vec3(bmax2.x, h, bmax2.y));
    }

    // Subtract aperture cutouts (doors, windows, archways) through unified `ApertureCutoutPod` emitter.
    for (const BlueprintFeatureSymbolPOD &feat : features) {
        if (feat.symbol_type == BlueprintFeatureSymbolType::SYMBOL_FIXTURE_PROP) {
            continue;
        }
        glm::mat4 cut_xf(1.0f);
        float wall_thickness = 0.30f;
        const float fw = std::max(0.1f, feat.width_meters);
        const float fh = std::max(0.1f, feat.height_meters);
        const float center_y = feat.sill_elevation + fh * 0.5f;

        const BlueprintWallSegmentPOD *host = nullptr;
        for (const BlueprintWallSegmentPOD &w : walls) {
            if (w.wall_id == feat.host_wall_id) {
                host = &w;
                break;
            }
        }
        if (host) {
            float seg_len = 0.0f;
            cut_xf = make_oriented_wall_transform(host->start_2d, host->end_2d, feat.sill_elevation, fh, seg_len);
            cut_xf[3] = glm::vec4(feat.position_2d.x, center_y, feat.position_2d.y, 1.0f);
            wall_thickness = host->thickness_meters;
        } else {
            cut_xf[3] = glm::vec4(feat.position_2d.x, center_y, feat.position_2d.y, 1.0f);
        }

        ApertureCutoutPod pod{};
        pod.aperture_node_id     = feat.feature_id;
        pod.host_wall_node_id    = feat.host_wall_id;
        pod.local_center_on_wall = glm::vec3(0.0f);
        pod.wall_thickness       = wall_thickness;
        pod.cutout_half_extents  = glm::vec3(fw * 0.5f, fh * 0.5f, wall_thickness * 0.5f + 0.12f);
        pod.arch_crown_radius    = (feat.symbol_type == BlueprintFeatureSymbolType::SYMBOL_ARCHWAY)
            ? std::min(fw * 0.5f, fh * 0.5f)
            : 0.0f;

        emit_aperture_cutouts(std::span<const ApertureCutoutPod>(&pod, 1u), cut_xf, p_wall_style_slot);
    }
}

} // namespace ideam::core

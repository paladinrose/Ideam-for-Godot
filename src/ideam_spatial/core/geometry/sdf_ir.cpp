#include "core/geometry/sdf_ir.h"

#include "core/splines/csg_spline_3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace ideam::core {

namespace {

[[nodiscard]] inline float sd_rounded_box_2d(
    const glm::vec2 &p_p,
    const glm::vec2 &p_center,
    const glm::vec2 &p_half,
    float p_r
) noexcept {
    const float r = std::max(0.0f, p_r);
    const glm::vec2 q = glm::abs(p_p - p_center) - (p_half - glm::vec2(r));
    return glm::length(glm::max(q, glm::vec2(0.0f))) + std::min(std::max(q.x, q.y), 0.0f) - r;
}

[[nodiscard]] inline float sd_rounded_box_3d(
    const glm::vec3 &p_p,
    const glm::vec3 &p_center,
    const glm::vec3 &p_half,
    float p_r
) noexcept {
    const float r = std::max(0.0f, p_r);
    const glm::vec3 q = glm::abs(p_p - p_center) - (p_half - glm::vec3(r));
    return glm::length(glm::max(q, glm::vec3(0.0f))) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f) - r;
}

[[nodiscard]] inline float sd_cylinder_3d(
    const glm::vec3 &p_p,
    const glm::vec3 &p_center,
    float p_radius,
    float p_half_h,
    float p_rounding
) noexcept {
    const glm::vec3 q = p_p - p_center;
    const float r = std::max(0.0f, p_rounding);
    const glm::vec2 d(
        glm::length(glm::vec2(q.x, q.z)) - std::max(0.0f, p_radius - r),
        std::abs(q.y) - std::max(0.0f, p_half_h - r)
    );
    return std::min(std::max(d.x, d.y), 0.0f) + glm::length(glm::max(d, glm::vec2(0.0f))) - r;
}

[[nodiscard]] inline float sd_round_cone_3d(
    const glm::vec3 &p_p,
    const glm::vec3 &p_a,
    const glm::vec3 &p_b,
    float p_r1,
    float p_r2
) noexcept {
    const glm::vec3 ba = p_b - p_a;
    const float l2 = glm::dot(ba, ba);
    if (l2 <= 1.0e-8f) {
        return glm::distance(p_p, p_a) - std::max(p_r1, p_r2);
    }
    const float rr = p_r1 - p_r2;
    const float a2 = l2 - rr * rr;
    if (a2 <= 1.0e-8f) {
        return SDFMath<float>::sd_capsule_3d(p_p, p_a, p_b, 0.5f * (p_r1 + p_r2));
    }
    const float il2 = 1.0f / l2;
    const glm::vec3 pa = p_p - p_a;
    const float y = glm::dot(pa, ba);
    const float z = y - l2;
    const glm::vec3 x = pa * l2 - ba * y;
    const float x2 = glm::dot(x, x);
    const float y2 = y * y * l2;
    const float z2 = z * z * l2;
    const float k = (rr >= 0.0f ? 1.0f : -1.0f) * rr * rr * x2;
    if ((z >= 0.0f ? 1.0f : -1.0f) * a2 * z2 > k) {
        return std::sqrt(x2 + z2) * il2 - p_r2;
    }
    if ((y >= 0.0f ? 1.0f : -1.0f) * a2 * y2 < k) {
        return std::sqrt(x2 + y2) * il2 - p_r1;
    }
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - p_r1;
}

[[nodiscard]] inline float sd_ellipsoid_3d(
    const glm::vec3 &p_p,
    const glm::vec3 &p_center,
    const glm::vec3 &p_radii
) noexcept {
    const glm::vec3 r = glm::max(p_radii, glm::vec3(1.0e-4f));
    const glm::vec3 q = p_p - p_center;
    const float k0 = glm::length(q / r);
    const float k1 = glm::length(q / (r * r));
    return (k1 > 1.0e-6f) ? (k0 * (k0 - 1.0f) / k1) : -std::min({r.x, r.y, r.z});
}

[[nodiscard]] inline SDFSamplePOD combine_samples(
    SDFOpCode p_op,
    const SDFSamplePOD &p_a,
    const SDFSamplePOD &p_b,
    float p_k
) noexcept {
    SDFSamplePOD out;
    const float k = std::max(0.0f, p_k);
    switch (p_op) {
        case SDFOpCode::OP_UNION:
            return (p_a.distance <= p_b.distance) ? p_a : p_b;
        case SDFOpCode::OP_SUBTRACTION:
            if (p_a.distance >= -p_b.distance) {
                return p_a;
            }
            out.distance = -p_b.distance;
            out.style_a  = p_b.style_a;
            out.style_b  = p_a.style_a;
            out.blend    = 0.0f;
            return out;
        case SDFOpCode::OP_INTERSECTION:
            return (p_a.distance >= p_b.distance) ? p_a : p_b;
        case SDFOpCode::OP_XOR: {
            const float u = std::min(p_a.distance, p_b.distance);
            const float i = std::max(p_a.distance, p_b.distance);
            const float d = std::max(u, -i);
            out.distance = d;
            out.style_a  = (std::abs(p_a.distance) <= std::abs(p_b.distance)) ? p_a.style_a : p_b.style_a;
            out.style_b  = out.style_a;
            out.blend    = 0.0f;
            return out;
        }
        case SDFOpCode::OP_SMOOTH_UNION: {
            if (k <= 1.0e-6f) {
                return (p_a.distance <= p_b.distance) ? p_a : p_b;
            }
            const float h = std::clamp(0.5f + 0.5f * (p_b.distance - p_a.distance) / k, 0.0f, 1.0f);
            out.distance = glm::mix(p_b.distance, p_a.distance, h) - k * h * (1.0f - h);
            out.style_a  = p_a.style_a;
            out.style_b  = p_b.style_a;
            out.blend    = 1.0f - h;
            return out;
        }
        case SDFOpCode::OP_SMOOTH_SUBTRACTION: {
            if (k <= 1.0e-6f) {
                return combine_samples(SDFOpCode::OP_SUBTRACTION, p_a, p_b, 0.0f);
            }
            const float h = std::clamp(0.5f - 0.5f * (p_a.distance + p_b.distance) / k, 0.0f, 1.0f);
            out.distance = glm::mix(p_a.distance, -p_b.distance, h) + k * h * (1.0f - h);
            out.style_a  = p_a.style_a;
            out.style_b  = p_b.style_a;
            out.blend    = h;
            return out;
        }
        case SDFOpCode::OP_SMOOTH_INTERSECTION: {
            if (k <= 1.0e-6f) {
                return (p_a.distance >= p_b.distance) ? p_a : p_b;
            }
            const float h = std::clamp(0.5f - 0.5f * (p_b.distance - p_a.distance) / k, 0.0f, 1.0f);
            out.distance = glm::mix(p_b.distance, p_a.distance, h) + k * h * (1.0f - h);
            out.style_a  = p_a.style_a;
            out.style_b  = p_b.style_a;
            out.blend    = 1.0f - h;
            return out;
        }
        default:
            return p_a;
    }
}

[[nodiscard]] inline glm::vec2 fold_wallpaper_point_2d(
    const glm::vec2 &p_xy,
    std::span<const SDFPayloadVec4POD> p_payloads,
    uint32_t p_idx
) noexcept {
    if (p_idx == kSDFInvalidPayloadIndex || p_idx + 2u >= p_payloads.size()) {
        return p_xy;
    }
    const SDFPayloadVec4POD &row0 = p_payloads[p_idx];     // (t1.x, t1.y, t2.x, t2.y)
    const SDFPayloadVec4POD &row1 = p_payloads[p_idx + 1]; // (origin.x, origin.y, inv_b00, inv_b01)
    const SDFPayloadVec4POD &row2 = p_payloads[p_idx + 2]; // (inv_b10, inv_b11, group_id, xz_flag)

    const glm::vec2 d = p_xy - glm::vec2(row1.x, row1.y);
    const float u = row1.z * d.x + row2.x * d.y;
    const float v = row1.w * d.x + row2.y * d.y;
    float fu = u - std::floor(u) - 0.5f;
    float fv = v - std::floor(v) - 0.5f;

    const int group_id = static_cast<int>(std::round(row2.z));
    // WallpaperGroupId: P1=0, P2=1, PM=2, PG=3, CM=4, PMM=5, PMG=6, PGG=7, CMM=8,
    //                   P4=9, P4M=10, P4G=11, P3=12, P3M1=13, P31M=14, P6=15, P6M=16
    if (group_id >= 12) {
        const glm::vec2 q(row0.x * fu + row0.z * fv, row0.y * fu + row0.w * fv);
        const float r = glm::length(q);
        if (r <= 1.0e-6f) {
            return glm::vec2(0.0f);
        }
        constexpr float kPi    = 3.14159265358979323846f;
        constexpr float kTwoPi = 6.28318530717958647692f;
        const float sector = (group_id >= 15) ? (kPi / 3.0f) : (kTwoPi / 3.0f);
        float ang = std::atan2(q.y, q.x);
        ang = ang - sector * std::floor(ang / sector);
        if (group_id == 13 || group_id == 14 || group_id == 16) {
            if (ang > 0.5f * sector) {
                ang = sector - ang;
            }
        }
        return glm::vec2(std::cos(ang), std::sin(ang)) * r;
    }

    switch (group_id) {
        case 0: // P1
            break;
        case 1: // P2
            if (fv < 0.0f) {
                fu = -fu;
                fv = -fv;
            }
            break;
        case 2: // PM
        case 4: // CM
            fu = std::abs(fu);
            break;
        case 3: // PG
            if (fv < 0.0f) {
                fv += 0.5f;
                fu = -fu;
            }
            break;
        case 5: // PMM
        case 6: // PMG
        case 7: // PGG
        case 8: // CMM
            fu = std::abs(fu);
            fv = std::abs(fv);
            break;
        case 9: // P4
            if (fu < 0.0f && fv >= 0.0f) {
                const float t = fu;
                fu = fv;
                fv = -t;
            } else if (fu < 0.0f && fv < 0.0f) {
                fu = -fu;
                fv = -fv;
            } else if (fu >= 0.0f && fv < 0.0f) {
                const float t = fu;
                fu = -fv;
                fv = t;
            }
            break;
        case 10: // P4M
        case 11: // P4G
            fu = std::abs(fu);
            fv = std::abs(fv);
            if (fu < fv) {
                const float t = fu;
                fu = fv;
                fv = t;
            }
            break;
        default:
            break;
    }

    return glm::vec2(row0.x * fu + row0.z * fv, row0.y * fu + row0.w * fv);
}

template <bool Is3D>
[[nodiscard]] SDFSamplePOD eval_op_stream(
    const glm::vec3 &p_initial_pos,
    std::span<const SDFInstructionPOD> p_base_ops,
    std::span<const SDFInstructionPOD> p_delta_ops,
    std::span<const SDFPayloadVec4POD> p_payloads
) noexcept {
    std::array<SDFSamplePOD, kSDFEvalMaxStackDepth> stack{};
    uint32_t sp = 0u;

    std::array<glm::vec3, kSDFEvalMaxDomainDepth> pos_stack{};
    std::array<float, kSDFEvalMaxDomainDepth> scale_stack{};
    uint32_t dp = 0u;
    glm::vec3 cur_pos = p_initial_pos;
    float cur_scale   = 1.0f;

    auto push_sample = [&](float p_d, uint8_t p_style) noexcept {
        if (sp < kSDFEvalMaxStackDepth) {
            SDFSamplePOD s;
            s.distance = p_d * cur_scale;
            s.style_a  = static_cast<uint32_t>(p_style);
            s.style_b  = static_cast<uint32_t>(p_style);
            s.blend    = 0.0f;
            stack[sp++] = s;
        }
    };

    auto exec_one = [&](const SDFInstructionPOD &op) noexcept {
        const SDFOpCode code = op.opcode();
        const uint8_t style  = op.style_slot_id();
        switch (code) {
            case SDFOpCode::NOP:
                break;

            // --- 2D Primitives ---
            case SDFOpCode::PRIM_CIRCLE_2D:
                push_sample(
                    SDFMath<float>::sd_circle(glm::vec2(cur_pos.x, cur_pos.y), glm::vec2(op.p0, op.p1), op.p2),
                    style
                );
                break;
            case SDFOpCode::PRIM_BOX_2D:
                push_sample(
                    SDFMath<float>::sd_box_2d(glm::vec2(cur_pos.x, cur_pos.y), glm::vec2(op.p0, op.p1), glm::vec2(op.p2, op.p3)),
                    style
                );
                break;
            case SDFOpCode::PRIM_ROUNDED_BOX_2D:
                push_sample(
                    sd_rounded_box_2d(glm::vec2(cur_pos.x, cur_pos.y), glm::vec2(op.p0, op.p1), glm::vec2(op.p2, op.p3), op.p4),
                    style
                );
                break;
            case SDFOpCode::PRIM_ORIENTED_BOX_2D:
                push_sample(
                    SDFMath<float>::sd_oriented_box_2d(
                        glm::vec2(cur_pos.x, cur_pos.y),
                        glm::vec2(op.p0, op.p1),
                        glm::vec2(op.p2, op.p3),
                        op.p4
                    ),
                    style
                );
                break;
            case SDFOpCode::PRIM_SEGMENT_2D:
                push_sample(
                    SDFMath<float>::sd_segment_2d(
                        glm::vec2(cur_pos.x, cur_pos.y),
                        glm::vec2(op.p0, op.p1),
                        glm::vec2(op.p2, op.p3),
                        op.p4
                    ),
                    style
                );
                break;
            case SDFOpCode::PRIM_POLYGON_2D_REF: {
                const uint32_t vcount = static_cast<uint32_t>(std::max(0.0f, op.p0));
                if (op.payload_index == kSDFInvalidPayloadIndex || vcount < 3u) {
                    push_sample(1.0e6f, style);
                    break;
                }
                const uint32_t needed_vec4 = (vcount + 1u) / 2u;
                if (op.payload_index + needed_vec4 > p_payloads.size()) {
                    push_sample(1.0e6f, style);
                    break;
                }
                // Stack-only polygon evaluator (zero heap allocations in hot loop)
                auto get_vert = [&](uint32_t vi) noexcept -> glm::vec2 {
                    const SDFPayloadVec4POD &pv = p_payloads[op.payload_index + (vi >> 1u)];
                    return ((vi & 1u) == 0u) ? glm::vec2(pv.x, pv.y) : glm::vec2(pv.z, pv.w);
                };
                const glm::vec2 q(cur_pos.x, cur_pos.y);
                const glm::vec2 v0 = get_vert(0u);
                float d_sq = glm::dot(q - v0, q - v0);
                float sign = 1.0f;
                for (uint32_t i = 0u, j = vcount - 1u; i < vcount; j = i++) {
                    const glm::vec2 vi = get_vert(i);
                    const glm::vec2 vj = get_vert(j);
                    const glm::vec2 e  = vj - vi;
                    const glm::vec2 w  = q - vi;
                    const float ee = glm::dot(e, e);
                    const float t  = (ee > 1.0e-12f) ? std::clamp(glm::dot(w, e) / ee, 0.0f, 1.0f) : 0.0f;
                    const glm::vec2 b = w - e * t;
                    d_sq = std::min(d_sq, glm::dot(b, b));
                    const bool c0 = (q.y >= vi.y);
                    const bool c1 = (q.y < vj.y);
                    const bool c2 = (e.x * w.y > e.y * w.x);
                    if ((c0 && c1 && c2) || (!c0 && !c1 && !c2)) {
                        sign = -sign;
                    }
                }
                push_sample(sign * std::sqrt(d_sq) - op.p1, style);
                break;
            }
            case SDFOpCode::PRIM_CHLADNI_2D: {
                const float scale = (std::abs(op.p4) > 1.0e-6f) ? op.p4 : 1.0f;
                const glm::vec2 uv(cur_pos.x * scale, cur_pos.y * scale);
                push_sample(SDFMath<float>::evaluate_chladni_wave_2d(uv, op.p0, op.p1, op.p2, op.p3), style);
                break;
            }
            case SDFOpCode::PRIM_POLYLINE_2D_REF: {
                const uint32_t vcount = std::min<uint32_t>(static_cast<uint32_t>(std::max(0.0f, op.p0)), 64u);
                if (op.payload_index == kSDFInvalidPayloadIndex || vcount < 2u) {
                    push_sample(1.0e6f, style);
                    break;
                }
                const glm::vec2 q(cur_pos.x, cur_pos.y);
                float min_d = 1.0e6f;
                if (op.aux_tag() == 1u) {
                    if (op.payload_index + vcount > p_payloads.size()) {
                        push_sample(1.0e6f, style);
                        break;
                    }
                    for (uint32_t i = 0u; i + 1u < vcount; ++i) {
                        const SDFPayloadVec4POD &va = p_payloads[op.payload_index + i];
                        const SDFPayloadVec4POD &vb = p_payloads[op.payload_index + i + 1u];
                        const glm::vec2 a(va.x, va.y);
                        const glm::vec2 b(vb.x, vb.y);
                        const glm::vec2 pa = q - a;
                        const glm::vec2 ba = b - a;
                        const float h = std::clamp(glm::dot(pa, ba) / std::max(glm::dot(ba, ba), 1.0e-8f), 0.0f, 1.0f);
                        const float r_seg = glm::mix(va.z, vb.z, h);
                        min_d = std::min(min_d, glm::length(pa - ba * h) - r_seg);
                    }
                } else {
                    const uint32_t needed_vec4 = (vcount + 1u) / 2u;
                    if (op.payload_index + needed_vec4 > p_payloads.size()) {
                        push_sample(1.0e6f, style);
                        break;
                    }
                    auto get_vert = [&](uint32_t vi) noexcept -> glm::vec2 {
                        const SDFPayloadVec4POD &pv = p_payloads[op.payload_index + (vi >> 1u)];
                        return ((vi & 1u) == 0u) ? glm::vec2(pv.x, pv.y) : glm::vec2(pv.z, pv.w);
                    };
                    for (uint32_t i = 0u; i + 1u < vcount; ++i) {
                        min_d = std::min(min_d, SDFMath<float>::sd_segment_2d(q, get_vert(i), get_vert(i + 1u), 0.0f));
                    }
                    min_d -= std::max(0.0f, op.p1);
                }
                push_sample(min_d, style);
                break;
            }

            // --- 3D Primitives ---
            case SDFOpCode::PRIM_SPHERE_3D:
                push_sample(SDFMath<float>::sd_sphere(cur_pos, glm::vec3(op.p0, op.p1, op.p2), op.p3), style);
                break;
            case SDFOpCode::PRIM_BOX_3D:
                push_sample(SDFMath<float>::sd_box_3d(cur_pos, glm::vec3(op.p0, op.p1, op.p2), glm::vec3(op.p3, op.p4, op.p5)), style);
                break;
            case SDFOpCode::PRIM_ROUNDED_BOX_3D: {
                float r = static_cast<float>(op.aux_tag()) * (1.0f / 255.0f);
                if (op.payload_index != kSDFInvalidPayloadIndex && op.payload_index < p_payloads.size()) {
                    r = p_payloads[op.payload_index].x;
                }
                push_sample(sd_rounded_box_3d(cur_pos, glm::vec3(op.p0, op.p1, op.p2), glm::vec3(op.p3, op.p4, op.p5), r), style);
                break;
            }
            case SDFOpCode::PRIM_CAPSULE_3D: {
                if (op.payload_index != kSDFInvalidPayloadIndex && op.payload_index + 1u < p_payloads.size()) {
                    const SDFPayloadVec4POD &pa = p_payloads[op.payload_index];
                    const SDFPayloadVec4POD &pb = p_payloads[op.payload_index + 1u];
                    push_sample(SDFMath<float>::sd_capsule_3d(cur_pos, glm::vec3(pa.x, pa.y, pa.z), glm::vec3(pb.x, pb.y, pb.z), pa.w), style);
                } else {
                    const glm::vec3 c(op.p0, op.p1, op.p2);
                    const float hh = op.p3;
                    push_sample(SDFMath<float>::sd_capsule_3d(cur_pos, c - glm::vec3(0.0f, hh, 0.0f), c + glm::vec3(0.0f, hh, 0.0f), op.p4), style);
                }
                break;
            }
            case SDFOpCode::PRIM_TORUS_3D:
                push_sample(SDFMath<float>::sd_torus_3d(cur_pos - glm::vec3(op.p0, op.p1, op.p2), op.p3, op.p4), style);
                break;
            case SDFOpCode::PRIM_CYLINDER_3D:
                push_sample(sd_cylinder_3d(cur_pos, glm::vec3(op.p0, op.p1, op.p2), op.p3, op.p4, op.p5), style);
                break;
            case SDFOpCode::PRIM_ROUND_CONE_3D: {
                if (op.payload_index != kSDFInvalidPayloadIndex && op.payload_index + 1u < p_payloads.size()) {
                    const SDFPayloadVec4POD &pa = p_payloads[op.payload_index];
                    const SDFPayloadVec4POD &pb = p_payloads[op.payload_index + 1u];
                    push_sample(sd_round_cone_3d(cur_pos, glm::vec3(pa.x, pa.y, pa.z), glm::vec3(pb.x, pb.y, pb.z), pa.w, pb.w), style);
                } else {
                    const glm::vec3 c(op.p0, op.p1, op.p2);
                    const float hh = op.p3;
                    push_sample(sd_round_cone_3d(cur_pos, c - glm::vec3(0.0f, hh, 0.0f), c + glm::vec3(0.0f, hh, 0.0f), op.p4, op.p5), style);
                }
                break;
            }
            case SDFOpCode::PRIM_ELLIPSOID_3D:
                push_sample(sd_ellipsoid_3d(cur_pos, glm::vec3(op.p0, op.p1, op.p2), glm::vec3(op.p3, op.p4, op.p5)), style);
                break;
            case SDFOpCode::PRIM_HALF_SPACE_3D: {
                const glm::vec3 n(op.p0, op.p1, op.p2);
                const float len = glm::length(n);
                const glm::vec3 un = (len > 1.0e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
                push_sample(glm::dot(cur_pos, un) - op.p3, style);
                break;
            }

            // --- Domain Operators ---
            case SDFOpCode::OP_DOMAIN_PUSH_TRANSFORM:
                if (dp < kSDFEvalMaxDomainDepth) {
                    pos_stack[dp]   = cur_pos;
                    scale_stack[dp] = cur_scale;
                    ++dp;
                }
                if (op.payload_index != kSDFInvalidPayloadIndex && op.payload_index + 2u < p_payloads.size()) {
                    const SDFPayloadVec4POD &r0 = p_payloads[op.payload_index];
                    const SDFPayloadVec4POD &r1 = p_payloads[op.payload_index + 1u];
                    const SDFPayloadVec4POD &r2 = p_payloads[op.payload_index + 2u];
                    const glm::vec3 p = cur_pos;
                    cur_pos = glm::vec3(
                        r0.x * p.x + r0.y * p.y + r0.z * p.z + r0.w,
                        r1.x * p.x + r1.y * p.y + r1.z * p.z + r1.w,
                        r2.x * p.x + r2.y * p.y + r2.z * p.z + r2.w
                    );
                    if (op.p0 > 1.0e-6f) {
                        cur_scale *= op.p0;
                    }
                }
                break;
            case SDFOpCode::OP_DOMAIN_REPEAT_2D:
                if (dp < kSDFEvalMaxDomainDepth) {
                    pos_stack[dp]   = cur_pos;
                    scale_stack[dp] = cur_scale;
                    ++dp;
                }
                if (op.p0 > 1.0e-5f && op.p1 > 1.0e-5f) {
                    const glm::vec2 period(op.p0, op.p1);
                    if ((op.aux_tag() & 1u) != 0u && Is3D) {
                        const glm::vec2 f = SDFMath<float>::op_repeat_2d(glm::vec2(cur_pos.x, cur_pos.z), period);
                        cur_pos.x = f.x;
                        cur_pos.z = f.y;
                    } else {
                        const glm::vec2 f = SDFMath<float>::op_repeat_2d(glm::vec2(cur_pos.x, cur_pos.y), period);
                        cur_pos.x = f.x;
                        cur_pos.y = f.y;
                    }
                }
                break;
            case SDFOpCode::OP_DOMAIN_REPEAT_3D:
                if (dp < kSDFEvalMaxDomainDepth) {
                    pos_stack[dp]   = cur_pos;
                    scale_stack[dp] = cur_scale;
                    ++dp;
                }
                if (op.p0 > 1.0e-5f) cur_pos.x -= op.p0 * std::round(cur_pos.x / op.p0);
                if (op.p1 > 1.0e-5f) cur_pos.y -= op.p1 * std::round(cur_pos.y / op.p1);
                if (op.p2 > 1.0e-5f) cur_pos.z -= op.p2 * std::round(cur_pos.z / op.p2);
                break;
            case SDFOpCode::OP_DOMAIN_MIRROR:
                if (dp < kSDFEvalMaxDomainDepth) {
                    pos_stack[dp]   = cur_pos;
                    scale_stack[dp] = cur_scale;
                    ++dp;
                }
                if ((op.aux_tag() & 1u) != 0u) cur_pos.x = std::abs(cur_pos.x - op.p0) + op.p0;
                if ((op.aux_tag() & 2u) != 0u) cur_pos.y = std::abs(cur_pos.y - op.p1) + op.p1;
                if ((op.aux_tag() & 4u) != 0u) cur_pos.z = std::abs(cur_pos.z - op.p2) + op.p2;
                break;
            case SDFOpCode::OP_DOMAIN_WALLPAPER_FOLD:
                if (dp < kSDFEvalMaxDomainDepth) {
                    pos_stack[dp]   = cur_pos;
                    scale_stack[dp] = cur_scale;
                    ++dp;
                }
                if (op.payload_index != kSDFInvalidPayloadIndex && op.payload_index + 2u < p_payloads.size()) {
                    const bool use_xz = (p_payloads[op.payload_index + 2u].w > 0.5f) && Is3D;
                    const glm::vec2 q = use_xz ? glm::vec2(cur_pos.x, cur_pos.z) : glm::vec2(cur_pos.x, cur_pos.y);
                    const glm::vec2 f = fold_wallpaper_point_2d(q, p_payloads, op.payload_index);
                    if (use_xz) {
                        cur_pos.x = f.x;
                        cur_pos.z = f.y;
                    } else {
                        cur_pos.x = f.x;
                        cur_pos.y = f.y;
                    }
                }
                break;
            case SDFOpCode::OP_DOMAIN_REVOLVE:
                if (dp < kSDFEvalMaxDomainDepth) {
                    pos_stack[dp]   = cur_pos;
                    scale_stack[dp] = cur_scale;
                    ++dp;
                }
                {
                    float r = 0.0f;
                    float h = 0.0f;
                    float ang = 0.0f;
                    const uint8_t axis = op.aux_tag();
                    if (axis == 1u) {
                        r   = glm::length(glm::vec2(cur_pos.y, cur_pos.z));
                        h   = cur_pos.x;
                        ang = std::atan2(cur_pos.z, cur_pos.y);
                    } else if (axis == 2u) {
                        r   = glm::length(glm::vec2(cur_pos.x, cur_pos.y));
                        h   = cur_pos.z;
                        ang = std::atan2(cur_pos.y, cur_pos.x);
                    } else {
                        r   = glm::length(glm::vec2(cur_pos.x, cur_pos.z));
                        h   = cur_pos.y;
                        ang = std::atan2(cur_pos.z, cur_pos.x);
                    }
                    if (op.p1 >= 0.5f && std::abs(op.p2) > 1.0e-5f) {
                        const float n = std::round(op.p1);
                        r += std::cos(ang * n) * op.p2;
                        cur_scale *= std::clamp(1.0f / (1.0f + std::abs(n * op.p2) * 2.0f), 0.25f, 1.0f);
                    }
                    cur_pos = glm::vec3(r - op.p0, h, 0.0f);
                }
                break;
            case SDFOpCode::OP_DOMAIN_POP:
                if (dp > 0u) {
                    --dp;
                    cur_pos   = pos_stack[dp];
                    cur_scale = scale_stack[dp];
                }
                break;

            // --- Unary Modifiers ---
            case SDFOpCode::OP_NEGATE:
                if (sp > 0u) stack[sp - 1u].distance = -stack[sp - 1u].distance;
                break;
            case SDFOpCode::OP_ONION:
                if (sp > 0u) stack[sp - 1u].distance = std::abs(stack[sp - 1u].distance) - op.p0;
                break;
            case SDFOpCode::OP_ROUND:
                if (sp > 0u) stack[sp - 1u].distance -= op.p0;
                break;

            // --- Binary CSG Combinators ---
            case SDFOpCode::OP_UNION:
            case SDFOpCode::OP_SUBTRACTION:
            case SDFOpCode::OP_INTERSECTION:
            case SDFOpCode::OP_XOR:
            case SDFOpCode::OP_SMOOTH_UNION:
            case SDFOpCode::OP_SMOOTH_SUBTRACTION:
            case SDFOpCode::OP_SMOOTH_INTERSECTION:
                if (sp >= 2u) {
                    const SDFSamplePOD b = stack[--sp];
                    const SDFSamplePOD a = stack[--sp];
                    stack[sp++] = combine_samples(code, a, b, op.p0);
                }
                break;
            default:
                break;
        }
    };

    for (const SDFInstructionPOD &op : p_base_ops) {
        exec_one(op);
    }
    for (const SDFInstructionPOD &op : p_delta_ops) {
        exec_one(op);
    }

    return (sp > 0u) ? stack[sp - 1u] : SDFSamplePOD{};
}

} // namespace

SDFInstructionPOD SDFInstructionPOD::from_csg_spline_op(
    const CSGSplineOpPod &p_op,
    uint8_t p_style_slot
) noexcept {
    SDFInstructionPOD out;
    if (p_op.kind == CSGSplineBytecodeKind::PUSH_LEAF) {
        out.header        = pack_header(SDFOpCode::NOP, p_op.invert_result, p_style_slot, 0u);
        out.payload_index = p_op.leaf_index;
        return out;
    }

    SDFOpCode code = SDFOpCode::OP_UNION;
    switch (p_op.op) {
        case CSGSplineOperation3D::UNION:             code = SDFOpCode::OP_UNION; break;
        case CSGSplineOperation3D::INTERSECTION:      code = SDFOpCode::OP_INTERSECTION; break;
        case CSGSplineOperation3D::DIFFERENCE:        code = SDFOpCode::OP_SUBTRACTION; break;
        case CSGSplineOperation3D::XOR:               code = SDFOpCode::OP_XOR; break;
        case CSGSplineOperation3D::SMOOTH_UNION:      code = SDFOpCode::OP_SMOOTH_UNION; break;
        case CSGSplineOperation3D::SMOOTH_DIFFERENCE: code = SDFOpCode::OP_SMOOTH_SUBTRACTION; break;
    }
    out.header = pack_header(code, p_op.invert_result, p_style_slot, 0u);
    out.p0     = p_op.smooth_k;
    return out;
}

SDFSamplePOD evaluate_sdf_slices_3d(
    const glm::vec3 &p_pos,
    std::span<const SDFInstructionPOD> p_base_ops,
    std::span<const SDFInstructionPOD> p_delta_ops,
    std::span<const SDFPayloadVec4POD> p_payloads
) noexcept {
    return eval_op_stream<true>(p_pos, p_base_ops, p_delta_ops, p_payloads);
}

SDFSamplePOD evaluate_sdf_slices_2d(
    const glm::vec2 &p_pos,
    std::span<const SDFInstructionPOD> p_base_ops,
    std::span<const SDFInstructionPOD> p_delta_ops,
    std::span<const SDFPayloadVec4POD> p_payloads
) noexcept {
    return eval_op_stream<false>(glm::vec3(p_pos.x, p_pos.y, 0.0f), p_base_ops, p_delta_ops, p_payloads);
}

void SDFBytecodeStream::clear() noexcept {
    base_ops_.clear();
    delta_ops_.clear();
    payloads_.clear();
    bounds_min_ = glm::vec3(-1.0f);
    bounds_max_ = glm::vec3(1.0f);
    is_2d_      = false;
    has_bounds_ = false;
    ++revision_;
}

void SDFBytecodeStream::_expand_bounds(const glm::vec3 &p_min, const glm::vec3 &p_max) noexcept {
    if (!has_bounds_) {
        bounds_min_ = p_min;
        bounds_max_ = p_max;
        has_bounds_ = true;
    } else {
        bounds_min_ = glm::min(bounds_min_, p_min);
        bounds_max_ = glm::max(bounds_max_, p_max);
    }
}

void SDFBytecodeStream::set_bounds(const glm::vec3 &p_min, const glm::vec3 &p_max) noexcept {
    bounds_min_ = p_min;
    bounds_max_ = p_max;
    has_bounds_ = true;
}

uint32_t SDFBytecodeStream::append_payload(const SDFPayloadVec4POD &p_val) {
    const uint32_t idx = static_cast<uint32_t>(payloads_.size());
    payloads_.push_back(p_val);
    ++revision_;
    return idx;
}

uint32_t SDFBytecodeStream::append_payloads(std::span<const SDFPayloadVec4POD> p_vals) {
    const uint32_t idx = static_cast<uint32_t>(payloads_.size());
    payloads_.insert(payloads_.end(), p_vals.begin(), p_vals.end());
    ++revision_;
    return idx;
}

void SDFBytecodeStream::append_base_op(const SDFInstructionPOD &p_op) {
    base_ops_.push_back(p_op);
    ++revision_;
}

void SDFBytecodeStream::append_delta_op(const SDFInstructionPOD &p_op) {
    delta_ops_.push_back(p_op);
    ++revision_;
}

void SDFBytecodeStream::append_delta_sphere_3d(
    const glm::vec3 &p_center,
    float p_radius,
    SDFOpCode p_combine_op,
    float p_smooth_k,
    uint8_t p_style_slot
) {
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_SPHERE_3D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = std::max(0.0f, p_radius);
    delta_ops_.push_back(prim);

    SDFInstructionPOD comb;
    comb.header = SDFInstructionPOD::pack_header(p_combine_op, 0u, p_style_slot, 0u);
    comb.p0 = std::max(0.0f, p_smooth_k);
    delta_ops_.push_back(comb);

    if (p_combine_op == SDFOpCode::OP_UNION || p_combine_op == SDFOpCode::OP_SMOOTH_UNION) {
        const float pad = p_radius + std::max(0.0f, p_smooth_k);
        _expand_bounds(p_center - glm::vec3(pad), p_center + glm::vec3(pad));
    }
    ++revision_;
}

void SDFBytecodeStream::append_delta_box_3d(
    const glm::vec3 &p_center,
    const glm::vec3 &p_half_extents,
    float p_rounding,
    SDFOpCode p_combine_op,
    float p_smooth_k,
    uint8_t p_style_slot
) {
    SDFInstructionPOD prim;
    if (p_rounding > 1.0e-5f) {
        const uint32_t pidx = append_payload({p_rounding, 0.0f, 0.0f, 0.0f});
        prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_ROUNDED_BOX_3D, 0u, p_style_slot, 0u);
        prim.payload_index = pidx;
    } else {
        prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_BOX_3D, 0u, p_style_slot, 0u);
    }
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = p_center.z;
    prim.p3 = std::max(0.0f, p_half_extents.x);
    prim.p4 = std::max(0.0f, p_half_extents.y);
    prim.p5 = std::max(0.0f, p_half_extents.z);
    delta_ops_.push_back(prim);

    SDFInstructionPOD comb;
    comb.header = SDFInstructionPOD::pack_header(p_combine_op, 0u, p_style_slot, 0u);
    comb.p0 = std::max(0.0f, p_smooth_k);
    delta_ops_.push_back(comb);

    if (p_combine_op == SDFOpCode::OP_UNION || p_combine_op == SDFOpCode::OP_SMOOTH_UNION) {
        const glm::vec3 pad = p_half_extents + glm::vec3(std::max(0.0f, p_smooth_k));
        _expand_bounds(p_center - pad, p_center + pad);
    }
    ++revision_;
}

void SDFBytecodeStream::append_delta_capsule_3d(
    const glm::vec3 &p_a,
    const glm::vec3 &p_b,
    float p_radius,
    SDFOpCode p_combine_op,
    float p_smooth_k,
    uint8_t p_style_slot
) {
    const float r = std::max(0.0f, p_radius);
    const std::array<SDFPayloadVec4POD, 2> pts = {{
        {p_a.x, p_a.y, p_a.z, r},
        {p_b.x, p_b.y, p_b.z, r}
    }};
    const uint32_t pidx = append_payloads(pts);

    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CAPSULE_3D, 0u, p_style_slot, 0u);
    prim.payload_index = pidx;
    delta_ops_.push_back(prim);

    SDFInstructionPOD comb;
    comb.header = SDFInstructionPOD::pack_header(p_combine_op, 0u, p_style_slot, 0u);
    comb.p0 = std::max(0.0f, p_smooth_k);
    delta_ops_.push_back(comb);

    if (p_combine_op == SDFOpCode::OP_UNION || p_combine_op == SDFOpCode::OP_SMOOTH_UNION) {
        const float pad = r + std::max(0.0f, p_smooth_k);
        _expand_bounds(glm::min(p_a, p_b) - glm::vec3(pad), glm::max(p_a, p_b) + glm::vec3(pad));
    }
    ++revision_;
}

void SDFBytecodeStream::append_delta_circle_2d(
    const glm::vec2 &p_center,
    float p_radius,
    SDFOpCode p_combine_op,
    float p_smooth_k,
    uint8_t p_style_slot
) {
    SDFInstructionPOD prim;
    prim.header = SDFInstructionPOD::pack_header(SDFOpCode::PRIM_CIRCLE_2D, 0u, p_style_slot, 0u);
    prim.p0 = p_center.x;
    prim.p1 = p_center.y;
    prim.p2 = std::max(0.0f, p_radius);
    delta_ops_.push_back(prim);

    SDFInstructionPOD comb;
    comb.header = SDFInstructionPOD::pack_header(p_combine_op, 0u, p_style_slot, 0u);
    comb.p0 = std::max(0.0f, p_smooth_k);
    delta_ops_.push_back(comb);
    ++revision_;
}

void SDFBytecodeStream::clear_deltas() noexcept {
    if (!delta_ops_.empty()) {
        delta_ops_.clear();
        ++revision_;
    }
}

void SDFBytecodeStream::bake_deltas_into_base() {
    if (!delta_ops_.empty()) {
        base_ops_.insert(base_ops_.end(), delta_ops_.begin(), delta_ops_.end());
        delta_ops_.clear();
        ++revision_;
    }
}

SDFSamplePOD SDFBytecodeStream::evaluate_sample_3d(const glm::vec3 &p_pos) const noexcept {
    return evaluate_sdf_slices_3d(p_pos, base_ops_, delta_ops_, payloads_);
}

glm::vec3 SDFBytecodeStream::evaluate_gradient_3d(const glm::vec3 &p_pos, float p_eps) const noexcept {
    const float e = std::max(1.0e-5f, p_eps);
    const glm::vec3 k0( 1.0f, -1.0f, -1.0f);
    const glm::vec3 k1(-1.0f, -1.0f,  1.0f);
    const glm::vec3 k2(-1.0f,  1.0f, -1.0f);
    const glm::vec3 k3( 1.0f,  1.0f,  1.0f);

    const glm::vec3 g =
        k0 * evaluate_sdf_3d(p_pos + k0 * e) +
        k1 * evaluate_sdf_3d(p_pos + k1 * e) +
        k2 * evaluate_sdf_3d(p_pos + k2 * e) +
        k3 * evaluate_sdf_3d(p_pos + k3 * e);
    const float len = glm::length(g);
    return (len > 1.0e-6f) ? (g / len) : glm::vec3(0.0f, 1.0f, 0.0f);
}

SDFSamplePOD SDFBytecodeStream::evaluate_sample_2d(const glm::vec2 &p_pos) const noexcept {
    return evaluate_sdf_slices_2d(p_pos, base_ops_, delta_ops_, payloads_);
}

SDFOpSliceHeaderPOD SDFBytecodeStream::make_slice_header() const noexcept {
    SDFOpSliceHeaderPOD h;
    h.base_op_offset  = 0u;
    h.base_op_count   = static_cast<uint32_t>(base_ops_.size());
    h.delta_op_offset = h.base_op_count;
    h.delta_op_count  = static_cast<uint32_t>(delta_ops_.size());
    h.payload_offset  = 0u;
    h.payload_count   = static_cast<uint32_t>(payloads_.size());
    h.revision        = revision_;
    h.flags           = (is_2d_ ? kSDFSliceFlag2D : 0u) |
                        (!delta_ops_.empty() ? kSDFSliceFlagDirtyDelta : 0u);
    return h;
}

std::vector<uint8_t> SDFBytecodeStream::pack_instructions_ssbo() const {
    const SDFOpSliceHeaderPOD hdr = make_slice_header();
    const size_t base_bytes  = base_ops_.size() * sizeof(SDFInstructionPOD);
    const size_t delta_bytes = delta_ops_.size() * sizeof(SDFInstructionPOD);
    std::vector<uint8_t> out(sizeof(SDFOpSliceHeaderPOD) + base_bytes + delta_bytes);

    std::memcpy(out.data(), &hdr, sizeof(hdr));
    if (base_bytes > 0u) {
        std::memcpy(out.data() + sizeof(hdr), base_ops_.data(), base_bytes);
    }
    if (delta_bytes > 0u) {
        std::memcpy(out.data() + sizeof(hdr) + base_bytes, delta_ops_.data(), delta_bytes);
    }
    return out;
}

std::vector<float> SDFBytecodeStream::pack_instructions_rgba32f() const {
    const size_t total = std::max<size_t>(1u, base_ops_.size() + delta_ops_.size());
    std::vector<float> out(total * 8u, 0.0f);

    auto write_op = [&](size_t idx, const SDFInstructionPOD &op) {
        float *dst = out.data() + idx * 8u;
        dst[0] = std::bit_cast<float>(op.header);
        dst[1] = std::bit_cast<float>(op.payload_index);
        dst[2] = op.p0;
        dst[3] = op.p1;
        dst[4] = op.p2;
        dst[5] = op.p3;
        dst[6] = op.p4;
        dst[7] = op.p5;
    };

    size_t cursor = 0u;
    for (const SDFInstructionPOD &op : base_ops_) {
        write_op(cursor++, op);
    }
    for (const SDFInstructionPOD &op : delta_ops_) {
        write_op(cursor++, op);
    }
    return out;
}

std::vector<uint8_t> SDFBytecodeStream::pack_payloads_ssbo() const {
    const size_t bytes = payloads_.size() * sizeof(SDFPayloadVec4POD);
    std::vector<uint8_t> out(bytes);
    if (bytes > 0u) {
        std::memcpy(out.data(), payloads_.data(), bytes);
    }
    return out;
}

std::vector<float> SDFBytecodeStream::pack_payloads_rgba32f() const {
    const size_t count = std::max<size_t>(1u, payloads_.size());
    std::vector<float> out(count * 4u, 0.0f);
    if (!payloads_.empty()) {
        std::memcpy(out.data(), payloads_.data(), payloads_.size() * sizeof(SDFPayloadVec4POD));
    }
    return out;
}

std::vector<float> SDFBytecodeStream::bake_grid_2d(
    uint32_t p_width,
    uint32_t p_height,
    const glm::vec2 &p_min,
    const glm::vec2 &p_max
) const {
    if (p_width == 0u || p_height == 0u) {
        return {};
    }
    std::vector<float> grid(static_cast<size_t>(p_width) * p_height, 0.0f);
    const float dx = (p_width > 1u) ? (p_max.x - p_min.x) / static_cast<float>(p_width - 1u) : 0.0f;
    const float dy = (p_height > 1u) ? (p_max.y - p_min.y) / static_cast<float>(p_height - 1u) : 0.0f;
    for (uint32_t y = 0u; y < p_height; ++y) {
        const float py = p_min.y + static_cast<float>(y) * dy;
        for (uint32_t x = 0u; x < p_width; ++x) {
            const float px = p_min.x + static_cast<float>(x) * dx;
            grid[static_cast<size_t>(y) * p_width + x] = evaluate_sdf_2d(glm::vec2(px, py));
        }
    }
    return grid;
}

std::vector<float> SDFBytecodeStream::bake_grid_3d(
    uint32_t p_width,
    uint32_t p_height,
    uint32_t p_depth,
    const glm::vec3 &p_min,
    const glm::vec3 &p_max
) const {
    if (p_width == 0u || p_height == 0u || p_depth == 0u) {
        return {};
    }
    std::vector<float> grid(static_cast<size_t>(p_width) * p_height * p_depth, 0.0f);
    const float dx = (p_width > 1u) ? (p_max.x - p_min.x) / static_cast<float>(p_width - 1u) : 0.0f;
    const float dy = (p_height > 1u) ? (p_max.y - p_min.y) / static_cast<float>(p_height - 1u) : 0.0f;
    const float dz = (p_depth > 1u) ? (p_max.z - p_min.z) / static_cast<float>(p_depth - 1u) : 0.0f;
    for (uint32_t z = 0u; z < p_depth; ++z) {
        const float pz = p_min.z + static_cast<float>(z) * dz;
        for (uint32_t y = 0u; y < p_height; ++y) {
            const float py = p_min.y + static_cast<float>(y) * dy;
            const size_t row = (static_cast<size_t>(z) * p_height + y) * p_width;
            for (uint32_t x = 0u; x < p_width; ++x) {
                const float px = p_min.x + static_cast<float>(x) * dx;
                grid[row + x] = evaluate_sdf_3d(glm::vec3(px, py, pz));
            }
        }
    }
    return grid;
}

} // namespace ideam::core

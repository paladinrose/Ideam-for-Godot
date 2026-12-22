#include "core/geometry/vector_ir.h"

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::core {

namespace {

[[nodiscard]] inline float sd_ellipse_approx(const glm::vec2 &p_p, const glm::vec2 &p_radii) noexcept {
    const glm::vec2 r = glm::max(p_radii, glm::vec2(1.0e-4f));
    const float k0 = glm::length(p_p / r);
    const float k1 = glm::length(p_p / (r * r));
    return (k1 > 1.0e-6f) ? (k0 * (k0 - 1.0f) / k1) : -std::min(r.x, r.y);
}

[[nodiscard]] inline float sd_rounded_rect_2d(
    const glm::vec2 &p_p,
    const glm::vec2 &p_half,
    float p_r
) noexcept {
    const float r = std::max(0.0f, p_r);
    const glm::vec2 q = glm::abs(p_p) - (p_half - glm::vec2(r));
    return glm::length(glm::max(q, glm::vec2(0.0f))) + std::min(std::max(q.x, q.y), 0.0f) - r;
}

[[nodiscard]] inline float sd_quadratic_bezier_2d(
    const glm::vec2 &p_pos,
    const glm::vec2 &p_a,
    const glm::vec2 &p_b,
    const glm::vec2 &p_c
) noexcept {
    // 12-segment exact-chord evaluation (fast, branch-stable, zero complex-root NaN risk)
    constexpr int kSteps = 12;
    float best_sq = 1.0e12f;
    glm::vec2 prev = p_a;
    for (int i = 1; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float it = 1.0f - t;
        const glm::vec2 cur = (it * it) * p_a + (2.0f * it * t) * p_b + (t * t) * p_c;
        const float d = SDFMath<float>::sd_segment_2d(p_pos, prev, cur, 0.0f);
        best_sq = std::min(best_sq, d * d);
        prev = cur;
    }
    return std::sqrt(best_sq);
}

[[nodiscard]] inline float sd_cubic_bezier_2d(
    const glm::vec2 &p_pos,
    const glm::vec2 &p_a,
    const glm::vec2 &p_b,
    const glm::vec2 &p_c,
    const glm::vec2 &p_d
) noexcept {
    constexpr int kSteps = 16;
    float best_sq = 1.0e12f;
    glm::vec2 prev = p_a;
    for (int i = 1; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float it = 1.0f - t;
        const glm::vec2 cur =
            (it * it * it) * p_a +
            (3.0f * it * it * t) * p_b +
            (3.0f * it * t * t) * p_c +
            (t * t * t) * p_d;
        const float d = SDFMath<float>::sd_segment_2d(p_pos, prev, cur, 0.0f);
        best_sq = std::min(best_sq, d * d);
        prev = cur;
    }
    return std::sqrt(best_sq);
}

[[nodiscard]] inline float sd_arc_2d(
    const glm::vec2 &p_pos,
    const glm::vec2 &p_center,
    float p_radius,
    float p_start_rad,
    float p_end_rad
) noexcept {
    constexpr int kSteps = 20;
    const float span = p_end_rad - p_start_rad;
    float best_sq = 1.0e12f;
    glm::vec2 prev = p_center + glm::vec2(std::cos(p_start_rad), std::sin(p_start_rad)) * p_radius;
    for (int i = 1; i <= kSteps; ++i) {
        const float ang = p_start_rad + span * (static_cast<float>(i) / static_cast<float>(kSteps));
        const glm::vec2 cur = p_center + glm::vec2(std::cos(ang), std::sin(ang)) * p_radius;
        const float d = SDFMath<float>::sd_segment_2d(p_pos, prev, cur, 0.0f);
        best_sq = std::min(best_sq, d * d);
        prev = cur;
    }
    return std::sqrt(best_sq);
}

[[nodiscard]] inline float combine_dist_2d(
    VectorCSGMode p_mode,
    float p_a,
    float p_b,
    float p_k
) noexcept {
    switch (p_mode) {
        case VectorCSGMode::UNION:
            return SDFMath<float>::op_union(p_a, p_b);
        case VectorCSGMode::SUBTRACTION:
            return SDFMath<float>::op_subtraction(p_a, p_b);
        case VectorCSGMode::INTERSECTION:
            return SDFMath<float>::op_intersection(p_a, p_b);
        case VectorCSGMode::XOR: {
            const float u = std::min(p_a, p_b);
            const float i = std::max(p_a, p_b);
            return std::max(u, -i);
        }
        case VectorCSGMode::SMOOTH_UNION:
            return SDFMath<float>::op_smooth_union(p_a, p_b, p_k);
        case VectorCSGMode::SMOOTH_SUBTRACTION:
            return SDFMath<float>::op_smooth_subtraction(p_a, p_b, p_k);
        default:
            return p_b;
    }
}

[[nodiscard]] inline glm::vec4 alpha_over(const glm::vec4 &p_dst, const glm::vec4 &p_src) noexcept {
    const float sa = std::clamp(p_src.a, 0.0f, 1.0f);
    const float out_a = sa + p_dst.a * (1.0f - sa);
    if (out_a <= 1.0e-6f) {
        return glm::vec4(0.0f);
    }
    const glm::vec3 rgb =
        (glm::vec3(p_src.r, p_src.g, p_src.b) * sa +
         glm::vec3(p_dst.r, p_dst.g, p_dst.b) * (p_dst.a * (1.0f - sa))) /
        out_a;
    return glm::vec4(rgb, out_a);
}

[[nodiscard]] inline float smoothstep_f(float p_edge0, float p_edge1, float p_x) noexcept {
    const float denom = p_edge1 - p_edge0;
    if (std::abs(denom) <= 1.0e-7f) {
        return (p_x >= p_edge1) ? 1.0f : 0.0f;
    }
    const float t = std::clamp((p_x - p_edge0) / denom, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

void VectorGraphicCore::clear() noexcept {
    base_ops_.clear();
    overlay_ops_.clear();
    payload_points_.clear();
    style_slots_.clear();
    view_box_ = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    ++revision_;
}

void VectorGraphicCore::set_style_slot(uint16_t p_slot_index, const VectorStyleSlotPOD &p_slot) {
    if (p_slot_index == kVectorStyleNone) {
        return;
    }
    if (static_cast<size_t>(p_slot_index) >= style_slots_.size()) {
        style_slots_.resize(static_cast<size_t>(p_slot_index) + 1u);
    }
    style_slots_[p_slot_index] = p_slot;
    ++revision_;
}

VectorStyleSlotPOD VectorGraphicCore::get_style_slot(uint16_t p_slot_index) const noexcept {
    if (p_slot_index < style_slots_.size()) {
        return style_slots_[p_slot_index];
    }
    return VectorStyleSlotPOD{};
}

void VectorGraphicCore::apply_palette_clamps(
    std::span<const primitives::PaletteSwatchPOD> p_swatches,
    std::span<const primitives::PaletteTierClampPOD> p_tier_clamps,
    bool p_force_bypass
) noexcept {
    for (VectorStyleSlotPOD &slot : style_slots_) {
        primitives::LinearColorPOD base_col{
            slot.color_rgba.r,
            slot.color_rgba.g,
            slot.color_rgba.b,
            slot.color_rgba.a
        };
        if (slot.palette_swatch_index < p_swatches.size()) {
            base_col = p_swatches[slot.palette_swatch_index].color;
        }
        const primitives::PaletteTierClampPOD *matched = nullptr;
        for (const primitives::PaletteTierClampPOD &tc : p_tier_clamps) {
            if (tc.focus_tier == slot.focus_tier) {
                matched = &tc;
                break;
            }
        }
        if (!matched && !p_tier_clamps.empty()) {
            matched = &p_tier_clamps[0];
        }
        if (matched) {
            base_col = primitives::clamp_color(base_col, *matched, p_force_bypass || slot.force_bypass != 0u);
        }
        slot.color_rgba = glm::vec4(base_col.r, base_col.g, base_col.b, base_col.a);
    }
    ++revision_;
}

void VectorGraphicCore::add_circle(
    const glm::vec2 &p_center,
    float p_radius,
    uint16_t p_fill_slot,
    uint16_t p_stroke_slot,
    float p_stroke_width,
    VectorCSGMode p_csg,
    float p_smooth_k
) {
    uint8_t flags = VECTOR_OP_CLOSED;
    if (p_fill_slot != kVectorStyleNone) flags |= VECTOR_OP_HAS_FILL;
    if (p_stroke_slot != kVectorStyleNone && p_stroke_width > 0.0f) flags |= VECTOR_OP_HAS_STROKE;

    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_CIRCLE, p_csg, flags, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(p_fill_slot, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.smooth_k     = std::max(0.0f, p_smooth_k);
    op.p0           = p_center;
    op.p1           = glm::vec2(std::max(0.0f, p_radius), 0.0f);
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_rect(
    const glm::vec2 &p_center,
    const glm::vec2 &p_half_extents,
    float p_rounding,
    uint16_t p_fill_slot,
    uint16_t p_stroke_slot,
    float p_stroke_width,
    VectorCSGMode p_csg,
    float p_smooth_k
) {
    uint8_t flags = VECTOR_OP_CLOSED;
    if (p_fill_slot != kVectorStyleNone) flags |= VECTOR_OP_HAS_FILL;
    if (p_stroke_slot != kVectorStyleNone && p_stroke_width > 0.0f) flags |= VECTOR_OP_HAS_STROKE;

    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_RECT, p_csg, flags, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(p_fill_slot, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.smooth_k     = std::max(0.0f, p_smooth_k);
    op.p0           = p_center;
    op.p1           = glm::max(p_half_extents, glm::vec2(0.0f));
    op.p2           = glm::vec2(std::max(0.0f, p_rounding), 0.0f);
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_ellipse(
    const glm::vec2 &p_center,
    const glm::vec2 &p_radii,
    uint16_t p_fill_slot,
    uint16_t p_stroke_slot,
    float p_stroke_width,
    VectorCSGMode p_csg
) {
    uint8_t flags = VECTOR_OP_CLOSED;
    if (p_fill_slot != kVectorStyleNone) flags |= VECTOR_OP_HAS_FILL;
    if (p_stroke_slot != kVectorStyleNone && p_stroke_width > 0.0f) flags |= VECTOR_OP_HAS_STROKE;

    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_ELLIPSE, p_csg, flags, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(p_fill_slot, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.p0           = p_center;
    op.p1           = glm::max(p_radii, glm::vec2(1.0e-4f));
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_segment(
    const glm::vec2 &p_a,
    const glm::vec2 &p_b,
    uint16_t p_stroke_slot,
    float p_stroke_width
) {
    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_LINE_SEGMENT, VectorCSGMode::UNION, VECTOR_OP_HAS_STROKE, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(kVectorStyleNone, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.p0           = p_a;
    op.p1           = p_b;
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_quadratic_bezier(
    const glm::vec2 &p_p0,
    const glm::vec2 &p_p1,
    const glm::vec2 &p_p2,
    uint16_t p_stroke_slot,
    float p_stroke_width
) {
    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_QUADRATIC_BEZ, VectorCSGMode::UNION, VECTOR_OP_HAS_STROKE, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(kVectorStyleNone, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.p0           = p_p0;
    op.p1           = p_p1;
    op.p2           = p_p2;
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_cubic_bezier(
    const glm::vec2 &p_p0,
    const glm::vec2 &p_p1,
    const glm::vec2 &p_p2,
    const glm::vec2 &p_p3,
    uint16_t p_stroke_slot,
    float p_stroke_width
) {
    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_CUBIC_BEZ, VectorCSGMode::UNION, VECTOR_OP_HAS_STROKE, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(kVectorStyleNone, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.p0           = p_p0;
    op.p1           = p_p1;
    op.p2           = p_p2;
    op.p3           = p_p3;
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_arc(
    const glm::vec2 &p_center,
    float p_radius,
    float p_start_angle_rad,
    float p_end_angle_rad,
    uint16_t p_stroke_slot,
    float p_stroke_width
) {
    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_ARC, VectorCSGMode::UNION, VECTOR_OP_HAS_STROKE, 0u);
    op.style_slots  = VectorPathOpPod::pack_styles(kVectorStyleNone, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_stroke_width);
    op.p0           = p_center;
    op.p1           = glm::vec2(std::max(0.0f, p_radius), 0.0f);
    op.p2           = glm::vec2(p_start_angle_rad, p_end_angle_rad);
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_polygon(
    std::span<const glm::vec2> p_points,
    uint16_t p_fill_slot,
    uint16_t p_stroke_slot,
    float p_stroke_width,
    VectorCSGMode p_csg,
    float p_smooth_k
) {
    if (p_points.size() < 3u) {
        return;
    }
    const uint32_t offset = static_cast<uint32_t>(payload_points_.size());
    payload_points_.insert(payload_points_.end(), p_points.begin(), p_points.end());

    uint8_t flags = VECTOR_OP_CLOSED;
    if (p_fill_slot != kVectorStyleNone) flags |= VECTOR_OP_HAS_FILL;
    if (p_stroke_slot != kVectorStyleNone && p_stroke_width > 0.0f) flags |= VECTOR_OP_HAS_STROKE;

    VectorPathOpPod op;
    op.header         = VectorPathOpPod::pack_header(VectorPathOpType::PRIM_POLYGON_REF, p_csg, flags, 0u);
    op.style_slots    = VectorPathOpPod::pack_styles(p_fill_slot, p_stroke_slot);
    op.stroke_width   = std::max(0.0f, p_stroke_width);
    op.smooth_k       = std::max(0.0f, p_smooth_k);
    op.payload_offset = offset;
    op.payload_count  = static_cast<uint32_t>(p_points.size());
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::add_csg_combine(VectorCSGMode p_mode, float p_smooth_k) {
    VectorPathOpPod op;
    op.header   = VectorPathOpPod::pack_header(VectorPathOpType::CSG_COMBINE, p_mode, VECTOR_OP_NONE, 0u);
    op.smooth_k = std::max(0.0f, p_smooth_k);
    base_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::append_surface_mark_op(const VectorPathOpPod &p_op) {
    VectorPathOpPod tagged = p_op;
    tagged.header |= (static_cast<uint32_t>(VECTOR_OP_SURFACE_MARK) << 16u);
    overlay_ops_.push_back(tagged);
    ++revision_;
}

void VectorGraphicCore::append_surface_mark_circle(
    const glm::vec2 &p_center,
    float p_radius,
    uint16_t p_fill_slot,
    float p_opacity,
    float p_feather
) {
    VectorPathOpPod op;
    op.header      = VectorPathOpPod::pack_header(
        VectorPathOpType::PRIM_CIRCLE,
        VectorCSGMode::UNION,
        VECTOR_OP_CLOSED | VECTOR_OP_HAS_FILL | VECTOR_OP_SURFACE_MARK,
        1u
    );
    op.style_slots = VectorPathOpPod::pack_styles(p_fill_slot, kVectorStyleNone);
    op.p0          = p_center;
    op.p1          = glm::vec2(std::max(0.0f, p_radius), 0.0f);
    op.opacity     = std::clamp(p_opacity, 0.0f, 1.0f);
    op.feather     = std::max(0.0f, p_feather);
    overlay_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::append_surface_mark_scratch(
    const glm::vec2 &p_a,
    const glm::vec2 &p_b,
    float p_width,
    uint16_t p_stroke_slot,
    float p_opacity
) {
    VectorPathOpPod op;
    op.header       = VectorPathOpPod::pack_header(
        VectorPathOpType::PRIM_LINE_SEGMENT,
        VectorCSGMode::UNION,
        VECTOR_OP_HAS_STROKE | VECTOR_OP_SURFACE_MARK,
        1u
    );
    op.style_slots  = VectorPathOpPod::pack_styles(kVectorStyleNone, p_stroke_slot);
    op.stroke_width = std::max(0.0f, p_width);
    op.p0           = p_a;
    op.p1           = p_b;
    op.opacity      = std::clamp(p_opacity, 0.0f, 1.0f);
    overlay_ops_.push_back(op);
    ++revision_;
}

void VectorGraphicCore::append_surface_mark_splash(
    const glm::vec2 &p_center,
    float p_radius,
    uint64_t p_seed,
    uint16_t p_fill_slot,
    float p_opacity
) {
    SeedStreamPOD rng(p_seed);
    append_surface_mark_circle(p_center, p_radius, p_fill_slot, p_opacity, p_radius * 0.08f);

    const uint32_t droplets = 4u + rng.next_range_u32(4u);
    for (uint32_t i = 0u; i < droplets; ++i) {
        const float angle = rng.next_float_range(0.0f, 6.2831853f);
        const float dist  = p_radius * rng.next_float_range(0.95f, 2.05f);
        const float r     = p_radius * rng.next_float_range(0.14f, 0.34f);
        const glm::vec2 pos = p_center + glm::vec2(std::cos(angle), std::sin(angle)) * dist;
        append_surface_mark_circle(pos, r, p_fill_slot, p_opacity * rng.next_float_range(0.75f, 1.0f), r * 0.1f);
    }
}

void VectorGraphicCore::clear_surface_marks() noexcept {
    if (!overlay_ops_.empty()) {
        overlay_ops_.clear();
        ++revision_;
    }
}

float VectorGraphicCore::_eval_op_distance(const VectorPathOpPod &p_op, const glm::vec2 &p_pt) const noexcept {
    switch (p_op.op_type()) {
        case VectorPathOpType::PRIM_CIRCLE:
            return SDFMath<float>::sd_circle(p_pt, p_op.p0, p_op.p1.x);
        case VectorPathOpType::PRIM_RECT:
            return sd_rounded_rect_2d(p_pt - p_op.p0, p_op.p1, p_op.p2.x);
        case VectorPathOpType::PRIM_ELLIPSE:
            return sd_ellipse_approx(p_pt - p_op.p0, p_op.p1);
        case VectorPathOpType::PRIM_LINE_SEGMENT:
            return SDFMath<float>::sd_segment_2d(p_pt, p_op.p0, p_op.p1, 0.0f);
        case VectorPathOpType::PRIM_QUADRATIC_BEZ:
            return sd_quadratic_bezier_2d(p_pt, p_op.p0, p_op.p1, p_op.p2);
        case VectorPathOpType::PRIM_CUBIC_BEZ:
            return sd_cubic_bezier_2d(p_pt, p_op.p0, p_op.p1, p_op.p2, p_op.p3);
        case VectorPathOpType::PRIM_ARC:
            return sd_arc_2d(p_pt, p_op.p0, p_op.p1.x, p_op.p2.x, p_op.p2.y);
        case VectorPathOpType::PRIM_POLYGON_REF: {
            if (p_op.payload_count < 3u ||
                static_cast<size_t>(p_op.payload_offset) + p_op.payload_count > payload_points_.size()) {
                return 1.0e6f;
            }
            const std::span<const glm::vec2> poly(
                payload_points_.data() + p_op.payload_offset,
                p_op.payload_count
            );
            return SDFMath<float>::sd_polygon_2d(poly, p_pt);
        }
        default:
            return 1.0e6f;
    }
}

glm::vec4 VectorGraphicCore::_resolve_style_color(uint16_t p_slot) const noexcept {
    if (p_slot < style_slots_.size()) {
        return style_slots_[p_slot].color_rgba;
    }
    return glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
}

void VectorGraphicCore::_composite_op_rgba(
    const VectorPathOpPod &p_op,
    const glm::vec2 &p_pt,
    float p_aa_width,
    glm::vec4 &r_rgba
) const noexcept {
    if (p_op.op_type() == VectorPathOpType::CSG_COMBINE) {
        return;
    }
    const float d = _eval_op_distance(p_op, p_pt);
    const float aa = std::max(1.0e-5f, p_aa_width + p_op.feather);
    const uint8_t flags = p_op.flags();

    if ((flags & VECTOR_OP_HAS_FILL) != 0u && p_op.fill_style_slot() != kVectorStyleNone) {
        const float cov = 1.0f - smoothstep_f(-aa, aa, d);
        if (cov > 1.0e-4f) {
            glm::vec4 col = _resolve_style_color(p_op.fill_style_slot());
            col.a *= cov * p_op.opacity;
            r_rgba = alpha_over(r_rgba, col);
        }
    }
    if ((flags & VECTOR_OP_HAS_STROKE) != 0u &&
        p_op.stroke_style_slot() != kVectorStyleNone &&
        p_op.stroke_width > 0.0f) {
        const float stroke_d = ((flags & VECTOR_OP_CLOSED) != 0u)
            ? (std::abs(d) - p_op.stroke_width * 0.5f)
            : (d - p_op.stroke_width * 0.5f);
        const float cov = 1.0f - smoothstep_f(-aa, aa, stroke_d);
        if (cov > 1.0e-4f) {
            glm::vec4 col = _resolve_style_color(p_op.stroke_style_slot());
            col.a *= cov * p_op.opacity;
            r_rgba = alpha_over(r_rgba, col);
        }
    }
}

float VectorGraphicCore::evaluate_sdf_2d(const glm::vec2 &p_pt) const noexcept {
    float acc = 1.0e6f;
    bool has_any = false;
    auto fold = [&](const VectorPathOpPod &op) noexcept {
        if (op.op_type() == VectorPathOpType::CSG_COMBINE) {
            return;
        }
        float d = _eval_op_distance(op, p_pt);
        if ((op.flags() & VECTOR_OP_CLOSED) == 0u && op.stroke_width > 0.0f) {
            d -= op.stroke_width * 0.5f;
        }
        if (!has_any) {
            acc = d;
            has_any = true;
        } else {
            acc = combine_dist_2d(op.csg_mode(), acc, d, op.smooth_k);
        }
    };
    for (const VectorPathOpPod &op : base_ops_) {
        fold(op);
    }
    for (const VectorPathOpPod &op : overlay_ops_) {
        fold(op);
    }
    return acc;
}

glm::vec4 VectorGraphicCore::evaluate_rgba(const glm::vec2 &p_pt, float p_aa_width) const noexcept {
    glm::vec4 out(0.0f);
    for (const VectorPathOpPod &op : base_ops_) {
        _composite_op_rgba(op, p_pt, p_aa_width, out);
    }
    for (const VectorPathOpPod &op : overlay_ops_) {
        _composite_op_rgba(op, p_pt, p_aa_width, out);
    }
    return out;
}

std::vector<float> VectorGraphicCore::rasterize_rgba32f(uint32_t p_width, uint32_t p_height) const {
    if (p_width == 0u || p_height == 0u) {
        return {};
    }
    std::vector<float> out(static_cast<size_t>(p_width) * p_height * 4u, 0.0f);
    const float sx = view_box_.z / static_cast<float>(p_width);
    const float sy = view_box_.w / static_cast<float>(p_height);
    const float aa = std::max(1.0e-5f, 0.75f * std::max(std::abs(sx), std::abs(sy)));
    for (uint32_t y = 0u; y < p_height; ++y) {
        const float py = view_box_.y + (static_cast<float>(y) + 0.5f) * sy;
        for (uint32_t x = 0u; x < p_width; ++x) {
            const float px = view_box_.x + (static_cast<float>(x) + 0.5f) * sx;
            const glm::vec4 c = evaluate_rgba(glm::vec2(px, py), aa);
            const size_t idx = (static_cast<size_t>(y) * p_width + x) * 4u;
            out[idx + 0u] = c.r;
            out[idx + 1u] = c.g;
            out[idx + 2u] = c.b;
            out[idx + 3u] = c.a;
        }
    }
    return out;
}

std::vector<float> VectorGraphicCore::rasterize_sdf_r32f(uint32_t p_width, uint32_t p_height) const {
    if (p_width == 0u || p_height == 0u) {
        return {};
    }
    std::vector<float> out(static_cast<size_t>(p_width) * p_height, 1.0e6f);
    const float sx = view_box_.z / static_cast<float>(p_width);
    const float sy = view_box_.w / static_cast<float>(p_height);
    for (uint32_t y = 0u; y < p_height; ++y) {
        const float py = view_box_.y + (static_cast<float>(y) + 0.5f) * sy;
        for (uint32_t x = 0u; x < p_width; ++x) {
            const float px = view_box_.x + (static_cast<float>(x) + 0.5f) * sx;
            out[static_cast<size_t>(y) * p_width + x] = evaluate_sdf_2d(glm::vec2(px, py));
        }
    }
    return out;
}

VectorGraphicHeaderPOD VectorGraphicCore::make_header() const noexcept {
    VectorGraphicHeaderPOD h;
    h.base_op_count       = static_cast<uint32_t>(base_ops_.size());
    h.overlay_op_count    = static_cast<uint32_t>(overlay_ops_.size());
    h.style_slot_count    = static_cast<uint32_t>(style_slots_.size());
    h.payload_point_count = static_cast<uint32_t>(payload_points_.size());
    h.view_box            = view_box_;
    return h;
}

std::vector<uint8_t> VectorGraphicCore::pack_ops_ssbo() const {
    const VectorGraphicHeaderPOD hdr = make_header();
    const size_t base_bytes    = base_ops_.size() * sizeof(VectorPathOpPod);
    const size_t overlay_bytes = overlay_ops_.size() * sizeof(VectorPathOpPod);
    std::vector<uint8_t> out(sizeof(VectorGraphicHeaderPOD) + base_bytes + overlay_bytes);
    std::memcpy(out.data(), &hdr, sizeof(hdr));
    if (base_bytes > 0u) {
        std::memcpy(out.data() + sizeof(hdr), base_ops_.data(), base_bytes);
    }
    if (overlay_bytes > 0u) {
        std::memcpy(out.data() + sizeof(hdr) + base_bytes, overlay_ops_.data(), overlay_bytes);
    }
    return out;
}

std::vector<uint8_t> VectorGraphicCore::pack_style_slots_ssbo() const {
    const size_t bytes = style_slots_.size() * sizeof(VectorStyleSlotPOD);
    std::vector<uint8_t> out(bytes);
    if (bytes > 0u) {
        std::memcpy(out.data(), style_slots_.data(), bytes);
    }
    return out;
}

} // namespace ideam::core

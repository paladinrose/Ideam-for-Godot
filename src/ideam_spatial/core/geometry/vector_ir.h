#pragma once

/**
 * @file vector_ir.h
 * @brief Contiguous 64-byte `VectorPathOpPod` 2D vector IR supporting `Spline2D` Bézier/arc
 *        segments, 2D primitives, `CSG2D` booleans, `PaletteBudgetResource`-bound fill/stroke
 *        slots, and appendable per-instance surface-mark overlays.
 *
 * @note Layer isolation: Pure C++26 (`ideam_spatial/core/geometry/`), ZERO `godot-cpp` includes.
 * @note Alignment & Layout:
 *       - `VectorPathOpPod`:        64 bytes, `alignas(64)`, trivially copyable, standard layout.
 *       - `VectorStyleSlotPOD`:     32 bytes, `alignas(16)`, trivially copyable, standard layout.
 *       - `VectorGraphicHeaderPOD`: 32 bytes, `alignas(16)`, trivially copyable, standard layout.
 * @note Thread-safety: Concurrent `evaluate_*()`, `rasterize_*()`, and `pack_*()` calls are
 *       lock-free safe once mutators finish.
 */

#include "export.h"
#include "core/geometry/sdf_math.h"
#include "core/primitives/palette_budget_core.h"
#include "core/splines/spline_2d.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace ideam::core {

inline constexpr uint16_t kVectorStyleNone = 0xFFFFu;

/**
 * @brief Opcode enum for `VectorPathOpPod` entries.
 */
enum class VectorPathOpType : uint8_t {
    PRIM_CIRCLE        = 0, ///< `p0`: center, `p1.x`: radius
    PRIM_RECT          = 1, ///< `p0`: center, `p1`: half extents, `p2.x`: corner rounding
    PRIM_ELLIPSE       = 2, ///< `p0`: center, `p1`: radii `(rx, ry)`
    PRIM_LINE_SEGMENT  = 3, ///< `p0`: start, `p1`: end
    PRIM_QUADRATIC_BEZ = 4, ///< `p0`: start, `p1`: control, `p2`: end
    PRIM_CUBIC_BEZ     = 5, ///< `p0`: start, `p1`: ctrl1, `p2`: ctrl2, `p3`: end
    PRIM_ARC           = 6, ///< `p0`: center, `p1`: `(radius, thickness_unused)`, `p2`: `(start_angle, end_angle)`
    PRIM_POLYGON_REF   = 7, ///< `payload_offset`, `payload_count` in `payload_points_`
    CSG_COMBINE        = 8  ///< Combines previous shape accumulator using `csg_mode` + `smooth_k`
};

/**
 * @brief Boolean combination mode for layered vector ops and surface marks.
 */
enum class VectorCSGMode : uint8_t {
    NONE               = 0,
    UNION              = 1,
    SUBTRACTION        = 2,
    INTERSECTION       = 3,
    XOR                = 4,
    SMOOTH_UNION       = 5,
    SMOOTH_SUBTRACTION = 6
};

/**
 * @brief Per-op flag bits packed inside `VectorPathOpPod::header`.
 */
enum VectorOpFlags : uint8_t {
    VECTOR_OP_NONE         = 0u,
    VECTOR_OP_CLOSED       = 1u << 0,
    VECTOR_OP_HAS_FILL     = 1u << 1,
    VECTOR_OP_HAS_STROKE   = 1u << 2,
    VECTOR_OP_SURFACE_MARK = 1u << 3
};

/**
 * @brief 64-byte GPU-aligned 2D vector path/primitive operation (`std430` 4x `vec4` layout).
 */
struct alignas(64) VectorPathOpPod {
    uint32_t  header         = 0u;          ///< `[0..7]=op_type, [8..15]=csg_mode, [16..23]=flags, [24..31]=layer_id`
    uint32_t  style_slots    = 0xFFFF0000u; ///< Low 16b = `fill_slot`, high 16b = `stroke_slot` (`0xFFFFu` = none)
    float     stroke_width   = 0.0f;
    float     smooth_k       = 0.0f;
    glm::vec2 p0{0.0f, 0.0f};
    glm::vec2 p1{0.0f, 0.0f};
    glm::vec2 p2{0.0f, 0.0f};
    glm::vec2 p3{0.0f, 0.0f};
    uint32_t  payload_offset = 0u;
    uint32_t  payload_count  = 0u;
    float     opacity        = 1.0f;
    float     feather        = 0.0f;

    [[nodiscard]] static constexpr uint32_t pack_header(
        VectorPathOpType p_type,
        VectorCSGMode p_csg = VectorCSGMode::UNION,
        uint8_t p_flags = VECTOR_OP_HAS_FILL,
        uint8_t p_layer = 0u
    ) noexcept {
        return static_cast<uint32_t>(p_type) |
               (static_cast<uint32_t>(p_csg) << 8u) |
               (static_cast<uint32_t>(p_flags) << 16u) |
               (static_cast<uint32_t>(p_layer) << 24u);
    }

    [[nodiscard]] static constexpr uint32_t pack_styles(uint16_t p_fill, uint16_t p_stroke) noexcept {
        return static_cast<uint32_t>(p_fill) | (static_cast<uint32_t>(p_stroke) << 16u);
    }

    [[nodiscard]] constexpr VectorPathOpType op_type() const noexcept {
        return static_cast<VectorPathOpType>(header & 0xFFu);
    }
    [[nodiscard]] constexpr VectorCSGMode csg_mode() const noexcept {
        return static_cast<VectorCSGMode>((header >> 8u) & 0xFFu);
    }
    [[nodiscard]] constexpr uint8_t flags() const noexcept {
        return static_cast<uint8_t>((header >> 16u) & 0xFFu);
    }
    [[nodiscard]] constexpr uint8_t layer_id() const noexcept {
        return static_cast<uint8_t>((header >> 24u) & 0xFFu);
    }
    [[nodiscard]] constexpr uint16_t fill_style_slot() const noexcept {
        return static_cast<uint16_t>(style_slots & 0xFFFFu);
    }
    [[nodiscard]] constexpr uint16_t stroke_style_slot() const noexcept {
        return static_cast<uint16_t>((style_slots >> 16u) & 0xFFFFu);
    }
};

static_assert(sizeof(VectorPathOpPod) == 64, "VectorPathOpPod must be exactly 64 bytes.");
static_assert(alignof(VectorPathOpPod) == 64, "VectorPathOpPod must be 64-byte aligned.");
static_assert(std::is_trivially_copyable_v<VectorPathOpPod>, "VectorPathOpPod must be trivially copyable.");
static_assert(std::is_standard_layout_v<VectorPathOpPod>, "VectorPathOpPod must be standard layout.");

/**
 * @brief 32-byte fill/stroke style slot bound to a `PaletteBudgetResource` swatch and focus tier.
 */
struct alignas(16) VectorStyleSlotPOD {
    glm::vec4 color_rgba{1.0f, 1.0f, 1.0f, 1.0f};
    uint32_t  palette_swatch_index = 0u;
    uint8_t   focus_tier           = 0u;
    uint8_t   force_bypass         = 0u;
    uint8_t   reserved[2]          = {0u, 0u};
    float     roughness            = 0.5f;
    float     metallic             = 0.0f;
};

static_assert(sizeof(VectorStyleSlotPOD) == 32, "VectorStyleSlotPOD must be exactly 32 bytes.");
static_assert(alignof(VectorStyleSlotPOD) == 16, "VectorStyleSlotPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<VectorStyleSlotPOD>, "VectorStyleSlotPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<VectorStyleSlotPOD>, "VectorStyleSlotPOD must be standard layout.");

/**
 * @brief 32-byte SSBO header preceding packed `base_ops` and appendable `overlay_ops`.
 */
struct alignas(16) VectorGraphicHeaderPOD {
    uint32_t  base_op_count       = 0u;
    uint32_t  overlay_op_count    = 0u;
    uint32_t  style_slot_count    = 0u;
    uint32_t  payload_point_count = 0u;
    glm::vec4 view_box{0.0f, 0.0f, 1.0f, 1.0f}; ///< `(x, y, width, height)`
};

static_assert(sizeof(VectorGraphicHeaderPOD) == 32, "VectorGraphicHeaderPOD must be exactly 32 bytes.");
static_assert(alignof(VectorGraphicHeaderPOD) == 16, "VectorGraphicHeaderPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<VectorGraphicHeaderPOD>, "VectorGraphicHeaderPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<VectorGraphicHeaderPOD>, "VectorGraphicHeaderPOD must be standard layout.");

/**
 * @brief Pure C++26 2D vector graphic document separating immutable base vector art from
 *        appendable per-instance surface-mark overlays (scratches, scorch marks, splashes).
 */
class IDEAM_SPATIAL_API VectorGraphicCore {
private:
    std::vector<VectorPathOpPod> base_ops_;
    std::vector<VectorPathOpPod> overlay_ops_;
    std::vector<glm::vec2> payload_points_;
    std::vector<VectorStyleSlotPOD> style_slots_;
    glm::vec4 view_box_{0.0f, 0.0f, 1.0f, 1.0f};
    uint32_t revision_ = 0u;

    [[nodiscard]] float _eval_op_distance(const VectorPathOpPod &p_op, const glm::vec2 &p_pt) const noexcept;
    [[nodiscard]] glm::vec4 _resolve_style_color(uint16_t p_slot) const noexcept;
    void _composite_op_rgba(
        const VectorPathOpPod &p_op,
        const glm::vec2 &p_pt,
        float p_aa_width,
        glm::vec4 &r_rgba
    ) const noexcept;

public:
    VectorGraphicCore() = default;
    ~VectorGraphicCore() = default;

    /** @brief Clears all base ops, overlay ops, payload points, and styles. */
    void clear() noexcept;

    void set_view_box(const glm::vec4 &p_view_box) noexcept { view_box_ = p_view_box; ++revision_; }
    [[nodiscard]] glm::vec4 view_box() const noexcept { return view_box_; }

    // --- Style Slots & PaletteBudgetResource Clamping ---
    void set_style_slot(uint16_t p_slot_index, const VectorStyleSlotPOD &p_slot);
    [[nodiscard]] VectorStyleSlotPOD get_style_slot(uint16_t p_slot_index) const noexcept;
    [[nodiscard]] size_t style_slot_count() const noexcept { return style_slots_.size(); }

    /**
     * @brief Applies `PaletteBudgetResource` swatch lookup and per-tier HSV/value clamping
     *        across all style slots using pure C++26 `clamp_color()`.
     */
    void apply_palette_clamps(
        std::span<const primitives::PaletteSwatchPOD> p_swatches,
        std::span<const primitives::PaletteTierClampPOD> p_tier_clamps,
        bool p_force_bypass = false
    ) noexcept;

    // --- Immutable Base Layer Authoring ---
    void add_circle(
        const glm::vec2 &p_center,
        float p_radius,
        uint16_t p_fill_slot = 0u,
        uint16_t p_stroke_slot = kVectorStyleNone,
        float p_stroke_width = 0.0f,
        VectorCSGMode p_csg = VectorCSGMode::UNION,
        float p_smooth_k = 0.0f
    );
    void add_rect(
        const glm::vec2 &p_center,
        const glm::vec2 &p_half_extents,
        float p_rounding = 0.0f,
        uint16_t p_fill_slot = 0u,
        uint16_t p_stroke_slot = kVectorStyleNone,
        float p_stroke_width = 0.0f,
        VectorCSGMode p_csg = VectorCSGMode::UNION,
        float p_smooth_k = 0.0f
    );
    void add_ellipse(
        const glm::vec2 &p_center,
        const glm::vec2 &p_radii,
        uint16_t p_fill_slot = 0u,
        uint16_t p_stroke_slot = kVectorStyleNone,
        float p_stroke_width = 0.0f,
        VectorCSGMode p_csg = VectorCSGMode::UNION
    );
    void add_segment(
        const glm::vec2 &p_a,
        const glm::vec2 &p_b,
        uint16_t p_stroke_slot = 0u,
        float p_stroke_width = 0.02f
    );
    void add_quadratic_bezier(
        const glm::vec2 &p_p0,
        const glm::vec2 &p_p1,
        const glm::vec2 &p_p2,
        uint16_t p_stroke_slot = 0u,
        float p_stroke_width = 0.02f
    );
    void add_cubic_bezier(
        const glm::vec2 &p_p0,
        const glm::vec2 &p_p1,
        const glm::vec2 &p_p2,
        const glm::vec2 &p_p3,
        uint16_t p_stroke_slot = 0u,
        float p_stroke_width = 0.02f
    );
    void add_arc(
        const glm::vec2 &p_center,
        float p_radius,
        float p_start_angle_rad,
        float p_end_angle_rad,
        uint16_t p_stroke_slot = 0u,
        float p_stroke_width = 0.02f
    );
    void add_polygon(
        std::span<const glm::vec2> p_points,
        uint16_t p_fill_slot = 0u,
        uint16_t p_stroke_slot = kVectorStyleNone,
        float p_stroke_width = 0.0f,
        VectorCSGMode p_csg = VectorCSGMode::UNION,
        float p_smooth_k = 0.0f
    );

    /**
     * @brief Lowers a `Spline2D<T>` into exact cubic Bézier / linear segment ops or a closed filled polygon.
     */
    template <typename T>
    void add_spline_2d(
        const Spline2D<T> &p_spline,
        uint16_t p_fill_slot = 0u,
        uint16_t p_stroke_slot = kVectorStyleNone,
        float p_stroke_width = 0.02f,
        bool p_fill_closed_polygon = true,
        int p_subdivisions = 10
    ) {
        const size_t sec_count = p_spline.get_section_count();
        if (sec_count == 0u) {
            return;
        }
        if (p_fill_closed_polygon && p_spline.get_wrap()) {
            const auto smoothed = p_spline.get_smoothed_points(p_subdivisions);
            if (smoothed.size() >= 3u) {
                std::vector<glm::vec2> pts;
                pts.reserve(smoothed.size());
                for (const auto &v : smoothed) {
                    pts.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
                }
                add_polygon(pts, p_fill_slot, p_stroke_slot, p_stroke_width);
                return;
            }
        }
        const uint16_t s_slot = (p_stroke_slot != kVectorStyleNone) ? p_stroke_slot : p_fill_slot;
        const auto coeffs = p_spline.bake_segment_coefficients();
        for (size_t i = 0; i < coeffs.size(); ++i) {
            // Convert cubic power basis P(t) = c0 + c1*t + c2*t^2 + c3*t^3 back to exact Bézier control points.
            const glm::vec2 c0(static_cast<float>(coeffs[i].c0.x), static_cast<float>(coeffs[i].c0.y));
            const glm::vec2 c1(static_cast<float>(coeffs[i].c1.x), static_cast<float>(coeffs[i].c1.y));
            const glm::vec2 c2(static_cast<float>(coeffs[i].c2.x), static_cast<float>(coeffs[i].c2.y));
            const glm::vec2 c3(static_cast<float>(coeffs[i].c3.x), static_cast<float>(coeffs[i].c3.y));
            const glm::vec2 b0 = c0;
            const glm::vec2 b1 = c0 + c1 * (1.0f / 3.0f);
            const glm::vec2 b2 = c0 + (c1 * 2.0f + c2) * (1.0f / 3.0f);
            const glm::vec2 b3 = c0 + c1 + c2 + c3;
            add_cubic_bezier(b0, b1, b2, b3, s_slot, p_stroke_width);
        }
    }

    void add_csg_combine(VectorCSGMode p_mode, float p_smooth_k = 0.0f);

    // --- Appendable Per-Instance Surface-Mark Overlays (Never Mutates `base_ops_`) ---
    void append_surface_mark_op(const VectorPathOpPod &p_op);
    void append_surface_mark_circle(
        const glm::vec2 &p_center,
        float p_radius,
        uint16_t p_fill_slot = 0u,
        float p_opacity = 1.0f,
        float p_feather = 0.005f
    );
    void append_surface_mark_scratch(
        const glm::vec2 &p_a,
        const glm::vec2 &p_b,
        float p_width,
        uint16_t p_stroke_slot = 0u,
        float p_opacity = 1.0f
    );
    /** @brief Appends a deterministic potion/scorch splash cluster (main blob + satellite droplets). */
    void append_surface_mark_splash(
        const glm::vec2 &p_center,
        float p_radius,
        uint64_t p_seed,
        uint16_t p_fill_slot = 0u,
        float p_opacity = 0.9f
    );
    void clear_surface_marks() noexcept;

    // --- Introspection ---
    [[nodiscard]] const std::vector<VectorPathOpPod> &base_ops() const noexcept { return base_ops_; }
    [[nodiscard]] const std::vector<VectorPathOpPod> &overlay_ops() const noexcept { return overlay_ops_; }
    [[nodiscard]] const std::vector<glm::vec2> &payload_points() const noexcept { return payload_points_; }
    [[nodiscard]] const std::vector<VectorStyleSlotPOD> &style_slots() const noexcept { return style_slots_; }
    [[nodiscard]] size_t base_op_count() const noexcept { return base_ops_.size(); }
    [[nodiscard]] size_t overlay_op_count() const noexcept { return overlay_ops_.size(); }
    [[nodiscard]] uint32_t revision() const noexcept { return revision_; }

    // --- Analytic Evaluation, Rasterization & GPU Packing ---
    [[nodiscard]] float evaluate_sdf_2d(const glm::vec2 &p_pt) const noexcept;
    [[nodiscard]] glm::vec4 evaluate_rgba(const glm::vec2 &p_pt, float p_aa_width = 0.002f) const noexcept;
    [[nodiscard]] std::vector<float> rasterize_rgba32f(uint32_t p_width, uint32_t p_height) const;
    [[nodiscard]] std::vector<float> rasterize_sdf_r32f(uint32_t p_width, uint32_t p_height) const;

    [[nodiscard]] VectorGraphicHeaderPOD make_header() const noexcept;
    /** @brief Packs `[VectorGraphicHeaderPOD (32B) | base_ops (N*64B) | overlay_ops (M*64B)]`. */
    [[nodiscard]] std::vector<uint8_t> pack_ops_ssbo() const;
    /** @brief Packs `style_slots_` as raw `std430` bytes (32B per slot). */
    [[nodiscard]] std::vector<uint8_t> pack_style_slots_ssbo() const;
};

} // namespace ideam::core

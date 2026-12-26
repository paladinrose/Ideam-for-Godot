#pragma once

/**
 * @file sdf_ir.h
 * @brief Unified 32-byte GPU-aligned 2D/3D SDF bytecode IR with immutable base slices and
 *        O(1) appendable per-instance CSG delta slices.
 *
 * Generalizes `CSGSplineOpPod` (16B) into `SDFInstructionPOD` (32B, `alignas(16)`), which maps
 * bit-identically to both `std430` Vulkan SSBOs and pairs of `RGBA32F` texels inside Godot 4.7
 * Forward+ spatial/canvas shaders (`ideam_sdf_core.gdshaderinc`).
 *
 * @note Layer isolation: Pure C++26 (`ideam_spatial/core/geometry/`), ZERO `godot-cpp` includes.
 * @note Alignment & Layout:
 *       - `SDFInstructionPOD`: 32 bytes, `alignas(16)`, trivially copyable, standard layout.
 *       - `SDFPayloadVec4POD`: 16 bytes, `alignas(16)`, trivially copyable, standard layout.
 *       - `SDFSamplePOD`:      16 bytes, `alignas(16)`, trivially copyable, standard layout.
 *       - `SDFOpSliceHeaderPOD`: 32 bytes, `alignas(16)`, trivially copyable, standard layout.
 * @note Thread-safety: Once compiled/modified on the owner thread, `evaluate_*()`, `pack_*()`,
 *       and `bake_*()` are `const` and lock-free safe across worker threads.
 */

#include "export.h"
#include "core/geometry/sdf_math.h"

#include <glm/glm.hpp>

#include <bit>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace ideam::core {

struct CSGSplineOpPod;

inline constexpr uint32_t kSDFInvalidPayloadIndex = 0xFFFFFFFFu;
inline constexpr uint32_t kSDFEvalMaxStackDepth   = 16u;
inline constexpr uint32_t kSDFEvalMaxDomainDepth  = 8u;

inline constexpr uint32_t kSDFSliceFlag2D         = 1u << 0;
inline constexpr uint32_t kSDFSliceFlagDirtyDelta = 1u << 1;

/**
 * @brief Instruction opcodes for the unified 2D/3D SDF postfix stack VM.
 *
 * Binary combinators pop operand `B` then `A` and push `op(A, B)`.
 * Domain operators push the current query point onto the 8-deep domain stack before modifying
 * it; `OP_DOMAIN_POP` restores the previous query point.
 */
enum class SDFOpCode : uint8_t {
    NOP = 0,

    // --- 2D Primitives ---
    PRIM_CIRCLE_2D       = 1,  ///< `p0,p1`: center, `p2`: radius
    PRIM_BOX_2D          = 2,  ///< `p0,p1`: center, `p2,p3`: half extents
    PRIM_ROUNDED_BOX_2D  = 3,  ///< `p0,p1`: center, `p2,p3`: half extents, `p4`: corner radius
    PRIM_ORIENTED_BOX_2D = 4,  ///< `p0,p1`: a, `p2,p3`: b, `p4`: thickness
    PRIM_SEGMENT_2D      = 5,  ///< `p0,p1`: a, `p2,p3`: b, `p4`: radius
    PRIM_POLYGON_2D_REF  = 6,  ///< `payload_index`: start vec4 (each stores `(x, y)` pair in xy/zw), `p0`: count, `p1`: rounding
    PRIM_CHLADNI_2D      = 7,  ///< `p0`: mode_n, `p1`: mode_m, `p2`: amp_a, `p3`: amp_b, `p4`: scale
    PRIM_POLYLINE_2D_REF = 8,  ///< `payload_index`: start vec4; `p0`: vertex count (>=2); `p1`: uniform radius when `aux_tag==0`; when `aux_tag==1`, each vec4 is `(x, y, radius, extra)`

    // --- 3D Primitives ---
    PRIM_SPHERE_3D       = 16, ///< `p0,p1,p2`: center, `p3`: radius
    PRIM_BOX_3D          = 17, ///< `p0,p1,p2`: center, `p3,p4,p5`: half extents
    PRIM_ROUNDED_BOX_3D  = 18, ///< `p0,p1,p2`: center, `p3,p4,p5`: half extents; `payload[idx].x` or `aux_tag/255` rounding
    PRIM_CAPSULE_3D      = 19, ///< Inline vertical `(center.xyz, half_h, r)` OR payload `a.xyz, b.xyz, r` if `payload_index != INVALID`
    PRIM_TORUS_3D        = 20, ///< `p0,p1,p2`: center, `p3`: major_r, `p4`: minor_r
    PRIM_CYLINDER_3D     = 21, ///< `p0,p1,p2`: center, `p3`: radius, `p4`: half_h, `p5`: rounding
    PRIM_ROUND_CONE_3D   = 22, ///< Payload `[a.xyz, r1], [b.xyz, r2]` OR inline vertical `(center.xyz, half_h, r1, r2)`
    PRIM_ELLIPSOID_3D    = 23, ///< `p0,p1,p2`: center, `p3,p4,p5`: radii
    PRIM_HALF_SPACE_3D   = 24, ///< `p0,p1,p2`: unit normal, `p3`: offset along normal (`dot(n, p) - d`)

    // --- Domain Transforms & Symmetry Folds ---
    OP_DOMAIN_PUSH_TRANSFORM = 40, ///< Payload `[row0(xyz,tx), row1(xyz,ty), row2(xyz,tz)]`, `p0`: distance scale factor (>0)
    OP_DOMAIN_REPEAT_2D      = 41, ///< `p0,p1`: cell period `(px, py)` (applies to XY in 2D or XZ in 3D when `aux_tag & 1`)
    OP_DOMAIN_REPEAT_3D      = 42, ///< `p0,p1,p2`: cell period `(px, py, pz)`
    OP_DOMAIN_MIRROR         = 43, ///< `aux_tag`: bit0=X, bit1=Y, bit2=Z; `p0,p1,p2`: mirror origin offset
    OP_DOMAIN_WALLPAPER_FOLD = 44, ///< Payload `[t1.xy, t2.xy], [origin.xy, inv_b00, inv_b01], [inv_b10, inv_b11, group_id, xz_flag]`
    OP_DOMAIN_REVOLVE        = 45, ///< `p0`: radial offset, `p1`: flute count, `p2`: flute depth; `aux_tag`: axis `0=Y, 1=X, 2=Z`
    OP_DOMAIN_POP            = 47, ///< Pops domain stack back to parent query coordinate

    // --- Unary Distance Modifiers ---
    OP_NEGATE = 48, ///< `d = -d`
    OP_ONION  = 49, ///< `d = abs(d) - p0`
    OP_ROUND  = 50, ///< `d = d - p0`

    // --- Binary CSG Combinators ---
    OP_UNION               = 64, ///< `min(A, B)`
    OP_SUBTRACTION         = 65, ///< `max(A, -B)`
    OP_INTERSECTION        = 66, ///< `max(A, B)`
    OP_XOR                 = 67, ///< `max(min(A, B), -max(A, B))`
    OP_SMOOTH_UNION        = 68, ///< `smin(A, B, p0)`
    OP_SMOOTH_SUBTRACTION  = 69, ///< `smax(A, -B, p0)`
    OP_SMOOTH_INTERSECTION = 70  ///< `smax(A, B, p0)`
};

/**
 * @brief 32-byte GPU-aligned SDF instruction POD (`std430` SSBO & 2x `RGBA32F` texels).
 *
 * Texel layout when packed to `RGBA32F`:
 * - Texel `2*i + 0`: `(uintBitsToFloat(header), uintBitsToFloat(payload_index), p0, p1)`
 * - Texel `2*i + 1`: `(p2, p3, p4, p5)`
 */
struct alignas(16) SDFInstructionPOD {
    uint32_t header        = 0u;                      ///< `[0..7]=opcode, [8..15]=flags, [16..23]=style_slot_id, [24..31]=aux_tag`
    uint32_t payload_index = kSDFInvalidPayloadIndex; ///< Start index in `SDFPayloadVec4POD` array, or `0xFFFFFFFFu`.
    float    p0            = 0.0f;
    float    p1            = 0.0f;
    float    p2            = 0.0f;
    float    p3            = 0.0f;
    float    p4            = 0.0f;
    float    p5            = 0.0f;

    /** @brief Packs opcode, flags, semantic style slot, and aux tag into `header`. */
    [[nodiscard]] static constexpr uint32_t pack_header(
        SDFOpCode p_op,
        uint8_t p_flags = 0u,
        uint8_t p_style_slot = 0u,
        uint8_t p_aux_tag = 0u
    ) noexcept {
        return static_cast<uint32_t>(p_op) |
               (static_cast<uint32_t>(p_flags) << 8u) |
               (static_cast<uint32_t>(p_style_slot) << 16u) |
               (static_cast<uint32_t>(p_aux_tag) << 24u);
    }

    /** @brief Extracts the instruction opcode. */
    [[nodiscard]] constexpr SDFOpCode opcode() const noexcept {
        return static_cast<SDFOpCode>(header & 0xFFu);
    }
    /** @brief Extracts instruction flags. */
    [[nodiscard]] constexpr uint8_t flags() const noexcept {
        return static_cast<uint8_t>((header >> 8u) & 0xFFu);
    }
    /** @brief Extracts the semantic material/style slot index (`0..255`). */
    [[nodiscard]] constexpr uint8_t style_slot_id() const noexcept {
        return static_cast<uint8_t>((header >> 16u) & 0xFFu);
    }
    /** @brief Extracts the opcode-specific auxiliary tag byte. */
    [[nodiscard]] constexpr uint8_t aux_tag() const noexcept {
        return static_cast<uint8_t>((header >> 24u) & 0xFFu);
    }

    /**
     * @brief Losslessly converts a legacy 16-byte `CSGSplineOpPod` into a 32-byte `SDFInstructionPOD`.
     */
    [[nodiscard]] static SDFInstructionPOD from_csg_spline_op(
        const CSGSplineOpPod &p_op,
        uint8_t p_style_slot = 0u
    ) noexcept;
};

static_assert(sizeof(SDFInstructionPOD) == 32, "SDFInstructionPOD must be exactly 32 bytes.");
static_assert(alignof(SDFInstructionPOD) == 16, "SDFInstructionPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<SDFInstructionPOD>, "SDFInstructionPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<SDFInstructionPOD>, "SDFInstructionPOD must be standard layout.");

/**
 * @brief 16-byte auxiliary payload vector accompanying `SDFInstructionPOD`.
 */
struct alignas(16) SDFPayloadVec4POD {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
};

static_assert(sizeof(SDFPayloadVec4POD) == 16, "SDFPayloadVec4POD must be exactly 16 bytes.");
static_assert(alignof(SDFPayloadVec4POD) == 16, "SDFPayloadVec4POD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<SDFPayloadVec4POD>, "SDFPayloadVec4POD must be trivially copyable.");
static_assert(std::is_standard_layout_v<SDFPayloadVec4POD>, "SDFPayloadVec4POD must be standard layout.");

/**
 * @brief 16-byte SDF sample carrying signed distance and semantic material blend weights.
 */
struct alignas(16) SDFSamplePOD {
    float    distance = 1.0e6f; ///< Signed distance (negative inside, positive outside).
    uint32_t style_a  = 0u;     ///< Primary semantic material/style slot.
    uint32_t style_b  = 0u;     ///< Secondary blended material/style slot.
    float    blend    = 0.0f;   ///< Blend factor `[0..1]` from `style_a` toward `style_b`.
};

static_assert(sizeof(SDFSamplePOD) == 16, "SDFSamplePOD must be exactly 16 bytes.");
static_assert(alignof(SDFSamplePOD) == 16, "SDFSamplePOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<SDFSamplePOD>, "SDFSamplePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<SDFSamplePOD>, "SDFSamplePOD must be standard layout.");

/**
 * @brief 32-byte header describing an immutable base op-range plus appendable delta slice.
 */
struct alignas(16) SDFOpSliceHeaderPOD {
    uint32_t base_op_offset  = 0u;
    uint32_t base_op_count   = 0u;
    uint32_t delta_op_offset = 0u;
    uint32_t delta_op_count  = 0u;
    uint32_t payload_offset  = 0u;
    uint32_t payload_count   = 0u;
    uint32_t revision        = 0u;
    uint32_t flags           = 0u; ///< Bitmask of `kSDFSliceFlag*`.
};

static_assert(sizeof(SDFOpSliceHeaderPOD) == 32, "SDFOpSliceHeaderPOD must be exactly 32 bytes.");
static_assert(alignof(SDFOpSliceHeaderPOD) == 16, "SDFOpSliceHeaderPOD must be 16-byte aligned.");
static_assert(std::is_trivially_copyable_v<SDFOpSliceHeaderPOD>, "SDFOpSliceHeaderPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<SDFOpSliceHeaderPOD>, "SDFOpSliceHeaderPOD must be standard layout.");

/**
 * @brief Stateless raw-span evaluator used by both `SDFBytecodeStream` and `TaskGraphDOD` kernels.
 */
[[nodiscard]] IDEAM_SPATIAL_API SDFSamplePOD evaluate_sdf_slices_3d(
    const glm::vec3 &p_pos,
    std::span<const SDFInstructionPOD> p_base_ops,
    std::span<const SDFInstructionPOD> p_delta_ops,
    std::span<const SDFPayloadVec4POD> p_payloads
) noexcept;

/**
 * @brief Stateless 2D raw-span evaluator mirroring `evaluate_sdf_slices_3d`.
 */
[[nodiscard]] IDEAM_SPATIAL_API SDFSamplePOD evaluate_sdf_slices_2d(
    const glm::vec2 &p_pos,
    std::span<const SDFInstructionPOD> p_base_ops,
    std::span<const SDFInstructionPOD> p_delta_ops,
    std::span<const SDFPayloadVec4POD> p_payloads
) noexcept;

/**
 * @brief Compiled SDF bytecode stream separating immutable base geometry ops from appendable
 *        per-instance CSG delta ops (carving, dents, erosion without recompiling base assets).
 */
class IDEAM_SPATIAL_API SDFBytecodeStream {
private:
    std::vector<SDFInstructionPOD> base_ops_;
    std::vector<SDFInstructionPOD> delta_ops_;
    std::vector<SDFPayloadVec4POD> payloads_;
    glm::vec3 bounds_min_{-1.0f, -1.0f, -1.0f};
    glm::vec3 bounds_max_{1.0f, 1.0f, 1.0f};
    uint32_t revision_ = 0u;
    bool is_2d_        = false;
    bool has_bounds_   = false;

    void _expand_bounds(const glm::vec3 &p_min, const glm::vec3 &p_max) noexcept;

public:
    SDFBytecodeStream() = default;
    ~SDFBytecodeStream() = default;

    /** @brief Clears base ops, delta ops, payloads, and bounds. */
    void clear() noexcept;

    /** @brief Marks whether this stream primarily encodes a 2D SDF field. */
    void set_is_2d(bool p_is_2d) noexcept { is_2d_ = p_is_2d; }
    [[nodiscard]] bool is_2d() const noexcept { return is_2d_; }

    /** @brief Appends an auxiliary `SDFPayloadVec4POD` and returns its start index. */
    uint32_t append_payload(const SDFPayloadVec4POD &p_val);
    /** @brief Appends a contiguous span of `SDFPayloadVec4POD` entries and returns the start index. */
    uint32_t append_payloads(std::span<const SDFPayloadVec4POD> p_vals);

    /** @brief Appends an immutable base instruction and optionally expands bounds. */
    void append_base_op(const SDFInstructionPOD &p_op);
    /** @brief Appends a per-instance delta instruction without mutating `base_ops_`. */
    void append_delta_op(const SDFInstructionPOD &p_op);

    /** @brief Explicitly expands the cached local AABB bounds. */
    void expand_bounds(const glm::vec3 &p_min, const glm::vec3 &p_max) noexcept { _expand_bounds(p_min, p_max); }
    /** @brief Explicitly sets the cached local AABB bounds. */
    void set_bounds(const glm::vec3 &p_min, const glm::vec3 &p_max) noexcept;

    // --- O(1) Appendable Per-Instance CSG Delta Helpers ---
    void append_delta_sphere_3d(
        const glm::vec3 &p_center,
        float p_radius,
        SDFOpCode p_combine_op = SDFOpCode::OP_SMOOTH_SUBTRACTION,
        float p_smooth_k = 0.04f,
        uint8_t p_style_slot = 0u
    );
    void append_delta_box_3d(
        const glm::vec3 &p_center,
        const glm::vec3 &p_half_extents,
        float p_rounding = 0.0f,
        SDFOpCode p_combine_op = SDFOpCode::OP_SUBTRACTION,
        float p_smooth_k = 0.0f,
        uint8_t p_style_slot = 0u
    );
    void append_delta_capsule_3d(
        const glm::vec3 &p_a,
        const glm::vec3 &p_b,
        float p_radius,
        SDFOpCode p_combine_op = SDFOpCode::OP_SMOOTH_SUBTRACTION,
        float p_smooth_k = 0.04f,
        uint8_t p_style_slot = 0u
    );
    void append_delta_circle_2d(
        const glm::vec2 &p_center,
        float p_radius,
        SDFOpCode p_combine_op = SDFOpCode::OP_SMOOTH_SUBTRACTION,
        float p_smooth_k = 0.02f,
        uint8_t p_style_slot = 0u
    );
    /** @brief Clears only the per-instance delta slice, restoring the immutable base field. */
    void clear_deltas() noexcept;
    /** @brief Appends `delta_ops_` onto `base_ops_`, clears `delta_ops_`, and bumps `revision_`. */
    void bake_deltas_into_base();

    // --- Zero-Allocation CPU Evaluation ---
    [[nodiscard]] SDFSamplePOD evaluate_sample_3d(const glm::vec3 &p_pos) const noexcept;
    [[nodiscard]] float evaluate_sdf_3d(const glm::vec3 &p_pos) const noexcept {
        return evaluate_sample_3d(p_pos).distance;
    }
    /** @brief Computes normalized 4-tap tetrahedron SDF gradient normal. */
    [[nodiscard]] glm::vec3 evaluate_gradient_3d(const glm::vec3 &p_pos, float p_eps = 1.0e-3f) const noexcept;

    [[nodiscard]] SDFSamplePOD evaluate_sample_2d(const glm::vec2 &p_pos) const noexcept;
    [[nodiscard]] float evaluate_sdf_2d(const glm::vec2 &p_pos) const noexcept {
        return evaluate_sample_2d(p_pos).distance;
    }

    // --- Introspection ---
    [[nodiscard]] const std::vector<SDFInstructionPOD> &base_ops() const noexcept { return base_ops_; }
    [[nodiscard]] const std::vector<SDFInstructionPOD> &delta_ops() const noexcept { return delta_ops_; }
    [[nodiscard]] const std::vector<SDFPayloadVec4POD> &payloads() const noexcept { return payloads_; }
    [[nodiscard]] size_t base_op_count() const noexcept { return base_ops_.size(); }
    [[nodiscard]] size_t delta_op_count() const noexcept { return delta_ops_.size(); }
    [[nodiscard]] size_t total_op_count() const noexcept { return base_ops_.size() + delta_ops_.size(); }
    [[nodiscard]] size_t payload_count() const noexcept { return payloads_.size(); }
    [[nodiscard]] uint32_t revision() const noexcept { return revision_; }
    [[nodiscard]] bool has_bounds() const noexcept { return has_bounds_; }
    [[nodiscard]] glm::vec3 bounds_min() const noexcept { return bounds_min_; }
    [[nodiscard]] glm::vec3 bounds_max() const noexcept { return bounds_max_; }

    // --- GPU Packing & Distance Field Baking ---
    [[nodiscard]] SDFOpSliceHeaderPOD make_slice_header() const noexcept;
    /** @brief Packs `[SDFOpSliceHeaderPOD (32B) | base_ops | delta_ops]` for `std430` SSBO upload. */
    [[nodiscard]] std::vector<uint8_t> pack_instructions_ssbo() const;
    /** @brief Packs instructions as 2 `RGBA32F` texels (8 floats) per instruction (`base_ops` then `delta_ops`). */
    [[nodiscard]] std::vector<float> pack_instructions_rgba32f() const;
    /** @brief Packs payload vec4 array as raw `std430` bytes. */
    [[nodiscard]] std::vector<uint8_t> pack_payloads_ssbo() const;
    /** @brief Packs payload vec4 array as 1 `RGBA32F` texel (4 floats) per entry. */
    [[nodiscard]] std::vector<float> pack_payloads_rgba32f() const;

    /** @brief Bakes a row-major 2D float32 signed distance grid over `[p_min, p_max]`. */
    [[nodiscard]] std::vector<float> bake_grid_2d(
        uint32_t p_width,
        uint32_t p_height,
        const glm::vec2 &p_min,
        const glm::vec2 &p_max
    ) const;

    /** @brief Bakes a row-major 3D float32 signed distance volume over `[p_min, p_max]`. */
    [[nodiscard]] std::vector<float> bake_grid_3d(
        uint32_t p_width,
        uint32_t p_height,
        uint32_t p_depth,
        const glm::vec3 &p_min,
        const glm::vec3 &p_max
    ) const;
};

} // namespace ideam::core

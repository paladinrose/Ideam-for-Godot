#pragma once

/**
 * @file render_tier_classifier.h
 * @brief Lean Godot `RefCounted` facade over `RenderTierClassifierMetadataLogic` (Wave 1).
 *
 * Exposes `RenderTier` and `RenderTierFlags` constants and runs the VR stereo screen-size +
 * hysteresis + damage classifier across entity batches into `tiers` (`lod_levels[]`) and
 * `group_masks[]`.
 */

#include "export.h"
#include "core/primitives/render_tier_contract.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Wave 1 VR stereo multi-representation LOD classifier (`0 = Impostor/HLOD` .. `3 = Live SDF`).
 */
class IDEAM_FOUNDATION_API RenderTierClassifier : public godot::RefCounted {
    GDCLASS(RenderTierClassifier, godot::RefCounted)

public:
    enum RenderTierConst : int32_t {
        TIER_IMPOSTOR_HLOD         = 0,
        TIER_LOW_POLY              = 1,
        TIER_HIGH_POLY_VECTOR_TILE = 2,
        TIER_LIVE_SDF              = 3
    };

    enum RenderTierFlagsConst : int32_t {
        FLAG_DIRTY_SDF_DELTA      = 1 << 0,
        FLAG_DIRTY_VECTOR_SURFACE = 1 << 1,
        FLAG_NEEDS_PHYSICS_REBAKE = 1 << 2,
        FLAG_HERO_LIGHT_PRIORITY  = 1 << 3,
        FLAG_FORCE_LIVE_SDF       = 1 << 4,
        FLAG_HAS_ACTIVE_DAMAGE    = 1 << 5
    };

private:
    godot::Vector3 eye_left_  = godot::Vector3(-0.032f, 1.6f, 0.0f);
    godot::Vector3 eye_right_ = godot::Vector3(0.032f, 1.6f, 0.0f);
    float focal_scale_        = 900.0f;
    float tier0_max_px_       = 24.0f;
    float tier1_max_px_       = 96.0f;
    float tier2_max_px_       = 280.0f;
    float hysteresis_ratio_   = 0.12f;
    float max_sdf_distance_   = 12.0f;

protected:
    static void _bind_methods();

public:
    RenderTierClassifier() = default;
    ~RenderTierClassifier() override = default;

    void set_eye_left(const godot::Vector3 &p_pos) noexcept { eye_left_ = p_pos; }
    [[nodiscard]] godot::Vector3 get_eye_left() const noexcept { return eye_left_; }

    void set_eye_right(const godot::Vector3 &p_pos) noexcept { eye_right_ = p_pos; }
    [[nodiscard]] godot::Vector3 get_eye_right() const noexcept { return eye_right_; }

    void set_focal_scale(float p_val) noexcept;
    [[nodiscard]] float get_focal_scale() const noexcept { return focal_scale_; }

    void set_tier0_max_px(float p_val) noexcept;
    [[nodiscard]] float get_tier0_max_px() const noexcept { return tier0_max_px_; }

    void set_tier1_max_px(float p_val) noexcept;
    [[nodiscard]] float get_tier1_max_px() const noexcept { return tier1_max_px_; }

    void set_tier2_max_px(float p_val) noexcept;
    [[nodiscard]] float get_tier2_max_px() const noexcept { return tier2_max_px_; }

    void set_hysteresis_ratio(float p_val) noexcept;
    [[nodiscard]] float get_hysteresis_ratio() const noexcept { return hysteresis_ratio_; }

    void set_max_sdf_distance(float p_val) noexcept;
    [[nodiscard]] float get_max_sdf_distance() const noexcept { return max_sdf_distance_; }

    /**
     * @brief Runs `RenderTierClassifierMetadataLogic` over a batch of entities and returns
     *        `{tiers: PackedByteArray, group_masks: PackedInt32Array}`.
     */
    [[nodiscard]] godot::Dictionary classify_batch(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedFloat32Array &p_radii,
        const godot::PackedInt32Array &p_state_flags = godot::PackedInt32Array(),
        const godot::PackedByteArray &p_prev_tiers = godot::PackedByteArray()
    ) const;
};

} // namespace ideam::godot_ext

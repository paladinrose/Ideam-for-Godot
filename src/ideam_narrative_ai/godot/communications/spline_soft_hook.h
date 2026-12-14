#pragma once

/**
 * @file spline_soft_hook.h
 * @brief Zero-include Tier 3 -> Tier 1 soft-hook helpers for `Spline1DResource` and `Spline2DResource`.
 *
 * `ideam_narrative_ai` does not link against `ideam_spatial` (`scripts/pack_manifest.py`).
 * These helpers inspect and invoke `Spline1DResource` / `Spline2DResource` dynamically via
 * `godot::Object::call()` and `godot::ClassDB::instantiate()` so prosody contours and reveal
 * curves work seamlessly when `ideam_spatial` is loaded and degrade cleanly otherwise.
 */

#include "core/communications/communications_common.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <algorithm>
#include <span>

namespace ideam::godot_ext::detail {

/**
 * @brief Samples a normalized 1D reveal curve (`Spline1DResource` or compatible `Resource`).
 * @param p_spline Soft-referenced spline resource (`Spline1DResource`).
 * @param p_t Normalized progress `[0.0 .. 1.0]`.
 * @param p_fallback Value returned when no valid spline with points is bound.
 */
[[nodiscard]] inline float sample_spline_1d_soft(
    const godot::Ref<godot::Resource> &p_spline,
    float p_t,
    float p_fallback
) {
    if (p_spline.is_null()) {
        return p_fallback;
    }
    static const godot::StringName kGetPointCount("get_point_count");
    if (!p_spline->has_method(kGetPointCount)) {
        return p_fallback;
    }
    const int count = static_cast<int>(p_spline->call(kGetPointCount));
    if (count <= 0) {
        return p_fallback;
    }

    const float clamped_t = std::clamp(p_t, 0.0f, 1.0f);
    static const godot::StringName kSampleNorm("sample_normalized");
    static const godot::StringName kSample("sample");
    godot::Variant res;
    if (p_spline->has_method(kSampleNorm)) {
        res = p_spline->call(kSampleNorm, clamped_t);
    } else if (p_spline->has_method(kSample)) {
        res = p_spline->call(kSample, clamped_t, true);
    } else {
        return p_fallback;
    }

    if (res.get_type() == godot::Variant::FLOAT || res.get_type() == godot::Variant::INT) {
        return std::clamp(static_cast<float>(res), 0.0f, 1.0f);
    }
    return p_fallback;
}

/**
 * @brief Samples a normalized 2D prosody curve (`Spline2DResource`, `X = Volume, Y = Pitch`).
 * @param p_spline Soft-referenced spline resource (`Spline2DResource`).
 * @param p_t Normalized progress `[0.0 .. 1.0]`.
 * @param p_fallback Value returned when no valid spline with points is bound.
 */
[[nodiscard]] inline godot::Vector2 sample_spline_2d_soft(
    const godot::Ref<godot::Resource> &p_spline,
    float p_t,
    const godot::Vector2 &p_fallback
) {
    if (p_spline.is_null()) {
        return p_fallback;
    }
    static const godot::StringName kGetPointCount("get_point_count");
    if (!p_spline->has_method(kGetPointCount)) {
        return p_fallback;
    }
    const int count = static_cast<int>(p_spline->call(kGetPointCount));
    if (count <= 0) {
        return p_fallback;
    }

    const float clamped_t = std::clamp(p_t, 0.0f, 1.0f);
    static const godot::StringName kSampleNorm("sample_normalized");
    static const godot::StringName kSample("sample");
    godot::Variant res;
    if (p_spline->has_method(kSampleNorm)) {
        res = p_spline->call(kSampleNorm, clamped_t);
    } else if (p_spline->has_method(kSample)) {
        res = p_spline->call(kSample, clamped_t, true);
    } else {
        return p_fallback;
    }

    if (res.get_type() == godot::Variant::VECTOR2) {
        return static_cast<godot::Vector2>(res);
    }
    return p_fallback;
}

/**
 * @brief Populates (and optionally instantiates via `ClassDB`) a `Spline2DResource` from `ProsodySamplePOD` points.
 * @param r_spline In/out soft-referenced `Spline2DResource`.
 * @param p_contour Parsed `(volume_gain, pitch_multiplier)` contour samples.
 */
inline void populate_prosody_spline_2d_soft(
    godot::Ref<godot::Resource> &r_spline,
    std::span<const core::ProsodySamplePOD> p_contour
) {
    if (p_contour.empty()) {
        return;
    }
    static const godot::StringName kSpline2DClass("Spline2DResource");
    if (r_spline.is_null() &&
        godot::ClassDB::class_exists(kSpline2DClass) &&
        godot::ClassDB::can_instantiate(kSpline2DClass)) {
        godot::Variant v = godot::ClassDB::instantiate(kSpline2DClass);
        r_spline = godot::Ref<godot::Resource>(godot::Object::cast_to<godot::Resource>(v.operator godot::Object *()));
    }
    if (r_spline.is_null()) {
        return;
    }

    static const godot::StringName kClearPoints("clear_points");
    static const godot::StringName kClear("clear");
    static const godot::StringName kAddPoint("add_point");

    if (r_spline->has_method(kClearPoints)) {
        r_spline->call(kClearPoints);
    } else if (r_spline->has_method(kClear)) {
        r_spline->call(kClear);
    }

    if (r_spline->has_method(kAddPoint)) {
        for (const core::ProsodySamplePOD &pt : p_contour) {
            r_spline->call(kAddPoint, godot::Vector2(pt.volume_gain, pt.pitch_multiplier));
        }
    }
}

} // namespace ideam::godot_ext::detail

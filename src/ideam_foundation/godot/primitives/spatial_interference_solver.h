#pragma once

/**
 * @file spatial_interference_solver.h
 * @brief Tier 0 `RefCounted` solver evaluating priority reservations, multi-channel
 *        interference, quiet-zone density/contrast falloff, sightlines, and aperture framing.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate zone lists on the Godot main thread; compiled `SpatialZonePOD`
 *       vectors are safe for lock-free worker reads.
 */

#include "export.h"
#include "godot/primitives/spatial_zone.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Evaluates spatial reservations, interference weights, quiet-zone damping, sightlines, and framing.
 */
class IDEAM_FOUNDATION_API SpatialInterferenceSolver : public godot::RefCounted {
    GDCLASS(SpatialInterferenceSolver, godot::RefCounted)

private:
    godot::Array zones_;

protected:
    static void _bind_methods();

public:
    SpatialInterferenceSolver() = default;
    ~SpatialInterferenceSolver() override = default;

    /** @brief Adds or replaces a `SpatialZone` in the solver set (keyed by `zone_id` if non-zero). */
    void add_zone(const godot::Ref<SpatialZone> &p_zone);
    /** @brief Removes zones matching `p_zone_id`; returns `true` if any were removed. */
    bool remove_zone(int64_t p_zone_id);
    /** @brief Clears all registered zones. */
    void clear_zones();
    /** @brief Returns the number of registered zones. */
    [[nodiscard]] int get_zone_count() const;

    /** @brief Returns `true` if `p_point` is reserved by an active zone matching channel mask and priority. */
    [[nodiscard]] bool is_point_reserved(
            const godot::Vector3 &p_point,
            int p_channel_mask = SpatialZone::CHANNEL_EXCLUSION,
            int p_requester_priority = 0,
            int64_t p_ignore_zone_id = 0) const;

    /** @brief Sums overlapping interference weights on `p_channel_mask` at `p_point`. */
    [[nodiscard]] float evaluate_interference(
            const godot::Vector3 &p_point,
            int p_channel_mask,
            int64_t p_ignore_zone_id = 0) const;

    /** @brief Returns `Vector2(density_multiplier, contrast_multiplier)` from active quiet zones. */
    [[nodiscard]] godot::Vector2 evaluate_quiet_zone_multipliers(const godot::Vector3 &p_point) const;

    /** @brief Returns `true` if the segment `p_origin -> p_target` avoids blocking zones. */
    [[nodiscard]] bool query_sightline_clear(
            const godot::Vector3 &p_origin,
            const godot::Vector3 &p_target,
            int p_blocking_channels = SpatialZone::CHANNEL_VISUAL | SpatialZone::CHANNEL_EXCLUSION,
            int p_min_priority = 0,
            int64_t p_ignore_zone_id = 0) const;

    /** @brief Checks if `p_focal_target` is framed through an aperture from `p_viewer`. */
    [[nodiscard]] godot::Dictionary evaluate_aperture_framing(
            const godot::Vector3 &p_viewer,
            const godot::Vector3 &p_aperture_center,
            const godot::Vector3 &p_aperture_normal,
            float p_aperture_radius,
            const godot::Vector3 &p_focal_target) const;

    /** @brief Compiles all registered zones into a contiguous `SpatialZonePOD` vector. */
    [[nodiscard]] std::vector<ideam::core::primitives::SpatialZonePOD> compile_pods() const;
};

} // namespace ideam::godot_ext

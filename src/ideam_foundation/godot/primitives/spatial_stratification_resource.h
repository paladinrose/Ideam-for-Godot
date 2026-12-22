#pragma once

/**
 * @file spatial_stratification_resource.h
 * @brief Tier 0 Godot `Resource` defining N stratification bands along `X`, `Y`, `Z`, `Radial`,
 *        or `PathT` axes with scale compression curves and optional `BudgetDistributionResource` shares.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate on the Godot main thread; compiled `StratificationBandPOD` vectors
 *       are safe for lock-free worker reads.
 */

#include "export.h"
#include "core/primitives/spatial_stratification_core.h"
#include "godot/primitives/budget_distribution_resource.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Serializable N-band spatial stratification rule set covering forced perspective,
 *        vertical architectural tiers, and radial macro/meso/micro readability rings.
 */
class IDEAM_FOUNDATION_API SpatialStratificationResource : public godot::Resource {
    GDCLASS(SpatialStratificationResource, godot::Resource)

public:
    enum StratificationAxis : int32_t {
        AXIS_X      = 0,
        AXIS_Y      = 1,
        AXIS_Z      = 2,
        AXIS_RADIAL = 3,
        AXIS_PATH_T = 4
    };

private:
    godot::String stratification_name_ = "Default Stratification";
    int axis_ = AXIS_Y;
    godot::Vector3 origin_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::Ref<BudgetDistributionResource> detail_distribution_;
    godot::Array bands_;

protected:
    static void _bind_methods();

public:
    SpatialStratificationResource();
    ~SpatialStratificationResource() override = default;

    void set_stratification_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_stratification_name() const { return stratification_name_; }

    void set_axis(int p_axis);
    [[nodiscard]] int get_axis() const { return axis_; }

    void set_origin(const godot::Vector3 &p_origin);
    [[nodiscard]] godot::Vector3 get_origin() const { return origin_; }

    void set_detail_distribution(const godot::Ref<BudgetDistributionResource> &p_dist);
    [[nodiscard]] godot::Ref<BudgetDistributionResource> get_detail_distribution() const { return detail_distribution_; }

    void set_bands(const godot::Array &p_bands);
    [[nodiscard]] godot::Array get_bands() const { return bands_; }

    /** @brief Adds or updates a named stratification band and syncs `detail_weight` into `detail_distribution`. */
    void add_band(
            const godot::StringName &p_role,
            float p_range_min,
            float p_range_max,
            float p_scale_start = 1.0f,
            float p_scale_end = 1.0f,
            int p_focus_tier = BudgetDistributionResource::FOCUS_BACKGROUND,
            const godot::PackedStringArray &p_tags = godot::PackedStringArray(),
            float p_detail_weight = 1.0f);

    bool remove_band(const godot::StringName &p_role);
    void clear_bands();
    [[nodiscard]] int get_band_count() const;

    /** @brief Returns the active band index containing `p_position` (or `p_path_t`), or `-1` if none match. */
    [[nodiscard]] int evaluate_band_index(const godot::Vector3 &p_position, float p_path_t = 0.0f) const;
    /** @brief Returns the role name of the band matching `p_position` (or empty `StringName`). */
    [[nodiscard]] godot::StringName evaluate_band_role(const godot::Vector3 &p_position, float p_path_t = 0.0f) const;
    /** @brief Returns semantic tags for the band matching `p_position`. */
    [[nodiscard]] godot::PackedStringArray evaluate_band_tags(const godot::Vector3 &p_position, float p_path_t = 0.0f) const;
    /** @brief Returns the linearly interpolated scale compression multiplier at `p_position`. */
    [[nodiscard]] float evaluate_scale_factor(const godot::Vector3 &p_position, float p_path_t = 0.0f) const;

    /** @brief Compiles bands into a contiguous `StratificationBandPOD` vector. */
    [[nodiscard]] std::vector<ideam::core::primitives::StratificationBandPOD> compile_pods() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SpatialStratificationResource::StratificationAxis);

#pragma once

/**
 * @file labeller_3d.h
 * @brief Priority-ranked world-space callout and billboard manager backed by `Control3DPool`.
 *
 * Powers scene-tree badges, diagnostics callouts, and 3D tutorial spotlights with
 * configurable hover/dwell delay, distance placement, and priority eviction.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/3d/control_3d_pool.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Priority-ranked world-space callout manager positioning pooled `Control3D` labels toward the viewer.
 */
class IDEAM_FOUNDATION_API Labeller3D : public godot::Node3D {
    GDCLASS(Labeller3D, godot::Node3D)

private:
    struct LabelEntry {
        godot::ObjectID target_id;
        godot::ObjectID label_control_id;
        godot::Callable on_show_callback;
        int32_t priority = 0;
        float delay_remaining = 0.0f;
        bool position_from_target = true;
        bool shown = false;
    };

    godot::ObjectID control_pool_id_;
    int32_t max_labels_ = 12;
    float label_distance_ = 0.35f;
    bool use_label_distance_as_percentage_ = false;
    bool default_position_from_target_ = true;
    float prelabel_time_ = 0.05f;
    int32_t default_priority_ = 0;

    std::vector<LabelEntry> entries_;

    [[nodiscard]] Control3DPool *_resolve_pool() const;
    void _show_entry(LabelEntry &r_entry);
    void _hide_entry(LabelEntry &r_entry);

protected:
    static void _bind_methods();

public:
    Labeller3D() = default;
    ~Labeller3D() override = default;

    void _process(double p_delta) override;

    /** @brief Assigns the `Control3DPool` supplying world-space callout panels. */
    void set_control_pool(Control3DPool *p_pool);
    /** @brief Returns the currently assigned `Control3DPool`, or `nullptr`. */
    [[nodiscard]] Control3DPool *get_control_pool() const { return _resolve_pool(); }

    /** @brief Sets maximum simultaneously visible callout labels (`0` = unbounded). */
    void set_max_labels(int32_t p_max);
    /** @brief Returns maximum simultaneously visible callout labels. */
    [[nodiscard]] int32_t get_max_labels() const noexcept { return max_labels_; }

    /** @brief Sets label offset distance in meters or fraction (`use_label_distance_as_percentage`). */
    void set_label_distance(float p_dist);
    /** @brief Returns the configured label offset distance. */
    [[nodiscard]] float get_label_distance() const noexcept { return label_distance_; }

    /** @brief Treats `label_distance` as a normalized fraction of viewer-to-target distance when `true`. */
    void set_use_label_distance_as_percentage(bool p_use_pct);
    /** @brief Returns `true` when `label_distance` is interpreted as a fraction. */
    [[nodiscard]] bool get_use_label_distance_as_percentage() const noexcept { return use_label_distance_as_percentage_; }

    /** @brief Anchors labels relative to `target` toward viewer (`true`) or viewer toward `target` (`false`). */
    void set_default_position_from_target(bool p_from_target);
    /** @brief Returns `true` when labels offset backward from target toward viewer. */
    [[nodiscard]] bool get_default_position_from_target() const noexcept { return default_position_from_target_; }

    /** @brief Sets the default dwell delay in seconds before a newly tracked target displays its label. */
    void set_prelabel_time(float p_time);
    /** @brief Returns the default dwell delay in seconds. */
    [[nodiscard]] float get_prelabel_time() const noexcept { return prelabel_time_; }

    /** @brief Sets the baseline priority used for eviction heuristics. */
    void set_default_priority(int32_t p_priority);
    /** @brief Returns the default priority value. */
    [[nodiscard]] int32_t get_default_priority() const noexcept { return default_priority_; }

    /**
     * @brief Registers `p_target` for world-space callout display after an optional delay.
     * @param p_target Target `Node3D` to track.
     * @param p_on_show Optional callback invoked as `p_on_show(label_control, target)` when shown.
     * @param p_priority Eviction priority (higher priority evicts lower priority when `max_labels` is reached).
     * @param p_delay Override dwell time in seconds (`< 0` uses `prelabel_time`).
     */
    void target_enter(
        godot::Node3D *p_target,
        const godot::Callable &p_on_show = godot::Callable(),
        int32_t p_priority = 0,
        float p_delay = -1.0f
    );

    /** @brief Stops tracking `p_target` and returns any active pooled label. */
    void target_exit(godot::Node3D *p_target);

    /** @brief Stops tracking all targets and returns all active pooled labels. */
    void clear_all_targets();
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file spatial_divergence_monitor_3d.h
 * @brief Performance-focused XR/spatial pose divergence monitor with hysteresis bands,
 *        C++ instance-shader uniform driver, visual auto-hide, and haptic feedback hooks.
 *
 * Designed for 90-144 Hz XR rigs (such as separating a real `XRController3D` hand pose from a
 * physics-constrained avatar hand) with zero per-frame GDScript allocations:
 * - Uses `core::evaluate_divergence_step()` on a cache-aligned `SpatialDivergenceStatePOD`.
 * - Optionally samples `get_global_transform_interpolated()` to eliminate physics/HMD beat jitter.
 * - Drives `GeometryInstance3D::set_instance_shader_parameter()` directly in C++ when values change.
 * - Emits ordered, hysteresis-debounced escalation/de-escalation, tolerance, and upper-limit dwell signals.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated and processed on the Godot main thread.
 */

#include "export.h"
#include "core/vr/spatial_divergence_math.h"
#include "godot/vr/spatial_divergence_profile.h"

#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/xr_controller3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Tracks divergence between two `Node3D` poses and drives diegetic shaders, haptics, and signals.
 */
class IDEAM_FOUNDATION_API SpatialDivergenceMonitor3D : public godot::Node3D {
    GDCLASS(SpatialDivergenceMonitor3D, godot::Node3D)

private:
    core::SpatialDivergenceStatePOD state_{};

    godot::Ref<SpatialDivergenceProfile> profile_;

    godot::NodePath reference_node_path_;
    godot::NodePath tracked_node_path_;
    godot::NodePath visual_root_path_;
    godot::NodePath haptic_controller_path_;
    godot::TypedArray<godot::NodePath> shader_target_paths_;

    godot::ObjectID reference_node_id_;
    godot::ObjectID tracked_node_id_;
    godot::ObjectID visual_root_id_;
    godot::ObjectID haptic_controller_id_;
    std::vector<godot::ObjectID> shader_target_ids_;

    bool monitoring_enabled_ = true;
    bool use_interpolated_transforms_ = true;
    float smoothing_hz_ = 0.0f;
    float signal_step_threshold_ = 0.0f;

    bool auto_hide_in_tolerance_ = true;
    godot::StringName shader_scalar_param_ = godot::StringName("divergence_ratio");
    godot::StringName shader_color_param_ = godot::StringName("divergence_color");

    godot::String haptic_action_name_ = "haptic";
    bool haptic_on_band_escalated_ = false;
    bool haptic_on_upper_limit_ = false;
    float haptic_frequency_ = 0.0f;
    float haptic_escalation_amplitude_ = 0.25f;
    float haptic_escalation_duration_sec_ = 0.025f;
    float haptic_upper_limit_amplitude_ = 0.65f;
    float haptic_upper_limit_duration_sec_ = 0.08f;

    float last_emitted_normalized_ = -1.0f;
    float last_pushed_shader_normalized_ = -1.0f;
    bool shader_dirty_ = true;

    void _resolve_all_paths();
    void _resolve_shader_target_paths();
    [[nodiscard]] godot::Node3D *_resolve_node3d(const godot::ObjectID &p_id) const;
    [[nodiscard]] godot::XRController3D *_resolve_haptic_controller() const;

    void _sync_visual_visibility();
    void _push_shader_parameters(bool p_force);
    void _trigger_haptic(float p_amplitude, float p_duration_sec) const;
    void _on_profile_changed();

protected:
    static void _bind_methods();

public:
    SpatialDivergenceMonitor3D() = default;
    ~SpatialDivergenceMonitor3D() override;

    void _ready() override;
    void _process(double p_delta) override;

    // --- Profile & Tracking Configuration ---

    /** @brief Assigns a reusable `SpatialDivergenceProfile` controlling thresholds, hysteresis, and curves. */
    void set_profile(const godot::Ref<SpatialDivergenceProfile> &p_profile);
    /** @brief Returns the active `SpatialDivergenceProfile`, or null if using built-in defaults. */
    [[nodiscard]] godot::Ref<SpatialDivergenceProfile> get_profile() const { return profile_; }

    /** @brief Sets the scene path to the reference `Node3D` (e.g., physics-driven avatar hand). */
    void set_reference_node_path(const godot::NodePath &p_path);
    /** @brief Returns the configured reference node path. */
    [[nodiscard]] godot::NodePath get_reference_node_path() const { return reference_node_path_; }

    /** @brief Directly binds the reference `Node3D` by pointer. */
    void set_reference_node(godot::Node3D *p_node);
    /** @brief Returns the resolved reference `Node3D`, or `nullptr`. */
    [[nodiscard]] godot::Node3D *get_reference_node() const { return _resolve_node3d(reference_node_id_); }

    /** @brief Sets the scene path to the tracked `Node3D` (e.g., real `XRController3D` or ghost hand). */
    void set_tracked_node_path(const godot::NodePath &p_path);
    /** @brief Returns the configured tracked node path. */
    [[nodiscard]] godot::NodePath get_tracked_node_path() const { return tracked_node_path_; }

    /** @brief Directly binds the tracked `Node3D` by pointer. */
    void set_tracked_node(godot::Node3D *p_node);
    /** @brief Returns the resolved tracked `Node3D`, or `nullptr`. */
    [[nodiscard]] godot::Node3D *get_tracked_node() const { return _resolve_node3d(tracked_node_id_); }

    /** @brief Enables or disables automatic per-frame evaluation in `_process()`. */
    void set_monitoring_enabled(bool p_enabled);
    /** @brief Returns `true` when per-frame monitoring is active. */
    [[nodiscard]] bool is_monitoring_enabled() const noexcept { return monitoring_enabled_; }

    /** @brief Uses `Node3D::get_global_transform_interpolated()` when `true` to prevent physics/HMD beat jitter. */
    void set_use_interpolated_transforms(bool p_interpolated);
    /** @brief Returns `true` when interpolated global transforms are sampled. */
    [[nodiscard]] bool get_use_interpolated_transforms() const noexcept { return use_interpolated_transforms_; }

    /** @brief Sets exponential low-pass smoothing cutoff in Hz (`0` = unsmoothed raw measurement). */
    void set_smoothing_hz(float p_hz);
    /** @brief Returns the exponential low-pass cutoff frequency in Hz. */
    [[nodiscard]] float get_smoothing_hz() const noexcept { return smoothing_hz_; }

    /** @brief Sets minimum normalized delta required to emit `divergence_changed` (`0` disables signal). */
    void set_signal_step_threshold(float p_step);
    /** @brief Returns the quantized `divergence_changed` emission step threshold. */
    [[nodiscard]] float get_signal_step_threshold() const noexcept { return signal_step_threshold_; }

    // --- Diegetic Visual & Instance-Shader Driver ---

    /** @brief Sets the scene path to an optional `Node3D` visual root auto-hidden in band `0`. */
    void set_visual_root_path(const godot::NodePath &p_path);
    /** @brief Returns the configured `visual_root` node path. */
    [[nodiscard]] godot::NodePath get_visual_root_path() const { return visual_root_path_; }

    /** @brief Directly binds the optional `visual_root` `Node3D`. */
    void set_visual_root(godot::Node3D *p_node);
    /** @brief Returns the resolved `visual_root` `Node3D`, or `nullptr`. */
    [[nodiscard]] godot::Node3D *get_visual_root() const { return _resolve_node3d(visual_root_id_); }

    /** @brief Controls whether `visual_root` is hidden automatically while settled in band `0`. */
    void set_auto_hide_in_tolerance(bool p_auto_hide);
    /** @brief Returns `true` when `visual_root` auto-hides in band `0`. */
    [[nodiscard]] bool get_auto_hide_in_tolerance() const noexcept { return auto_hide_in_tolerance_; }

    /** @brief Assigns `GeometryInstance3D` node paths receiving per-instance shader parameters. */
    void set_shader_target_paths(const godot::TypedArray<godot::NodePath> &p_paths);
    /** @brief Returns the configured `GeometryInstance3D` target paths. */
    [[nodiscard]] godot::TypedArray<godot::NodePath> get_shader_target_paths() const { return shader_target_paths_; }

    /** @brief Adds a runtime `GeometryInstance3D` to receive instance shader parameter updates. */
    void add_shader_target(godot::GeometryInstance3D *p_target);
    /** @brief Removes a runtime `GeometryInstance3D` from instance shader updates. */
    void remove_shader_target(godot::GeometryInstance3D *p_target);
    /** @brief Clears all runtime-bound `GeometryInstance3D` shader targets. */
    void clear_shader_targets();

    /** @brief Sets the instance uniform name receiving shaped normalized `[0..1]` divergence (`""` disables). */
    void set_shader_scalar_param(const godot::StringName &p_param);
    /** @brief Returns the scalar instance uniform name. */
    [[nodiscard]] godot::StringName get_shader_scalar_param() const { return shader_scalar_param_; }

    /** @brief Sets the instance uniform name receiving sampled `profile.color_gradient` (`""` disables). */
    void set_shader_color_param(const godot::StringName &p_param);
    /** @brief Returns the color instance uniform name. */
    [[nodiscard]] godot::StringName get_shader_color_param() const { return shader_color_param_; }

    // --- XR Haptic Pulse Hooks ---

    /** @brief Sets the scene path to an `XRController3D` receiving haptic pulses on divergence events. */
    void set_haptic_controller_path(const godot::NodePath &p_path);
    /** @brief Returns the configured `XRController3D` path. */
    [[nodiscard]] godot::NodePath get_haptic_controller_path() const { return haptic_controller_path_; }

    /** @brief Directly binds the target `XRController3D` for haptic feedback. */
    void set_haptic_controller(godot::XRController3D *p_controller);
    /** @brief Returns the resolved `XRController3D`, or `nullptr`. */
    [[nodiscard]] godot::XRController3D *get_haptic_controller() const { return _resolve_haptic_controller(); }

    /** @brief Sets the OpenXR haptic output action name passed to `trigger_haptic_pulse()`. */
    void set_haptic_action_name(const godot::String &p_action);
    /** @brief Returns the OpenXR haptic action name. */
    [[nodiscard]] godot::String get_haptic_action_name() const { return haptic_action_name_; }

    /** @brief Enables a brief haptic tick whenever divergence escalates to a higher band. */
    void set_haptic_on_band_escalated(bool p_enabled);
    /** @brief Returns `true` if band escalation triggers a haptic pulse. */
    [[nodiscard]] bool get_haptic_on_band_escalated() const noexcept { return haptic_on_band_escalated_; }

    /** @brief Enables a stronger haptic pulse when `upper_limit` latches exceeded. */
    void set_haptic_on_upper_limit(bool p_enabled);
    /** @brief Returns `true` if upper-limit exceedance triggers a haptic pulse. */
    [[nodiscard]] bool get_haptic_on_upper_limit() const noexcept { return haptic_on_upper_limit_; }

    /** @brief Sets haptic pulse frequency in Hz (`0.0` = OpenXR runtime default). */
    void set_haptic_frequency(float p_freq);
    /** @brief Returns haptic pulse frequency in Hz. */
    [[nodiscard]] float get_haptic_frequency() const noexcept { return haptic_frequency_; }

    /** @brief Sets haptic amplitude `[0..1]` for band escalation ticks. */
    void set_haptic_escalation_amplitude(float p_amp);
    /** @brief Returns band-escalation haptic amplitude. */
    [[nodiscard]] float get_haptic_escalation_amplitude() const noexcept { return haptic_escalation_amplitude_; }

    /** @brief Sets haptic duration in seconds for band escalation ticks. */
    void set_haptic_escalation_duration_sec(float p_sec);
    /** @brief Returns band-escalation haptic duration in seconds. */
    [[nodiscard]] float get_haptic_escalation_duration_sec() const noexcept { return haptic_escalation_duration_sec_; }

    /** @brief Sets haptic amplitude `[0..1]` when upper limit latches exceeded. */
    void set_haptic_upper_limit_amplitude(float p_amp);
    /** @brief Returns upper-limit haptic amplitude. */
    [[nodiscard]] float get_haptic_upper_limit_amplitude() const noexcept { return haptic_upper_limit_amplitude_; }

    /** @brief Sets haptic duration in seconds when upper limit latches exceeded. */
    void set_haptic_upper_limit_duration_sec(float p_sec);
    /** @brief Returns upper-limit haptic duration in seconds. */
    [[nodiscard]] float get_haptic_upper_limit_duration_sec() const noexcept { return haptic_upper_limit_duration_sec_; }

    // --- Runtime Queries & Control ---

    /** @brief Evaluates divergence immediately for `p_delta` seconds, updating shaders, haptics, and signals. */
    void evaluate_now(double p_delta = 0.0);

    /** @brief Resets cached state, dwell timers, and shader dirty flags back to baseline. */
    void reset_state();

    /** @brief Returns the raw Euclidean translation distance in meters (`tracked - reference`). */
    [[nodiscard]] float get_linear_distance() const noexcept { return state_.linear_distance; }
    /** @brief Returns the shortest-arc rotation error in radians. */
    [[nodiscard]] float get_angular_radians() const noexcept { return state_.angular_radians; }
    /** @brief Returns the active (and optionally smoothed) metric value. */
    [[nodiscard]] float get_metric_value() const noexcept { return state_.metric_value; }
    /** @brief Returns the curve-shaped normalized `[0..1]` divergence value. */
    [[nodiscard]] float get_normalized_divergence() const noexcept { return state_.shaped_normalized; }
    /** @brief Returns the unshaped linear normalized `[0..1]` divergence value. */
    [[nodiscard]] float get_raw_normalized_divergence() const noexcept { return state_.normalized; }
    /** @brief Returns the world-space vector from `reference_node` to `tracked_node`. */
    [[nodiscard]] godot::Vector3 get_divergence_vector() const noexcept {
        return godot::Vector3(state_.delta_x, state_.delta_y, state_.delta_z);
    }
    /** @brief Returns the current monotonic hysteresis band index (`0` = within tolerance). */
    [[nodiscard]] int32_t get_current_band() const noexcept { return state_.current_band; }
    /** @brief Returns the label for the active band from `profile`, or `"Band_<index>"`. */
    [[nodiscard]] godot::StringName get_current_band_name() const;
    /** @brief Returns `true` when settled in band `0`. */
    [[nodiscard]] bool is_within_tolerance() const noexcept { return state_.current_band == 0; }
    /** @brief Returns `true` while latched past `upper_limit`. */
    [[nodiscard]] bool is_upper_limit_exceeded() const noexcept { return state_.upper_limit_active != 0u; }
    /** @brief Returns accumulated dwell seconds currently spent at or above `upper_limit`. */
    [[nodiscard]] float get_upper_limit_dwell_sec() const noexcept { return state_.upper_limit_dwell_sec; }
    /** @brief Samples `profile.color_gradient` at `get_normalized_divergence()` (white if unset). */
    [[nodiscard]] godot::Color sample_current_color() const;
    /** @brief Returns a read-only reference to the underlying cache-aligned `SpatialDivergenceStatePOD`. */
    [[nodiscard]] const core::SpatialDivergenceStatePOD &get_state_pod() const noexcept { return state_; }
};

} // namespace ideam::godot_ext

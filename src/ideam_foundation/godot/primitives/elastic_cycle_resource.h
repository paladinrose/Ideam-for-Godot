#pragma once

/**
 * @file elastic_cycle_resource.h
 * @brief Tier 0 Godot `Resource` wrapping `ElasticCycleConfigPOD`/`ElasticCycleStatePOD` for
 *        4-phase interruptible cyclic behaviors (`Ambient -> Hook -> ElasticBeat -> Recover`).
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate, step, and emit signals on the Godot main thread;
 *       the compiled `ElasticCycleConfigPOD` is safe for lock-free worker reads.
 */

#include "export.h"
#include "core/primitives/elastic_cycle_core.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable 4-phase interruptible cyclic state machine with cooldown and escape-hatch hooks.
 */
class IDEAM_FOUNDATION_API ElasticCycleResource : public godot::Resource {
    GDCLASS(ElasticCycleResource, godot::Resource)

public:
    enum ElasticPhase : int32_t {
        PHASE_AMBIENT      = 0, ///< Idle/attract loop with no active disruption.
        PHASE_HOOK         = 1, ///< Immediate acknowledgment beat after interruption.
        PHASE_ELASTIC_BEAT = 2, ///< Core improv/reaction beat.
        PHASE_RECOVER      = 3  ///< Graceful exit/escape transition returning to `PHASE_AMBIENT`.
    };

private:
    godot::String cycle_name_ = "Default Elastic Cycle";
    float interrupt_sensitivity_ = 0.5f;
    float hook_duration_ = 0.75f;
    float beat_min_duration_ = 1.0f;
    float beat_max_duration_ = 4.0f;
    float recover_duration_ = 1.25f;
    float cooldown_duration_ = 1.0f;
    int max_interrupts_before_escape_ = 3;
    bool allow_beat_reinterrupt_ = true;
    bool allow_recover_interrupt_ = false;
    godot::PackedStringArray escape_hatch_tags_;

    godot::Callable escape_hatch_predicate_;
    ideam::core::primitives::ElasticCycleStatePOD state_{};

protected:
    static void _bind_methods();

public:
    ElasticCycleResource() = default;
    ~ElasticCycleResource() override = default;

    // --- Configuration Properties ---
    void set_cycle_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_cycle_name() const { return cycle_name_; }

    void set_interrupt_sensitivity(float p_sensitivity);
    [[nodiscard]] float get_interrupt_sensitivity() const { return interrupt_sensitivity_; }

    void set_hook_duration(float p_duration);
    [[nodiscard]] float get_hook_duration() const { return hook_duration_; }

    void set_beat_min_duration(float p_duration);
    [[nodiscard]] float get_beat_min_duration() const { return beat_min_duration_; }

    void set_beat_max_duration(float p_duration);
    [[nodiscard]] float get_beat_max_duration() const { return beat_max_duration_; }

    void set_recover_duration(float p_duration);
    [[nodiscard]] float get_recover_duration() const { return recover_duration_; }

    void set_cooldown_duration(float p_duration);
    [[nodiscard]] float get_cooldown_duration() const { return cooldown_duration_; }

    void set_max_interrupts_before_escape(int p_count);
    [[nodiscard]] int get_max_interrupts_before_escape() const { return max_interrupts_before_escape_; }

    void set_allow_beat_reinterrupt(bool p_allow);
    [[nodiscard]] bool get_allow_beat_reinterrupt() const { return allow_beat_reinterrupt_; }

    void set_allow_recover_interrupt(bool p_allow);
    [[nodiscard]] bool get_allow_recover_interrupt() const { return allow_recover_interrupt_; }

    void set_escape_hatch_tags(const godot::PackedStringArray &p_tags);
    [[nodiscard]] godot::PackedStringArray get_escape_hatch_tags() const { return escape_hatch_tags_; }

    /** @brief Assigns an optional predicate `Callable(context: Dictionary) -> bool` triggering recovery. */
    void set_escape_hatch_predicate(const godot::Callable &p_predicate);
    /** @brief Returns the active escape-hatch predicate callback. */
    [[nodiscard]] godot::Callable get_escape_hatch_predicate() const { return escape_hatch_predicate_; }

    // --- Runtime State Machine API ---
    /** @brief Resets the live state cursor back to `PHASE_AMBIENT`. */
    void reset_state();

    /** @brief Advances the cycle by `p_delta` seconds, checking escape-hatch tags and predicate. */
    int step(float p_delta, const godot::Dictionary &p_context = godot::Dictionary());

    /** @brief Attempts to interrupt the cycle with strength `p_intensity`. */
    bool try_interrupt(float p_intensity, const godot::StringName &p_stimulus_tag = godot::StringName(), bool p_force = false);

    /** @brief Immediately trips the escape hatch from `PHASE_HOOK` or `PHASE_ELASTIC_BEAT` into `PHASE_RECOVER`. */
    bool trigger_escape_hatch(const godot::StringName &p_reason = godot::StringName("manual_escape"));

    // --- State Queries ---
    [[nodiscard]] int get_current_phase() const { return static_cast<int>(state_.current_phase); }
    [[nodiscard]] int get_previous_phase() const { return static_cast<int>(state_.previous_phase); }
    [[nodiscard]] float get_phase_elapsed() const { return state_.phase_elapsed; }
    [[nodiscard]] float get_cooldown_remaining() const { return state_.cooldown_remaining; }
    [[nodiscard]] int get_interrupt_count() const { return static_cast<int>(state_.interrupt_count); }
    [[nodiscard]] int get_cycle_generation() const { return static_cast<int>(state_.cycle_generation); }
    [[nodiscard]] bool is_in_cooldown() const { return state_.cooldown_remaining > 0.0f; }

    /** @brief Compiles configuration fields into a pure C++26 `ElasticCycleConfigPOD`. */
    [[nodiscard]] ideam::core::primitives::ElasticCycleConfigPOD compile_config_pod() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ElasticCycleResource::ElasticPhase);

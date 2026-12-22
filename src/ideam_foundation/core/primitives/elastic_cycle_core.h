#pragma once

/**
 * @file elastic_cycle_core.h
 * @brief Pure C++26 DOD PODs and state-machine step/interrupt evaluators for 4-phase
 *        interruptible cyclic behaviors (`Ambient -> Hook -> ElasticBeat -> Recover`).
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `ElasticCycleConfigPOD` and `ElasticCycleStatePOD` are `alignas(32)`
 *       and exactly 32 bytes each, trivially copyable for direct embedding in DOD buffers.
 * @note Thread-safety: All free functions are stateless and reentrant; callers own the
 *       passed state POD.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Canonical 4-phase state enumeration for an interruptible elastic cycle.
 */
enum class ElasticPhase : uint8_t {
    AMBIENT      = 0u, ///< Idle/attract loop with no active disruption.
    HOOK         = 1u, ///< Immediate acknowledgment beat after an interruption.
    ELASTIC_BEAT = 2u, ///< Core improv/reaction beat.
    RECOVER      = 3u  ///< Graceful exit/escape transition returning to `AMBIENT`.
};

inline constexpr uint8_t kElasticFlagPhaseChanged = 1u << 0; ///< Phase changed during last op.
inline constexpr uint8_t kElasticFlagEscaped      = 1u << 1; ///< Escape hatch tripped during last op.
inline constexpr uint8_t kElasticFlagRecovered    = 1u << 2; ///< Completed `RECOVER -> AMBIENT`.

/**
 * @brief Immutable timing and sensitivity configuration for an elastic cycle (32 bytes, `alignas(32)`).
 */
struct alignas(32) ElasticCycleConfigPOD {
    float    interrupt_sensitivity        = 0.5f;  ///< `[0, 1]`; threshold = `1 - sensitivity` (`0` blocks non-forced).
    float    hook_duration                = 0.75f; ///< Seconds spent in `HOOK` before advancing to `ELASTIC_BEAT`.
    float    beat_min_duration            = 1.0f;  ///< Minimum duration of `ELASTIC_BEAT` in seconds.
    float    beat_max_duration            = 4.0f;  ///< Maximum duration of `ELASTIC_BEAT` before auto-recover (`<= 0` = manual).
    float    recover_duration             = 1.25f; ///< Seconds spent in `RECOVER` before returning to `AMBIENT`.
    float    cooldown_duration            = 1.0f;  ///< Post-recovery immunity window rejecting non-forced interrupts.
    uint16_t max_interrupts_before_escape = 3u;    ///< Escalates into `RECOVER` when reached (`0` = unlimited).
    uint8_t  allow_beat_reinterrupt       = 1u;    ///< Non-zero allows refreshing `ELASTIC_BEAT` on interrupt.
    uint8_t  allow_recover_interrupt      = 0u;    ///< Non-zero allows interrupting out of `RECOVER`.
    uint8_t  reserved[4]                  = {0};   ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(ElasticCycleConfigPOD) == 32, "ElasticCycleConfigPOD must be exactly 32 bytes.");
static_assert(alignof(ElasticCycleConfigPOD) == 32, "ElasticCycleConfigPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<ElasticCycleConfigPOD>, "ElasticCycleConfigPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ElasticCycleConfigPOD>, "ElasticCycleConfigPOD must be standard layout.");

/**
 * @brief Per-instance mutable runtime state for an elastic cycle (32 bytes, `alignas(32)`).
 */
struct alignas(32) ElasticCycleStatePOD {
    float    phase_elapsed            = 0.0f; ///< Seconds elapsed inside the current phase.
    float    cooldown_remaining       = 0.0f; ///< Remaining post-recovery cooldown seconds.
    float    last_interrupt_intensity = 0.0f; ///< Intensity of the most recent accepted interrupt.
    uint32_t last_stimulus_hash       = 0u;   ///< Hash of the most recent accepted stimulus tag.
    uint32_t escape_reason_hash       = 0u;   ///< Hash of the most recent escape-hatch reason.
    uint16_t interrupt_count          = 0u;   ///< Accepted interrupts since entering from `AMBIENT`.
    uint16_t cycle_generation         = 0u;   ///< Increments on every completed `RECOVER -> AMBIENT`.
    uint8_t  current_phase            = 0u;   ///< Current `ElasticPhase` cast to `uint8_t`.
    uint8_t  previous_phase           = 0u;   ///< Previous `ElasticPhase` cast to `uint8_t`.
    uint8_t  flags                    = 0u;   ///< Per-operation transition bitflags (`kElasticFlag*`).
    uint8_t  reserved[5]              = {0};  ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(ElasticCycleStatePOD) == 32, "ElasticCycleStatePOD must be exactly 32 bytes.");
static_assert(alignof(ElasticCycleStatePOD) == 32, "ElasticCycleStatePOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<ElasticCycleStatePOD>, "ElasticCycleStatePOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<ElasticCycleStatePOD>, "ElasticCycleStatePOD must be standard layout.");

/**
 * @brief Resets runtime state back to clean `AMBIENT` with zero timers or flags.
 * @param r_state State POD to reset.
 */
constexpr void reset_elastic_cycle_state(ElasticCycleStatePOD &r_state) noexcept {
    r_state = ElasticCycleStatePOD{};
}

/**
 * @brief Immediately diverts an active `HOOK` or `ELASTIC_BEAT` cycle into `RECOVER`.
 * @param r_state Mutable runtime state.
 * @param p_reason_hash Optional FNV-1a hash of the escape reason tag.
 * @return `true` if transitioned into `RECOVER`, `false` if already in `AMBIENT` or `RECOVER`.
 */
constexpr bool trigger_elastic_escape_hatch(
        ElasticCycleStatePOD &r_state,
        uint32_t p_reason_hash = 0u) noexcept {
    const auto phase = static_cast<ElasticPhase>(r_state.current_phase);
    if (phase != ElasticPhase::HOOK && phase != ElasticPhase::ELASTIC_BEAT) {
        return false;
    }
    r_state.previous_phase = r_state.current_phase;
    r_state.current_phase = static_cast<uint8_t>(ElasticPhase::RECOVER);
    r_state.phase_elapsed = 0.0f;
    r_state.escape_reason_hash = p_reason_hash;
    r_state.flags |= (kElasticFlagPhaseChanged | kElasticFlagEscaped);
    return true;
}

/**
 * @brief Attempts to interrupt the cycle with a stimulus of strength `p_intensity`.
 *
 * Non-forced interrupts require:
 * - `cooldown_remaining <= 0.0f`
 * - `interrupt_sensitivity > 0.0f` and `p_intensity > 0.0f`
 * - `p_intensity >= clamp(1.0f - interrupt_sensitivity, 0.0f, 1.0f)`
 * - Phase permission (`allow_beat_reinterrupt` / `allow_recover_interrupt`).
 *
 * If `max_interrupts_before_escape > 0` and the accepted interrupt count reaches it,
 * the cycle automatically trips its escape hatch into `RECOVER`.
 *
 * @param p_cfg Immutable timing and sensitivity configuration.
 * @param r_state Mutable runtime state.
 * @param p_intensity Stimulus strength (typically `[0, 1]`).
 * @param p_stimulus_hash Optional FNV-1a hash of the stimulus tag.
 * @param p_force When `true`, bypasses sensitivity, cooldown, and phase guards.
 * @return `true` if the interrupt was accepted (including when escalating to escape hatch).
 */
inline bool try_interrupt_elastic_cycle(
        const ElasticCycleConfigPOD &p_cfg,
        ElasticCycleStatePOD &r_state,
        float p_intensity,
        uint32_t p_stimulus_hash = 0u,
        bool p_force = false) noexcept {
    r_state.flags = 0u;
    const auto phase = static_cast<ElasticPhase>(r_state.current_phase);
    const float safe_intensity = std::isfinite(p_intensity) ? p_intensity : 0.0f;

    if (!p_force) {
        if (r_state.cooldown_remaining > 0.0f) {
            return false;
        }
        if (p_cfg.interrupt_sensitivity <= 0.0f || safe_intensity <= 0.0f) {
            return false;
        }
        const float threshold = std::clamp(1.0f - std::clamp(p_cfg.interrupt_sensitivity, 0.0f, 1.0f), 0.0f, 1.0f);
        if (safe_intensity < threshold) {
            return false;
        }
        if (phase == ElasticPhase::RECOVER && p_cfg.allow_recover_interrupt == 0u) {
            return false;
        }
        if (phase == ElasticPhase::ELASTIC_BEAT && p_cfg.allow_beat_reinterrupt == 0u) {
            return false;
        }
    }

    r_state.last_interrupt_intensity = safe_intensity;
    r_state.last_stimulus_hash = p_stimulus_hash;
    if (r_state.interrupt_count < 0xFFFFu) {
        ++r_state.interrupt_count;
    }

    if (p_cfg.max_interrupts_before_escape > 0u &&
        r_state.interrupt_count >= p_cfg.max_interrupts_before_escape) {
        if (phase == ElasticPhase::HOOK || phase == ElasticPhase::ELASTIC_BEAT) {
            (void)trigger_elastic_escape_hatch(r_state, p_stimulus_hash);
            return true;
        }
    }

    r_state.previous_phase = r_state.current_phase;
    r_state.phase_elapsed = 0.0f;
    if (phase == ElasticPhase::AMBIENT || phase == ElasticPhase::RECOVER) {
        r_state.current_phase = static_cast<uint8_t>(ElasticPhase::HOOK);
        r_state.flags |= kElasticFlagPhaseChanged;
    }
    return true;
}

/**
 * @brief Advances the elastic cycle state machine by `p_delta` seconds.
 * @param p_cfg Immutable timing and sensitivity configuration.
 * @param r_state Mutable runtime state.
 * @param p_delta Elapsed time step in seconds (clamped `>= 0`).
 * @param p_escape_condition_met When `true`, forces `HOOK`/`ELASTIC_BEAT` into `RECOVER`.
 * @return Resulting active `ElasticPhase`.
 */
inline ElasticPhase step_elastic_cycle(
        const ElasticCycleConfigPOD &p_cfg,
        ElasticCycleStatePOD &r_state,
        float p_delta,
        bool p_escape_condition_met = false) noexcept {
    r_state.flags = 0u;
    const float dt = (std::isfinite(p_delta) && p_delta > 0.0f) ? p_delta : 0.0f;
    r_state.cooldown_remaining = std::max(0.0f, r_state.cooldown_remaining - dt);
    r_state.phase_elapsed += dt;

    auto phase = static_cast<ElasticPhase>(r_state.current_phase);
    if (p_escape_condition_met && (phase == ElasticPhase::HOOK || phase == ElasticPhase::ELASTIC_BEAT)) {
        (void)trigger_elastic_escape_hatch(r_state, 0u);
        return ElasticPhase::RECOVER;
    }

    switch (phase) {
        case ElasticPhase::AMBIENT:
            break;
        case ElasticPhase::HOOK: {
            const float hook_dur = std::max(0.0f, p_cfg.hook_duration);
            if (r_state.phase_elapsed >= hook_dur) {
                r_state.previous_phase = r_state.current_phase;
                r_state.current_phase = static_cast<uint8_t>(ElasticPhase::ELASTIC_BEAT);
                r_state.phase_elapsed = 0.0f;
                r_state.flags |= kElasticFlagPhaseChanged;
                phase = ElasticPhase::ELASTIC_BEAT;
            }
            break;
        }
        case ElasticPhase::ELASTIC_BEAT: {
            if (p_cfg.beat_max_duration > 0.0f) {
                const float beat_dur = std::max(std::max(0.0f, p_cfg.beat_min_duration), p_cfg.beat_max_duration);
                if (r_state.phase_elapsed >= beat_dur) {
                    r_state.previous_phase = r_state.current_phase;
                    r_state.current_phase = static_cast<uint8_t>(ElasticPhase::RECOVER);
                    r_state.phase_elapsed = 0.0f;
                    r_state.flags |= kElasticFlagPhaseChanged;
                    phase = ElasticPhase::RECOVER;
                }
            }
            break;
        }
        case ElasticPhase::RECOVER: {
            const float recover_dur = std::max(0.0f, p_cfg.recover_duration);
            if (r_state.phase_elapsed >= recover_dur) {
                r_state.previous_phase = r_state.current_phase;
                r_state.current_phase = static_cast<uint8_t>(ElasticPhase::AMBIENT);
                r_state.phase_elapsed = 0.0f;
                r_state.interrupt_count = 0u;
                r_state.cooldown_remaining = std::max(0.0f, p_cfg.cooldown_duration);
                ++r_state.cycle_generation;
                r_state.flags |= (kElasticFlagPhaseChanged | kElasticFlagRecovered);
                phase = ElasticPhase::AMBIENT;
            }
            break;
        }
    }

    return phase;
}

} // namespace ideam::core::primitives

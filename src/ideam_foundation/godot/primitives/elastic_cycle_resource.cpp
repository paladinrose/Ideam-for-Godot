#include "godot/primitives/elastic_cycle_resource.h"

#include "core/utilities/hash_and_serialization.h"

#include <algorithm>
#include <string>

namespace ideam::godot_ext {

namespace {

uint32_t _hash_string_name(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return ideam::core::hash_fnv1a_32(std::string_view(utf8.get_data(), static_cast<size_t>(utf8.length())));
}

} // namespace

void ElasticCycleResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(PHASE_AMBIENT);
    BIND_ENUM_CONSTANT(PHASE_HOOK);
    BIND_ENUM_CONSTANT(PHASE_ELASTIC_BEAT);
    BIND_ENUM_CONSTANT(PHASE_RECOVER);

    ClassDB::bind_method(D_METHOD("set_cycle_name", "name"), &ElasticCycleResource::set_cycle_name);
    ClassDB::bind_method(D_METHOD("get_cycle_name"), &ElasticCycleResource::get_cycle_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "cycle_name"), "set_cycle_name", "get_cycle_name");

    ClassDB::bind_method(D_METHOD("set_interrupt_sensitivity", "sensitivity"), &ElasticCycleResource::set_interrupt_sensitivity);
    ClassDB::bind_method(D_METHOD("get_interrupt_sensitivity"), &ElasticCycleResource::get_interrupt_sensitivity);
    ADD_PROPERTY(
            PropertyInfo(Variant::FLOAT, "interrupt_sensitivity", godot::PROPERTY_HINT_RANGE, "0.0,1.0,0.01"),
            "set_interrupt_sensitivity",
            "get_interrupt_sensitivity");

    ClassDB::bind_method(D_METHOD("set_hook_duration", "duration"), &ElasticCycleResource::set_hook_duration);
    ClassDB::bind_method(D_METHOD("get_hook_duration"), &ElasticCycleResource::get_hook_duration);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hook_duration"), "set_hook_duration", "get_hook_duration");

    ClassDB::bind_method(D_METHOD("set_beat_min_duration", "duration"), &ElasticCycleResource::set_beat_min_duration);
    ClassDB::bind_method(D_METHOD("get_beat_min_duration"), &ElasticCycleResource::get_beat_min_duration);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "beat_min_duration"), "set_beat_min_duration", "get_beat_min_duration");

    ClassDB::bind_method(D_METHOD("set_beat_max_duration", "duration"), &ElasticCycleResource::set_beat_max_duration);
    ClassDB::bind_method(D_METHOD("get_beat_max_duration"), &ElasticCycleResource::get_beat_max_duration);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "beat_max_duration"), "set_beat_max_duration", "get_beat_max_duration");

    ClassDB::bind_method(D_METHOD("set_recover_duration", "duration"), &ElasticCycleResource::set_recover_duration);
    ClassDB::bind_method(D_METHOD("get_recover_duration"), &ElasticCycleResource::get_recover_duration);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "recover_duration"), "set_recover_duration", "get_recover_duration");

    ClassDB::bind_method(D_METHOD("set_cooldown_duration", "duration"), &ElasticCycleResource::set_cooldown_duration);
    ClassDB::bind_method(D_METHOD("get_cooldown_duration"), &ElasticCycleResource::get_cooldown_duration);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cooldown_duration"), "set_cooldown_duration", "get_cooldown_duration");

    ClassDB::bind_method(
            D_METHOD("set_max_interrupts_before_escape", "count"),
            &ElasticCycleResource::set_max_interrupts_before_escape);
    ClassDB::bind_method(
            D_METHOD("get_max_interrupts_before_escape"),
            &ElasticCycleResource::get_max_interrupts_before_escape);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "max_interrupts_before_escape"),
            "set_max_interrupts_before_escape",
            "get_max_interrupts_before_escape");

    ClassDB::bind_method(D_METHOD("set_allow_beat_reinterrupt", "allow"), &ElasticCycleResource::set_allow_beat_reinterrupt);
    ClassDB::bind_method(D_METHOD("get_allow_beat_reinterrupt"), &ElasticCycleResource::get_allow_beat_reinterrupt);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "allow_beat_reinterrupt"), "set_allow_beat_reinterrupt", "get_allow_beat_reinterrupt");

    ClassDB::bind_method(D_METHOD("set_allow_recover_interrupt", "allow"), &ElasticCycleResource::set_allow_recover_interrupt);
    ClassDB::bind_method(D_METHOD("get_allow_recover_interrupt"), &ElasticCycleResource::get_allow_recover_interrupt);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "allow_recover_interrupt"), "set_allow_recover_interrupt", "get_allow_recover_interrupt");

    ClassDB::bind_method(D_METHOD("set_escape_hatch_tags", "tags"), &ElasticCycleResource::set_escape_hatch_tags);
    ClassDB::bind_method(D_METHOD("get_escape_hatch_tags"), &ElasticCycleResource::get_escape_hatch_tags);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "escape_hatch_tags"), "set_escape_hatch_tags", "get_escape_hatch_tags");

    ClassDB::bind_method(D_METHOD("set_escape_hatch_predicate", "predicate"), &ElasticCycleResource::set_escape_hatch_predicate);
    ClassDB::bind_method(D_METHOD("get_escape_hatch_predicate"), &ElasticCycleResource::get_escape_hatch_predicate);

    ClassDB::bind_method(D_METHOD("reset_state"), &ElasticCycleResource::reset_state);
    ClassDB::bind_method(D_METHOD("step", "delta", "context"), &ElasticCycleResource::step, DEFVAL(godot::Dictionary()));
    ClassDB::bind_method(
            D_METHOD("try_interrupt", "intensity", "stimulus_tag", "force"),
            &ElasticCycleResource::try_interrupt,
            DEFVAL(godot::StringName()),
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("trigger_escape_hatch", "reason"),
            &ElasticCycleResource::trigger_escape_hatch,
            DEFVAL(godot::StringName("manual_escape")));

    ClassDB::bind_method(D_METHOD("get_current_phase"), &ElasticCycleResource::get_current_phase);
    ClassDB::bind_method(D_METHOD("get_previous_phase"), &ElasticCycleResource::get_previous_phase);
    ClassDB::bind_method(D_METHOD("get_phase_elapsed"), &ElasticCycleResource::get_phase_elapsed);
    ClassDB::bind_method(D_METHOD("get_cooldown_remaining"), &ElasticCycleResource::get_cooldown_remaining);
    ClassDB::bind_method(D_METHOD("get_interrupt_count"), &ElasticCycleResource::get_interrupt_count);
    ClassDB::bind_method(D_METHOD("get_cycle_generation"), &ElasticCycleResource::get_cycle_generation);
    ClassDB::bind_method(D_METHOD("is_in_cooldown"), &ElasticCycleResource::is_in_cooldown);

    ADD_SIGNAL(godot::MethodInfo(
            "phase_changed",
            PropertyInfo(Variant::INT, "from_phase"),
            PropertyInfo(Variant::INT, "to_phase")));
    ADD_SIGNAL(godot::MethodInfo(
            "interrupted",
            PropertyInfo(Variant::FLOAT, "intensity"),
            PropertyInfo(Variant::INT, "interrupt_count"),
            PropertyInfo(Variant::STRING_NAME, "stimulus_tag")));
    ADD_SIGNAL(godot::MethodInfo(
            "escape_hatch_triggered",
            PropertyInfo(Variant::STRING_NAME, "reason")));
    ADD_SIGNAL(godot::MethodInfo(
            "cycle_recovered",
            PropertyInfo(Variant::INT, "cycle_generation")));
}

void ElasticCycleResource::set_cycle_name(const godot::String &p_name) {
    cycle_name_ = p_name;
    emit_changed();
}

void ElasticCycleResource::set_interrupt_sensitivity(float p_sensitivity) {
    interrupt_sensitivity_ = std::clamp(p_sensitivity, 0.0f, 1.0f);
    emit_changed();
}

void ElasticCycleResource::set_hook_duration(float p_duration) {
    hook_duration_ = std::max(0.0f, p_duration);
    emit_changed();
}

void ElasticCycleResource::set_beat_min_duration(float p_duration) {
    beat_min_duration_ = std::max(0.0f, p_duration);
    emit_changed();
}

void ElasticCycleResource::set_beat_max_duration(float p_duration) {
    beat_max_duration_ = std::max(0.0f, p_duration);
    emit_changed();
}

void ElasticCycleResource::set_recover_duration(float p_duration) {
    recover_duration_ = std::max(0.0f, p_duration);
    emit_changed();
}

void ElasticCycleResource::set_cooldown_duration(float p_duration) {
    cooldown_duration_ = std::max(0.0f, p_duration);
    emit_changed();
}

void ElasticCycleResource::set_max_interrupts_before_escape(int p_count) {
    max_interrupts_before_escape_ = std::clamp(p_count, 0, 0xFFFF);
    emit_changed();
}

void ElasticCycleResource::set_allow_beat_reinterrupt(bool p_allow) {
    allow_beat_reinterrupt_ = p_allow;
    emit_changed();
}

void ElasticCycleResource::set_allow_recover_interrupt(bool p_allow) {
    allow_recover_interrupt_ = p_allow;
    emit_changed();
}

void ElasticCycleResource::set_escape_hatch_tags(const godot::PackedStringArray &p_tags) {
    escape_hatch_tags_ = p_tags;
    emit_changed();
}

void ElasticCycleResource::set_escape_hatch_predicate(const godot::Callable &p_predicate) {
    escape_hatch_predicate_ = p_predicate;
}

ideam::core::primitives::ElasticCycleConfigPOD ElasticCycleResource::compile_config_pod() const {
    ideam::core::primitives::ElasticCycleConfigPOD cfg;
    cfg.interrupt_sensitivity = interrupt_sensitivity_;
    cfg.hook_duration = hook_duration_;
    cfg.beat_min_duration = beat_min_duration_;
    cfg.beat_max_duration = beat_max_duration_;
    cfg.recover_duration = recover_duration_;
    cfg.cooldown_duration = cooldown_duration_;
    cfg.max_interrupts_before_escape = static_cast<uint16_t>(std::clamp(max_interrupts_before_escape_, 0, 0xFFFF));
    cfg.allow_beat_reinterrupt = allow_beat_reinterrupt_ ? 1u : 0u;
    cfg.allow_recover_interrupt = allow_recover_interrupt_ ? 1u : 0u;
    return cfg;
}

void ElasticCycleResource::reset_state() {
    ideam::core::primitives::reset_elastic_cycle_state(state_);
}

int ElasticCycleResource::step(float p_delta, const godot::Dictionary &p_context) {
    using namespace ideam::core::primitives;
    bool escape_met = false;
    godot::StringName escape_reason("escape_condition");

    if (!p_context.is_empty()) {
        for (int64_t i = 0; i < escape_hatch_tags_.size(); ++i) {
            const godot::String tag = escape_hatch_tags_[i];
            if (p_context.has(tag) && bool(p_context[tag])) {
                escape_met = true;
                escape_reason = godot::StringName(tag);
                break;
            }
            const godot::StringName tag_sn(tag);
            if (p_context.has(tag_sn) && bool(p_context[tag_sn])) {
                escape_met = true;
                escape_reason = tag_sn;
                break;
            }
        }
    }

    if (!escape_met && escape_hatch_predicate_.is_valid()) {
        const godot::Variant pred_res = escape_hatch_predicate_.call(p_context);
        if (pred_res.get_type() == godot::Variant::BOOL && static_cast<bool>(pred_res)) {
            escape_met = true;
            escape_reason = godot::StringName("predicate_escape");
        }
    }

    const ElasticCycleConfigPOD cfg = compile_config_pod();
    const ideam::core::primitives::ElasticPhase next_phase = step_elastic_cycle(cfg, state_, p_delta, escape_met);

    if ((state_.flags & kElasticFlagEscaped) != 0u) {
        emit_signal("escape_hatch_triggered", escape_reason);
    }
    if ((state_.flags & kElasticFlagPhaseChanged) != 0u) {
        emit_signal("phase_changed", static_cast<int>(state_.previous_phase), static_cast<int>(state_.current_phase));
    }
    if ((state_.flags & kElasticFlagRecovered) != 0u) {
        emit_signal("cycle_recovered", static_cast<int>(state_.cycle_generation));
    }

    return static_cast<int>(next_phase);
}

bool ElasticCycleResource::try_interrupt(
        float p_intensity,
        const godot::StringName &p_stimulus_tag,
        bool p_force) {
    using namespace ideam::core::primitives;
    const ElasticCycleConfigPOD cfg = compile_config_pod();
    const uint32_t stim_hash = _hash_string_name(p_stimulus_tag);
    const bool accepted = try_interrupt_elastic_cycle(cfg, state_, p_intensity, stim_hash, p_force);
    if (!accepted) {
        return false;
    }

    emit_signal("interrupted", p_intensity, static_cast<int>(state_.interrupt_count), p_stimulus_tag);
    if ((state_.flags & kElasticFlagEscaped) != 0u) {
        const godot::StringName reason = p_stimulus_tag.is_empty()
            ? godot::StringName("max_interrupts")
            : p_stimulus_tag;
        emit_signal("escape_hatch_triggered", reason);
    }
    if ((state_.flags & kElasticFlagPhaseChanged) != 0u) {
        emit_signal("phase_changed", static_cast<int>(state_.previous_phase), static_cast<int>(state_.current_phase));
    }
    return true;
}

bool ElasticCycleResource::trigger_escape_hatch(const godot::StringName &p_reason) {
    using namespace ideam::core::primitives;
    state_.flags = 0u;
    const bool escaped = trigger_elastic_escape_hatch(state_, _hash_string_name(p_reason));
    if (!escaped) {
        return false;
    }
    emit_signal("escape_hatch_triggered", p_reason);
    emit_signal("phase_changed", static_cast<int>(state_.previous_phase), static_cast<int>(state_.current_phase));
    return true;
}

} // namespace ideam::godot_ext

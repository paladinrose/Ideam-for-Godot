#include "godot/games/gameplay/gameplay_condition.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>

namespace ideam::godot_ext {

void GameplayConditionBase::_bind_methods() {
    using namespace godot;
    using ideam::core::CANNOT_MEET;
    using ideam::core::MET;
    using ideam::core::NOT_MET;
    using ideam::core::PERMANENT;
    using ideam::core::UNKNOWN;

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &GameplayConditionBase::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &GameplayConditionBase::get_undo_redo);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "undo_redo", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE),
        "set_undo_redo",
        "get_undo_redo"
    );

    ClassDB::bind_method(D_METHOD("set_title", "title"), &GameplayConditionBase::set_title);
    ClassDB::bind_method(D_METHOD("get_title"), &GameplayConditionBase::get_title);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "title"), "set_title", "get_title");

    ClassDB::bind_method(
        D_METHOD("commit_title", "title", "action_name"),
        &GameplayConditionBase::commit_title,
        DEFVAL(String("Rename Condition"))
    );

    ClassDB::bind_method(D_METHOD("set_last_status", "last_status"), &GameplayConditionBase::set_last_status);
    ClassDB::bind_method(D_METHOD("get_last_status"), &GameplayConditionBase::get_last_status);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "last_status", PROPERTY_HINT_ENUM, "Cannot Meet:-2,Not Met:-1,Unknown:0,Met:1,Permanent:2"),
        "set_last_status",
        "get_last_status"
    );

    ClassDB::bind_method(D_METHOD("initialize"), &GameplayConditionBase::initialize);
    ClassDB::bind_method(D_METHOD("evaluate_condition"), &GameplayConditionBase::evaluate_condition);

    BIND_ENUM_CONSTANT(CANNOT_MEET);
    BIND_ENUM_CONSTANT(NOT_MET);
    BIND_ENUM_CONSTANT(UNKNOWN);
    BIND_ENUM_CONSTANT(MET);
    BIND_ENUM_CONSTANT(PERMANENT);

    ADD_SIGNAL(MethodInfo("met"));
    ADD_SIGNAL(MethodInfo("unmet"));
    ADD_SIGNAL(MethodInfo("cannot_meet"));
    ADD_SIGNAL(MethodInfo("became_unknown"));
}

void GameplayConditionBase::initialize() {
    if (_is_ready) {
        return;
    }
    _is_ready = true;
    if (title_.is_empty()) {
        title_ = get_class();
    }
}

void GameplayConditionBase::set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    undo_redo_ = p_undo_redo;
}

void GameplayConditionBase::_set_title_direct(const godot::String &p_title) {
    if (title_ == p_title) {
        return;
    }
    title_ = p_title;
    emit_changed();
}

void GameplayConditionBase::set_title(const godot::String &p_title) {
    _set_title_direct(p_title);
}

godot::String GameplayConditionBase::get_title() const {
    return title_;
}

void GameplayConditionBase::commit_title(const godot::String &p_title, const godot::String &p_action_name) {
    if (title_ == p_title) {
        return;
    }
    if (_can_record_undo()) {
        const godot::String old_title = title_;
        undo_redo_->create_action(p_action_name.is_empty() ? godot::String("Rename Condition") : p_action_name);
        undo_redo_->add_do_method(callable_mp(this, &GameplayConditionBase::_set_title_direct).bind(p_title));
        undo_redo_->add_undo_method(callable_mp(this, &GameplayConditionBase::_set_title_direct).bind(old_title));
        undo_redo_->commit_action();
    } else {
        _set_title_direct(p_title);
    }
}

void GameplayConditionBase::set_last_status(GameplayConditionStatus p_status) {
    last_status_ = p_status;
}

GameplayConditionStatus GameplayConditionBase::get_last_status() const {
    return last_status_;
}

GameplayConditionStatus GameplayConditionBase::evaluate_condition() {
    return GameplayConditionStatus::UNKNOWN;
}

// ============================================================================
// GameplayCondition
// ============================================================================

void GameplayCondition::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_gameplay_status", "gameplay_status"), &GameplayCondition::set_gameplay_status);
    ClassDB::bind_method(D_METHOD("get_gameplay_status"), &GameplayCondition::get_gameplay_status);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "gameplay_status", PROPERTY_HINT_ENUM, "Cannot Meet:-2,Not Met:-1,Unknown:0,Met:1,Permanent:2"),
        "set_gameplay_status",
        "get_gameplay_status"
    );

    ClassDB::bind_method(D_METHOD("set_condition_met"), &GameplayCondition::set_condition_met);
    ClassDB::bind_method(D_METHOD("set_condition_not_met"), &GameplayCondition::set_condition_not_met);
    ClassDB::bind_method(D_METHOD("set_condition_unknown"), &GameplayCondition::set_condition_unknown);
    ClassDB::bind_method(D_METHOD("set_condition_permanent"), &GameplayCondition::set_condition_permanent);
    ClassDB::bind_method(D_METHOD("set_condition_cannot_meet"), &GameplayCondition::set_condition_cannot_meet);
}

void GameplayCondition::set_gameplay_status(GameplayConditionStatus p_status) {
    gameplay_status_ = p_status;
}

GameplayConditionStatus GameplayCondition::get_gameplay_status() const {
    return gameplay_status_;
}

void GameplayCondition::set_condition_met() {
    const GameplayConditionStatus status = get_last_status();
    if (status == GameplayConditionStatus::CANNOT_MEET || status == GameplayConditionStatus::PERMANENT) {
        return;
    }
    gameplay_status_ = GameplayConditionStatus::MET;
    evaluate_condition();
}

void GameplayCondition::set_condition_not_met() {
    const GameplayConditionStatus status = get_last_status();
    if (status == GameplayConditionStatus::CANNOT_MEET || status == GameplayConditionStatus::PERMANENT) {
        return;
    }
    gameplay_status_ = GameplayConditionStatus::NOT_MET;
    evaluate_condition();
}

void GameplayCondition::set_condition_unknown() {
    const GameplayConditionStatus status = get_last_status();
    if (status == GameplayConditionStatus::CANNOT_MEET || status == GameplayConditionStatus::PERMANENT) {
        return;
    }
    gameplay_status_ = GameplayConditionStatus::UNKNOWN;
    evaluate_condition();
}

void GameplayCondition::set_condition_permanent() {
    const GameplayConditionStatus status = get_last_status();
    if (status == GameplayConditionStatus::CANNOT_MEET || status == GameplayConditionStatus::PERMANENT) {
        return;
    }
    gameplay_status_ = GameplayConditionStatus::PERMANENT;
    evaluate_condition();
}

void GameplayCondition::set_condition_cannot_meet() {
    const GameplayConditionStatus status = get_last_status();
    if (status == GameplayConditionStatus::CANNOT_MEET || status == GameplayConditionStatus::PERMANENT) {
        return;
    }
    gameplay_status_ = GameplayConditionStatus::CANNOT_MEET;
    evaluate_condition();
}

GameplayConditionStatus GameplayCondition::evaluate_condition() {
    const GameplayConditionStatus status = get_last_status();

    if (gameplay_status_ == status) {
        return status;
    }
    if (status == GameplayConditionStatus::CANNOT_MEET || status == GameplayConditionStatus::PERMANENT) {
        return status;
    }

    switch (gameplay_status_) {
        case GameplayConditionStatus::UNKNOWN:
            emit_signal("became_unknown");
            break;
        case GameplayConditionStatus::MET:
            emit_signal("met");
            break;
        case GameplayConditionStatus::CANNOT_MEET:
            emit_signal("cannot_meet");
            break;
        case GameplayConditionStatus::NOT_MET:
            emit_signal("unmet");
            break;
        case GameplayConditionStatus::PERMANENT:
            emit_signal("met");
            break;
    }

    set_last_status(gameplay_status_);
    return gameplay_status_;
}

} // namespace ideam::godot_ext

#include "godot/narratives/helpers/incident_condition.h"

namespace ideam::godot_ext {

void Incident_Condition::_bind_methods() {
    // Properties, methods, and signals (`title`, `last_status`, `evaluate_condition`,
    // `met`/`unmet`/`cannot_meet`/`became_unknown`) are inherited from `GameplayConditionBase`.
}

void Incident_Condition::initialize() {
    if (_is_ready) return;
    _is_ready = true;
    GameplayConditionBase::initialize();
}

void Incident_Condition::set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    ic_undo_redo_ = p_undo_redo;
    GameplayConditionBase::set_undo_redo(p_undo_redo);
}

} // namespace ideam::godot_ext

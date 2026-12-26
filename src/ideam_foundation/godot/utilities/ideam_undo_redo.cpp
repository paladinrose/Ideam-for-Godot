#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

void execute_runtime_op(
        uint8_t p_kind,
        uint64_t p_target_id,
        const godot::StringName &p_name,
        const godot::Array &p_args,
        const godot::Variant &p_value,
        const godot::Callable &p_raw) {
    if (p_kind == 2u) { // RAW_CALLABLE
        if (p_raw.is_valid()) {
            p_raw.callv(godot::Array());
        }
        return;
    }
    godot::Object *obj = godot::ObjectDB::get_instance(p_target_id);
    if (!obj) {
        return;
    }
    if (p_kind == 0u) { // METHOD
        obj->callv(p_name, p_args);
    } else if (p_kind == 1u) { // PROPERTY
        obj->set(p_name, p_value);
    }
}

} // namespace

#ifdef TOOLS_ENABLED
namespace {

void forward_callable_to_editor_undo_redo(
        godot::EditorUndoRedoManager *p_manager,
        const char *p_target_method,
        const godot::Callable &p_callable) {
    if (!p_manager || !p_callable.is_valid()) {
        return;
    }
    godot::Object *obj = p_callable.get_object();
    if (!obj) {
        return;
    }
    godot::Array args;
    args.push_back(obj);
    args.push_back(p_callable.get_method());
    const godot::Array bound = p_callable.get_bound_arguments();
    for (int64_t i = 0; i < bound.size(); ++i) {
        args.push_back(bound[i]);
    }
    p_manager->callv(p_target_method, args);
}

} // namespace
#endif

std::vector<UndoRedoCommitObserver> &IdeamUndoRedo::commit_observers_() {
    static std::vector<UndoRedoCommitObserver> observers;
    return observers;
}

void IdeamUndoRedo::register_commit_observer(UndoRedoCommitObserver p_observer) {
    auto &obs = commit_observers_();
    for (auto &existing : obs) {
        if (existing.observer_id == p_observer.observer_id) {
            existing = std::move(p_observer);
            return;
        }
    }
    obs.push_back(std::move(p_observer));
}

void IdeamUndoRedo::unregister_commit_observer(const godot::StringName &p_observer_id) {
    auto &obs = commit_observers_();
    std::erase_if(obs, [&](const UndoRedoCommitObserver &o) {
        return o.observer_id == p_observer_id;
    });
}

void IdeamUndoRedo::clear_commit_observers() {
    commit_observers_().clear();
}

IdeamUndoRedo::IdeamUndoRedo() = default;

IdeamUndoRedo::~IdeamUndoRedo() = default;

void IdeamUndoRedo::_bind_methods() {
    ADD_SIGNAL(godot::MethodInfo(
            "action_committed",
            godot::PropertyInfo(godot::Variant::STRING, "action_name"),
            godot::PropertyInfo(godot::Variant::BOOL, "executed")));
    ADD_SIGNAL(godot::MethodInfo("history_changed"));

    godot::ClassDB::bind_method(godot::D_METHOD("is_using_editor_undo_redo"), &IdeamUndoRedo::is_using_editor_undo_redo);
    godot::ClassDB::bind_method(godot::D_METHOD("undo"), &IdeamUndoRedo::undo);
    godot::ClassDB::bind_method(godot::D_METHOD("redo"), &IdeamUndoRedo::redo);
    godot::ClassDB::bind_method(godot::D_METHOD("has_undo"), &IdeamUndoRedo::has_undo);
    godot::ClassDB::bind_method(godot::D_METHOD("has_redo"), &IdeamUndoRedo::has_redo);
    godot::ClassDB::bind_method(
            godot::D_METHOD("clear_history", "increase_version"),
            &IdeamUndoRedo::clear_history,
            DEFVAL(true));
    godot::ClassDB::bind_method(godot::D_METHOD("get_current_action_name"), &IdeamUndoRedo::get_current_action_name);
}

#ifdef TOOLS_ENABLED
void IdeamUndoRedo::set_editor_undo_redo(godot::EditorUndoRedoManager *p_manager) {
    editor_undo_redo_ = p_manager;
}
#endif

bool IdeamUndoRedo::is_using_editor_undo_redo() const {
#ifdef TOOLS_ENABLED
    godot::Engine *engine = godot::Engine::get_singleton();
    return engine != nullptr && engine->is_editor_hint() && editor_undo_redo_ != nullptr;
#else
    return false;
#endif
}

void IdeamUndoRedo::notify_commit_(const godot::String &p_action_name, bool p_executed) {
    emit_signal("action_committed", p_action_name, p_executed);
    emit_signal("history_changed");

    // Copy before iterating so an observer may safely register/unregister during callback.
    const auto observers_copy = commit_observers_();
    for (const auto &obs : observers_copy) {
        if (obs.on_committed) {
            obs.on_committed(p_action_name, p_executed);
        }
    }
}

void IdeamUndoRedo::create_action(
        const godot::String &p_name,
        godot::UndoRedo::MergeMode p_merge_mode,
        godot::Object *p_custom_context) {
    pending_action_name_ = p_name;
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        if (p_custom_context) {
            editor_undo_redo_->create_action(p_name, p_merge_mode, p_custom_context);
        } else {
            editor_undo_redo_->create_action(p_name, p_merge_mode);
        }
        return;
    }
#else
    (void)p_custom_context;
#endif
    pending_runtime_action_ = RuntimeAction{ p_name, p_merge_mode, {}, {} };
    has_pending_runtime_action_ = true;
}

void IdeamUndoRedo::add_do_method(const godot::Callable &p_callable) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        forward_callable_to_editor_undo_redo(editor_undo_redo_, "add_do_method", p_callable);
        return;
    }
#endif
    if (!has_pending_runtime_action_) {
        return;
    }
    if (p_callable.is_valid() && p_callable.get_object() != nullptr && !p_callable.get_method().is_empty()) {
        pending_runtime_action_.do_ops.push_back(RuntimeOp{
            RuntimeOp::METHOD,
            p_callable.get_object()->get_instance_id(),
            p_callable.get_method(),
            p_callable.get_bound_arguments(),
            godot::Variant(),
            godot::Callable()
        });
    } else {
        pending_runtime_action_.do_ops.push_back(RuntimeOp{
            RuntimeOp::RAW_CALLABLE,
            0u,
            godot::StringName(),
            godot::Array(),
            godot::Variant(),
            p_callable
        });
    }
}

void IdeamUndoRedo::add_undo_method(const godot::Callable &p_callable) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        forward_callable_to_editor_undo_redo(editor_undo_redo_, "add_undo_method", p_callable);
        return;
    }
#endif
    if (!has_pending_runtime_action_) {
        return;
    }
    if (p_callable.is_valid() && p_callable.get_object() != nullptr && !p_callable.get_method().is_empty()) {
        pending_runtime_action_.undo_ops.push_back(RuntimeOp{
            RuntimeOp::METHOD,
            p_callable.get_object()->get_instance_id(),
            p_callable.get_method(),
            p_callable.get_bound_arguments(),
            godot::Variant(),
            godot::Callable()
        });
    } else {
        pending_runtime_action_.undo_ops.push_back(RuntimeOp{
            RuntimeOp::RAW_CALLABLE,
            0u,
            godot::StringName(),
            godot::Array(),
            godot::Variant(),
            p_callable
        });
    }
}

void IdeamUndoRedo::add_do_property(
        godot::Object *p_object,
        const godot::StringName &p_property,
        const godot::Variant &p_value) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        editor_undo_redo_->add_do_property(p_object, p_property, p_value);
        return;
    }
#endif
    if (has_pending_runtime_action_ && p_object) {
        pending_runtime_action_.do_ops.push_back(RuntimeOp{
            RuntimeOp::PROPERTY,
            p_object->get_instance_id(),
            p_property,
            godot::Array(),
            p_value,
            godot::Callable()
        });
    }
}

void IdeamUndoRedo::add_undo_property(
        godot::Object *p_object,
        const godot::StringName &p_property,
        const godot::Variant &p_value) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        editor_undo_redo_->add_undo_property(p_object, p_property, p_value);
        return;
    }
#endif
    if (has_pending_runtime_action_ && p_object) {
        pending_runtime_action_.undo_ops.push_back(RuntimeOp{
            RuntimeOp::PROPERTY,
            p_object->get_instance_id(),
            p_property,
            godot::Array(),
            p_value,
            godot::Callable()
        });
    }
}

void IdeamUndoRedo::commit_action(bool p_execute) {
    const godot::String committed_name = pending_action_name_;
    pending_action_name_               = godot::String();

#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        editor_undo_redo_->commit_action(p_execute);
        notify_commit_(committed_name, p_execute);
        return;
    }
#endif
    if (has_pending_runtime_action_) {
        has_pending_runtime_action_ = false;
        if (runtime_current_index_ + 1 < static_cast<int>(runtime_actions_.size())) {
            runtime_actions_.resize(static_cast<size_t>(runtime_current_index_ + 1));
        }
        if (p_execute) {
            for (const RuntimeOp &op : pending_runtime_action_.do_ops) {
                execute_runtime_op(static_cast<uint8_t>(op.kind), op.target_id, op.name, op.args, op.value, op.raw);
            }
        }
        const bool can_merge =
                pending_runtime_action_.merge_mode != godot::UndoRedo::MERGE_DISABLE &&
                runtime_current_index_ >= 0 &&
                runtime_actions_[static_cast<size_t>(runtime_current_index_)].name == pending_runtime_action_.name;
        if (can_merge) {
            RuntimeAction &top = runtime_actions_[static_cast<size_t>(runtime_current_index_)];
            if (pending_runtime_action_.merge_mode == godot::UndoRedo::MERGE_ENDS) {
                top.do_ops = std::move(pending_runtime_action_.do_ops);
            } else if (pending_runtime_action_.merge_mode == godot::UndoRedo::MERGE_ALL) {
                top.do_ops.insert(
                        top.do_ops.end(),
                        std::make_move_iterator(pending_runtime_action_.do_ops.begin()),
                        std::make_move_iterator(pending_runtime_action_.do_ops.end()));
                top.undo_ops.insert(
                        top.undo_ops.end(),
                        std::make_move_iterator(pending_runtime_action_.undo_ops.begin()),
                        std::make_move_iterator(pending_runtime_action_.undo_ops.end()));
            }
        } else {
            runtime_actions_.push_back(std::move(pending_runtime_action_));
            runtime_current_index_ = static_cast<int>(runtime_actions_.size()) - 1;
        }
        pending_runtime_action_ = RuntimeAction{};
    }
    notify_commit_(committed_name, p_execute);
}

bool IdeamUndoRedo::undo() {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        if (godot::UndoRedo *ur = editor_undo_redo_->get_history_undo_redo(godot::EditorUndoRedoManager::GLOBAL_HISTORY)) {
            const bool ok = ur->undo();
            if (ok) {
                emit_signal("history_changed");
            }
            return ok;
        }
        return false;
    }
#endif
    if (runtime_current_index_ < 0) {
        return false;
    }
    const auto &ops = runtime_actions_[static_cast<size_t>(runtime_current_index_)].undo_ops;
    for (auto it = ops.rbegin(); it != ops.rend(); ++it) {
        execute_runtime_op(static_cast<uint8_t>(it->kind), it->target_id, it->name, it->args, it->value, it->raw);
    }
    --runtime_current_index_;
    emit_signal("history_changed");
    return true;
}

bool IdeamUndoRedo::redo() {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        if (godot::UndoRedo *ur = editor_undo_redo_->get_history_undo_redo(godot::EditorUndoRedoManager::GLOBAL_HISTORY)) {
            const bool ok = ur->redo();
            if (ok) {
                emit_signal("history_changed");
            }
            return ok;
        }
        return false;
    }
#endif
    if (runtime_current_index_ + 1 >= static_cast<int>(runtime_actions_.size())) {
        return false;
    }
    ++runtime_current_index_;
    const auto &ops = runtime_actions_[static_cast<size_t>(runtime_current_index_)].do_ops;
    for (const RuntimeOp &op : ops) {
        execute_runtime_op(static_cast<uint8_t>(op.kind), op.target_id, op.name, op.args, op.value, op.raw);
    }
    emit_signal("history_changed");
    return true;
}

bool IdeamUndoRedo::has_undo() const {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        if (godot::UndoRedo *ur = editor_undo_redo_->get_history_undo_redo(godot::EditorUndoRedoManager::GLOBAL_HISTORY)) {
            return ur->has_undo();
        }
        return false;
    }
#endif
    return runtime_current_index_ >= 0;
}

bool IdeamUndoRedo::has_redo() const {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        if (godot::UndoRedo *ur = editor_undo_redo_->get_history_undo_redo(godot::EditorUndoRedoManager::GLOBAL_HISTORY)) {
            return ur->has_redo();
        }
        return false;
    }
#endif
    return runtime_current_index_ + 1 < static_cast<int>(runtime_actions_.size());
}

void IdeamUndoRedo::clear_history(bool p_increase_version) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        editor_undo_redo_->clear_history(godot::EditorUndoRedoManager::GLOBAL_HISTORY, p_increase_version);
        emit_signal("history_changed");
        return;
    }
#endif
    (void)p_increase_version;
    runtime_actions_.clear();
    runtime_current_index_ = -1;
    has_pending_runtime_action_ = false;
    pending_runtime_action_ = RuntimeAction{};
    emit_signal("history_changed");
}

godot::String IdeamUndoRedo::get_current_action_name() const {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        if (godot::UndoRedo *ur = editor_undo_redo_->get_history_undo_redo(godot::EditorUndoRedoManager::GLOBAL_HISTORY)) {
            return ur->get_current_action_name();
        }
        return godot::String();
    }
#endif
    return (runtime_current_index_ >= 0 && runtime_current_index_ < static_cast<int>(runtime_actions_.size()))
            ? runtime_actions_[static_cast<size_t>(runtime_current_index_)].name
            : godot::String();
}

} // namespace ideam::godot_ext

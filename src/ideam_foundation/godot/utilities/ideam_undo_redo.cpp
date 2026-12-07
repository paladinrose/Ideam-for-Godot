#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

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

IdeamUndoRedo::IdeamUndoRedo() {
    runtime_undo_redo_ = memnew(godot::UndoRedo);
}

IdeamUndoRedo::~IdeamUndoRedo() {
    if (runtime_undo_redo_) {
        memdelete(runtime_undo_redo_);
        runtime_undo_redo_ = nullptr;
    }
}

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
    if (runtime_undo_redo_) {
        runtime_undo_redo_->create_action(p_name, p_merge_mode);
    }
}

void IdeamUndoRedo::add_do_method(const godot::Callable &p_callable) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        forward_callable_to_editor_undo_redo(editor_undo_redo_, "add_do_method", p_callable);
        return;
    }
#endif
    if (runtime_undo_redo_) {
        runtime_undo_redo_->add_do_method(p_callable);
    }
}

void IdeamUndoRedo::add_undo_method(const godot::Callable &p_callable) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        forward_callable_to_editor_undo_redo(editor_undo_redo_, "add_undo_method", p_callable);
        return;
    }
#endif
    if (runtime_undo_redo_) {
        runtime_undo_redo_->add_undo_method(p_callable);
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
    if (runtime_undo_redo_) {
        runtime_undo_redo_->add_do_property(p_object, p_property, p_value);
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
    if (runtime_undo_redo_) {
        runtime_undo_redo_->add_undo_property(p_object, p_property, p_value);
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
    if (runtime_undo_redo_) {
        runtime_undo_redo_->commit_action(p_execute);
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
    if (runtime_undo_redo_) {
        const bool ok = runtime_undo_redo_->undo();
        if (ok) {
            emit_signal("history_changed");
        }
        return ok;
    }
    return false;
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
    if (runtime_undo_redo_) {
        const bool ok = runtime_undo_redo_->redo();
        if (ok) {
            emit_signal("history_changed");
        }
        return ok;
    }
    return false;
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
    return runtime_undo_redo_ ? runtime_undo_redo_->has_undo() : false;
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
    return runtime_undo_redo_ ? runtime_undo_redo_->has_redo() : false;
}

void IdeamUndoRedo::clear_history(bool p_increase_version) {
#ifdef TOOLS_ENABLED
    if (is_using_editor_undo_redo()) {
        editor_undo_redo_->clear_history(godot::EditorUndoRedoManager::GLOBAL_HISTORY, p_increase_version);
        emit_signal("history_changed");
        return;
    }
#endif
    if (runtime_undo_redo_) {
        runtime_undo_redo_->clear_history(p_increase_version);
        emit_signal("history_changed");
    }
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
    return runtime_undo_redo_ ? runtime_undo_redo_->get_current_action_name() : godot::String();
}

} // namespace ideam::godot_ext

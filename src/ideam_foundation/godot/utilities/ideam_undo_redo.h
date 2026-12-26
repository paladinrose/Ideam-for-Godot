#pragma once

/**
 * @file ideam_undo_redo.h
 * @brief Unified Editor/Runtime UndoRedo wrapper with commit observer hooks.
 *
 * Bridges Godot's `EditorUndoRedoManager` (when running in the editor with `TOOLS_ENABLED`)
 * and a standalone runtime `UndoRedo` instance so tools, tutorials, and runtime editors
 * share a single undo/redo API.
 *
 * @note Thread-safety: Must be used on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Observer callback entry notified whenever `IdeamUndoRedo::commit_action()` runs.
 */
struct UndoRedoCommitObserver {
    godot::StringName observer_id; ///< Unique identifier used for replacement/unregistration.
    std::function<void(const godot::String &p_action_name, bool p_executed)> on_committed; ///< Commit callback.
};

/**
 * @brief Dual-environment UndoRedo facade supporting both Godot Editor and exported Runtime sessions.
 */
class IDEAM_FOUNDATION_API IdeamUndoRedo : public godot::RefCounted {
    GDCLASS(IdeamUndoRedo, godot::RefCounted);

private:
    struct RuntimeOp {
        enum Kind : uint8_t { METHOD = 0, PROPERTY = 1, RAW_CALLABLE = 2 };
        Kind kind          = METHOD;
        uint64_t target_id = 0u;
        godot::StringName name;
        godot::Array args;
        godot::Variant value;
        godot::Callable raw;
    };

    struct RuntimeAction {
        godot::String name;
        godot::UndoRedo::MergeMode merge_mode = godot::UndoRedo::MERGE_DISABLE;
        std::vector<RuntimeOp> do_ops;
        std::vector<RuntimeOp> undo_ops;
    };

    std::vector<RuntimeAction> runtime_actions_;
    int runtime_current_index_       = -1;
    RuntimeAction pending_runtime_action_;
    bool has_pending_runtime_action_ = false;
    godot::String pending_action_name_;

#ifdef TOOLS_ENABLED
    godot::EditorUndoRedoManager *editor_undo_redo_ = nullptr;
#endif

    static std::vector<UndoRedoCommitObserver> &commit_observers_();
    void notify_commit_(const godot::String &p_action_name, bool p_executed);

protected:
    static void _bind_methods();

public:
    IdeamUndoRedo();
    ~IdeamUndoRedo() override;

#ifdef TOOLS_ENABLED
    /**
     * @brief Attaches the active Godot `EditorUndoRedoManager` for editor-mode delegation.
     * @param p_manager Editor undo/redo manager pointer (non-owning; may be `nullptr` to detach).
     */
    void set_editor_undo_redo(godot::EditorUndoRedoManager *p_manager);

    /**
     * @brief Returns the currently attached `EditorUndoRedoManager`, or `nullptr`.
     */
    [[nodiscard]] godot::EditorUndoRedoManager *get_editor_undo_redo() const noexcept {
        return editor_undo_redo_;
    }
#endif

    /**
     * @brief Returns `true` when actively delegating to `EditorUndoRedoManager`.
     */
    [[nodiscard]] bool is_using_editor_undo_redo() const;

    /**
     * @brief Registers or replaces a global commit observer (e.g., Tutorials validator or macro recorder).
     * @param p_observer Observer descriptor with unique `observer_id`.
     */
    static void register_commit_observer(UndoRedoCommitObserver p_observer);

    /**
     * @brief Unregisters a previously registered commit observer by ID.
     * @param p_observer_id Identifier passed to `register_commit_observer()`.
     */
    static void unregister_commit_observer(const godot::StringName &p_observer_id);

    /**
     * @brief Clears all registered static commit observers during module teardown.
     */
    static void clear_commit_observers();

    // --- Unified Action Recording API ---

    /**
     * @brief Begins a new undoable action.
     * @param p_name Human-readable action title.
     * @param p_merge_mode Merge policy for consecutive actions with the same name.
     * @param p_custom_context Optional editor history context object (ignored in runtime mode).
     */
    void create_action(
            const godot::String &p_name,
            godot::UndoRedo::MergeMode p_merge_mode = godot::UndoRedo::MERGE_DISABLE,
            godot::Object *p_custom_context         = nullptr);

    /**
     * @brief Appends a `Callable` to execute when doing/redoing the current action.
     */
    void add_do_method(const godot::Callable &p_callable);

    /**
     * @brief Appends a `Callable` to execute when undoing the current action.
     */
    void add_undo_method(const godot::Callable &p_callable);

    /**
     * @brief Convenience template binding an object method and arguments as a do-action.
     */
    template <typename... Args>
    void add_do_method(godot::Object *p_object, const godot::StringName &p_method, Args &&...p_args) {
        if (!p_object) {
            return;
        }
        godot::Callable c(p_object, p_method);
        if constexpr (sizeof...(Args) > 0) {
            c = c.bind(std::forward<Args>(p_args)...);
        }
        add_do_method(c);
    }

    /**
     * @brief Convenience template binding an object method and arguments as an undo-action.
     */
    template <typename... Args>
    void add_undo_method(godot::Object *p_object, const godot::StringName &p_method, Args &&...p_args) {
        if (!p_object) {
            return;
        }
        godot::Callable c(p_object, p_method);
        if constexpr (sizeof...(Args) > 0) {
            c = c.bind(std::forward<Args>(p_args)...);
        }
        add_undo_method(c);
    }

    /**
     * @brief Records a property assignment for the do/redo pass.
     */
    void add_do_property(godot::Object *p_object, const godot::StringName &p_property, const godot::Variant &p_value);

    /**
     * @brief Records a property restoration for the undo pass.
     */
    void add_undo_property(godot::Object *p_object, const godot::StringName &p_property, const godot::Variant &p_value);

    /**
     * @brief Commits the pending action, emits signals, and notifies all commit observers.
     * @param p_execute When `true`, immediately executes the do-operations.
     */
    void commit_action(bool p_execute = true);

    // --- History Controls ---

    /**
     * @brief Undoes the most recent action on the active history stack.
     * @return `true` if an action was undone.
     */
    bool undo();

    /**
     * @brief Redoes the next action on the active history stack.
     * @return `true` if an action was redone.
     */
    bool redo();

    /**
     * @brief Returns `true` if an undoable action exists.
     */
    [[nodiscard]] bool has_undo() const;

    /**
     * @brief Returns `true` if a redoable action exists.
     */
    [[nodiscard]] bool has_redo() const;

    /**
     * @brief Clears recorded undo/redo history.
     * @param p_increase_version Whether to increment Godot's history version counter.
     */
    void clear_history(bool p_increase_version = true);

    /**
     * @brief Returns the name of the current action at the top of the undo stack.
     */
    [[nodiscard]] godot::String get_current_action_name() const;
};

} // namespace ideam::godot_ext

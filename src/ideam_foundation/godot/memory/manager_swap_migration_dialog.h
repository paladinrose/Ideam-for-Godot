#pragma once

/**
 * @file manager_swap_migration_dialog.h
 * @brief Editor modal dialog letting the user choose per-buffer migration actions
 *        (Move, Duplicate, Create New) when switching a graph between MemoryManagerResources.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/memory/managed_buffer_resource.h"
#include "godot/memory/memory_manager_resource.h"

#include <godot_cpp/classes/confirmation_dialog.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/templates/vector.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Columned migration dialog shown when reassigning a graph from one MemoryManagerResource to another.
 */
class IDEAM_FOUNDATION_API ManagerSwapMigrationDialog : public godot::ConfirmationDialog {
    GDCLASS(ManagerSwapMigrationDialog, godot::ConfirmationDialog)

public:
    enum MigrationAction {
        ACTION_MOVE           = 0,
        ACTION_DUPLICATE      = 1,
        ACTION_CREATE_DEFAULT = 2
    };

private:
    struct BufferRow {
        godot::String purpose_key;
        godot::OptionButton* action_selector = nullptr;
    };

    godot::VBoxContainer* root_vbox = nullptr;
    godot::Label* summary_label     = nullptr;
    godot::ScrollContainer* scroll  = nullptr;
    godot::GridContainer* grid      = nullptr;
    godot::Vector<BufferRow> rows_;
    bool completed_ = false;

    void _ensure_ui();
    void _apply_bulk_action(int p_action);
    void _on_confirmed();
    void _on_canceled();

protected:
    static void _bind_methods();

public:
    ManagerSwapMigrationDialog() = default;
    ~ManagerSwapMigrationDialog() override = default;

    void _ready() override;

    /**
     * @brief Populates rows for `p_buffers` and opens the modal window.
     */
    void setup_migration(
            const godot::String& p_consumer_label,
            const godot::Ref<MemoryManagerResource>& p_old_manager,
            const godot::Ref<MemoryManagerResource>& p_new_manager,
            const godot::TypedArray<ManagedBufferResource>& p_buffers);

    /**
     * @brief Allocates, mounts to the active SceneTree root, wires callbacks, and pops up centered.
     */
    static ManagerSwapMigrationDialog* show_for_swap(
            const godot::String& p_consumer_label,
            const godot::Ref<MemoryManagerResource>& p_old_manager,
            const godot::Ref<MemoryManagerResource>& p_new_manager,
            const godot::TypedArray<ManagedBufferResource>& p_buffers,
            const godot::Callable& p_on_confirmed,
            const godot::Callable& p_on_cancelled);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ManagerSwapMigrationDialog::MigrationAction);

#endif // TOOLS_ENABLED

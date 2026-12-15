#ifdef TOOLS_ENABLED

#include "godot/memory/manager_swap_migration_dialog.h"

#include "core/memory/memory_common.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

namespace {

String format_layout_name(int p_layout_type) {
    switch (static_cast<core::BufferLayoutType>(p_layout_type)) {
        case core::BufferLayoutType::FLAT:      return "FLAT";
        case core::BufferLayoutType::AOS:       return "AoS";
        case core::BufferLayoutType::SOA:       return "SoA";
        case core::BufferLayoutType::TILED_SOA: return "Tiled SoA";
        case core::BufferLayoutType::SPARSE_SET:return "Sparse Set";
        case core::BufferLayoutType::RING:      return "Ring";
        case core::BufferLayoutType::PAGED:     return "Paged";
        default:                                return "Custom";
    }
}

String format_footprint(int64_t p_bytes) {
    if (p_bytes >= 1024 * 1024) {
        return String::num(static_cast<double>(p_bytes) / (1024.0 * 1024.0), 2) + String(" MB");
    }
    if (p_bytes >= 1024) {
        return String::num(static_cast<double>(p_bytes) / 1024.0, 1) + String(" KB");
    }
    return String::num_int64(p_bytes) + String(" B");
}

String format_manager_label(const Ref<MemoryManagerResource>& p_mgr) {
    if (p_mgr.is_null()) {
        return "<None>";
    }
    const String path = p_mgr->get_path();
    if (!path.is_empty()) {
        return path.get_file();
    }
    if (!p_mgr->get_name().is_empty()) {
        return p_mgr->get_name();
    }
    return "Unsaved MemoryManagerResource";
}

} // namespace

void ManagerSwapMigrationDialog::_bind_methods() {
    BIND_ENUM_CONSTANT(ACTION_MOVE);
    BIND_ENUM_CONSTANT(ACTION_DUPLICATE);
    BIND_ENUM_CONSTANT(ACTION_CREATE_DEFAULT);

    ADD_SIGNAL(MethodInfo("migration_confirmed", PropertyInfo(Variant::DICTIONARY, "actions_by_purpose")));
    ADD_SIGNAL(MethodInfo("migration_cancelled"));

    ClassDB::bind_method(D_METHOD("_apply_bulk_action", "action"), &ManagerSwapMigrationDialog::_apply_bulk_action);
    ClassDB::bind_method(D_METHOD("_on_confirmed"), &ManagerSwapMigrationDialog::_on_confirmed);
    ClassDB::bind_method(D_METHOD("_on_canceled"), &ManagerSwapMigrationDialog::_on_canceled);
}

void ManagerSwapMigrationDialog::_ready() {
    _ensure_ui();
}

void ManagerSwapMigrationDialog::_ensure_ui() {
    if (root_vbox) {
        return;
    }

    set_title("Migrate Managed Buffers Between Memory Managers");
    set_min_size(Vector2i(680, 380));
    set_size(Vector2i(760, 440));
    set_ok_button_text("Apply Migration");
    set_cancel_button_text("Cancel");

    // Non-exclusive + non-transient so popping over Inspector never triggers
    // Godot Windows' transient/on-top clash.
    set_exclusive(false);
    set_transient(false);
    set_transient_to_focused(false);

    root_vbox = memnew(VBoxContainer);
    root_vbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    root_vbox->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(root_vbox);

    summary_label = memnew(Label);
    summary_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
    root_vbox->add_child(summary_label);

    auto* bulk_bar = memnew(HBoxContainer);
    bulk_bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    root_vbox->add_child(bulk_bar);

    auto* bulk_label = memnew(Label);
    bulk_label->set_text("Set All Buffers:");
    bulk_bar->add_child(bulk_label);

    auto* move_all_btn = memnew(Button);
    move_all_btn->set_text("Move All");
    move_all_btn->connect("pressed", Callable(this, "_apply_bulk_action").bind(static_cast<int>(ACTION_MOVE)));
    bulk_bar->add_child(move_all_btn);

    auto* dup_all_btn = memnew(Button);
    dup_all_btn->set_text("Duplicate All");
    dup_all_btn->connect("pressed", Callable(this, "_apply_bulk_action").bind(static_cast<int>(ACTION_DUPLICATE)));
    bulk_bar->add_child(dup_all_btn);

    auto* new_all_btn = memnew(Button);
    new_all_btn->set_text("Create New (Default)");
    new_all_btn->connect("pressed", Callable(this, "_apply_bulk_action").bind(static_cast<int>(ACTION_CREATE_DEFAULT)));
    bulk_bar->add_child(new_all_btn);

    scroll = memnew(ScrollContainer);
    scroll->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    scroll->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    scroll->set_custom_minimum_size(Vector2(620.0f, 220.0f));
    scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_AUTO);
    scroll->set_vertical_scroll_mode(ScrollContainer::SCROLL_MODE_AUTO);
    root_vbox->add_child(scroll);

    grid = memnew(GridContainer);
    grid->set_columns(4);
    grid->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    grid->add_theme_constant_override("h_separation", 14);
    grid->add_theme_constant_override("v_separation", 8);
    scroll->add_child(grid);

    connect("confirmed", Callable(this, "_on_confirmed"));
    connect("canceled", Callable(this, "_on_canceled"));
    connect("close_requested", Callable(this, "_on_canceled"));
}

void ManagerSwapMigrationDialog::setup_migration(
        const String& p_consumer_label,
        const Ref<MemoryManagerResource>& p_old_manager,
        const Ref<MemoryManagerResource>& p_new_manager,
        const TypedArray<ManagedBufferResource>& p_buffers) {
    _ensure_ui();

    for (int i = grid->get_child_count() - 1; i >= 0; --i) {
        Node* child = grid->get_child(i);
        grid->remove_child(child);
        if (child) {
            child->queue_free();
        }
    }
    rows_.clear();
    completed_ = false;

    const String consumer_display = p_consumer_label.is_empty() ? String("Graph Consumer") : p_consumer_label;
    summary_label->set_text(
            String("Reassigning '") + consumer_display + String("' from '") + format_manager_label(p_old_manager) +
            String("' to '") + format_manager_label(p_new_manager) +
            String("'.\nChoose how each managed buffer should be migrated:"));

    auto add_header = [&](const String& p_text) {
        auto* lbl = memnew(Label);
        lbl->set_theme_type_variation("HeaderSmall");
        lbl->set_text(p_text);
        lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        grid->add_child(lbl);
    };

    add_header("Buffer Purpose");
    add_header("Footprint / Layout");
    add_header("Schema");
    add_header("Migration Action");

    for (int i = 0; i < p_buffers.size(); ++i) {
        Ref<ManagedBufferResource> buf = p_buffers[i];
        if (buf.is_null()) {
            continue;
        }

        const String purpose_key = String(buf->get_purpose());
        const String purpose_display = purpose_key.is_empty() ? String(buf->get_effective_buffer_name()) : purpose_key;

        auto* purpose_lbl = memnew(Label);
        purpose_lbl->set_text(purpose_display);
        purpose_lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        grid->add_child(purpose_lbl);

        auto* spec_lbl = memnew(Label);
        spec_lbl->set_text(
                format_footprint(buf->get_byte_footprint()) + String(" (") +
                format_layout_name(buf->get_layout_type()) + String(")"));
        grid->add_child(spec_lbl);

        auto* schema_lbl = memnew(Label);
        schema_lbl->set_text(buf->has_schema() ? "Custom" : "Auto");
        grid->add_child(schema_lbl);

        auto* opt = memnew(OptionButton);
        opt->add_item("Move to New Manager", ACTION_MOVE);
        opt->add_item("Duplicate to New Manager", ACTION_DUPLICATE);
        opt->add_item("Create New (Default)", ACTION_CREATE_DEFAULT);
        opt->select(0);
        grid->add_child(opt);

        rows_.push_back({purpose_key, opt});
    }
}

void ManagerSwapMigrationDialog::_apply_bulk_action(int p_action) {
    const int clamped = (p_action < ACTION_MOVE || p_action > ACTION_CREATE_DEFAULT) ? ACTION_MOVE : p_action;
    for (int i = 0; i < rows_.size(); ++i) {
        if (rows_[i].action_selector) {
            rows_[i].action_selector->select(clamped);
        }
    }
}

void ManagerSwapMigrationDialog::_on_confirmed() {
    if (completed_) {
        return;
    }
    completed_ = true;

    Dictionary actions;
    for (int i = 0; i < rows_.size(); ++i) {
        if (rows_[i].action_selector) {
            actions[rows_[i].purpose_key] = rows_[i].action_selector->get_selected_id();
        }
    }

    emit_signal("migration_confirmed", actions);
    queue_free();
}

void ManagerSwapMigrationDialog::_on_canceled() {
    if (completed_) {
        return;
    }
    completed_ = true;

    emit_signal("migration_cancelled");
    queue_free();
}

ManagerSwapMigrationDialog* ManagerSwapMigrationDialog::show_for_swap(
        const String& p_consumer_label,
        const Ref<MemoryManagerResource>& p_old_manager,
        const Ref<MemoryManagerResource>& p_new_manager,
        const TypedArray<ManagedBufferResource>& p_buffers,
        const Callable& p_on_confirmed,
        const Callable& p_on_cancelled) {
    auto* dlg = memnew(ManagerSwapMigrationDialog);
    if (p_on_confirmed.is_valid()) {
        dlg->connect("migration_confirmed", p_on_confirmed);
    }
    if (p_on_cancelled.is_valid()) {
        dlg->connect("migration_cancelled", p_on_cancelled);
    }

    if (auto* tree = Object::cast_to<SceneTree>(Engine::get_singleton()->get_main_loop())) {
        if (Window* root = tree->get_root()) {
            root->add_child(dlg);
        }
    }
    dlg->setup_migration(p_consumer_label, p_old_manager, p_new_manager, p_buffers);
    dlg->popup_centered();
    return dlg;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

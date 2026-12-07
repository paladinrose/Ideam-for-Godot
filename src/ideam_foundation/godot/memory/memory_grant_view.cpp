#ifdef TOOLS_ENABLED

#include "godot/memory/memory_grant_view.h"
#include "godot/memory/grant_part_view.h"

#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>

using namespace godot;

namespace ideam::godot_ext {

void MemoryGrantView::_bind_methods() {
    ClassDB::bind_method(D_METHOD("populate_from_inspector", "inspector"), &MemoryGrantView::populate_from_inspector);
    ClassDB::bind_method(D_METHOD("clear"), &MemoryGrantView::clear);

    ClassDB::bind_method(D_METHOD("_on_part_inspect_requested", "index"), &MemoryGrantView::_on_part_inspect_requested);
    ADD_SIGNAL(MethodInfo("part_selection_inspection_requested", PropertyInfo(Variant::INT, "part_index")));
}

MemoryGrantView::MemoryGrantView() {
    set_h_size_flags(SIZE_EXPAND_FILL);

    HBoxContainer* header = memnew(HBoxContainer);
    add_child(header);

    title_label = memnew(Label);
    title_label->set_text("Memory Grant Profile");
    title_label->set_theme_type_variation("HeaderMedium");
    title_label->set_h_size_flags(SIZE_EXPAND_FILL);
    header->add_child(title_label);

    status_label = memnew(Label);
    status_label->set_text("Status: -");
    header->add_child(status_label);

    manager_version_label = memnew(Label);
    manager_version_label->set_text("Version: -");
    add_child(manager_version_label);

    ScrollContainer* scroll = memnew(ScrollContainer);
    scroll->set_h_size_flags(SIZE_EXPAND_FILL);
    scroll->set_v_size_flags(SIZE_EXPAND_FILL);
    scroll->set_custom_minimum_size(Vector2(0.0f, 150.0f));
    add_child(scroll);

    parts_container = memnew(VBoxContainer);
    parts_container->set_h_size_flags(SIZE_EXPAND_FILL);
    scroll->add_child(parts_container);
}

void MemoryGrantView::clear() {
    status_label->set_text("Status: -");
    manager_version_label->set_text("Version: -");

    for (int i = parts_container->get_child_count() - 1; i >= 0; --i) {
        Node* child = parts_container->get_child(i);
        parts_container->remove_child(child);
        child->queue_free();
    }
}

void MemoryGrantView::populate_from_inspector(const Ref<MemoryGrantInspector>& p_inspector) {
    clear();

    if (p_inspector.is_null()) {
        return;
    }

    String status = "Active";
    if (p_inspector->has_error()) {
        status = "Error";
    } else if (p_inspector->is_emulated()) {
        status = "Emulated";
    } else if (!p_inspector->is_active()) {
        status = "Inactive";
    }

    if (p_inspector->is_dirty()) {
        status += " (Dirty)";
    }

    status_label->set_text("Status: " + status);
    manager_version_label->set_text("Version: " + String::num_int64(p_inspector->get_manager_version()));

    const int part_count = p_inspector->get_part_count();
    for (int i = 0; i < part_count; ++i) {
        const Dictionary part_data = p_inspector->get_part_snapshot(i);

        GrantPartView* part_view = memnew(GrantPartView);
        parts_container->add_child(part_view);

        part_view->populate(part_data, i);
        part_view->connect("inspect_requested", Callable(this, "_on_part_inspect_requested"));
    }
}

void MemoryGrantView::_on_part_inspect_requested(int p_index) {
    emit_signal("part_selection_inspection_requested", p_index);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

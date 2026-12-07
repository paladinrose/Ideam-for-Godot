#pragma once

/**
 * @file memory_grant_view.h
 * @brief Grant snapshot inspector panel listing `GrantPartView` cards for an active or emulated grant.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/memory/memory_inspectors.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace ideam::godot_ext {

/**
 * @brief Renders status, manager version, and per-part telemetry cards from a `MemoryGrantInspector`.
 */
class IDEAM_FOUNDATION_API MemoryGrantView : public godot::VBoxContainer {
    GDCLASS(MemoryGrantView, godot::VBoxContainer)

private:
    godot::Label* title_label = nullptr;
    godot::Label* status_label = nullptr;
    godot::Label* manager_version_label = nullptr;

    godot::VBoxContainer* parts_container = nullptr;

protected:
    static void _bind_methods();

public:
    MemoryGrantView();
    ~MemoryGrantView() override = default;

    /** @brief Populates grant status headers and `GrantPartView` rows from `p_inspector`. */
    void populate_from_inspector(const godot::Ref<MemoryGrantInspector>& p_inspector);
    /** @brief Clears all grant labels and frees displayed part cards. */
    void clear();

    void _on_part_inspect_requested(int p_index);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

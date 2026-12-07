#pragma once

/**
 * @file grant_part_view.h
 * @brief Telemetry card widget displaying a single `GrantPartPOD` snapshot inside `MemoryGrantView`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

/**
 * @brief Displays buffer ID, access mode, element count, stride, and capacity for one grant part.
 */
class IDEAM_FOUNDATION_API GrantPartView : public godot::PanelContainer {
    GDCLASS(GrantPartView, godot::PanelContainer)

private:
    godot::GridContainer* grid = nullptr;
    godot::Label* buffer_id_label = nullptr;
    godot::Label* access_mode_label = nullptr;
    godot::Label* element_count_label = nullptr;
    godot::Label* element_stride_label = nullptr;
    godot::Label* capacity_label = nullptr;
    int part_index = -1;
    godot::Button* inspect_button = nullptr;

protected:
    static void _bind_methods();

public:
    GrantPartView();
    ~GrantPartView() override = default;

    /** @brief Populates all telemetry labels from a `MemoryGrantInspector` part snapshot dictionary. */
    void populate(const godot::Dictionary& p_data, int p_index);
    void _on_inspect_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

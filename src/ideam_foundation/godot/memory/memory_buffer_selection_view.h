#pragma once

/**
 * @file memory_buffer_selection_view.h
 * @brief Pseudo-inspector view for `MemorySelectionInspector` selection ranges and race-condition highlights.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/memory/memory_inspectors.h"

#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Displays selection mode, contiguous range bounds, and conflict diagnostics for a grant part.
 */
class IDEAM_FOUNDATION_API MemoryBufferSelectionView : public godot::VBoxContainer {
    GDCLASS(MemoryBufferSelectionView, godot::VBoxContainer)

private:
    godot::Ref<MemorySelectionInspector> active_inspector;

    godot::OptionButton* mode_selector = nullptr;

    godot::HBoxContainer* range_container = nullptr;
    godot::SpinBox* start_index_spin = nullptr;
    godot::SpinBox* element_count_spin = nullptr;

    godot::ColorRect* interactive_visualizer = nullptr;
    godot::Label* conflict_warning_label = nullptr;

    bool is_updating_ui = false;

protected:
    static void _bind_methods();

public:
    MemoryBufferSelectionView();
    ~MemoryBufferSelectionView() override = default;

    /** @brief Populates UI controls from a `MemorySelectionInspector` snapshot. */
    void populate(const godot::Ref<MemorySelectionInspector>& p_inspector);

    /** @brief Displays or clears a concurrency conflict banner and visualizer tint. */
    void set_conflict_state(bool p_has_conflict, const godot::String& p_message);

    void _on_mode_selected(int p_index);
    void _on_range_changed(float p_value);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

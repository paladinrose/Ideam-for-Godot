#pragma once

/**
 * @file memory_buffer_view.h
 * @brief Interactive schema, layout visualizer, shadow-bitset heatmap, and linkage view for `MemoryBufferResource`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_common.h"
#include "godot/controls/heatmap_grid.h"
#include "godot/memory/memory_buffer_column_panel.h"
#include "godot/memory/memory_buffer_linkage_panel.h"
#include "godot/memory/memory_buffer_resource.h"
#include "godot/memory/memory_manager_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/v_split_container.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Comprehensive editor view for inspecting and editing a `MemoryBufferResource` schema.
 */
class IDEAM_FOUNDATION_API MemoryBufferView : public godot::VBoxContainer {
    GDCLASS(MemoryBufferView, godot::VBoxContainer)

public:
    using BufferLayoutType = ideam::core::BufferLayoutType;
    using BufferAlignmentMode = ideam::core::BufferAlignmentMode;
    using SelectionMode = ideam::godot_ext::MemoryBufferResource::SelectionMode;

private:
    godot::TypedArray<MemoryBufferResource> active_buffers;
    godot::Ref<MemoryManagerResource> manager_resource;

    godot::Label* status_label = nullptr;

    godot::HBoxContainer* header_container = nullptr;
    godot::LineEdit* name_edit = nullptr;
    godot::OptionButton* layout_option = nullptr;
    godot::OptionButton* alignment_mode_option = nullptr;
    godot::SpinBox* max_elements_spin = nullptr;

    godot::HBoxContainer* layout_toolbar = nullptr;
    godot::OptionButton* page_preset_option = nullptr;
    godot::SpinBox* page_size_spin = nullptr;
    godot::OptionButton* access_strategy_option = nullptr;
    godot::Label* page_count_label = nullptr;

    godot::SpinBox* tile_elements_spin = nullptr;
    godot::Label* tile_count_label = nullptr;

    godot::SpinBox* sparse_universe_spin = nullptr;

    godot::HBoxContainer* shadow_toolbar = nullptr;
    godot::CheckBox* shadow_enable_check = nullptr;
    godot::OptionButton* selection_mode_option = nullptr;
    godot::Label* shadow_telemetry_label = nullptr;

    godot::VSplitContainer* main_split = nullptr;
    godot::VBoxContainer* visualization_container = nullptr;

    godot::VBoxContainer* lower_work_container = nullptr;
    MemoryBufferColumnPanel* column_panel = nullptr;
    MemoryBufferLinkagePanel* linkage_panel = nullptr;

    godot::TabContainer* shadow_tab_container = nullptr;
    HeatmapGrid* shadow_heatmap = nullptr;
    godot::PackedByteArray simulated_shadow_data;

    godot::Tree* selection_tree = nullptr;
    godot::LineEdit* details_filter_edit = nullptr;
    godot::CheckBox* show_selected_only_check = nullptr;
    godot::Label* details_summary_label = nullptr;
    godot::Button* btn_page_prev = nullptr;
    godot::Button* btn_page_next = nullptr;
    godot::Label* page_number_label = nullptr;

    int details_current_page = 0;
    static constexpr int DETAILS_PAGE_SIZE = 128;

    bool is_updating_ui = false;

    void _clear_view();
    void _build_view();
    void _update_layout_toolbar();
    void _update_shadow_toolbar();
    void _setup_shadow_inspection_ui(godot::Ref<MemoryBufferResource> p_buffer);
    void _rebuild_selection_tree();

protected:
    static void _bind_methods();

public:
    MemoryBufferView();
    ~MemoryBufferView() override;

    /** @brief Binds an array of selected `MemoryBufferResource` instances and rebuilds the view. */
    void open_buffers(const godot::TypedArray<MemoryBufferResource>& p_buffers);
    /** @brief Sets the owning `MemoryManagerResource` forwarded to `MemoryBufferLinkagePanel`. */
    void set_manager_resource(const godot::Ref<MemoryManagerResource>& p_manager);
    /** @brief Returns the bound `MemoryManagerResource`. */
    [[nodiscard]] godot::Ref<MemoryManagerResource> get_manager_resource() const;

    void _on_buffer_changed();
    void _on_manager_changed();
    void _on_name_submitted(const godot::String& p_text);
    void _on_name_focus_exited();
    void _on_layout_type_selected(int p_index);
    void _on_alignment_mode_selected(int p_index);
    void _on_max_elements_changed(double p_value);

    void _on_page_preset_selected(int p_index);
    void _on_page_size_changed(double p_value);
    void _on_access_strategy_selected(int p_index);
    void _on_tile_elements_changed(double p_value);
    void _on_sparse_universe_changed(double p_value);

    void _on_shadow_enable_toggled(bool p_enabled);
    void _on_selection_mode_selected(int p_index);

    void _on_heatmap_cell_clicked(int p_index, int p_button);
    void _on_heatmap_cell_hovered(int p_index);
    void _on_select_all_pressed();
    void _on_clear_selection_pressed();
    void _on_invert_selection_pressed();

    void _on_details_tree_item_selected();
    void _on_filter_text_changed(const godot::String& p_text);
    void _on_show_selected_only_toggled(bool p_toggled);
    void _on_page_prev_pressed();
    void _on_page_next_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

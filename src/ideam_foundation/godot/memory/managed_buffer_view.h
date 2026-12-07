#pragma once

/**
 * @file managed_buffer_view.h
 * @brief Live ground-truth telemetry and layout visualizer view for `ManagedBufferResource`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/memory/managed_buffer_resource.h"
#include "godot/memory/memory_buffer_linkage_panel.h"
#include "godot/memory/memory_buffer_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/v_split_container.hpp>

namespace ideam::godot_ext {

/**
 * @brief Displays 10 Hz polled `MemoryBufferPOD` telemetry, layout visualizers, read-only columns, and linkage cards.
 */
class IDEAM_FOUNDATION_API ManagedBufferView : public godot::VBoxContainer {
    GDCLASS(ManagedBufferView, godot::VBoxContainer)

private:
    godot::Ref<ManagedBufferResource> active_resource;

    godot::Label* header_title = nullptr;
    godot::Label* purpose_label = nullptr;
    godot::Label* badge_lifecycle = nullptr;
    godot::Label* badge_mode = nullptr;
    godot::Label* badge_backend = nullptr;
    godot::Label* badge_locks = nullptr;

    godot::HBoxContainer* telemetry_strip = nullptr;
    godot::Label* val_elements = nullptr;
    godot::Label* val_footprint = nullptr;
    godot::Label* val_slack = nullptr;
    godot::Label* val_layout_specs = nullptr;
    godot::Button* btn_refresh = nullptr;

    godot::VSplitContainer* main_split = nullptr;
    godot::VBoxContainer* visualizer_container = nullptr;

    godot::VBoxContainer* lower_work_container = nullptr;
    godot::PanelContainer* columns_card = nullptr;
    godot::VBoxContainer* columns_rows_container = nullptr;
    MemoryBufferLinkagePanel* linkage_panel = nullptr;

    double poll_accumulator = 0.0;
    static constexpr double POLL_INTERVAL = 0.1;

    void _clear_connections();
    void _setup_ui();
    void _rebuild_view();
    void _update_telemetry_ui();
    void _rebuild_columns_card();
    void _route_visualizer(const godot::Ref<MemoryBufferResource>& p_schema);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    ManagedBufferView();
    ~ManagedBufferView() override;

    /** @brief Binds `p_resource`, subscribes to `changed`, and rebuilds the view. */
    void open_resource(const godot::Ref<ManagedBufferResource>& p_resource);
    /** @brief Returns the currently bound `ManagedBufferResource`. */
    [[nodiscard]] godot::Ref<ManagedBufferResource> get_resource() const;

    /** @brief Polls physical POD metrics and updates header badges and telemetry strip. */
    void poll_telemetry();
    void _on_resource_changed();
    void _on_refresh_pressed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

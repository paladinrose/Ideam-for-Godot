#pragma once

/**
 * @file ring_visualizer.h
 * @brief Interactive ring-buffer streaming visualizer backed by `CircularGauge`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_common.h"
#include "godot/controls/circular_gauge.h"
#include "godot/memory/memory_buffer_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/center_container.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Visualizes circular ring-buffer write head, read tail, wrap-around, and overflow state.
 */
class IDEAM_FOUNDATION_API RingVisualizer : public godot::VBoxContainer {
    GDCLASS(RingVisualizer, godot::VBoxContainer)

    using DataType = ideam::core::DataType;

private:
    godot::Ref<MemoryBufferResource> active_buffer;

    int sim_head = 0;
    int sim_tail = 0;
    int sim_count = 0;
    bool is_overflowing = false;

    godot::HBoxContainer* toolbar = nullptr;
    godot::Button* btn_enqueue = nullptr;
    godot::Button* btn_dequeue = nullptr;
    godot::Button* btn_batch = nullptr;
    godot::Button* btn_reset = nullptr;
    godot::Label* telemetry_label = nullptr;
    godot::Label* hazard_badge = nullptr;

    godot::CenterContainer* gauge_container = nullptr;
    CircularGauge* gauge = nullptr;

    godot::HBoxContainer* legend_container = nullptr;

    void _clear_connections();
    void _update_gauge_and_ui();

protected:
    static void _bind_methods();

public:
    RingVisualizer();
    ~RingVisualizer() override;

    /** @brief Binds `p_buffer` and resets the ring-buffer stream simulation. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Synchronizes capacity and stream layer colors when `active_buffer` changes. */
    void _on_buffer_changed();

    /** @brief Advances the simulated write head by `p_count` elements. */
    void step_enqueue(int p_count = 1);
    /** @brief Advances the simulated read tail by `p_count` elements. */
    void step_dequeue(int p_count = 1);
    /** @brief Resets write head, read tail, element count, and overflow flag. */
    void reset_simulation();

    /** @brief Returns the simulated write head index. */
    [[nodiscard]] int get_head_index() const;
    /** @brief Returns the simulated read tail index. */
    [[nodiscard]] int get_tail_index() const;
    /** @brief Returns the simulated live element count. */
    [[nodiscard]] int get_element_count() const;
    /** @brief Returns `true` if simulated writes have overwritten unread tail elements. */
    [[nodiscard]] bool get_is_overflowing() const;

    void _on_enqueue_pressed();
    void _on_dequeue_pressed();
    void _on_batch_pressed();
    void _on_reset_pressed();

    godot::Vector2 _get_minimum_size() const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

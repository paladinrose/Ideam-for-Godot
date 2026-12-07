#pragma once

/**
 * @file flat_visualizer.h
 * @brief Contiguous flat memory ribbon visualizer for `MemoryBufferResource`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_common.h"
#include "godot/memory/memory_buffer_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Renders a contiguous byte-ruler and element-stride ribbon for flat memory buffers.
 */
class IDEAM_FOUNDATION_API FlatVisualizer : public godot::Control {
    GDCLASS(FlatVisualizer, godot::Control)

    using DataType = ideam::core::DataType;

private:
    godot::Ref<MemoryBufferResource> active_buffer;
    int hovered_element = -1;

    void _clear_connections();
    [[nodiscard]] godot::Color _get_data_type_color(DataType p_type) const;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    FlatVisualizer();
    ~FlatVisualizer() override;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds `p_buffer` and subscribes to its `changed` signal. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Refreshes layout and minimum size when the bound buffer changes. */
    void _on_buffer_changed();

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2& p_at_position) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

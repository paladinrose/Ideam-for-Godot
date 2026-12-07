#pragma once

/**
 * @file aos_visualizer.h
 * @brief Array-of-Structures (AoS) struct stride, field alignment, and padding visualizer.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_common.h"
#include "godot/memory/memory_buffer_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/templates/vector.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Visualizes per-element struct field offsets, alignment padding, and trailing stride waste.
 */
class IDEAM_FOUNDATION_API AoSVisualizer : public godot::Control {
    GDCLASS(AoSVisualizer, godot::Control)

    using DataType = ideam::core::DataType;
    using BufferAlignmentMode = ideam::core::BufferAlignmentMode;

public:
    /** @brief Cached byte-segment layout block for a struct member or padding gap. */
    struct RenderBlock {
        godot::String name;
        int size_bytes = 0;
        int offset_bytes = 0;
        int alignment = 1;
        DataType data_type = DataType::BYTE;
        bool is_padding = false;
        bool is_trailing_padding = false;
        godot::Rect2 rect;
    };

private:
    godot::Ref<MemoryBufferResource> active_buffer;
    godot::Vector<RenderBlock> cached_blocks;

    int total_stride_bytes = 0;
    int max_struct_alignment = 1;
    int total_padding_bytes = 0;
    int hovered_block_index = -1;

    void _clear_connections();
    void _recalculate_layout();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    AoSVisualizer();
    ~AoSVisualizer() override;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds `p_buffer`, subscribes to `changed`, and recalculates struct block geometry. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Recalculates block offsets and redraws when the bound buffer changes. */
    void _on_buffer_changed();

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2& p_at_position) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

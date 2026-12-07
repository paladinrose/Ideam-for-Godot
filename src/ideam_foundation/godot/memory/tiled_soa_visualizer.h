#pragma once

/**
 * @file tiled_soa_visualizer.h
 * @brief Tiled Structure-of-Arrays (AoSoA) macro/micro tile layout and cache-locality visualizer.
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
 * @brief Visualizes macro tiles, intra-tile SoA sub-streams, 64B inter-tile padding, and cache locality gain.
 */
class IDEAM_FOUNDATION_API TiledSoAVisualizer : public godot::Control {
    GDCLASS(TiledSoAVisualizer, godot::Control)

    using DataType = ideam::core::DataType;

public:
    /** @brief Cached geometry for an intra-tile column sub-stream or alignment pad. */
    struct SubBlockInfo {
        godot::String name;
        DataType data_type = DataType::FLOAT32;
        int col_size = 4;
        int alignment = 4;
        size_t intra_offset = 0;
        size_t byte_size = 0;
        bool is_padding = false;
        godot::Rect2 rect;
    };

    /** @brief Cached geometry and offset telemetry for a single macro tile. */
    struct TileLayout {
        int tile_index = 0;
        int element_start = 0;
        int element_count = 0;
        size_t tile_offset_bytes = 0;
        size_t raw_bytes = 0;
        size_t stride_bytes = 0;
        size_t padding_bytes = 0;
        godot::Rect2 macro_rect;
    };

private:
    godot::Ref<MemoryBufferResource> active_buffer;
    godot::Vector<TileLayout> cached_tiles;
    godot::Vector<SubBlockInfo> cached_sub_blocks;

    size_t single_tile_stride = 0;
    size_t single_tile_raw = 0;
    size_t single_tile_padding = 0;

    int focused_tile_index = 0;
    int hovered_tile_index = -1;
    int hovered_sub_block_index = -1;
    bool show_locality_comparison = true;

    void _clear_connections();
    void _recalculate_layout();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    TiledSoAVisualizer();
    ~TiledSoAVisualizer() override;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds `p_buffer`, subscribes to `changed`, and recalculates tile geometry. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Recalculates tile layout and redraws when the bound buffer changes. */
    void _on_buffer_changed();

    /** @brief Sets the macro tile index expanded in the micro sub-stream breakdown. */
    void set_focused_tile_index(int p_index);
    /** @brief Returns the currently focused macro tile index. */
    [[nodiscard]] int get_focused_tile_index() const;

    /** @brief Toggles the working-set cache locality comparison bar. */
    void set_show_locality_comparison(bool p_show);
    /** @brief Returns `true` when the cache locality comparison bar is displayed. */
    [[nodiscard]] bool get_show_locality_comparison() const;

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2& p_at_position) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

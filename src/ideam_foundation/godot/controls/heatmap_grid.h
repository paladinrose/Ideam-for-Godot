#pragma once

/**
 * @file heatmap_grid.h
 * @brief High-capacity 2D byte-grid heatmap and DOD selection bitset visualizer control.
 *
 * Renders `PackedByteArray` cell states or scalar intensities with view-rect row culling,
 * optional [Gradient] color mapping, hover/click signals, and a zero-Variant `set_grid_data()`
 * C++ bridge consumed by `HeatmapGridBufferSyncTransformLogic`.
 *
 * @note Thread-safety: Scene-tree Control; `set_grid_data()` and rendering must execute on the main thread.
 */

#include "export.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive 2D byte-array grid control with view-rect culling and selection telemetry.
 */
class IDEAM_FOUNDATION_API HeatmapGrid : public godot::Control {
    GDCLASS(HeatmapGrid, godot::Control)

public:
    /**
     * @brief Semantic cell state codes used when no custom `color_gradient` is assigned.
     */
    enum CellState {
        STATE_UNSELECTED = 0, ///< Free / unselected element.
        STATE_SELECTED = 1,   ///< Active / claimed write selection.
        STATE_HOVERED = 2,    ///< Pointer hover highlight state.
        STATE_PENDING = 3     ///< Pending / queued selection state.
    };

private:
    struct GridLayout {
        int total_cells = 0;
        int rows = 0;
        float margin = 1.5f;
        float cell_w = 0.0f;
        float cell_h = 0.0f;
        float grid_total_w = 0.0f;
        float grid_total_h = 0.0f;
        float offset_x = 0.0f;
        float offset_y = 0.0f;
        bool valid = false;
    };

    godot::PackedByteArray data;
    godot::Ref<godot::Gradient> color_gradient;
    int columns = 64;
    bool square_cells = true;

    // Interactive State Tracking
    int hovered_index = -1;
    int selected_index = -1;

    // Helper Geometry & Coloring
    [[nodiscard]] GridLayout _compute_grid_layout() const;
    [[nodiscard]] godot::Color _get_color_for_value(uint8_t p_value) const;
    [[nodiscard]] int _get_cell_index_at_pos(const godot::Vector2 &p_pos) const;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    HeatmapGrid();
    ~HeatmapGrid() override = default;

    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    /** @brief Replaces the grid byte buffer and schedules a redraw. */
    void set_data(const godot::PackedByteArray &p_data);
    /** @brief Returns a copy of the current cell byte buffer. */
    [[nodiscard]] godot::PackedByteArray get_data() const;

    /** @brief Assigns an optional `Gradient` mapping `[0..255]` bytes to normalized colors. */
    void set_gradient(const godot::Ref<godot::Gradient> &p_gradient);
    /** @brief Returns the active `Gradient` resource, if any. */
    [[nodiscard]] godot::Ref<godot::Gradient> get_gradient() const;

    /** @brief Sets the number of columns per row (must be `> 0`). */
    void set_columns(int p_columns);
    /** @brief Returns the column count. */
    [[nodiscard]] int get_columns() const;

    /** @brief Toggles uniform square cell aspect ratio (`true`) vs. stretched fill (`false`). */
    void set_square_cells(bool p_square);
    /** @brief Returns `true` when cells maintain a 1:1 aspect ratio. */
    [[nodiscard]] bool get_square_cells() const;

    /** @brief Sets the highlighted selected cell index (`-1` clears selection). */
    void set_selected_index(int p_index);
    /** @brief Returns the currently selected cell index. */
    [[nodiscard]] int get_selected_index() const;

    /** @brief Sets the highlighted hovered cell index (`-1` clears hover). */
    void set_hovered_index(int p_index);
    /** @brief Returns the currently hovered cell index. */
    [[nodiscard]] int get_hovered_index() const;

    /** @brief Writes a single cell byte at `p_index` and schedules a redraw. */
    void set_value(int p_index, uint8_t p_value);
    /** @brief Reads the cell byte at `p_index` (returns `0` if out of bounds). */
    [[nodiscard]] uint8_t get_value(int p_index) const;
    /** @brief Clears all cell data and resets hover/selection indices. */
    void clear_data();
    /** @brief Resizes the cell byte array to `p_size`. */
    void resize_data(int p_size);

    /**
     * @brief Zero-Variant C++ entry point copying raw bytes directly into the grid buffer.
     * @param p_bytes Contiguous byte array pointer (may be `nullptr` to clear).
     * @param p_count Number of bytes to copy.
     * @param p_columns Optional column override when `> 0` (`-1` keeps existing column count).
     */
    void set_grid_data(const uint8_t *p_bytes, int p_count, int p_columns = -1);

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2 &p_at_position) const override;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::HeatmapGrid::CellState);

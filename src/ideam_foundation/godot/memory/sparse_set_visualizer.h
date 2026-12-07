#pragma once

/**
 * @file sparse_set_visualizer.h
 * @brief Two-tier Sparse Set indirection visualizer linking sparse Entity IDs to packed dense pools.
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
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Visualizes sparse entity-ID lookup tables, Bezier indirection links, and dense component streams.
 */
class IDEAM_FOUNDATION_API SparseSetVisualizer : public godot::Control {
    GDCLASS(SparseSetVisualizer, godot::Control)

    using DataType = ideam::core::DataType;

public:
    /** @brief Cached layout metadata for a packed dense component stream. */
    struct DenseColumnInfo {
        godot::String name;
        DataType data_type = DataType::FLOAT32;
        int col_size = 4;
        int alignment = 4;
        size_t stream_offset = 0;
        size_t stream_bytes = 0;
        godot::Rect2 ribbon_rect;
    };

private:
    godot::Ref<MemoryBufferResource> active_buffer;
    godot::Vector<DenseColumnInfo> cached_columns;

    int simulated_dense_count = 12;
    godot::PackedInt64Array dense_to_entity_map;

    godot::Rect2 sparse_tier_rect;
    godot::Rect2 dense_tier_rect;
    float trace_channel_y = 0.0f;
    float trace_channel_height = 40.0f;

    int hovered_tier = -1;
    int64_t hovered_entity_id = -1;
    int hovered_dense_index = -1;

    void _clear_connections();
    void _recalculate_layout();
    void _ensure_simulation_mapping();

    [[nodiscard]] int _find_dense_for_entity(int64_t p_entity_id) const;
    [[nodiscard]] int64_t _get_entity_for_dense(int p_dense_idx) const;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SparseSetVisualizer();
    ~SparseSetVisualizer() override;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds `p_buffer`, subscribes to `changed`, and builds simulated entity-to-dense mappings. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Recalculates sparse/dense geometry and redraws when the bound buffer changes. */
    void _on_buffer_changed();

    /** @brief Sets the number of simulated active dense slots. */
    void set_simulated_dense_count(int p_count);
    /** @brief Returns the simulated dense element count. */
    [[nodiscard]] int get_simulated_dense_count() const;

    /** @brief Sets an explicit dense-slot-to-entity-ID mapping array for tracing. */
    void set_dense_to_entity_map(const godot::PackedInt64Array& p_map);
    /** @brief Returns the active dense-to-entity ID mapping array. */
    [[nodiscard]] godot::PackedInt64Array get_dense_to_entity_map() const;

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2& p_at_position) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

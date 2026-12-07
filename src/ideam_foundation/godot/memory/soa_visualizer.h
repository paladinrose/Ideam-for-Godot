#pragma once

/**
 * @file soa_visualizer.h
 * @brief Parallel Structure-of-Arrays (SoA) stream, cache-line, and tombstone compaction visualizer.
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
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Visualizes stacked 64B cache-aligned SoA streams, SIMD lane ticks, headroom, and tombstones.
 */
class IDEAM_FOUNDATION_API SoAVisualizer : public godot::Control {
    GDCLASS(SoAVisualizer, godot::Control)

    using DataType = ideam::core::DataType;

public:
    /** @brief Cached layout metadata for a single SoA column ribbon. */
    struct RibbonMetadata {
        godot::String name;
        DataType data_type = DataType::FLOAT32;
        int col_size = 4;
        int alignment = 4;
        size_t stream_offset_bytes = 0;
        size_t total_stream_bytes = 0;
        godot::Rect2 rect;
    };

private:
    godot::Ref<MemoryBufferResource> active_buffer;
    godot::Vector<RibbonMetadata> cached_ribbons;

    bool needs_compaction = false;
    int active_element_count = -1;
    int dead_element_count = 0;
    godot::PackedInt32Array tombstone_indices;

    int hovered_element_index = -1;
    int hovered_ribbon_index = -1;

    void _clear_connections();
    void _recalculate_layout();
    [[nodiscard]] bool _is_element_dead(int p_index, int p_effective_active) const;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SoAVisualizer();
    ~SoAVisualizer() override;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds `p_buffer`, subscribes to `changed`, and recalculates SoA stream ribbons. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Rebuilds stream geometry and redraws when the bound buffer changes. */
    void _on_buffer_changed();

    /** @brief Sets whether the stream banner displays a compaction-required alert. */
    void set_needs_compaction(bool p_needed);
    /** @brief Returns `true` if compaction is flagged as needed. */
    [[nodiscard]] bool get_needs_compaction() const;

    /** @brief Sets the active element count (`-1` defaults to `max_elements`). */
    void set_active_element_count(int p_count);
    /** @brief Returns the active element count override (`-1` when unset). */
    [[nodiscard]] int get_active_element_count() const;

    /** @brief Sets the trailing dead element count when explicit `tombstone_indices` are empty. */
    void set_dead_element_count(int p_count);
    /** @brief Returns the trailing dead element count. */
    [[nodiscard]] int get_dead_element_count() const;

    /** @brief Sets explicit tombstone element indices highlighted across all SoA ribbons. */
    void set_tombstone_indices(const godot::PackedInt32Array& p_indices);
    /** @brief Returns the active tombstone element index array. */
    [[nodiscard]] godot::PackedInt32Array get_tombstone_indices() const;

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2& p_at_position) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

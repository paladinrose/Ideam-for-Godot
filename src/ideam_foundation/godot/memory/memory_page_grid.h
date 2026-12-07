#pragma once

/**
 * @file memory_page_grid.h
 * @brief Virtual-to-physical paged memory table and slack visualizer for `PAGED` buffers.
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
 * @brief Visualizes virtual page numbers (VPN), physical page frames (PFN), access routing, and internal slack.
 */
class IDEAM_FOUNDATION_API MemoryPageGrid : public godot::Control {
    GDCLASS(MemoryPageGrid, godot::Control)

public:
    /** @brief Commitment state of a virtual page or physical frame. */
    enum PageState {
        PAGE_STATE_COMMITTED_FULL = 0,
        PAGE_STATE_COMMITTED_PARTIAL = 1,
        PAGE_STATE_UNCOMMITTED = 2
    };

    /** @brief Simulated memory traversal pattern across committed pages. */
    enum AccessStrategy {
        ACCESS_LINEAR_SCAN = 0,
        ACCESS_RANDOM_SCATTER = 1
    };

    /** @brief Cached page directory entry in virtual address space. */
    struct VirtualPageEntry {
        int vpn = 0;
        int pfn = -1;
        PageState state = PAGE_STATE_UNCOMMITTED;
        size_t used_bytes = 0;
        size_t slack_bytes = 0;
        godot::Rect2 rect;
    };

    /** @brief Cached committed physical backing frame entry. */
    struct PhysicalFrameEntry {
        int pfn = 0;
        int vpn = -1;
        PageState state = PAGE_STATE_UNCOMMITTED;
        size_t used_bytes = 0;
        size_t slack_bytes = 0;
        godot::Rect2 rect;
    };

private:
    godot::Ref<MemoryBufferResource> active_buffer;

    int page_size = 4096;
    int target_columns = 16;
    bool enforce_square_cells = false;
    AccessStrategy access_strategy = ACCESS_LINEAR_SCAN;
    int virtual_headroom_pages = 2;

    godot::Vector<VirtualPageEntry> virtual_pages;
    godot::Vector<PhysicalFrameEntry> physical_frames;

    godot::Rect2 directory_tier_rect;
    godot::Rect2 physical_tier_rect;
    float routing_channel_y = 0.0f;
    float routing_channel_h = 42.0f;

    int hovered_layer = -1;
    int hovered_vpn = -1;
    int hovered_pfn = -1;

    void _clear_connections();
    void _recalculate_layout();
    void _draw_access_strategy_overlay(const godot::Vector2& p_size);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    MemoryPageGrid();
    ~MemoryPageGrid() override;

    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds `p_buffer`, subscribes to `changed`, and builds virtual/physical page tables. */
    void setup_from_resource(godot::Ref<MemoryBufferResource> p_buffer);
    /** @brief Syncs `page_size` and redraws when the bound buffer changes. */
    void _on_buffer_changed();

    /** @brief Sets the page size in bytes (minimum `64`) and propagates to `active_buffer`. */
    void set_page_size(int p_size);
    /** @brief Returns the active page size in bytes. */
    [[nodiscard]] int get_page_size() const;

    /** @brief Sets the target column count hint (`> 0`). */
    void set_target_columns(int p_columns);
    /** @brief Returns the target column count hint. */
    [[nodiscard]] int get_target_columns() const;

    /** @brief Toggles square cell aspect enforcement. */
    void set_enforce_square_cells(bool p_enforce);
    /** @brief Returns `true` when square cell enforcement is enabled. */
    [[nodiscard]] bool get_enforce_square_cells() const;

    /** @brief Sets the access strategy overlay (`0 = Linear Scan`, `1 = Random Scatter`). */
    void set_access_strategy(int p_strategy);
    /** @brief Returns the active access strategy index. */
    [[nodiscard]] int get_access_strategy() const;

    /** @brief Sets the number of uncommitted virtual reserve pages appended to the directory. */
    void set_virtual_headroom_pages(int p_count);
    /** @brief Returns the uncommitted virtual headroom page count. */
    [[nodiscard]] int get_virtual_headroom_pages() const;

    godot::Vector2 _get_minimum_size() const override;
    godot::String _get_tooltip(const godot::Vector2& p_at_position) const override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

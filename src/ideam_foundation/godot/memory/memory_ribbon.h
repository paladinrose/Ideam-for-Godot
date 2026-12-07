#pragma once

/**
 * @file memory_ribbon.h
 * @brief Proportional bar visualizer of active buffers, managed pools, transient arena, free gaps, and tail slack.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/memory/memory_buffer_resource.h"
#include "godot/memory/memory_manager_resource.h"

#include <godot_cpp/classes/box_container.hpp>
#include <godot_cpp/classes/color_rect.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Proportional memory arena ribbon supporting drag-reorder, grant highlighting, and tooltips.
 */
class IDEAM_FOUNDATION_API MemoryRibbon : public godot::BoxContainer {
    GDCLASS(MemoryRibbon, godot::BoxContainer)

public:
    /** @brief Segment classification for blocks displayed along the ribbon. */
    enum BlockType {
        BLOCK_BUFFER = 0,
        BLOCK_MANAGED = 1,
        BLOCK_TRANSIENT = 2,
        BLOCK_FREE = 3
    };

private:
    godot::Ref<MemoryManagerResource> memory_manager;
    godot::PackedInt32Array selected_buffer_ids;
    godot::ColorRect* drop_spacer = nullptr;
    godot::TypedArray<MemoryBufferResource> connected_schemas;

    void _clear_ribbon();
    void _build_ribbon();
    [[nodiscard]] int _get_drop_target_index(const godot::Vector2& p_at_position) const;

protected:
    static void _bind_methods();

public:
    MemoryRibbon();
    ~MemoryRibbon() override;

    void _notification(int p_what);
    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    bool _can_drop_data(const godot::Vector2& p_at_position, const godot::Variant& p_data) const override;
    void _drop_data(const godot::Vector2& p_at_position, const godot::Variant& p_data) override;

    /** @brief Binds `p_manager`, hooks `changed`, and rebuilds the proportional ribbon layout. */
    void sync_with_resource(godot::Ref<MemoryManagerResource> p_manager);

    /** @brief Switches between horizontal (`false`) and vertical (`true`) ribbon flow. */
    void set_is_vertical(bool p_vertical);
    /** @brief Returns `true` when the ribbon flows vertically. */
    [[nodiscard]] bool get_is_vertical() const;

    /** @brief Dims buffer blocks not present in `p_active_buffer_ids`. */
    void highlight_grant_buffers(const godot::PackedInt32Array& p_active_buffer_ids);
    /** @brief Clears dimming on all buffer blocks. */
    void clear_dimming();
    /** @brief Marks buffer IDs in `p_indices` as visually selected. */
    void set_selected_buffers(const godot::PackedInt32Array& p_indices);
    /** @brief Clears selection state on all buffer blocks. */
    void clear_selection();

    /** @brief Marks buffer IDs in `p_indices` as staged for clipboard cut. */
    void set_cut_buffers(const godot::PackedInt32Array& p_indices);
    /** @brief Clears cut state on all buffer blocks. */
    void clear_cut_buffers();

    void _on_resource_changed();
    void _on_block_selected(int p_buffer_id, bool p_shift_pressed, bool p_ctrl_pressed);
    void _on_block_context_menu_requested(const godot::Vector2& p_global_pos, int p_buffer_id);
    void _on_block_navigated(int p_buffer_id, int p_direction);
    void _on_block_select_all_requested();
    void _on_block_invert_selection_requested();
    void _on_block_copy_requested();
    void _on_block_cut_requested();
    void _on_block_paste_requested();
    void _on_block_cancel_requested();
    void _on_block_drag_initiated(int p_buffer_id);
    void _on_block_delete_requested(bool p_bypass_confirm);
    void _on_block_tooltip_requested(int p_buffer_id, godot::Dictionary p_out_data);

    void _on_grant_badge_pressed(int p_grant_index);
    void _on_grant_badge_mouse_entered(int p_grant_index);
    void _on_grant_badge_mouse_exited(int p_grant_index);

    void _on_non_buffer_block_selected(int p_block_type, int p_index, bool p_shift_pressed, bool p_ctrl_pressed);
    void _on_non_buffer_block_context_menu_requested(const godot::Vector2& p_global_pos, int p_block_type, int p_index);
    void _on_non_buffer_block_tooltip_requested(int p_block_type, int p_index, godot::Dictionary p_out_data);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

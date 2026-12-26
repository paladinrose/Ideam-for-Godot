#pragma once

/**
 * @file paged_vector_tile_atlas_editor_control.h
 * @brief Visual `atlas_cols x atlas_rows` slot grid preview and management panel
 *        (`DomainToolInterface`) for editor-creatable `PagedVectorTileCache` resources.
 */

#include "export.h"
#include "godot/controls/ideam_asset_picker.h"
#include "godot/geometry/paged_vector_tile_cache_bridge.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Interactive grid drawing every slot in a `PagedVectorTileCache` atlas with status badges.
 */
class IDEAM_SPATIAL_API PagedVectorTileSlotGrid : public godot::Control {
    GDCLASS(PagedVectorTileSlotGrid, godot::Control)

private:
    godot::Ref<PagedVectorTileCache> cache_;
    int selected_slot_ = -1;

    [[nodiscard]] int _hit_test_slot(const godot::Vector2 &p_pos) const;
    void _on_cache_changed();

protected:
    static void _bind_methods();

public:
    PagedVectorTileSlotGrid();
    ~PagedVectorTileSlotGrid() override;

    void _draw() override;
    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    void set_cache(const godot::Ref<PagedVectorTileCache> &p_cache);
    [[nodiscard]] godot::Ref<PagedVectorTileCache> get_cache() const { return cache_; }

    void set_selected_slot(int p_slot);
    [[nodiscard]] int get_selected_slot() const noexcept { return selected_slot_; }
};

/**
 * @brief Tier 1 `DomainToolInterface` editor panel managing a `PagedVectorTileCache` resource.
 */
class IDEAM_SPATIAL_API PagedVectorTileAtlasEditorControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(PagedVectorTileAtlasEditorControl, godot::VBoxContainer)

private:
    godot::Ref<PagedVectorTileCache> cache_;
    godot::Ref<ToolContext> tool_context_;
    bool ui_built_ = false;

    godot::Label *stats_label_        = nullptr;
    PagedVectorTileSlotGrid *grid_    = nullptr;
    godot::Label *slot_status_label_  = nullptr;
    godot::Button *edit_btn_          = nullptr;
    godot::Button *pin_btn_           = nullptr;
    godot::Button *req_btn_           = nullptr;
    godot::Button *evict_btn_  = nullptr;
    godot::Button *remove_btn_ = nullptr;
    uint64_t asset_picker_id_  = 0u;

    void _ensure_ui();
    void _connect_cache_signals();
    void _disconnect_cache_signals();
    void _sync_footer();
    void _on_cache_changed();
    void _on_slot_selected(int p_slot);
    void _on_edit_tile_requested(int p_tile_id);
    void _on_add_tile_pressed();
    void _on_rasterize_all_pressed();
    void _on_recolor_pressed();
    void _on_edit_selected_pressed();
    void _on_pin_pressed();
    void _on_request_pressed();
    void _on_evict_pressed();
    void _on_remove_pressed();
    void _on_export_pbr_pressed();
    void _on_picker_asset_selected(const godot::Dictionary &p_result);
    IdeamAssetPicker *_get_or_create_picker();
    void _cleanup_picker();

protected:
    static void _bind_methods();

public:
    PagedVectorTileAtlasEditorControl();
    ~PagedVectorTileAtlasEditorControl() override;

    void _ready() override;
    void _exit_tree() override;

    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override { return godot::StringName("PagedVectorTileAtlasEditor"); }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_cache(const godot::Ref<PagedVectorTileCache> &p_cache);
    [[nodiscard]] godot::Ref<PagedVectorTileCache> get_cache() const { return cache_; }

    int add_starter_tile();
    void refresh_view();
};

} // namespace ideam::godot_ext

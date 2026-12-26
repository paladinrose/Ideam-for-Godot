#include "godot/geometry/ui/paged_vector_tile_atlas_editor_control.h"

#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/geometry/ui/geometry_composer.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/rect2.hpp>
#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#endif

#include <algorithm>

namespace ideam::godot_ext {

// ============================================================================
// PagedVectorTileSlotGrid
// ============================================================================

PagedVectorTileSlotGrid::PagedVectorTileSlotGrid() {
    set_custom_minimum_size(godot::Vector2(0.0f, 176.0f));
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_mouse_filter(Control::MOUSE_FILTER_STOP);
}

PagedVectorTileSlotGrid::~PagedVectorTileSlotGrid() {
    if (cache_.is_valid()) {
        const godot::Callable cb(this, "_on_cache_changed");
        if (cache_->is_connected("changed", cb)) {
            cache_->disconnect("changed", cb);
        }
    }
}

void PagedVectorTileSlotGrid::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("slot_selected", PropertyInfo(Variant::INT, "slot_index")));
    ADD_SIGNAL(MethodInfo("edit_tile_requested", PropertyInfo(Variant::INT, "tile_id")));

    ClassDB::bind_method(D_METHOD("set_cache", "cache"), &PagedVectorTileSlotGrid::set_cache);
    ClassDB::bind_method(D_METHOD("get_cache"), &PagedVectorTileSlotGrid::get_cache);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "cache", PROPERTY_HINT_RESOURCE_TYPE, "PagedVectorTileCache"), "set_cache", "get_cache");

    ClassDB::bind_method(D_METHOD("set_selected_slot", "slot"), &PagedVectorTileSlotGrid::set_selected_slot);
    ClassDB::bind_method(D_METHOD("get_selected_slot"), &PagedVectorTileSlotGrid::get_selected_slot);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "selected_slot"), "set_selected_slot", "get_selected_slot");

    ClassDB::bind_method(D_METHOD("_on_cache_changed"), &PagedVectorTileSlotGrid::_on_cache_changed);
}

void PagedVectorTileSlotGrid::_on_cache_changed() {
    queue_redraw();
}

void PagedVectorTileSlotGrid::set_cache(const godot::Ref<PagedVectorTileCache> &p_cache) {
    if (cache_ == p_cache) return;
    if (cache_.is_valid()) {
        const godot::Callable cb(this, "_on_cache_changed");
        if (cache_->is_connected("changed", cb)) {
            cache_->disconnect("changed", cb);
        }
    }
    cache_ = p_cache;
    if (cache_.is_valid()) {
        const godot::Callable cb(this, "_on_cache_changed");
        if (!cache_->is_connected("changed", cb)) {
            cache_->connect("changed", cb);
        }
    }
    queue_redraw();
}

void PagedVectorTileSlotGrid::set_selected_slot(int p_slot) {
    selected_slot_ = p_slot;
    queue_redraw();
}

int PagedVectorTileSlotGrid::_hit_test_slot(const godot::Vector2 &p_pos) const {
    if (cache_.is_null()) return -1;
    const int cols = std::max(1, cache_->get_atlas_cols());
    const int rows = std::max(1, cache_->get_atlas_rows());
    const godot::Vector2 sz = get_size();
    const float cw = std::max(1.0f, sz.x / static_cast<float>(cols));
    const float ch = std::max(1.0f, sz.y / static_cast<float>(rows));
    const int cx = std::clamp(static_cast<int>(p_pos.x / cw), 0, cols - 1);
    const int cy = std::clamp(static_cast<int>(p_pos.y / ch), 0, rows - 1);
    return cy * cols + cx;
}

void PagedVectorTileSlotGrid::_draw() {
    const godot::Vector2 sz = get_size();
    draw_rect(godot::Rect2(godot::Vector2(), sz), godot::Color(0.10f, 0.11f, 0.13f, 1.0f), true);

    if (cache_.is_null()) {
        draw_rect(godot::Rect2(godot::Vector2(), sz), godot::Color(0.30f, 0.32f, 0.36f, 1.0f), false, 1.0f);
        return;
    }

    const int cols = std::max(1, cache_->get_atlas_cols());
    const int rows = std::max(1, cache_->get_atlas_rows());
    const float cw = sz.x / static_cast<float>(cols);
    const float ch = sz.y / static_cast<float>(rows);
    const godot::Ref<godot::Texture2D> albedo = cache_->get_albedo_atlas_texture();
    auto font = get_theme_default_font();

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const int slot = r * cols + c;
            const godot::Rect2 cell(godot::Vector2(c * cw + 2.0f, r * ch + 2.0f), godot::Vector2(cw - 4.0f, ch - 4.0f));
            const godot::Dictionary info = cache_->get_slot_info(slot);
            const bool occupied = static_cast<bool>(info.get("occupied", false));
            const bool resident = static_cast<bool>(info.get("resident", false));
            const bool pinned   = static_cast<bool>(info.get("pinned", false));
            const bool dirty    = static_cast<bool>(info.get("dirty", false));
            const int tid       = static_cast<int>(info.get("tile_id", -1));

            draw_rect(cell, occupied ? godot::Color(0.18f, 0.20f, 0.24f, 1.0f) : godot::Color(0.13f, 0.14f, 0.17f, 1.0f), true);

            if (occupied && resident && albedo.is_valid()) {
                const godot::Rect2 uv = cache_->get_tile_uv_rect(tid);
                const godot::Vector2 ts = albedo->get_size();
                const godot::Rect2 src(uv.position * ts, uv.size * ts);
                draw_texture_rect_region(albedo, cell.grow(-2.0f), src);
            } else if (occupied) {
                draw_line(cell.position, cell.position + cell.size, godot::Color(0.32f, 0.34f, 0.40f, 0.5f), 1.0f);
                draw_line(godot::Vector2(cell.position.x + cell.size.x, cell.position.y), godot::Vector2(cell.position.x, cell.position.y + cell.size.y), godot::Color(0.32f, 0.34f, 0.40f, 0.5f), 1.0f);
            }

            if (occupied && font.is_valid()) {
                draw_string(font, cell.position + godot::Vector2(4.0f, 13.0f), godot::vformat("#%d", tid), godot::HORIZONTAL_ALIGNMENT_LEFT, -1, 10, godot::Color(0.92f, 0.94f, 0.98f));
                // Status dots: Green=Resident, Gold=Pinned, Amber=Dirty
                float dot_x = cell.position.x + cell.size.x - 6.0f;
                const float dot_y = cell.position.y + 8.0f;
                if (dirty) {
                    draw_circle(godot::Vector2(dot_x, dot_y), 3.0f, godot::Color(0.96f, 0.52f, 0.18f));
                    dot_x -= 8.0f;
                }
                if (pinned) {
                    draw_circle(godot::Vector2(dot_x, dot_y), 3.0f, godot::Color(0.98f, 0.84f, 0.24f));
                    dot_x -= 8.0f;
                }
                if (resident) {
                    draw_circle(godot::Vector2(dot_x, dot_y), 3.0f, godot::Color(0.28f, 0.86f, 0.48f));
                }
            }

            const bool is_sel = (slot == selected_slot_);
            draw_rect(cell, is_sel ? godot::Color(0.38f, 0.82f, 1.0f, 1.0f) : godot::Color(0.30f, 0.32f, 0.38f, 0.85f), false, is_sel ? 2.0f : 1.0f);
        }
    }
}

void PagedVectorTileSlotGrid::_gui_input(const godot::Ref<godot::InputEvent> &p_event) {
    if (auto *mb = godot::Object::cast_to<godot::InputEventMouseButton>(p_event.ptr())) {
        if (mb->get_button_index() == godot::MOUSE_BUTTON_LEFT && mb->is_pressed()) {
            const int slot = _hit_test_slot(mb->get_position());
            if (slot >= 0) {
                selected_slot_ = slot;
                emit_signal("slot_selected", slot);
                if (mb->is_double_click() && cache_.is_valid()) {
                    const godot::Dictionary info = cache_->get_slot_info(slot);
                    if (static_cast<bool>(info.get("occupied", false))) {
                        emit_signal("edit_tile_requested", static_cast<int>(info.get("tile_id", -1)));
                    }
                }
                queue_redraw();
                accept_event();
            }
        }
    }
}

// ============================================================================
// PagedVectorTileAtlasEditorControl
// ============================================================================

PagedVectorTileAtlasEditorControl::PagedVectorTileAtlasEditorControl() {
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_v_size_flags(Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(this, "geometry.paged_vector_tile_atlas_editor");
    domain_tool::attach_help_topic(this, godot::StringName("PagedVectorTileAtlasEditor"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
}

PagedVectorTileAtlasEditorControl::~PagedVectorTileAtlasEditorControl() {
    _disconnect_cache_signals();
    _cleanup_picker();
}

void PagedVectorTileAtlasEditorControl::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_cache", "cache"), &PagedVectorTileAtlasEditorControl::set_cache);
    ClassDB::bind_method(D_METHOD("get_cache"), &PagedVectorTileAtlasEditorControl::get_cache);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "cache", PROPERTY_HINT_RESOURCE_TYPE, "PagedVectorTileCache"), "set_cache", "get_cache");

    ClassDB::bind_method(D_METHOD("add_starter_tile"), &PagedVectorTileAtlasEditorControl::add_starter_tile);
    ClassDB::bind_method(D_METHOD("refresh_view"), &PagedVectorTileAtlasEditorControl::refresh_view);

    ClassDB::bind_method(D_METHOD("_on_cache_changed"), &PagedVectorTileAtlasEditorControl::_on_cache_changed);
    ClassDB::bind_method(D_METHOD("_on_slot_selected", "slot"), &PagedVectorTileAtlasEditorControl::_on_slot_selected);
    ClassDB::bind_method(D_METHOD("_on_edit_tile_requested", "tile_id"), &PagedVectorTileAtlasEditorControl::_on_edit_tile_requested);
    ClassDB::bind_method(D_METHOD("_on_add_tile_pressed"), &PagedVectorTileAtlasEditorControl::_on_add_tile_pressed);
    ClassDB::bind_method(D_METHOD("_on_rasterize_all_pressed"), &PagedVectorTileAtlasEditorControl::_on_rasterize_all_pressed);
    ClassDB::bind_method(D_METHOD("_on_recolor_pressed"), &PagedVectorTileAtlasEditorControl::_on_recolor_pressed);
    ClassDB::bind_method(D_METHOD("_on_edit_selected_pressed"), &PagedVectorTileAtlasEditorControl::_on_edit_selected_pressed);
    ClassDB::bind_method(D_METHOD("_on_pin_pressed"), &PagedVectorTileAtlasEditorControl::_on_pin_pressed);
    ClassDB::bind_method(D_METHOD("_on_request_pressed"), &PagedVectorTileAtlasEditorControl::_on_request_pressed);
    ClassDB::bind_method(D_METHOD("_on_evict_pressed"), &PagedVectorTileAtlasEditorControl::_on_evict_pressed);
    ClassDB::bind_method(D_METHOD("_on_remove_pressed"), &PagedVectorTileAtlasEditorControl::_on_remove_pressed);
    ClassDB::bind_method(D_METHOD("_on_export_pbr_pressed"), &PagedVectorTileAtlasEditorControl::_on_export_pbr_pressed);
    ClassDB::bind_method(D_METHOD("_on_picker_asset_selected", "result"), &PagedVectorTileAtlasEditorControl::_on_picker_asset_selected);
}

void PagedVectorTileAtlasEditorControl::_ready() {
    _ensure_ui();
    refresh_view();
}

void PagedVectorTileAtlasEditorControl::_exit_tree() {
    _disconnect_cache_signals();
    _cleanup_picker();
}

void PagedVectorTileAtlasEditorControl::_cleanup_picker() {
    if (asset_picker_id_ != 0u) {
        if (auto *win = godot::Object::cast_to<godot::Window>(godot::ObjectDB::get_instance(godot::ObjectID(asset_picker_id_)))) {
            win->hide();
            win->queue_free();
        }
        asset_picker_id_ = 0u;
    }
}

IdeamAssetPicker *PagedVectorTileAtlasEditorControl::_get_or_create_picker() {
    auto *picker = asset_picker_id_ != 0u
        ? godot::Object::cast_to<IdeamAssetPicker>(godot::ObjectDB::get_instance(godot::ObjectID(asset_picker_id_)))
        : nullptr;
    if (!picker) {
        picker = memnew(IdeamAssetPicker);
        picker->connect("asset_selected", godot::Callable(this, "_on_picker_asset_selected"));
        if (godot::SceneTree *tree = get_tree()) {
            if (godot::Window *root = tree->get_root()) {
                root->add_child(picker);
            }
        }
        asset_picker_id_ = picker->get_instance_id();
    }
    return picker;
}

godot::PackedStringArray PagedVectorTileAtlasEditorControl::get_domain_semantic_tags() const {
    return godot::PackedStringArray({"tier1", "geometry", "vector", "tiles", "atlas"});
}

void PagedVectorTileAtlasEditorControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    tool_context_ = p_context;
    set_cache(godot::Ref<PagedVectorTileCache>(p_asset));
}

void PagedVectorTileAtlasEditorControl::_connect_cache_signals() {
    if (cache_.is_valid()) {
        const godot::Callable cb(this, "_on_cache_changed");
        if (!cache_->is_connected("changed", cb)) {
            cache_->connect("changed", cb);
        }
    }
}

void PagedVectorTileAtlasEditorControl::_disconnect_cache_signals() {
    if (cache_.is_valid()) {
        const godot::Callable cb(this, "_on_cache_changed");
        if (cache_->is_connected("changed", cb)) {
            cache_->disconnect("changed", cb);
        }
    }
}

void PagedVectorTileAtlasEditorControl::_ensure_ui() {
    if (ui_built_) return;
    ui_built_ = true;

    auto *top = memnew(godot::HBoxContainer);
    add_child(top);
    stats_label_ = memnew(godot::Label);
    stats_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    stats_label_->set_text("No atlas");
    top->add_child(stats_label_);

    auto *add_btn = memnew(godot::Button);
    add_btn->set_text("+ Add Tile");
    add_btn->connect("pressed", godot::Callable(this, "_on_add_tile_pressed"));
    top->add_child(add_btn);

    auto *rast_btn = memnew(godot::Button);
    rast_btn->set_text("Rasterize");
    rast_btn->connect("pressed", godot::Callable(this, "_on_rasterize_all_pressed"));
    top->add_child(rast_btn);

    auto *recol_btn = memnew(godot::Button);
    recol_btn->set_text("Recolor");
    recol_btn->connect("pressed", godot::Callable(this, "_on_recolor_pressed"));
    top->add_child(recol_btn);

    grid_ = memnew(PagedVectorTileSlotGrid);
    grid_->connect("slot_selected", godot::Callable(this, "_on_slot_selected"));
    grid_->connect("edit_tile_requested", godot::Callable(this, "_on_edit_tile_requested"));
    add_child(grid_);

    slot_status_label_ = memnew(godot::Label);
    slot_status_label_->set_text("Select a slot");
    add_child(slot_status_label_);

    auto *actions = memnew(godot::HBoxContainer);
    add_child(actions);

    edit_btn_ = memnew(godot::Button);
    edit_btn_->set_text("Edit Vector Tile");
    edit_btn_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    edit_btn_->connect("pressed", godot::Callable(this, "_on_edit_selected_pressed"));
    actions->add_child(edit_btn_);

    pin_btn_ = memnew(godot::Button);
    pin_btn_->set_text("Pin");
    pin_btn_->connect("pressed", godot::Callable(this, "_on_pin_pressed"));
    actions->add_child(pin_btn_);

    req_btn_ = memnew(godot::Button);
    req_btn_->set_text("Req");
    req_btn_->connect("pressed", godot::Callable(this, "_on_request_pressed"));
    actions->add_child(req_btn_);

    evict_btn_ = memnew(godot::Button);
    evict_btn_->set_text("Evict");
    evict_btn_->connect("pressed", godot::Callable(this, "_on_evict_pressed"));
    actions->add_child(evict_btn_);

    remove_btn_ = memnew(godot::Button);
    remove_btn_->set_text("×");
    remove_btn_->connect("pressed", godot::Callable(this, "_on_remove_pressed"));
    actions->add_child(remove_btn_);

    auto *export_row = memnew(godot::HBoxContainer);
    add_child(export_row);
    auto *export_pbr_btn = memnew(godot::Button);
    export_pbr_btn->set_text("Export PBR...");
    export_pbr_btn->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    export_pbr_btn->set_tooltip_text("Pick a folder and base name to export _albedo, _normal, and _roughness PNGs.");
    export_pbr_btn->connect("pressed", godot::Callable(this, "_on_export_pbr_pressed"));
    export_row->add_child(export_pbr_btn);
}

void PagedVectorTileAtlasEditorControl::set_cache(const godot::Ref<PagedVectorTileCache> &p_cache) {
    if (cache_ == p_cache) return;
    _disconnect_cache_signals();
    cache_ = p_cache;
    _connect_cache_signals();
    refresh_view();
}

int PagedVectorTileAtlasEditorControl::add_starter_tile() {
    if (cache_.is_null()) return -1;
    cache_->rasterize_all_registered(); // ensures configured
    const int total = cache_->get_atlas_cols() * cache_->get_atlas_rows();
    int next_id = 0;
    for (int s = 0; s < total; ++s) {
        const godot::Dictionary info = cache_->get_slot_info(s);
        if (static_cast<bool>(info.get("occupied", false))) {
            next_id = std::max(next_id, static_cast<int>(info.get("tile_id", 0)) + 1);
        }
    }
    godot::Ref<VectorGraphicResource> vg;
    vg.instantiate();
    vg->set_view_box(godot::Rect2(0.0f, 0.0f, 16.0f, 16.0f));
    vg->bind_style_slot(0, godot::Color(0.28f, 0.56f, 0.78f, 1.0f), 0, 0);
    vg->bind_style_slot(1, godot::Color(0.92f, 0.78f, 0.36f, 1.0f), 1, 1);
    vg->add_rect(godot::Vector2(8.0f, 8.0f), godot::Vector2(6.0f, 6.0f), 1.5f, 0);
    vg->add_circle(godot::Vector2(8.0f, 8.0f), 3.0f, 1);
    if (cache_->get_palette_budget().is_valid()) {
        vg->set_palette_budget(cache_->get_palette_budget());
        vg->resolve_palette_slots(false);
    }
    if (!cache_->register_tile(next_id, vg)) {
        return -1;
    }
    cache_->request_tile(next_id, false);
    cache_->step_dirty_rasterize(1);
    ToolRegistry::get_singleton().mark_external_resource_dirty(cache_);
    refresh_view();
    return next_id;
}

void PagedVectorTileAtlasEditorControl::refresh_view() {
    _ensure_ui();
    if (grid_) {
        grid_->set_cache(cache_);
        grid_->queue_redraw();
    }
    if (cache_.is_null()) {
        stats_label_->set_text("No PagedVectorTileCache bound");
        _sync_footer();
        return;
    }
    const godot::Dictionary st = cache_->get_cache_stats();
    stats_label_->set_text(godot::vformat(
        "%dx%d @ %dpx | Res:%d/%d Pin:%d Dirty:%d",
        cache_->get_atlas_cols(),
        cache_->get_atlas_rows(),
        cache_->get_tile_size_px(),
        static_cast<int>(st.get("resident_pages", 0)),
        cache_->get_max_resident_pages(),
        static_cast<int>(st.get("pinned_pages", 0)),
        static_cast<int>(st.get("dirty_pages", 0))
    ));
    _sync_footer();
}

void PagedVectorTileAtlasEditorControl::_sync_footer() {
    const int slot = grid_ ? grid_->get_selected_slot() : -1;
    if (cache_.is_null() || slot < 0) {
        slot_status_label_->set_text("Select a slot (double-click to edit)");
        edit_btn_->set_disabled(true);
        pin_btn_->set_disabled(true);
        req_btn_->set_disabled(true);
        evict_btn_->set_disabled(true);
        remove_btn_->set_disabled(true);
        return;
    }
    const godot::Dictionary info = cache_->get_slot_info(slot);
    const bool occ = static_cast<bool>(info.get("occupied", false));
    if (!occ) {
        slot_status_label_->set_text(godot::vformat("Slot %d: Empty", slot));
        edit_btn_->set_disabled(true);
        pin_btn_->set_disabled(true);
        req_btn_->set_disabled(true);
        evict_btn_->set_disabled(true);
        remove_btn_->set_disabled(true);
        return;
    }
    const bool res = static_cast<bool>(info.get("resident", false));
    const bool pin = static_cast<bool>(info.get("pinned", false));
    const bool dir = static_cast<bool>(info.get("dirty", false));
    const int tid = static_cast<int>(info.get("tile_id", -1));
    slot_status_label_->set_text(godot::vformat(
        "Slot %d | Tile #%d | %s%s%s",
        slot, tid,
        res ? "Resident " : "Evicted ",
        pin ? "[Pinned] " : "",
        dir ? "[Dirty]" : ""
    ));
    edit_btn_->set_disabled(false);
    pin_btn_->set_disabled(false);
    pin_btn_->set_text(pin ? "Unpin" : "Pin");
    req_btn_->set_disabled(false);
    evict_btn_->set_disabled(!res);
    remove_btn_->set_disabled(false);
}

void PagedVectorTileAtlasEditorControl::_on_cache_changed() {
    ToolRegistry::get_singleton().mark_external_resource_dirty(cache_);
    refresh_view();
}
void PagedVectorTileAtlasEditorControl::_on_slot_selected(int /*p_slot*/) { _sync_footer(); }
void PagedVectorTileAtlasEditorControl::_on_edit_tile_requested(int p_tile_id) {
    if (cache_.is_null()) return;
    const int total = cache_->get_atlas_cols() * cache_->get_atlas_rows();
    for (int s = 0; s < total; ++s) {
        const godot::Dictionary info = cache_->get_slot_info(s);
        if (static_cast<bool>(info.get("occupied", false)) && static_cast<int>(info.get("tile_id", -1)) == p_tile_id) {
            godot::Ref<VectorGraphicResource> vg = info.get("graphic", godot::Ref<VectorGraphicResource>());
            if (vg.is_valid()) {
                GeometryComposer::open_geometry_resource(vg);
            }
            break;
        }
    }
}
void PagedVectorTileAtlasEditorControl::_on_add_tile_pressed() { (void)add_starter_tile(); }
void PagedVectorTileAtlasEditorControl::_on_rasterize_all_pressed() {
    if (cache_.is_valid()) {
        cache_->rasterize_all_registered();
        refresh_view();
    }
}
void PagedVectorTileAtlasEditorControl::_on_recolor_pressed() {
    if (cache_.is_valid() && cache_->get_palette_budget().is_valid()) {
        cache_->recolor_all_with_palette(cache_->get_palette_budget(), false);
        cache_->step_dirty_rasterize(cache_->get_max_resident_pages());
        ToolRegistry::get_singleton().mark_external_resource_dirty(cache_);
        refresh_view();
    }
}
void PagedVectorTileAtlasEditorControl::_on_edit_selected_pressed() {
    if (cache_.is_null() || !grid_) return;
    const godot::Dictionary info = cache_->get_slot_info(grid_->get_selected_slot());
    if (static_cast<bool>(info.get("occupied", false))) {
        _on_edit_tile_requested(static_cast<int>(info.get("tile_id", -1)));
    }
}
void PagedVectorTileAtlasEditorControl::_on_pin_pressed() {
    if (cache_.is_null() || !grid_) return;
    const godot::Dictionary info = cache_->get_slot_info(grid_->get_selected_slot());
    if (!static_cast<bool>(info.get("occupied", false))) return;
    const int tid = static_cast<int>(info.get("tile_id", -1));
    if (static_cast<bool>(info.get("pinned", false))) cache_->unpin_tile(tid);
    else cache_->request_tile(tid, true);
    refresh_view();
}
void PagedVectorTileAtlasEditorControl::_on_request_pressed() {
    if (cache_.is_null() || !grid_) return;
    const godot::Dictionary info = cache_->get_slot_info(grid_->get_selected_slot());
    if (!static_cast<bool>(info.get("occupied", false))) return;
    const int tid = static_cast<int>(info.get("tile_id", -1));
    cache_->request_tile(tid, false);
    cache_->step_dirty_rasterize(1);
    refresh_view();
}
void PagedVectorTileAtlasEditorControl::_on_evict_pressed() {
    if (cache_.is_null() || !grid_) return;
    const godot::Dictionary info = cache_->get_slot_info(grid_->get_selected_slot());
    if (!static_cast<bool>(info.get("occupied", false))) return;
    cache_->evict_tile(static_cast<int>(info.get("tile_id", -1)), true);
    refresh_view();
}
void PagedVectorTileAtlasEditorControl::_on_remove_pressed() {
    if (cache_.is_null() || !grid_) return;
    const godot::Dictionary info = cache_->get_slot_info(grid_->get_selected_slot());
    if (!static_cast<bool>(info.get("occupied", false))) return;
    cache_->unregister_tile(static_cast<int>(info.get("tile_id", -1)));
    ToolRegistry::get_singleton().mark_external_resource_dirty(cache_);
    refresh_view();
}

void PagedVectorTileAtlasEditorControl::_on_export_pbr_pressed() {
    if (cache_.is_null()) return;
    IdeamAssetPicker *picker = _get_or_create_picker();
    if (!picker) return;
    const godot::String cur_base = cache_->get_path().get_file().get_basename();
    picker->configure_for_save_file(
        cur_base.is_empty() ? godot::String("tile_atlas") : cur_base,
        godot::String(),
        "_{albedo,normal,roughness}.png",
        godot::StringName("export_pbr"),
        "res://"
    );
    picker->set_title("Export PBR Texture Set");
    picker->open_picker();
}

void PagedVectorTileAtlasEditorControl::_on_picker_asset_selected(const godot::Dictionary &p_result) {
    if (cache_.is_null()) return;
    const godot::String base_path = p_result.get("path", godot::String());
    if (base_path.is_empty()) return;
    const godot::Dictionary res = cache_->export_pbr_png_set(base_path);
    const bool ok = static_cast<bool>(res.get("ok", false));
#ifdef TOOLS_ENABLED
    if (ok && base_path.begins_with("res://") && godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint()) {
        if (auto *ei = godot::EditorInterface::get_singleton()) {
            if (auto *efs = ei->get_resource_filesystem()) {
                efs->scan();
            }
        }
    }
#endif
    if (slot_status_label_) {
        if (ok) {
            slot_status_label_->set_text(godot::vformat(
                "Exported PBR %dx%d: %s_{albedo,normal,roughness}.png",
                static_cast<int>(res.get("width", 0)),
                static_cast<int>(res.get("height", 0)),
                base_path.get_file()
            ));
        } else {
            slot_status_label_->set_text("PBR export failed");
        }
    }
}

} // namespace ideam::godot_ext

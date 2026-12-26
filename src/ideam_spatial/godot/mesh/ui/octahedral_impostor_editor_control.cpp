#include "godot/mesh/ui/octahedral_impostor_editor_control.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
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
#include <cmath>

namespace ideam::godot_ext {

namespace {
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
} // namespace

// ============================================================================
// OctahedralImpostorTurntablePreview
// ============================================================================

OctahedralImpostorTurntablePreview::OctahedralImpostorTurntablePreview() {
    set_custom_minimum_size(godot::Vector2(0.0f, 156.0f));
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_mouse_filter(Control::MOUSE_FILTER_STOP);
}

OctahedralImpostorTurntablePreview::~OctahedralImpostorTurntablePreview() {
    if (atlas_.is_valid()) {
        const godot::Callable cb(this, "_on_atlas_changed");
        if (atlas_->is_connected("changed", cb)) {
            atlas_->disconnect("changed", cb);
        }
    }
}

void OctahedralImpostorTurntablePreview::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(CHANNEL_ALBEDO);
    BIND_ENUM_CONSTANT(CHANNEL_NORMAL_DEPTH);

    ADD_SIGNAL(MethodInfo("angle_changed", PropertyInfo(Variant::FLOAT, "yaw_deg"), PropertyInfo(Variant::FLOAT, "pitch_deg")));

    ClassDB::bind_method(D_METHOD("set_atlas", "atlas"), &OctahedralImpostorTurntablePreview::set_atlas);
    ClassDB::bind_method(D_METHOD("get_atlas"), &OctahedralImpostorTurntablePreview::get_atlas);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "atlas", PROPERTY_HINT_RESOURCE_TYPE, "OctahedralImpostorAtlas"), "set_atlas", "get_atlas");

    ClassDB::bind_method(D_METHOD("set_yaw_deg", "yaw_deg"), &OctahedralImpostorTurntablePreview::set_yaw_deg);
    ClassDB::bind_method(D_METHOD("get_yaw_deg"), &OctahedralImpostorTurntablePreview::get_yaw_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "yaw_deg"), "set_yaw_deg", "get_yaw_deg");

    ClassDB::bind_method(D_METHOD("set_pitch_deg", "pitch_deg"), &OctahedralImpostorTurntablePreview::set_pitch_deg);
    ClassDB::bind_method(D_METHOD("get_pitch_deg"), &OctahedralImpostorTurntablePreview::get_pitch_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "pitch_deg"), "set_pitch_deg", "get_pitch_deg");

    ClassDB::bind_method(D_METHOD("set_preview_channel", "channel"), &OctahedralImpostorTurntablePreview::set_preview_channel);
    ClassDB::bind_method(D_METHOD("get_preview_channel"), &OctahedralImpostorTurntablePreview::get_preview_channel);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "preview_channel", PROPERTY_HINT_ENUM, "Albedo,Normal / Depth"), "set_preview_channel", "get_preview_channel");

    ClassDB::bind_method(D_METHOD("reset_view"), &OctahedralImpostorTurntablePreview::reset_view);
    ClassDB::bind_method(D_METHOD("get_view_direction"), &OctahedralImpostorTurntablePreview::get_view_direction);
    ClassDB::bind_method(D_METHOD("_on_atlas_changed"), &OctahedralImpostorTurntablePreview::_on_atlas_changed);
}

void OctahedralImpostorTurntablePreview::_on_atlas_changed() {
    queue_redraw();
}

void OctahedralImpostorTurntablePreview::set_atlas(const godot::Ref<OctahedralImpostorAtlas> &p_atlas) {
    if (atlas_ == p_atlas) return;
    if (atlas_.is_valid()) {
        const godot::Callable cb(this, "_on_atlas_changed");
        if (atlas_->is_connected("changed", cb)) {
            atlas_->disconnect("changed", cb);
        }
    }
    atlas_ = p_atlas;
    if (atlas_.is_valid()) {
        const godot::Callable cb(this, "_on_atlas_changed");
        if (!atlas_->is_connected("changed", cb)) {
            atlas_->connect("changed", cb);
        }
    }
    queue_redraw();
}

void OctahedralImpostorTurntablePreview::set_yaw_deg(float p_yaw_deg) {
    float y = std::fmod(p_yaw_deg, 360.0f);
    if (y < 0.0f) y += 360.0f;
    yaw_deg_ = y;
    queue_redraw();
}

void OctahedralImpostorTurntablePreview::set_pitch_deg(float p_pitch_deg) {
    const float lo = (atlas_.is_valid() && atlas_->is_hemisphere_only()) ? 0.0f : -88.0f;
    pitch_deg_ = std::clamp(p_pitch_deg, lo, 88.0f);
    queue_redraw();
}

void OctahedralImpostorTurntablePreview::set_preview_channel(int p_channel) {
    preview_channel_ = std::clamp<int>(p_channel, CHANNEL_ALBEDO, CHANNEL_NORMAL_DEPTH);
    queue_redraw();
}

void OctahedralImpostorTurntablePreview::reset_view() {
    yaw_deg_ = 35.0f;
    pitch_deg_ = 25.0f;
    emit_signal("angle_changed", yaw_deg_, pitch_deg_);
    queue_redraw();
}

godot::Vector3 OctahedralImpostorTurntablePreview::get_view_direction() const {
    const float yr = yaw_deg_ * kDegToRad;
    const float pr = pitch_deg_ * kDegToRad;
    const float cp = std::cos(pr);
    return godot::Vector3(std::sin(yr) * cp, std::sin(pr), std::cos(yr) * cp).normalized();
}

void OctahedralImpostorTurntablePreview::_draw() {
    const godot::Vector2 sz = get_size();
    const godot::Rect2 full(godot::Vector2(), sz);
    draw_rect(full, godot::Color(0.09f, 0.10f, 0.12f, 1.0f), true);
    draw_line(godot::Vector2(0.0f, sz.y * 0.5f), godot::Vector2(sz.x, sz.y * 0.5f), godot::Color(0.20f, 0.22f, 0.26f, 0.45f), 1.0f);
    draw_line(godot::Vector2(sz.x * 0.5f, 0.0f), godot::Vector2(sz.x * 0.5f, sz.y), godot::Color(0.20f, 0.22f, 0.26f, 0.45f), 1.0f);

    auto font = get_theme_default_font();
    godot::Ref<godot::ImageTexture> tex = (atlas_.is_valid())
        ? (preview_channel_ == CHANNEL_NORMAL_DEPTH ? atlas_->get_normal_depth_texture() : atlas_->get_albedo_texture())
        : godot::Ref<godot::ImageTexture>();

    if (atlas_.is_null() || tex.is_null()) {
        if (font.is_valid()) {
            draw_string(font, godot::Vector2(10.0f, sz.y * 0.5f + 4.0f), "No baked atlas — assign source_sdf_field & click Bake Atlas", godot::HORIZONTAL_ALIGNMENT_CENTER, sz.x - 20.0f, 12, godot::Color(0.72f, 0.74f, 0.78f));
        }
        draw_rect(full, godot::Color(0.30f, 0.32f, 0.36f, 1.0f), false, 1.0f);
        return;
    }

    const godot::Vector3 dir = get_view_direction();
    const godot::Rect2 src_rect = atlas_->get_cell_rect_for_direction(dir);
    const float cell_draw = std::max(24.0f, std::min(sz.x, sz.y) - 18.0f);
    const godot::Rect2 dst_rect(
        godot::Vector2((sz.x - cell_draw) * 0.5f, (sz.y - cell_draw) * 0.5f),
        godot::Vector2(cell_draw, cell_draw)
    );
    draw_texture_rect_region(tex, dst_rect, src_rect);

    if (font.is_valid()) {
        const godot::String hud = godot::vformat("Drag to spin | Yaw %.0f° Pitch %.0f°", yaw_deg_, pitch_deg_);
        draw_string(font, godot::Vector2(8.0f, 16.0f), hud, godot::HORIZONTAL_ALIGNMENT_LEFT, -1, 11, godot::Color(0.88f, 0.90f, 0.94f));
    }

    // Mini octahedral cell locator grid in bottom-right corner
    const int g = std::max(1, atlas_->get_grid_dim());
    const float tile_px = static_cast<float>(std::max(1, atlas_->get_tile_size_px()));
    const int active_ix = static_cast<int>(std::floor(src_rect.position.x / tile_px + 0.5f));
    const int active_iy = static_cast<int>(std::floor(src_rect.position.y / tile_px + 0.5f));
    const float mini_sz = 36.0f;
    const float cs = mini_sz / static_cast<float>(g);
    const godot::Vector2 origin(sz.x - mini_sz - 8.0f, sz.y - mini_sz - 8.0f);
    draw_rect(godot::Rect2(origin, godot::Vector2(mini_sz, mini_sz)), godot::Color(0.05f, 0.05f, 0.07f, 0.85f), true);
    draw_rect(godot::Rect2(origin + godot::Vector2(active_ix * cs, active_iy * cs), godot::Vector2(cs, cs)), godot::Color(0.98f, 0.78f, 0.25f, 1.0f), true);
    draw_rect(godot::Rect2(origin, godot::Vector2(mini_sz, mini_sz)), godot::Color(0.45f, 0.48f, 0.54f, 0.9f), false, 1.0f);

    draw_rect(full, godot::Color(0.30f, 0.32f, 0.36f, 1.0f), false, 1.0f);
}

void OctahedralImpostorTurntablePreview::_gui_input(const godot::Ref<godot::InputEvent> &p_event) {
    if (auto *mb = godot::Object::cast_to<godot::InputEventMouseButton>(p_event.ptr())) {
        if (mb->get_button_index() == godot::MOUSE_BUTTON_LEFT) {
            if (mb->is_pressed() && mb->is_double_click()) {
                reset_view();
                accept_event();
                return;
            }
            dragging_ = mb->is_pressed();
            accept_event();
        }
    } else if (auto *mm = godot::Object::cast_to<godot::InputEventMouseMotion>(p_event.ptr())) {
        if (dragging_) {
            const godot::Vector2 rel = mm->get_relative();
            set_yaw_deg(yaw_deg_ + rel.x * 0.8f);
            set_pitch_deg(pitch_deg_ - rel.y * 0.6f);
            emit_signal("angle_changed", yaw_deg_, pitch_deg_);
            accept_event();
        }
    }
}

// ============================================================================
// OctahedralImpostorEditorControl
// ============================================================================

OctahedralImpostorEditorControl::OctahedralImpostorEditorControl() {
    set_h_size_flags(Control::SIZE_EXPAND_FILL);
    set_v_size_flags(Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(this, "mesh.octahedral_impostor_editor");
    domain_tool::attach_help_topic(this, godot::StringName("OctahedralImpostorEditor"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
}

OctahedralImpostorEditorControl::~OctahedralImpostorEditorControl() {
    _disconnect_atlas_signals();
    _cleanup_picker();
}

void OctahedralImpostorEditorControl::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("atlas_baked", PropertyInfo(Variant::OBJECT, "atlas")));

    ClassDB::bind_method(D_METHOD("set_atlas", "atlas"), &OctahedralImpostorEditorControl::set_atlas);
    ClassDB::bind_method(D_METHOD("get_atlas"), &OctahedralImpostorEditorControl::get_atlas);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "atlas", PROPERTY_HINT_RESOURCE_TYPE, "OctahedralImpostorAtlas"), "set_atlas", "get_atlas");

    ClassDB::bind_method(D_METHOD("bake_now"), &OctahedralImpostorEditorControl::bake_now);
    ClassDB::bind_method(D_METHOD("refresh_view"), &OctahedralImpostorEditorControl::refresh_view);
    ClassDB::bind_method(D_METHOD("_on_atlas_changed"), &OctahedralImpostorEditorControl::_on_atlas_changed);
    ClassDB::bind_method(D_METHOD("_on_bake_pressed"), &OctahedralImpostorEditorControl::_on_bake_pressed);
    ClassDB::bind_method(D_METHOD("_on_save_res_pressed"), &OctahedralImpostorEditorControl::_on_save_res_pressed);
    ClassDB::bind_method(D_METHOD("_on_save_res_file_selected", "path"), &OctahedralImpostorEditorControl::_on_save_res_file_selected);
    ClassDB::bind_method(D_METHOD("_on_picker_asset_selected", "result"), &OctahedralImpostorEditorControl::_on_picker_asset_selected);
    ClassDB::bind_method(D_METHOD("_on_channel_pressed", "channel"), &OctahedralImpostorEditorControl::_on_channel_pressed);
    ClassDB::bind_method(D_METHOD("_on_reset_pressed"), &OctahedralImpostorEditorControl::_on_reset_pressed);
}

void OctahedralImpostorEditorControl::_ready() {
    _ensure_ui();
    refresh_view();
}

void OctahedralImpostorEditorControl::_exit_tree() {
    _disconnect_atlas_signals();
    _cleanup_picker();
}

void OctahedralImpostorEditorControl::_cleanup_picker() {
    if (asset_picker_id_ != 0u) {
        if (auto *win = godot::Object::cast_to<godot::Window>(godot::ObjectDB::get_instance(godot::ObjectID(asset_picker_id_)))) {
            win->hide();
            win->queue_free();
        }
        asset_picker_id_ = 0u;
    }
}

godot::PackedStringArray OctahedralImpostorEditorControl::get_domain_semantic_tags() const {
    return godot::PackedStringArray({"tier1", "mesh", "impostor", "octahedral", "hlod"});
}

void OctahedralImpostorEditorControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    tool_context_ = p_context;
    set_atlas(godot::Ref<OctahedralImpostorAtlas>(p_asset));
}

void OctahedralImpostorEditorControl::_connect_atlas_signals() {
    if (atlas_.is_valid()) {
        const godot::Callable cb(this, "_on_atlas_changed");
        if (!atlas_->is_connected("changed", cb)) {
            atlas_->connect("changed", cb);
        }
    }
}

void OctahedralImpostorEditorControl::_disconnect_atlas_signals() {
    if (atlas_.is_valid()) {
        const godot::Callable cb(this, "_on_atlas_changed");
        if (atlas_->is_connected("changed", cb)) {
            atlas_->disconnect("changed", cb);
        }
    }
}

void OctahedralImpostorEditorControl::_ensure_ui() {
    if (ui_built_) return;
    ui_built_ = true;

    // 1. Status & Bake bar
    auto *top = memnew(godot::HBoxContainer);
    add_child(top);

    status_label_ = memnew(godot::Label);
    status_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    status_label_->set_text("No atlas bound");
    top->add_child(status_label_);

    bake_btn_ = memnew(godot::Button);
    bake_btn_->set_text("Bake Atlas");
    bake_btn_->set_tooltip_text("Bakes source_sdf_field into paired RGBA8 albedo and normal/depth octahedral atlases.");
    bake_btn_->connect("pressed", godot::Callable(this, "_on_bake_pressed"));
    top->add_child(bake_btn_);

    save_res_btn_ = memnew(godot::Button);
    save_res_btn_->set_text("Save .res");
    save_res_btn_->set_tooltip_text("Saves this baked atlas as a compressed binary .res resource (smaller & faster than .tres).");
    save_res_btn_->connect("pressed", godot::Callable(this, "_on_save_res_pressed"));
    top->add_child(save_res_btn_);

    // 2. Turntable header + interactive control
    auto *tt_hdr = memnew(godot::HBoxContainer);
    add_child(tt_hdr);
    auto *tt_lbl = memnew(godot::Label);
    tt_lbl->set_text("Turntable Preview");
    tt_lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    tt_hdr->add_child(tt_lbl);

    albedo_btn_ = memnew(godot::Button);
    albedo_btn_->set_text("Albedo");
    albedo_btn_->set_toggle_mode(true);
    albedo_btn_->set_pressed_no_signal(true);
    albedo_btn_->connect("pressed", godot::Callable(this, "_on_channel_pressed").bind(static_cast<int>(OctahedralImpostorTurntablePreview::CHANNEL_ALBEDO)));
    tt_hdr->add_child(albedo_btn_);

    normal_btn_ = memnew(godot::Button);
    normal_btn_->set_text("Normal");
    normal_btn_->set_toggle_mode(true);
    normal_btn_->connect("pressed", godot::Callable(this, "_on_channel_pressed").bind(static_cast<int>(OctahedralImpostorTurntablePreview::CHANNEL_NORMAL_DEPTH)));
    tt_hdr->add_child(normal_btn_);

    auto *reset_btn = memnew(godot::Button);
    reset_btn->set_text("Reset");
    reset_btn->connect("pressed", godot::Callable(this, "_on_reset_pressed"));
    tt_hdr->add_child(reset_btn);

    turntable_ = memnew(OctahedralImpostorTurntablePreview);
    add_child(turntable_);

    // 3. Side-by-side Albedo / Normal+Depth sheet previews
    auto *sheets = memnew(godot::HBoxContainer);
    sheets->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(sheets);

    auto *left = memnew(godot::VBoxContainer);
    left->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    sheets->add_child(left);
    auto *a_lbl = memnew(godot::Label); a_lbl->set_text("Albedo Atlas"); left->add_child(a_lbl);
    albedo_sheet_rect_ = memnew(godot::TextureRect);
    albedo_sheet_rect_->set_custom_minimum_size(godot::Vector2(120.0f, 120.0f));
    albedo_sheet_rect_->set_expand_mode(godot::TextureRect::EXPAND_IGNORE_SIZE);
    albedo_sheet_rect_->set_stretch_mode(godot::TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
    albedo_sheet_rect_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    left->add_child(albedo_sheet_rect_);

    auto *right = memnew(godot::VBoxContainer);
    right->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    sheets->add_child(right);
    auto *n_lbl = memnew(godot::Label); n_lbl->set_text("Normal / Depth Atlas"); right->add_child(n_lbl);
    normal_sheet_rect_ = memnew(godot::TextureRect);
    normal_sheet_rect_->set_custom_minimum_size(godot::Vector2(120.0f, 120.0f));
    normal_sheet_rect_->set_expand_mode(godot::TextureRect::EXPAND_IGNORE_SIZE);
    normal_sheet_rect_->set_stretch_mode(godot::TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
    normal_sheet_rect_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    right->add_child(normal_sheet_rect_);
}

void OctahedralImpostorEditorControl::set_atlas(const godot::Ref<OctahedralImpostorAtlas> &p_atlas) {
    if (atlas_ == p_atlas) return;
    _disconnect_atlas_signals();
    atlas_ = p_atlas;
    _connect_atlas_signals();
    refresh_view();
}

bool OctahedralImpostorEditorControl::bake_now() {
    if (atlas_.is_null()) return false;
    const bool ok = atlas_->bake_from_source();
    refresh_view();
    if (ok) {
        ToolRegistry::get_singleton().mark_external_resource_dirty(atlas_);
        emit_signal("atlas_baked", atlas_);
    }
    return ok;
}

void OctahedralImpostorEditorControl::refresh_view() {
    _ensure_ui();
    if (turntable_) {
        turntable_->set_atlas(atlas_);
    }
    if (atlas_.is_null()) {
        status_label_->set_text("No atlas bound");
        bake_btn_->set_disabled(true);
        if (save_res_btn_) save_res_btn_->set_disabled(true);
        albedo_sheet_rect_->set_texture(godot::Ref<godot::Texture2D>());
        normal_sheet_rect_->set_texture(godot::Ref<godot::Texture2D>());
        return;
    }

    const int g = atlas_->get_grid_dim();
    const int tp = atlas_->get_tile_size_px();
    const int dim = g * tp;
    const bool has_src = atlas_->get_source_sdf_field().is_valid();
    bake_btn_->set_disabled(!has_src);
    if (save_res_btn_) {
        save_res_btn_->set_disabled(atlas_->get_albedo_image().is_null());
    }

    if (atlas_->get_albedo_texture().is_valid()) {
        status_label_->set_text(godot::vformat("%dx%d @ %dpx (%dx%d) | r=%.2f", g, g, tp, dim, dim, atlas_->get_bounding_radius()));
    } else if (has_src) {
        status_label_->set_text(godot::vformat("Ready to bake: %dx%d @ %dpx", g, g, tp));
    } else {
        status_label_->set_text("Not baked — assign source_sdf_field below");
    }

    albedo_sheet_rect_->set_texture(atlas_->get_albedo_texture());
    normal_sheet_rect_->set_texture(atlas_->get_normal_depth_texture());
}

void OctahedralImpostorEditorControl::_on_atlas_changed() {
    refresh_view();
}

void OctahedralImpostorEditorControl::_on_bake_pressed() {
    (void)bake_now();
}

void OctahedralImpostorEditorControl::_on_save_res_pressed() {
    if (atlas_.is_null() || atlas_->get_albedo_image().is_null()) {
        return;
    }
    const godot::String cur_path = atlas_->get_path().strip_edges();
    if (!cur_path.is_empty() && cur_path.find("::") == -1) {
        _on_save_res_file_selected(cur_path);
        return;
    }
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
    picker->configure_for_save_file(
        "impostor_atlas",
        ".res",
        ".res",
        godot::StringName("save_res"),
        "res://"
    );
    picker->set_title("Save Impostor Atlas (.res)");
    picker->open_picker();
}

void OctahedralImpostorEditorControl::_on_picker_asset_selected(const godot::Dictionary &p_result) {
    const godot::String path = p_result.get("path", godot::String());
    if (!path.is_empty()) {
        _on_save_res_file_selected(path);
    }
}

void OctahedralImpostorEditorControl::_on_save_res_file_selected(const godot::String &p_path) {
    if (atlas_.is_null()) {
        return;
    }
    if (atlas_->save_binary_res(p_path)) {
#ifdef TOOLS_ENABLED
        if (p_path.begins_with("res://") && godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint()) {
            if (auto *ei = godot::EditorInterface::get_singleton()) {
                if (auto *efs = ei->get_resource_filesystem()) {
                    efs->scan();
                }
            }
        }
#endif
        if (status_label_) {
            status_label_->set_text(godot::vformat("Saved binary: %s", atlas_->get_path().get_file()));
        }
    } else if (status_label_) {
        status_label_->set_text("Failed to save binary .res");
    }
}

void OctahedralImpostorEditorControl::_on_channel_pressed(int p_channel) {
    if (turntable_) turntable_->set_preview_channel(p_channel);
    if (albedo_btn_) albedo_btn_->set_pressed_no_signal(p_channel == OctahedralImpostorTurntablePreview::CHANNEL_ALBEDO);
    if (normal_btn_) normal_btn_->set_pressed_no_signal(p_channel == OctahedralImpostorTurntablePreview::CHANNEL_NORMAL_DEPTH);
}

void OctahedralImpostorEditorControl::_on_reset_pressed() {
    if (turntable_) turntable_->reset_view();
}

} // namespace ideam::godot_ext

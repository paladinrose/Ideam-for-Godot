#ifdef TOOLS_ENABLED

#include "godot/geometry/ui/sdf_volume_viewport_toolbar.h"

#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

SDFVolumeViewportToolbar::SDFVolumeViewportToolbar() {
    set_visible(false);
}

void SDFVolumeViewportToolbar::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo("mode_changed", PropertyInfo(Variant::STRING_NAME, "mode_id")));

    ClassDB::bind_method(D_METHOD("bind_volume", "volume"), &SDFVolumeViewportToolbar::bind_volume);
    ClassDB::bind_method(D_METHOD("set_active_mode", "mode"), &SDFVolumeViewportToolbar::set_active_mode);
    ClassDB::bind_method(D_METHOD("get_active_mode"), &SDFVolumeViewportToolbar::get_active_mode);
    ClassDB::bind_method(D_METHOD("get_smooth_k"), &SDFVolumeViewportToolbar::get_smooth_k);
    ClassDB::bind_method(D_METHOD("get_brush_radius"), &SDFVolumeViewportToolbar::get_brush_radius);
    ClassDB::bind_method(D_METHOD("get_selected_combine"), &SDFVolumeViewportToolbar::get_selected_combine);

    ClassDB::bind_method(D_METHOD("_on_mode_pressed", "mode"), &SDFVolumeViewportToolbar::_on_mode_pressed);
    ClassDB::bind_method(D_METHOD("_on_quick_add", "kind"), &SDFVolumeViewportToolbar::_on_quick_add);
    ClassDB::bind_method(D_METHOD("_on_more_id_pressed", "id"), &SDFVolumeViewportToolbar::_on_more_id_pressed);
    ClassDB::bind_method(D_METHOD("_on_view_selected", "idx"), &SDFVolumeViewportToolbar::_on_view_selected);
    ClassDB::bind_method(D_METHOD("_on_slice_toggled", "pressed"), &SDFVolumeViewportToolbar::_on_slice_toggled);
    ClassDB::bind_method(D_METHOD("_on_bake_id_pressed", "id"), &SDFVolumeViewportToolbar::_on_bake_id_pressed);
}

void SDFVolumeViewportToolbar::_ready() {
    _ensure_ui();
    _sync_from_volume();
}

void SDFVolumeViewportToolbar::_ensure_ui() {
    if (ui_built_) {
        return;
    }
    ui_built_ = true;

    // 1. Exclusive Modes
    select_btn_ = memnew(godot::Button);
    select_btn_->set_text("Select");
    select_btn_->set_toggle_mode(true);
    select_btn_->set_pressed_no_signal(true);
    select_btn_->set_tooltip_text("Click SDF surface or gizmo handles to select and transform layers.");
    select_btn_->connect("pressed", godot::Callable(this, "_on_mode_pressed").bind(godot::StringName("select")));
    add_child(select_btn_);

    carve_btn_ = memnew(godot::Button);
    carve_btn_->set_text("Carve");
    carve_btn_->set_toggle_mode(true);
    carve_btn_->set_tooltip_text("Click/drag on the SDF surface to carve live CSG sphere deltas.");
    carve_btn_->connect("pressed", godot::Callable(this, "_on_mode_pressed").bind(godot::StringName("sculpt_carve")));
    add_child(carve_btn_);

    add_btn_ = memnew(godot::Button);
    add_btn_->set_text("Add");
    add_btn_->set_toggle_mode(true);
    add_btn_->set_tooltip_text("Click/drag on the SDF surface to add live CSG sphere deltas.");
    add_btn_->connect("pressed", godot::Callable(this, "_on_mode_pressed").bind(godot::StringName("sculpt_add")));
    add_child(add_btn_);

    add_child(memnew(godot::VSeparator));

    // 2. Quick-Add Primitives & Domain Modifiers
    auto *add_sph = memnew(godot::Button);
    add_sph->set_text("+Sph");
    add_sph->connect("pressed", godot::Callable(this, "_on_quick_add").bind(static_cast<int>(SDFFieldResource::LAYER_SPHERE)));
    add_child(add_sph);

    auto *add_box = memnew(godot::Button);
    add_box->set_text("+Box");
    add_box->connect("pressed", godot::Callable(this, "_on_quick_add").bind(static_cast<int>(SDFFieldResource::LAYER_BOX)));
    add_child(add_box);

    auto *more_btn = memnew(godot::MenuButton);
    more_btn->set_text("+More");
    auto *mp = more_btn->get_popup();
    mp->add_item("Round Box", SDFFieldResource::LAYER_ROUNDED_BOX);
    mp->add_item("Capsule", SDFFieldResource::LAYER_CAPSULE);
    mp->add_item("Cylinder", SDFFieldResource::LAYER_CYLINDER);
    mp->add_item("Torus", SDFFieldResource::LAYER_TORUS);
    mp->add_item("Ellipsoid", SDFFieldResource::LAYER_ELLIPSOID);
    mp->add_item("Spline Lathe", SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE);
    mp->add_separator();
    mp->add_item("Mirror Fold", SDFFieldResource::LAYER_DOMAIN_MIRROR);
    mp->add_item("Repeat 3D", SDFFieldResource::LAYER_DOMAIN_REPEAT);
    mp->add_item("Shell (Onion)", SDFFieldResource::LAYER_UNARY_SHELL);
    mp->connect("id_pressed", godot::Callable(this, "_on_more_id_pressed"));
    add_child(more_btn);

    add_child(memnew(godot::VSeparator));

    // 3. Combine, Smooth k, Brush Radius
    combine_opt_ = memnew(godot::OptionButton);
    combine_opt_->add_item("Add", SDFFieldResource::COMBINE_UNION);
    combine_opt_->add_item("Smooth Add", SDFFieldResource::COMBINE_SMOOTH_UNION);
    combine_opt_->add_item("Carve", SDFFieldResource::COMBINE_SUBTRACTION);
    combine_opt_->add_item("Smooth Carve", SDFFieldResource::COMBINE_SMOOTH_SUBTRACTION);
    combine_opt_->add_item("Intersect", SDFFieldResource::COMBINE_INTERSECTION);
    combine_opt_->add_item("Smooth Intersect", SDFFieldResource::COMBINE_SMOOTH_INTERSECTION);
    combine_opt_->select(1); // Default: Smooth Add
    add_child(combine_opt_);

    auto *k_lbl = memnew(godot::Label);
    k_lbl->set_text("k");
    add_child(k_lbl);
    smooth_k_spin_ = memnew(godot::SpinBox);
    smooth_k_spin_->set_min(0.0);
    smooth_k_spin_->set_max(0.5);
    smooth_k_spin_->set_step(0.01);
    smooth_k_spin_->set_value(0.05);
    add_child(smooth_k_spin_);

    auto *br_lbl = memnew(godot::Label);
    br_lbl->set_text("R");
    add_child(br_lbl);
    brush_radius_spin_ = memnew(godot::SpinBox);
    brush_radius_spin_->set_min(0.05);
    brush_radius_spin_->set_max(1.5);
    brush_radius_spin_->set_step(0.05);
    brush_radius_spin_->set_value(0.20);
    add_child(brush_radius_spin_);

    add_child(memnew(godot::VSeparator));

    // 4. View Switcher, Slice Diagnostic & Bake Menu
    view_opt_ = memnew(godot::OptionButton);
    view_opt_->add_item("Auto", SDFVolumeNode3D::MODE_AUTO_TIER);
    view_opt_->add_item("Baked", SDFVolumeNode3D::MODE_BAKED_MESH);
    view_opt_->add_item("Live SDF", SDFVolumeNode3D::MODE_LIVE_SDF);
    view_opt_->add_item("Impostor", SDFVolumeNode3D::MODE_IMPOSTOR);
    view_opt_->connect("item_selected", godot::Callable(this, "_on_view_selected"));
    add_child(view_opt_);

    slice_btn_ = memnew(godot::Button);
    slice_btn_->set_text("Slice");
    slice_btn_->set_toggle_mode(true);
    slice_btn_->set_tooltip_text("Toggle 2D signed-distance isoline diagnostic slice plane.");
    slice_btn_->connect("toggled", godot::Callable(this, "_on_slice_toggled"));
    add_child(slice_btn_);

    auto *bake_btn = memnew(godot::MenuButton);
    bake_btn->set_text("Bake");
    auto *bp = bake_btn->get_popup();
    bp->add_item("Bake Mesh", BAKE_MESH);
    bp->add_item("Bake Collider (Concave)", BAKE_COLLIDER_CONCAVE);
    bp->add_item("Bake Collider (Convex)", BAKE_COLLIDER_CONVEX);
    bp->add_item("Bake Impostor Atlas", BAKE_IMPOSTOR);
    bp->add_separator();
    bp->add_item("Bake Deltas into Base", BAKE_DELTAS_TO_BASE);
    bp->add_item("Clear Deltas", CLEAR_DELTAS);
    bp->connect("id_pressed", godot::Callable(this, "_on_bake_id_pressed"));
    add_child(bake_btn);
}

void SDFVolumeViewportToolbar::set_tool_context(const godot::Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
}

SDFVolumeNode3D *SDFVolumeViewportToolbar::_get_volume() const {
    if (target_volume_id_ == 0u) {
        return nullptr;
    }
    return godot::Object::cast_to<SDFVolumeNode3D>(godot::ObjectDB::get_instance(target_volume_id_));
}

godot::Ref<SDFFieldResource> SDFVolumeViewportToolbar::_ensure_field(SDFVolumeNode3D *p_vol) {
    if (!p_vol) {
        return {};
    }
    godot::Ref<SDFFieldResource> field = p_vol->get_sdf_field();
    if (field.is_null()) {
        field.instantiate();
        if (tool_context_.is_valid() && tool_context_->get_undo_redo().is_valid()) {
            auto ur = tool_context_->get_undo_redo();
            ur->create_action("Create SDF Field");
            ur->add_do_method(p_vol, "set_sdf_field", field);
            ur->add_undo_method(p_vol, "set_sdf_field", godot::Ref<SDFFieldResource>());
            ur->commit_action(true);
        } else {
            p_vol->set_sdf_field(field);
        }
        p_vol->transition_to_live_sdf();
    }
    return field;
}

void SDFVolumeViewportToolbar::bind_volume(godot::Object *p_volume) {
    auto *vol = godot::Object::cast_to<SDFVolumeNode3D>(p_volume);
    target_volume_id_ = vol ? vol->get_instance_id() : 0u;
    _ensure_ui();
    _sync_from_volume();
}

void SDFVolumeViewportToolbar::_sync_from_volume() {
    auto *vol = _get_volume();
    if (!vol || !view_opt_ || !slice_btn_) {
        return;
    }
    syncing_ = true;
    view_opt_->select(vol->get_render_mode());
    slice_btn_->set_pressed_no_signal(vol->is_slice_preview_enabled());
    syncing_ = false;
}

void SDFVolumeViewportToolbar::set_active_mode(const godot::StringName &p_mode) {
    active_mode_id_ = p_mode;
    _ensure_ui();
    if (select_btn_) select_btn_->set_pressed_no_signal(p_mode == godot::StringName("select"));
    if (carve_btn_)  carve_btn_->set_pressed_no_signal(p_mode == godot::StringName("sculpt_carve"));
    if (add_btn_)    add_btn_->set_pressed_no_signal(p_mode == godot::StringName("sculpt_add"));
    emit_signal("mode_changed", active_mode_id_);
}

float SDFVolumeViewportToolbar::get_smooth_k() const {
    return smooth_k_spin_ ? static_cast<float>(smooth_k_spin_->get_value()) : 0.05f;
}

float SDFVolumeViewportToolbar::get_brush_radius() const {
    return brush_radius_spin_ ? static_cast<float>(brush_radius_spin_->get_value()) : 0.20f;
}

int SDFVolumeViewportToolbar::get_selected_combine() const {
    return combine_opt_ ? combine_opt_->get_selected_id() : static_cast<int>(SDFFieldResource::COMBINE_SMOOTH_UNION);
}

void SDFVolumeViewportToolbar::_on_mode_pressed(const godot::StringName &p_mode) {
    set_active_mode(p_mode);
}

void SDFVolumeViewportToolbar::_on_quick_add(int p_kind) {
    auto *vol = _get_volume();
    if (!vol) {
        return;
    }
    godot::Ref<SDFFieldResource> field = _ensure_field(vol);
    if (field.is_null()) {
        return;
    }
    const int new_idx = field->add_primitive_layer(
        p_kind,
        godot::Vector3(),
        get_selected_combine(),
        get_smooth_k(),
        0
    );
    vol->set_selected_layer_index(new_idx);
    if (vol->get_render_mode() == SDFVolumeNode3D::MODE_AUTO_TIER) {
        vol->transition_to_live_sdf();
    }
}

void SDFVolumeViewportToolbar::_on_more_id_pressed(int p_id) {
    _on_quick_add(p_id);
}

void SDFVolumeViewportToolbar::_on_view_selected(int p_idx) {
    if (syncing_) return;
    if (auto *vol = _get_volume()) {
        vol->set_render_mode(view_opt_->get_item_id(p_idx));
    }
}

void SDFVolumeViewportToolbar::_on_slice_toggled(bool p_pressed) {
    if (syncing_) return;
    if (auto *vol = _get_volume()) {
        vol->set_slice_preview_enabled(p_pressed);
    }
}

void SDFVolumeViewportToolbar::_on_bake_id_pressed(int p_id) {
    auto *vol = _get_volume();
    if (!vol) return;
    switch (p_id) {
        case BAKE_MESH:
            (void)vol->bake_array_mesh(vol->get_bake_resolution());
            vol->transition_to_baked_mesh();
            break;
        case BAKE_COLLIDER_CONCAVE:
            vol->set_auto_sync_collider(true);
            (void)vol->bake_collision_shape(false, 16);
            break;
        case BAKE_COLLIDER_CONVEX:
            vol->set_auto_sync_collider(true);
            (void)vol->bake_collision_shape(true, 16);
            break;
        case BAKE_IMPOSTOR:
            (void)vol->bake_impostor_atlas(8, 32, true);
            ToolRegistry::get_singleton().mark_external_resource_dirty(vol->get_impostor_atlas());
            break;
        case BAKE_DELTAS_TO_BASE:
            if (auto f = vol->get_sdf_field(); f.is_valid()) {
                f->bake_deltas_into_base();
            }
            break;
        case CLEAR_DELTAS:
            if (auto f = vol->get_sdf_field(); f.is_valid()) {
                f->clear_deltas();
            }
            break;
        default:
            break;
    }
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

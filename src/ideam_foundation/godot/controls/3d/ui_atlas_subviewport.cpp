#include "godot/controls/3d/ui_atlas_subviewport.h"

#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

namespace {

constexpr const char *IDEAM_UI_ATLAS_SHADER_CODE = R"SHADER(
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_opaque;

uniform sampler2D atlas_texture : source_color, filter_linear_mipmap;
instance uniform vec4 atlas_uv_rect = vec4(0.0, 0.0, 1.0, 1.0);
instance uniform vec4 panel_tint = vec4(1.0, 1.0, 1.0, 1.0);
instance uniform float hover_boost = 0.0;

void fragment() {
    vec2 atlas_uv = atlas_uv_rect.xy + UV * atlas_uv_rect.zw;
    vec4 tex = texture(atlas_texture, atlas_uv) * panel_tint;
    ALBEDO = tex.rgb + vec3(hover_boost * 0.08);
    ALPHA = tex.a;
}
)SHADER";

} // namespace

void UIAtlasSubViewport::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(POINTER_EVENT_ENTERED);
    BIND_ENUM_CONSTANT(POINTER_EVENT_EXITED);
    BIND_ENUM_CONSTANT(POINTER_EVENT_MOVED);
    BIND_ENUM_CONSTANT(POINTER_EVENT_PRESSED);
    BIND_ENUM_CONSTANT(POINTER_EVENT_RELEASED);

    ClassDB::bind_method(D_METHOD("set_atlas_padding_px", "padding"), &UIAtlasSubViewport::set_atlas_padding_px);
    ClassDB::bind_method(D_METHOD("get_atlas_padding_px"), &UIAtlasSubViewport::get_atlas_padding_px);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "atlas_padding_px", PROPERTY_HINT_RANGE, "0,32,1,suffix:px"),
        "set_atlas_padding_px",
        "get_atlas_padding_px"
    );

    ClassDB::bind_method(D_METHOD("set_always_update", "always"), &UIAtlasSubViewport::set_always_update);
    ClassDB::bind_method(D_METHOD("get_always_update"), &UIAtlasSubViewport::get_always_update);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "always_update"), "set_always_update", "get_always_update");

    ClassDB::bind_method(
        D_METHOD("register_control", "control", "restore_on_release"),
        &UIAtlasSubViewport::register_control,
        DEFVAL(false)
    );
    ClassDB::bind_method(D_METHOD("unregister_control", "control"), &UIAtlasSubViewport::unregister_control);
    ClassDB::bind_method(D_METHOD("repack_atlas"), &UIAtlasSubViewport::repack_atlas);
    ClassDB::bind_method(D_METHOD("mark_dirty"), &UIAtlasSubViewport::mark_dirty);

    ClassDB::bind_method(D_METHOD("get_control_uv_rect", "control"), &UIAtlasSubViewport::get_control_uv_rect);
    ClassDB::bind_method(D_METHOD("get_control_pixel_rect", "control"), &UIAtlasSubViewport::get_control_pixel_rect);
    ClassDB::bind_method(D_METHOD("get_shared_atlas_material"), &UIAtlasSubViewport::get_shared_atlas_material);
    ClassDB::bind_method(
        D_METHOD("dispatch_pointer_event", "control", "event_type", "local_uv", "prev_local_uv", "button_index"),
        &UIAtlasSubViewport::dispatch_pointer_event,
        DEFVAL(1)
    );
    ClassDB::bind_method(D_METHOD("_on_viewport_size_changed"), &UIAtlasSubViewport::_on_viewport_size_changed);

    ADD_SIGNAL(MethodInfo("atlas_repacked"));
}

UIAtlasSubViewport::UIAtlasSubViewport() {
    set_size(godot::Vector2i(2048, 2048));
    set_transparent_background(true);
    set_handle_input_locally(true);
    set_update_mode(godot::SubViewport::UPDATE_ONCE);
}

void UIAtlasSubViewport::_ready() {
    if (!is_connected("size_changed", godot::Callable(this, "_on_viewport_size_changed"))) {
        connect("size_changed", godot::Callable(this, "_on_viewport_size_changed"));
    }
    _ensure_shared_material();
    repack_atlas();
}

void UIAtlasSubViewport::_ensure_shared_material() {
    if (shared_atlas_shader_.is_null()) {
        shared_atlas_shader_.instantiate();
        shared_atlas_shader_->set_code(IDEAM_UI_ATLAS_SHADER_CODE);
    }
    if (shared_atlas_material_.is_null()) {
        shared_atlas_material_.instantiate();
        shared_atlas_material_->set_shader(shared_atlas_shader_);
    }
    godot::Ref<godot::ViewportTexture> vtex = get_texture();
    if (vtex.is_valid()) {
        shared_atlas_material_->set_shader_parameter("atlas_texture", vtex);
    }
}

int32_t UIAtlasSubViewport::_find_entry_index(const godot::Control *p_control) const {
    if (!p_control) {
        return -1;
    }
    const godot::ObjectID target_id(p_control->get_instance_id());
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].control_id == target_id) {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

void UIAtlasSubViewport::_on_viewport_size_changed() {
    repack_atlas();
}

void UIAtlasSubViewport::set_atlas_padding_px(int32_t p_padding) {
    atlas_padding_px_ = std::clamp(p_padding, 0, 32);
    repack_atlas();
}

void UIAtlasSubViewport::set_always_update(bool p_always) {
    always_update_ = p_always;
    set_update_mode(always_update_ ? godot::SubViewport::UPDATE_ALWAYS : godot::SubViewport::UPDATE_ONCE);
}

bool UIAtlasSubViewport::register_control(godot::Control *p_control, bool p_restore_on_release) {
    if (!p_control) {
        return false;
    }
    if (_find_entry_index(p_control) >= 0) {
        return true;
    }

    PackedEntry entry;
    entry.control_id = godot::ObjectID(p_control->get_instance_id());
    entry.restore_on_release = p_restore_on_release;

    godot::Node *old_parent = p_control->get_parent();
    if (old_parent && old_parent != this) {
        entry.original_parent_id = godot::ObjectID(old_parent->get_instance_id());
        old_parent->remove_child(p_control);
    }
    if (p_control->get_parent() != this) {
        add_child(p_control);
    }

    entries_.push_back(entry);
    return repack_atlas();
}

void UIAtlasSubViewport::unregister_control(godot::Control *p_control) {
    const int32_t idx = _find_entry_index(p_control);
    if (idx < 0) {
        return;
    }

    const PackedEntry entry = entries_[static_cast<size_t>(idx)];
    entries_.erase(entries_.begin() + idx);

    if (p_control && p_control->get_parent() == this) {
        remove_child(p_control);
        if (entry.restore_on_release && entry.original_parent_id.is_valid()) {
            if (godot::Node *orig = godot::Object::cast_to<godot::Node>(godot::ObjectDB::get_instance(entry.original_parent_id))) {
                orig->add_child(p_control);
            }
        }
    }

    repack_atlas();
}

bool UIAtlasSubViewport::repack_atlas() {
    entries_.erase(
        std::remove_if(entries_.begin(), entries_.end(), [](const PackedEntry &e) {
            return !e.control_id.is_valid() || godot::ObjectDB::get_instance(e.control_id) == nullptr;
        }),
        entries_.end()
    );

    if (entries_.empty()) {
        emit_signal("atlas_repacked");
        return true;
    }

    std::vector<core::AtlasRectInput> inputs;
    inputs.reserve(entries_.size());

    for (size_t i = 0; i < entries_.size(); ++i) {
        godot::Control *ctrl = godot::Object::cast_to<godot::Control>(godot::ObjectDB::get_instance(entries_[i].control_id));
        godot::Vector2 sz = ctrl ? ctrl->get_size() : godot::Vector2(256.0f, 256.0f);
        if (ctrl) {
            const godot::Vector2 min_sz = ctrl->get_combined_minimum_size();
            sz.x = std::max(sz.x, std::max(min_sz.x, 32.0f));
            sz.y = std::max(sz.y, std::max(min_sz.y, 32.0f));
        }
        inputs.push_back(core::AtlasRectInput{
            static_cast<int32_t>(i),
            static_cast<int32_t>(std::ceil(sz.x)),
            static_cast<int32_t>(std::ceil(sz.y))
        });
    }

    const godot::Vector2i vp_size = get_size();
    std::vector<core::AtlasRectResult> results;
    const bool ok = core::RectAtlasPacker::pack(inputs, vp_size.x, vp_size.y, atlas_padding_px_, results);

    for (size_t i = 0; i < results.size() && i < entries_.size(); ++i) {
        const core::AtlasRectResult &r = results[i];
        if (!r.packed) {
            continue;
        }

        entries_[i].pixel_rect = godot::Rect2i(r.x, r.y, r.width, r.height);
        entries_[i].uv_rect = godot::Vector4(r.u0, r.v0, r.du, r.dv);

        if (godot::Control *ctrl = godot::Object::cast_to<godot::Control>(godot::ObjectDB::get_instance(entries_[i].control_id))) {
            ctrl->set_position(godot::Vector2(static_cast<float>(r.x), static_cast<float>(r.y)));
            ctrl->set_size(godot::Vector2(static_cast<float>(r.width), static_cast<float>(r.height)));
        }
    }

    mark_dirty();
    emit_signal("atlas_repacked");
    return ok;
}

void UIAtlasSubViewport::mark_dirty() {
    if (!always_update_) {
        set_update_mode(godot::SubViewport::UPDATE_ONCE);
    }
}

godot::Vector4 UIAtlasSubViewport::get_control_uv_rect(const godot::Control *p_control) const {
    const int32_t idx = _find_entry_index(p_control);
    if (idx < 0) {
        return godot::Vector4(0.0f, 0.0f, 1.0f, 1.0f);
    }
    return entries_[static_cast<size_t>(idx)].uv_rect;
}

godot::Rect2i UIAtlasSubViewport::get_control_pixel_rect(const godot::Control *p_control) const {
    const int32_t idx = _find_entry_index(p_control);
    if (idx < 0) {
        return godot::Rect2i();
    }
    return entries_[static_cast<size_t>(idx)].pixel_rect;
}

godot::Ref<godot::ShaderMaterial> UIAtlasSubViewport::get_shared_atlas_material() {
    _ensure_shared_material();
    return shared_atlas_material_;
}

void UIAtlasSubViewport::dispatch_pointer_event(
    godot::Control *p_control,
    SpatialPointerEventType p_event_type,
    const godot::Vector2 &p_local_uv,
    const godot::Vector2 &p_prev_local_uv,
    int32_t p_button_index
) {
    const int32_t idx = _find_entry_index(p_control);
    if (idx < 0) {
        return;
    }

    const godot::Rect2i &rect = entries_[static_cast<size_t>(idx)].pixel_rect;
    const godot::Vector2 pos(
        static_cast<float>(rect.position.x) + std::clamp(p_local_uv.x, 0.0f, 1.0f) * static_cast<float>(rect.size.x),
        static_cast<float>(rect.position.y) + std::clamp(p_local_uv.y, 0.0f, 1.0f) * static_cast<float>(rect.size.y)
    );
    const godot::Vector2 prev_pos(
        static_cast<float>(rect.position.x) + std::clamp(p_prev_local_uv.x, 0.0f, 1.0f) * static_cast<float>(rect.size.x),
        static_cast<float>(rect.position.y) + std::clamp(p_prev_local_uv.y, 0.0f, 1.0f) * static_cast<float>(rect.size.y)
    );

    if (p_event_type == POINTER_EVENT_MOVED || p_event_type == POINTER_EVENT_ENTERED || p_event_type == POINTER_EVENT_EXITED) {
        godot::Ref<godot::InputEventMouseMotion> ev;
        ev.instantiate();
        ev->set_position(pos);
        ev->set_global_position(pos);
        ev->set_relative(pos - prev_pos);
        push_input(ev, true);
    } else if (p_event_type == POINTER_EVENT_PRESSED || p_event_type == POINTER_EVENT_RELEASED) {
        godot::Ref<godot::InputEventMouseButton> ev;
        ev.instantiate();
        ev->set_position(pos);
        ev->set_global_position(pos);
        ev->set_button_index(static_cast<godot::MouseButton>(p_button_index));
        ev->set_pressed(p_event_type == POINTER_EVENT_PRESSED);
        push_input(ev, true);
    }

    mark_dirty();
}

} // namespace ideam::godot_ext

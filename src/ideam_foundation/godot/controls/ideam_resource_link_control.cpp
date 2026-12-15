#include "godot/controls/ideam_resource_link_control.h"

#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/text_server.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace ideam::godot_ext {

namespace {

const Color ACCENT_EMPTY(0.44f, 0.50f, 0.59f, 1.0f);
const Color ACCENT_DISK(0.31f, 0.82f, 0.77f, 1.0f);
const Color ACCENT_RUNTIME(0.96f, 0.68f, 0.33f, 1.0f);
const Color ACCENT_BROKEN(0.99f, 0.51f, 0.51f, 1.0f);

void configure_non_transient_dialog(Window *p_win) {
    if (!p_win) {
        return;
    }
    p_win->set_exclusive(false);
    p_win->set_transient(false);
    p_win->set_transient_to_focused(false);
}

bool is_resource_file_path(const String &p_path) {
    const String lower = p_path.to_lower();
    return lower.ends_with(".tres") || lower.ends_with(".res");
}

String extract_preview_name(const Ref<Resource> &p_res) {
    if (p_res.is_null()) {
        return String();
    }
    const Variant official = p_res->get("official_name");
    if (official.get_type() == Variant::STRING) {
        const String s = official;
        if (!s.is_empty()) {
            return s;
        }
    }
    if (!p_res->get_name().is_empty()) {
        return p_res->get_name();
    }
    const String path = p_res->get_path();
    if (!path.is_empty() && !path.contains("::")) {
        return path.get_file().get_basename();
    }
    return p_res->get_class();
}

} // namespace

void IdeamResourceLinkControl::_bind_methods() {
    ADD_SIGNAL(MethodInfo(
            "link_changed",
            PropertyInfo(Variant::OBJECT, "link", PROPERTY_HINT_RESOURCE_TYPE, "IdeamResourceLink")));

    ClassDB::bind_method(D_METHOD("set_link", "link"), &IdeamResourceLinkControl::set_link);
    ClassDB::bind_method(D_METHOD("get_link"), &IdeamResourceLinkControl::get_link);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "link", PROPERTY_HINT_RESOURCE_TYPE, "IdeamResourceLink"),
            "set_link",
            "get_link");

    ClassDB::bind_method(D_METHOD("set_expected_class", "expected_class"), &IdeamResourceLinkControl::set_expected_class);
    ClassDB::bind_method(D_METHOD("get_expected_class"), &IdeamResourceLinkControl::get_expected_class);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "expected_class"), "set_expected_class", "get_expected_class");

    ClassDB::bind_method(D_METHOD("set_read_only", "read_only"), &IdeamResourceLinkControl::set_read_only);
    ClassDB::bind_method(D_METHOD("is_read_only"), &IdeamResourceLinkControl::is_read_only);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "read_only"), "set_read_only", "is_read_only");

    ClassDB::bind_method(
            D_METHOD("_on_forwarded_can_drop", "at_position", "data"),
            &IdeamResourceLinkControl::_on_forwarded_can_drop);
    ClassDB::bind_method(
            D_METHOD("_on_forwarded_drop", "at_position", "data"),
            &IdeamResourceLinkControl::_on_forwarded_drop);
    ClassDB::bind_method(D_METHOD("_on_browse_pressed"), &IdeamResourceLinkControl::_on_browse_pressed);
    ClassDB::bind_method(D_METHOD("_on_clear_pressed"), &IdeamResourceLinkControl::_on_clear_pressed);
    ClassDB::bind_method(D_METHOD("_on_file_selected", "path"), &IdeamResourceLinkControl::_on_file_selected);
    ClassDB::bind_method(D_METHOD("_on_runtime_picker_confirmed"), &IdeamResourceLinkControl::_on_runtime_picker_confirmed);
    ClassDB::bind_method(D_METHOD("_on_runtime_item_activated", "index"), &IdeamResourceLinkControl::_on_runtime_item_activated);
    ClassDB::bind_method(D_METHOD("_on_runtime_browse_file_pressed"), &IdeamResourceLinkControl::_on_runtime_browse_file_pressed);
}

IdeamResourceLinkControl::~IdeamResourceLinkControl() {
    _cleanup_dialogs();
}

void IdeamResourceLinkControl::_ready() {
    _ensure_ui();
    _refresh_display();
}

void IdeamResourceLinkControl::_exit_tree() {
    _cleanup_dialogs();
}

void IdeamResourceLinkControl::_cleanup_dialogs() {
    auto free_by_id = [](uint64_t &p_id) {
        if (p_id == 0u) {
            return;
        }
        if (auto *win = Object::cast_to<Window>(ObjectDB::get_instance(ObjectID(p_id)))) {
            win->hide();
            win->queue_free();
        }
        p_id = 0u;
    };
    free_by_id(editor_file_dialog_id_);
    free_by_id(runtime_picker_dialog_id_);
    free_by_id(runtime_file_dialog_id_);
    runtime_item_list_ = nullptr;
}

void IdeamResourceLinkControl::_ensure_ui() {
    if (row_) {
        return;
    }

    set_h_size_flags(SIZE_EXPAND_FILL);
    set_clip_contents(true);
    set_custom_minimum_size(Vector2(0.0f, 0.0f));

    card_style_.instantiate();
    card_style_->set_bg_color(Color(0.13f, 0.15f, 0.19f, 0.92f));
    card_style_->set_border_color(ACCENT_EMPTY);
    card_style_->set_border_width(SIDE_LEFT, 4);
    card_style_->set_border_width(SIDE_TOP, 1);
    card_style_->set_border_width(SIDE_RIGHT, 1);
    card_style_->set_border_width(SIDE_BOTTOM, 1);
    card_style_->set_corner_radius_all(4);
    card_style_->set_content_margin(SIDE_LEFT, 8.0f);
    card_style_->set_content_margin(SIDE_RIGHT, 6.0f);
    card_style_->set_content_margin(SIDE_TOP, 4.0f);
    card_style_->set_content_margin(SIDE_BOTTOM, 4.0f);
    add_theme_stylebox_override("panel", card_style_);

    const Callable can_drop_cb(this, "_on_forwarded_can_drop");
    const Callable drop_cb(this, "_on_forwarded_drop");

    auto *vbox = memnew(VBoxContainer);
    vbox->set_h_size_flags(SIZE_EXPAND_FILL);
    vbox->set_clip_contents(true);
    vbox->add_theme_constant_override("separation", 2);
    vbox->set_drag_forwarding(Callable(), can_drop_cb, drop_cb);
    add_child(vbox);

    row_ = memnew(HBoxContainer);
    row_->set_h_size_flags(SIZE_EXPAND_FILL);
    row_->set_clip_contents(true);
    row_->add_theme_constant_override("separation", 4);
    row_->set_drag_forwarding(Callable(), can_drop_cb, drop_cb);
    vbox->add_child(row_);

    name_button_ = memnew(Button);
    name_button_->set_flat(true);
    name_button_->set_clip_text(true);
    name_button_->set_text_alignment(HORIZONTAL_ALIGNMENT_LEFT);
    name_button_->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
    name_button_->set_h_size_flags(SIZE_EXPAND_FILL);
    name_button_->set_custom_minimum_size(Vector2(0.0f, 0.0f));
    name_button_->set_drag_forwarding(Callable(), can_drop_cb, drop_cb);
    name_button_->connect("pressed", Callable(this, "_on_browse_pressed"));
    row_->add_child(name_button_);

    browse_button_ = memnew(Button);
    browse_button_->set_text("...");
    browse_button_->set_drag_forwarding(Callable(), can_drop_cb, drop_cb);
    browse_button_->connect("pressed", Callable(this, "_on_browse_pressed"));
    row_->add_child(browse_button_);

    clear_button_ = memnew(Button);
    clear_button_->set_text("×");
    clear_button_->set_tooltip_text("Clear link");
    clear_button_->connect("pressed", Callable(this, "_on_clear_pressed"));
    row_->add_child(clear_button_);

    id_label_ = memnew(Label);
    id_label_->set_h_size_flags(SIZE_EXPAND_FILL);
    id_label_->set_custom_minimum_size(Vector2(0.0f, 0.0f));
    id_label_->set_clip_text(true);
    id_label_->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
    id_label_->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
    id_label_->add_theme_font_size_override("font_size", 11);
    id_label_->set_mouse_filter(MOUSE_FILTER_PASS);
    id_label_->set_drag_forwarding(Callable(), can_drop_cb, drop_cb);
    vbox->add_child(id_label_);
}

void IdeamResourceLinkControl::set_link(const Ref<IdeamResourceLink> &p_link) {
    link_ = p_link;
    if (link_.is_valid() && String(expected_class_).is_empty()) {
        const StringName link_cls = link_->get_expected_class();
        if (!String(link_cls).is_empty()) {
            expected_class_ = link_cls;
        }
    }
    _refresh_display();
}

void IdeamResourceLinkControl::set_expected_class(const StringName &p_expected_class) {
    if (expected_class_ == p_expected_class) {
        return;
    }
    expected_class_ = p_expected_class;
    _refresh_display();
}

void IdeamResourceLinkControl::set_read_only(bool p_read_only) {
    if (read_only_ == p_read_only) {
        return;
    }
    read_only_ = p_read_only;
    _refresh_display();
}

void IdeamResourceLinkControl::_refresh_display() {
    if (!row_) {
        return;
    }

    const String expected_str = String(expected_class_).is_empty() ? String("Resource") : String(expected_class_);
    const bool empty = link_.is_null() || link_->is_empty();

    if (empty) {
        name_button_->set_text(String("<Empty ") + expected_str + String(" Link>"));
        name_button_->add_theme_color_override("font_color", Color(0.68f, 0.72f, 0.78f, 0.90f));
        id_label_->set_text(String());
        id_label_->set_visible(false);
        clear_button_->set_visible(false);
        card_style_->set_border_color(ACCENT_EMPTY);
        const String tip = String("Drop a ") + expected_str + String(" resource or click to pick/load");
        name_button_->set_tooltip_text(tip);
        set_tooltip_text(tip);
    } else {
        const Ref<Resource> resolved = link_->resolve();
        const bool is_resolved = resolved.is_valid();
        const bool is_disk = link_->is_disk_backed();
        const Color accent = !is_resolved ? ACCENT_BROKEN : (is_disk ? ACCENT_DISK : ACCENT_RUNTIME);

        String label_name = link_->get_display_name();
        if (label_name.is_empty() && is_resolved) {
            label_name = extract_preview_name(resolved);
        }
        if (label_name.is_empty()) {
            label_name = expected_str;
        }
        if (!is_resolved) {
            label_name = label_name + String(" (Unresolved)");
        }

        name_button_->set_text(label_name);
        name_button_->add_theme_color_override(
                "font_color",
                is_resolved ? Color(0.93f, 0.95f, 0.98f, 1.0f) : ACCENT_BROKEN);

        const String badge = link_->get_badge_text();
        id_label_->set_text(badge);
        id_label_->set_visible(!badge.is_empty());
        id_label_->add_theme_color_override("font_color", accent);

        clear_button_->set_visible(!read_only_);
        card_style_->set_border_color(accent);

        const String tip = String("Target Class: ") + expected_str +
                String("\nUID: ") + (link_->get_resource_uid().is_empty() ? String("<none>") : link_->get_resource_uid()) +
                String("\nStable ID: #0x") + String::num_int64(link_->get_stable_id(), 16) +
                String("\nPath: ") + (link_->get_fallback_path().is_empty() ? String("<runtime>") : link_->get_fallback_path());
        name_button_->set_tooltip_text(tip);
        id_label_->set_tooltip_text(tip);
        set_tooltip_text(tip);
    }

    name_button_->set_disabled(read_only_);
    browse_button_->set_visible(!read_only_);
    browse_button_->set_tooltip_text(String("Load or pick ") + expected_str);
}

Ref<Resource> IdeamResourceLinkControl::_extract_drop_resource(const Variant &p_data) const {
    if (p_data.get_type() != Variant::DICTIONARY) {
        return Ref<Resource>();
    }
    const Dictionary dict = p_data;
    const String expected_str(expected_class_);

    auto accepts_resource = [&](const Ref<Resource> &p_res) -> Ref<Resource> {
        if (p_res.is_null()) {
            return Ref<Resource>();
        }
        if (auto *other_link = Object::cast_to<IdeamResourceLink>(p_res.ptr())) {
            const Ref<Resource> target = other_link->resolve();
            if (target.is_valid() && (expected_str.is_empty() || target->is_class(expected_str))) {
                return target;
            }
            return Ref<Resource>();
        }
        if (expected_str.is_empty() || p_res->is_class(expected_str)) {
            return p_res;
        }
        return Ref<Resource>();
    };

    const String drag_type = dict.get("type", String());
    if (drag_type == "resource") {
        const Variant res_var = dict.get("resource", Variant());
        if (res_var.get_type() == Variant::OBJECT) {
            Object *obj = res_var;
            return accepts_resource(Ref<Resource>(Object::cast_to<Resource>(obj)));
        }
    }

    if (drag_type == "files") {
        const PackedStringArray files = dict.get("files", PackedStringArray());
        if (files.size() == 1 && is_resource_file_path(files[0])) {
            if (ResourceLoader *loader = ResourceLoader::get_singleton()) {
                if (loader->exists(files[0])) {
                    return accepts_resource(loader->load(files[0]));
                }
            }
        }
    }

    return Ref<Resource>();
}

bool IdeamResourceLinkControl::_can_drop_data(const Vector2 & /*p_at_position*/, const Variant &p_data) const {
    if (read_only_) {
        return false;
    }
    return _extract_drop_resource(p_data).is_valid();
}

void IdeamResourceLinkControl::_drop_data(const Vector2 & /*p_at_position*/, const Variant &p_data) {
    if (read_only_) {
        return;
    }
    const Ref<Resource> res = _extract_drop_resource(p_data);
    if (res.is_valid()) {
        _apply_picked_resource(res);
    }
}

bool IdeamResourceLinkControl::_on_forwarded_can_drop(const Vector2 &p_at_position, const Variant &p_data) const {
    return _can_drop_data(p_at_position, p_data);
}

void IdeamResourceLinkControl::_on_forwarded_drop(const Vector2 &p_at_position, const Variant &p_data) {
    _drop_data(p_at_position, p_data);
}

void IdeamResourceLinkControl::_on_browse_pressed() {
    if (read_only_) {
        return;
    }
    _open_picker();
}

void IdeamResourceLinkControl::_on_clear_pressed() {
    if (read_only_) {
        return;
    }
    link_.unref();
    _refresh_display();
    emit_signal("link_changed", link_);
}

void IdeamResourceLinkControl::_apply_picked_resource(const Ref<Resource> &p_res) {
    if (p_res.is_null()) {
        return;
    }
    const String expected_str(expected_class_);
    if (!expected_str.is_empty() && !p_res->is_class(expected_str)) {
        UtilityFunctions::push_warning(
                String("IdeamResourceLinkControl: Selected resource '") + p_res->get_class() +
                String("' does not match expected type '") + expected_str + String("'."));
        return;
    }

    Ref<IdeamResourceLink> next_link = IdeamResourceLink::from_resource(p_res, expected_class_);
    link_ = next_link;
    _refresh_display();
    emit_signal("link_changed", link_);
}

void IdeamResourceLinkControl::_open_picker() {
#ifdef TOOLS_ENABLED
    if (Engine::get_singleton()->is_editor_hint()) {
        auto *dlg = editor_file_dialog_id_ != 0u
                ? Object::cast_to<EditorFileDialog>(ObjectDB::get_instance(ObjectID(editor_file_dialog_id_)))
                : nullptr;
        if (!dlg) {
            dlg = memnew(EditorFileDialog);
            dlg->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_FILE);
            dlg->set_access(EditorFileDialog::ACCESS_RESOURCES);
            dlg->add_filter("*.tres, *.res", "Godot Resources");
            configure_non_transient_dialog(dlg);
            dlg->connect("file_selected", Callable(this, "_on_file_selected"));
            if (SceneTree *tree = get_tree()) {
                if (Window *root = tree->get_root()) {
                    root->add_child(dlg);
                }
            }
            editor_file_dialog_id_ = dlg->get_instance_id();
        }
        const String expected_str = String(expected_class_).is_empty() ? String("Resource") : String(expected_class_);
        dlg->set_title(String("Select ") + expected_str + String(" Resource"));
        dlg->popup_centered_ratio(0.55f);
        return;
    }
#endif
    _open_runtime_picker();
}

void IdeamResourceLinkControl::_open_runtime_picker() {
    auto *dlg = runtime_picker_dialog_id_ != 0u
            ? Object::cast_to<ConfirmationDialog>(ObjectDB::get_instance(ObjectID(runtime_picker_dialog_id_)))
            : nullptr;

    if (!dlg) {
        dlg = memnew(ConfirmationDialog);
        dlg->set_min_size(Vector2i(420, 320));
        dlg->set_size(Vector2i(460, 360));
        dlg->set_ok_button_text("Select");
        dlg->set_cancel_button_text("Cancel");
        configure_non_transient_dialog(dlg);

        auto *vbox = memnew(VBoxContainer);
        vbox->set_h_size_flags(SIZE_EXPAND_FILL);
        vbox->set_v_size_flags(SIZE_EXPAND_FILL);
        dlg->add_child(vbox);

        runtime_item_list_ = memnew(ItemList);
        runtime_item_list_->set_h_size_flags(SIZE_EXPAND_FILL);
        runtime_item_list_->set_v_size_flags(SIZE_EXPAND_FILL);
        runtime_item_list_->set_custom_minimum_size(Vector2(380.0f, 200.0f));
        runtime_item_list_->connect("item_activated", Callable(this, "_on_runtime_item_activated"));
        vbox->add_child(runtime_item_list_);

        auto *load_file_btn = memnew(Button);
        load_file_btn->set_text("Load From File (user:// / res://)...");
        load_file_btn->connect("pressed", Callable(this, "_on_runtime_browse_file_pressed"));
        vbox->add_child(load_file_btn);

        dlg->connect("confirmed", Callable(this, "_on_runtime_picker_confirmed"));

        if (SceneTree *tree = get_tree()) {
            if (Window *root = tree->get_root()) {
                root->add_child(dlg);
            }
        }
        runtime_picker_dialog_id_ = dlg->get_instance_id();
    }

    const String expected_str = String(expected_class_).is_empty() ? String("Resource") : String(expected_class_);
    dlg->set_title(String("Select Live ") + expected_str);

    if (runtime_item_list_) {
        runtime_item_list_->clear();
        const TypedArray<Resource> live = IdeamResourceRegistry::list_live_resources(expected_class_);
        for (int i = 0; i < live.size(); ++i) {
            Ref<Resource> res = live[i];
            if (res.is_null()) {
                continue;
            }
            const uint64_t sid = IdeamResourceRegistry::register_resource(res);
            const String label = extract_preview_name(res) +
                    String("  [#0x") + String::num_int64(static_cast<int64_t>(sid), 16) + String("]");
            const int idx = runtime_item_list_->add_item(label);
            runtime_item_list_->set_item_metadata(idx, static_cast<int64_t>(sid));
        }
    }

    dlg->popup_centered();
}

void IdeamResourceLinkControl::_open_runtime_file_dialog() {
    auto *dlg = runtime_file_dialog_id_ != 0u
            ? Object::cast_to<FileDialog>(ObjectDB::get_instance(ObjectID(runtime_file_dialog_id_)))
            : nullptr;
    if (!dlg) {
        dlg = memnew(FileDialog);
        dlg->set_file_mode(FileDialog::FILE_MODE_OPEN_FILE);
        dlg->set_access(FileDialog::ACCESS_USERDATA);
        dlg->add_filter("*.tres, *.res", "Godot Resources");
        configure_non_transient_dialog(dlg);
        dlg->connect("file_selected", Callable(this, "_on_file_selected"));
        if (SceneTree *tree = get_tree()) {
            if (Window *root = tree->get_root()) {
                root->add_child(dlg);
            }
        }
        runtime_file_dialog_id_ = dlg->get_instance_id();
    }
    const String expected_str = String(expected_class_).is_empty() ? String("Resource") : String(expected_class_);
    dlg->set_title(String("Load ") + expected_str + String(" File"));
    dlg->popup_centered_ratio(0.55f);
}

void IdeamResourceLinkControl::_on_runtime_browse_file_pressed() {
    _open_runtime_file_dialog();
}

void IdeamResourceLinkControl::_on_runtime_item_activated(int p_index) {
    if (!runtime_item_list_ || p_index < 0 || p_index >= runtime_item_list_->get_item_count()) {
        return;
    }
    const int64_t sid = runtime_item_list_->get_item_metadata(p_index);
    const Ref<Resource> res = IdeamResourceRegistry::find_by_id(static_cast<uint64_t>(sid));
    if (res.is_valid()) {
        _apply_picked_resource(res);
        if (auto *dlg = Object::cast_to<ConfirmationDialog>(ObjectDB::get_instance(ObjectID(runtime_picker_dialog_id_)))) {
            dlg->hide();
        }
    }
}

void IdeamResourceLinkControl::_on_runtime_picker_confirmed() {
    if (!runtime_item_list_) {
        return;
    }
    const PackedInt32Array sel = runtime_item_list_->get_selected_items();
    if (!sel.is_empty()) {
        _on_runtime_item_activated(sel[0]);
    }
}

void IdeamResourceLinkControl::_on_file_selected(const String &p_path) {
    if (p_path.is_empty()) {
        return;
    }
    if (ResourceLoader *loader = ResourceLoader::get_singleton()) {
        if (loader->exists(p_path)) {
            const Ref<Resource> res = loader->load(p_path);
            if (res.is_valid()) {
                _apply_picked_resource(res);
            }
        }
    }
}

} // namespace ideam::godot_ext

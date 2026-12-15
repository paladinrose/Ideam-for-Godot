#ifdef TOOLS_ENABLED

#include "godot/editor/ideam_link_inspector_plugin.h"

#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/text_server.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

using namespace godot;

namespace ideam::godot_ext {

namespace {

Ref<Resource> extract_typed_drop(const Variant &p_data, const StringName &p_expected_class) {
    if (p_data.get_type() != Variant::DICTIONARY) {
        return Ref<Resource>();
    }
    const Dictionary dict = p_data;
    const String expected_str(p_expected_class);

    auto accepts = [&](const Ref<Resource> &p_res) -> Ref<Resource> {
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
        const Variant v = dict.get("resource", Variant());
        if (v.get_type() == Variant::OBJECT) {
            Object *obj = v;
            return accepts(Ref<Resource>(Object::cast_to<Resource>(obj)));
        }
    } else if (drag_type == "files") {
        const PackedStringArray files = dict.get("files", PackedStringArray());
        if (files.size() == 1) {
            const String lower = files[0].to_lower();
            if (lower.ends_with(".tres") || lower.ends_with(".res")) {
                if (ResourceLoader *loader = ResourceLoader::get_singleton()) {
                    if (loader->exists(files[0])) {
                        return accepts(loader->load(files[0]));
                    }
                }
            }
        }
    }
    return Ref<Resource>();
}

} // namespace

// ============================================================================
// IdeamLinkEditorProperty
// ============================================================================

void IdeamLinkEditorProperty::_bind_methods() {
    ClassDB::bind_method(
            D_METHOD("_on_control_link_changed", "link"),
            &IdeamLinkEditorProperty::_on_control_link_changed);
}

void IdeamLinkEditorProperty::setup(const StringName &p_expected_class) {
    expected_class_ = p_expected_class;
    set_clip_contents(true);
    if (!control_) {
        control_ = memnew(IdeamResourceLinkControl);
        control_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        control_->set_expected_class(expected_class_);
        control_->connect("link_changed", Callable(this, "_on_control_link_changed"));
        add_child(control_);
        add_focusable(control_);
    } else {
        control_->set_expected_class(expected_class_);
    }
}

void IdeamLinkEditorProperty::_update_property() {
    if (!control_ || updating_) {
        return;
    }
    updating_ = true;
    Object *edited = get_edited_object();
    Ref<IdeamResourceLink> current;
    if (edited) {
        const Variant val = edited->get(get_edited_property());
        if (val.get_type() == Variant::OBJECT) {
            Object *obj = val;
            current = Ref<IdeamResourceLink>(Object::cast_to<IdeamResourceLink>(obj));
        }
    }
    control_->set_expected_class(expected_class_);
    control_->set_link(current);
    updating_ = false;
}

void IdeamLinkEditorProperty::_on_control_link_changed(const Ref<IdeamResourceLink> &p_link) {
    if (updating_) {
        return;
    }
    updating_ = true;
    emit_changed(get_edited_property(), p_link);
    updating_ = false;
}

// ============================================================================
// IdeamLinkArrayEditorProperty
// ============================================================================

void IdeamLinkArrayEditorProperty::_bind_methods() {
    ClassDB::bind_method(D_METHOD("_on_add_pressed"), &IdeamLinkArrayEditorProperty::_on_add_pressed);
    ClassDB::bind_method(
            D_METHOD("_on_row_link_changed", "link", "index"),
            &IdeamLinkArrayEditorProperty::_on_row_link_changed);
    ClassDB::bind_method(
            D_METHOD("_on_row_remove_pressed", "index"),
            &IdeamLinkArrayEditorProperty::_on_row_remove_pressed);
    ClassDB::bind_method(
            D_METHOD("_on_header_can_drop", "at_position", "data"),
            &IdeamLinkArrayEditorProperty::_on_header_can_drop);
    ClassDB::bind_method(
            D_METHOD("_on_header_drop", "at_position", "data"),
            &IdeamLinkArrayEditorProperty::_on_header_drop);
}

void IdeamLinkArrayEditorProperty::setup(const StringName &p_expected_class) {
    expected_class_ = p_expected_class;
    if (container_) {
        return;
    }

    container_ = memnew(VBoxContainer);
    container_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    container_->set_clip_contents(true);
    container_->add_theme_constant_override("separation", 4);
    add_child(container_);
    set_bottom_editor(container_);

    auto *header = memnew(HBoxContainer);
    header->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    header->set_clip_contents(true);
    header->set_drag_forwarding(
            Callable(),
            Callable(this, "_on_header_can_drop"),
            Callable(this, "_on_header_drop"));
    container_->add_child(header);

    header_label_ = memnew(Label);
    header_label_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    header_label_->set_custom_minimum_size(Vector2(0.0f, 0.0f));
    header_label_->set_clip_text(true);
    header_label_->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
    header_label_->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
    header_label_->set_drag_forwarding(
            Callable(),
            Callable(this, "_on_header_can_drop"),
            Callable(this, "_on_header_drop"));
    header->add_child(header_label_);

    const String expected_str = String(expected_class_).is_empty() ? String("Resource") : String(expected_class_);
    auto *add_btn = memnew(Button);
    add_btn->set_text("+ Add");
    add_btn->set_tooltip_text(String("Append a new ") + expected_str + String(" link (or drop one here)"));
    add_btn->set_drag_forwarding(
            Callable(),
            Callable(this, "_on_header_can_drop"),
            Callable(this, "_on_header_drop"));
    add_btn->connect("pressed", Callable(this, "_on_add_pressed"));
    header->add_child(add_btn);

    rows_box_ = memnew(VBoxContainer);
    rows_box_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    rows_box_->add_theme_constant_override("separation", 4);
    container_->add_child(rows_box_);
}

TypedArray<IdeamResourceLink> IdeamLinkArrayEditorProperty::_read_edited_array() {
    TypedArray<IdeamResourceLink> out;
    Object *edited = get_edited_object();
    if (!edited) {
        return out;
    }
    const Variant val = edited->get(get_edited_property());
    if (val.get_type() == Variant::ARRAY) {
        const Array raw = val;
        for (int i = 0; i < raw.size(); ++i) {
            const Variant elem = raw[i];
            if (elem.get_type() == Variant::OBJECT) {
                Object *obj = elem;
                Ref<IdeamResourceLink> link(Object::cast_to<IdeamResourceLink>(obj));
                out.append(link);
            } else {
                out.append(Ref<IdeamResourceLink>());
            }
        }
    }
    return out;
}

void IdeamLinkArrayEditorProperty::_rebuild_rows(const TypedArray<IdeamResourceLink> &p_links) {
    if (!rows_box_ || !header_label_) {
        return;
    }

    for (int i = rows_box_->get_child_count() - 1; i >= 0; --i) {
        Node *child = rows_box_->get_child(i);
        rows_box_->remove_child(child);
        if (child) {
            child->queue_free();
        }
    }

    const String expected_str = String(expected_class_).is_empty() ? String("Resource") : String(expected_class_);
    header_label_->set_text(String::num_int64(p_links.size()) + String(" ") + expected_str + String(" Link(s)"));

    for (int i = 0; i < p_links.size(); ++i) {
        Ref<IdeamResourceLink> link = p_links[i];

        auto *row = memnew(HBoxContainer);
        row->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        row->add_theme_constant_override("separation", 4);
        rows_box_->add_child(row);

        auto *ctrl = memnew(IdeamResourceLinkControl);
        ctrl->set_expected_class(expected_class_);
        ctrl->set_link(link);
        ctrl->connect("link_changed", Callable(this, "_on_row_link_changed").bind(i));
        row->add_child(ctrl);

        auto *rem_btn = memnew(Button);
        rem_btn->set_text("-");
        rem_btn->set_tooltip_text("Remove link entry");
        rem_btn->connect("pressed", Callable(this, "_on_row_remove_pressed").bind(i));
        row->add_child(rem_btn);
    }
}

void IdeamLinkArrayEditorProperty::_update_property() {
    if (!container_ || updating_) {
        return;
    }
    updating_ = true;
    _rebuild_rows(_read_edited_array());
    updating_ = false;
}

void IdeamLinkArrayEditorProperty::_commit_array(const TypedArray<IdeamResourceLink> &p_links) {
    updating_ = true;
    emit_changed(get_edited_property(), p_links);
    _rebuild_rows(p_links);
    updating_ = false;
}

void IdeamLinkArrayEditorProperty::_on_add_pressed() {
    if (updating_) {
        return;
    }
    TypedArray<IdeamResourceLink> next = _read_edited_array();
    Ref<IdeamResourceLink> blank;
    blank.instantiate();
    blank->set_expected_class(expected_class_);
    next.append(blank);
    _commit_array(next);
}

void IdeamLinkArrayEditorProperty::_on_row_link_changed(const Ref<IdeamResourceLink> &p_link, int p_index) {
    if (updating_) {
        return;
    }
    TypedArray<IdeamResourceLink> next = _read_edited_array();
    if (p_index < 0 || p_index >= next.size()) {
        return;
    }
    next[p_index] = p_link;
    _commit_array(next);
}

void IdeamLinkArrayEditorProperty::_on_row_remove_pressed(int p_index) {
    if (updating_) {
        return;
    }
    TypedArray<IdeamResourceLink> next = _read_edited_array();
    if (p_index < 0 || p_index >= next.size()) {
        return;
    }
    next.remove_at(p_index);
    _commit_array(next);
}

bool IdeamLinkArrayEditorProperty::_on_header_can_drop(const Vector2 & /*p_at_position*/, const Variant &p_data) const {
    return extract_typed_drop(p_data, expected_class_).is_valid();
}

void IdeamLinkArrayEditorProperty::_on_header_drop(const Vector2 & /*p_at_position*/, const Variant &p_data) {
    if (updating_) {
        return;
    }
    const Ref<Resource> res = extract_typed_drop(p_data, expected_class_);
    if (res.is_null()) {
        return;
    }
    TypedArray<IdeamResourceLink> next = _read_edited_array();
    next.append(IdeamResourceLink::from_resource(res, expected_class_));
    _commit_array(next);
}

// ============================================================================
// IdeamLinkInspectorPlugin
// ============================================================================

void IdeamLinkInspectorPlugin::_bind_methods() {}

bool IdeamLinkInspectorPlugin::_can_handle(Object *p_object) const {
    return p_object != nullptr;
}

bool IdeamLinkInspectorPlugin::_parse_property(
        Object *p_object,
        Variant::Type p_type,
        const String &p_name,
        PropertyHint p_hint_type,
        const String &p_hint_string,
        BitField<PropertyUsageFlags> /*p_usage_flags*/,
        bool /*p_wide*/) {
    if (!p_object) {
        return false;
    }

    if (p_type == Variant::OBJECT
            && p_hint_type == PROPERTY_HINT_RESOURCE_TYPE
            && p_hint_string == "IdeamResourceLink") {
        const StringName expected_class =
                IdeamResourceRegistry::get_property_link_type(StringName(p_object->get_class()), StringName(p_name));
        auto *prop_ed = memnew(IdeamLinkEditorProperty);
        prop_ed->setup(expected_class);
        add_property_editor(p_name, prop_ed);
        return true;
    }

    if (p_type == Variant::ARRAY
            && p_hint_type == PROPERTY_HINT_ARRAY_TYPE
            && p_hint_string == "IdeamResourceLink") {
        const StringName expected_class =
                IdeamResourceRegistry::get_property_link_type(StringName(p_object->get_class()), StringName(p_name));
        auto *arr_ed = memnew(IdeamLinkArrayEditorProperty);
        arr_ed->setup(expected_class);
        add_property_editor(p_name, arr_ed);
        return true;
    }

    return false;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

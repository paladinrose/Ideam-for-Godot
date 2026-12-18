#include "godot/controls/runtime_inspector.h"

#include "godot/controls/ideam_asset_picker.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/color_picker_button.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <godot_cpp/variant/vector4.hpp>
#include <godot_cpp/variant/vector4i.hpp>

#include <cmath>
#include <cstdint>

using namespace godot;

namespace ideam::godot_ext {

void RuntimeInspector::_bind_methods() {
    ClassDB::bind_method(D_METHOD("clear_inspector"), &RuntimeInspector::clear_inspector);
    ClassDB::bind_method(D_METHOD("inspect_object", "target", "undo_redo"), &RuntimeInspector::inspect_object, DEFVAL(Ref<IdeamUndoRedo>()));

    ADD_SIGNAL(MethodInfo("property_changed",
            PropertyInfo(Variant::STRING_NAME, "property_name"),
            PropertyInfo(Variant::NIL, "new_value")));

    ClassDB::bind_method(D_METHOD("_on_bool_toggled", "pressed", "prop_name"), &RuntimeInspector::_on_bool_toggled);
    ClassDB::bind_method(D_METHOD("_on_spinbox_value_changed", "value", "prop_name"), &RuntimeInspector::_on_spinbox_value_changed);
    ClassDB::bind_method(D_METHOD("_on_hex_text_submitted", "text", "prop_name"), &RuntimeInspector::_on_hex_text_submitted);
    ClassDB::bind_method(D_METHOD("_on_option_item_selected", "index", "prop_name", "btn"), &RuntimeInspector::_on_option_item_selected);
    ClassDB::bind_method(D_METHOD("_on_bitfield_toggled", "pressed", "prop_name", "bit_index", "current_mask"), &RuntimeInspector::_on_bitfield_toggled);
    ClassDB::bind_method(D_METHOD("_on_vector_component_changed", "value", "prop_name", "component", "current_vector"), &RuntimeInspector::_on_vector_component_changed);
    ClassDB::bind_method(D_METHOD("_on_color_changed", "color", "prop_name"), &RuntimeInspector::_on_color_changed);
    ClassDB::bind_method(D_METHOD("_on_packed_color_changed", "color", "prop_name"), &RuntimeInspector::_on_packed_color_changed);

    // Array Struct Mutators
    ClassDB::bind_method(D_METHOD("_on_array_element_added", "array_name", "schema"), &RuntimeInspector::_on_array_element_added);
    ClassDB::bind_method(D_METHOD("_on_array_element_removed", "array_name", "index"), &RuntimeInspector::_on_array_element_removed);

    // Resource picker handlers
    ClassDB::bind_method(D_METHOD("_on_resource_picker_pressed", "prop_name", "hint_string", "button"), &RuntimeInspector::_on_resource_picker_pressed);
    ClassDB::bind_method(D_METHOD("_on_asset_selected", "result", "hint_string", "button", "picker"), &RuntimeInspector::_on_asset_selected);
}

Variant RuntimeInspector::_get_cached_or_fallback(const StringName &p_prop_name, const Variant &p_fallback) const {
    const String prop_str(p_prop_name);
    if (!prop_str.contains("/")) {
        return cached_state.has(p_prop_name) ? cached_state[p_prop_name] : p_fallback;
    }

    const PackedStringArray parts = prop_str.split("/");
    if (parts.is_empty()) {
        return p_fallback;
    }

    const StringName root_name(parts[0]);
    if (!cached_state.has(root_name)) {
        return p_fallback;
    }

    Variant current = cached_state[root_name];
    for (int64_t i = 1; i < parts.size(); ++i) {
        const String &token = parts[i];
        if (current.get_type() == Variant::ARRAY) {
            const Array arr = current;
            const int64_t idx = token.to_int();
            if (idx >= 0 && idx < arr.size()) {
                current = arr[idx];
            } else {
                return p_fallback;
            }
        } else if (current.get_type() == Variant::DICTIONARY) {
            const Dictionary dict = current;
            if (dict.has(token)) {
                current = dict[token];
            } else {
                return p_fallback;
            }
        } else {
            return p_fallback;
        }
    }
    return (current.get_type() != Variant::NIL) ? current : p_fallback;
}

void RuntimeInspector::clear_inspector() {
    if (content == nullptr) {
        return;
    }

    for (int i = 0; i < content->get_child_count(); ++i) {
        Node *child = content->get_child(i);
        child->queue_free();
    }
}

void RuntimeInspector::build_inspector(const Array &p_properties, const Dictionary &p_state, Variant::Type p_resolved_t) {
    clear_inspector();

    if (content == nullptr) {
        content = memnew(VBoxContainer);
        content->set_h_size_flags(Control::SIZE_EXPAND_FILL);
        add_child(content);
    }

    current_t_type = p_resolved_t;
    cached_state = p_state.duplicate(true); // Cache state for deep mutations

    for (int64_t i = 0; i < p_properties.size(); ++i) {
        const Dictionary prop_def = p_properties[i];
        const StringName prop_name = prop_def["name"];

        const Variant current_val = p_state.has(prop_name) ? p_state[prop_name] : Variant();

        HBoxContainer *row = memnew(HBoxContainer);

        // For Array and Struct properties, push the label handling into the creator
        // to give it full structural width.
        bool is_structural = false;
        if (prop_def.has("type")) {
            const Variant type_val = prop_def["type"];
            if (type_val.get_type() == Variant::INT && static_cast<int>(type_val) == Variant::ARRAY) {
                is_structural = true;
            } else if (type_val.get_type() == Variant::STRING) {
                const String type_str = type_val;
                if (type_str == "Struct" || type_str == "Custom") {
                    is_structural = true;
                }
            }
        }

        if (is_structural) {
            Control *complex_control = _create_control_for_property(prop_def, current_val);
            if (complex_control) {
                complex_control->set_h_size_flags(Control::SIZE_EXPAND_FILL);
                row->add_child(complex_control);
            }
        } else {
            Label *label = memnew(Label);
            label->set_text(String(prop_name).capitalize());
            label->set_custom_minimum_size(Vector2(140.0f, 0.0f));
            row->add_child(label);

            Control *input_control = _create_control_for_property(prop_def, current_val);
            if (input_control) {
                input_control->set_h_size_flags(Control::SIZE_EXPAND_FILL);
                row->add_child(input_control);
            }
        }

        content->add_child(row);
    }
}

Control *RuntimeInspector::_create_control_for_property(const Dictionary &p_prop, const Variant &p_current_value) {
    const Variant type_val = p_prop["type"];
    Variant::Type actual_type = Variant::NIL;

    // Type Designation via String Interception
    if (type_val.get_type() == Variant::STRING) {
        const String type_str = type_val;
        if (type_str == "T") {
            actual_type = current_t_type;
        } else if (type_str == "Struct" || type_str == "Custom") {
            return _create_struct_edit(p_prop, p_current_value);
        } else {
            Label *error_lbl = memnew(Label);
            error_lbl->set_text(String("[Unsupported String Type: ") + type_str + "]");
            return error_lbl;
        }
    } else {
        actual_type = static_cast<Variant::Type>(static_cast<int>(type_val));
    }

    const int hint = p_prop.has("hint") ? static_cast<int>(p_prop["hint"]) : PROPERTY_HINT_NONE;
    const String hint_str = p_prop.has("hint_string") ? String(p_prop["hint_string"]) : "";

    switch (actual_type) {
        case Variant::BOOL:
            return _create_bool_edit(p_prop, p_current_value);
        case Variant::INT:
            if (hint == PROPERTY_HINT_ENUM) {
                return _create_enum_dropdown(p_prop, p_current_value);
            }
            if (hint == PROPERTY_HINT_FLAGS || hint_str.begins_with("bitfield:")) {
                return _create_bitfield_edit(p_prop, p_current_value);
            }
            if (hint_str == "packed_color") {
                return _create_packed_color_edit(p_prop, p_current_value);
            }
            return _create_spinbox(p_prop, p_current_value, false);
        case Variant::FLOAT:
            return _create_spinbox(p_prop, p_current_value, true);
        case Variant::VECTOR2:
            return _create_vector_edit(p_prop, p_current_value, 2, false);
        case Variant::VECTOR2I:
            return _create_vector_edit(p_prop, p_current_value, 2, true);
        case Variant::VECTOR3:
            return _create_vector_edit(p_prop, p_current_value, 3, false);
        case Variant::VECTOR3I:
            return _create_vector_edit(p_prop, p_current_value, 3, true);
        case Variant::VECTOR4:
            return _create_vector_edit(p_prop, p_current_value, 4, false);
        case Variant::VECTOR4I:
            return _create_vector_edit(p_prop, p_current_value, 4, true);
        case Variant::COLOR:
            return _create_color_edit(p_prop, p_current_value);
        case Variant::ARRAY:
            return _create_array_edit(p_prop, p_current_value);
        case Variant::OBJECT:
            if (hint == PROPERTY_HINT_RESOURCE_TYPE) {
                return _create_resource_picker(p_prop, p_current_value);
            }
            break;
        default:
            break;
    }

    Label *error_lbl = memnew(Label);
    error_lbl->set_text("[Unsupported DOD Type]");
    return error_lbl;
}

Control *RuntimeInspector::_create_bool_edit(const Dictionary &p_prop, const Variant &p_value) {
    CheckBox *cb = memnew(CheckBox);
    cb->set_text("Enabled");
    if (p_value.get_type() != Variant::NIL) {
        cb->set_pressed(static_cast<bool>(p_value));
    }
    const StringName prop_name = p_prop["name"];
    cb->connect("toggled", Callable(this, "_on_bool_toggled").bind(prop_name));
    return cb;
}

Control *RuntimeInspector::_create_spinbox(const Dictionary &p_prop, const Variant &p_value, bool p_is_float) {
    const StringName prop_name = p_prop["name"];
    const String hint_str = p_prop.has("hint_string") ? String(p_prop["hint_string"]) : "";
    const int64_t usage = p_prop.has("usage") ? static_cast<int64_t>(p_prop["usage"]) : 0;

    if (!p_is_float && p_value.get_type() == Variant::INT) {
        const int64_t raw_int = static_cast<int64_t>(p_value);
        if (raw_int > 999999999999LL || raw_int < -999999999999LL) {
            LineEdit *hex_edit = memnew(LineEdit);
            hex_edit->set_h_size_flags(Control::SIZE_EXPAND_FILL);
            hex_edit->set_text("0x" + String::num_uint64(static_cast<uint64_t>(raw_int), 16));
            if ((usage & PROPERTY_USAGE_READ_ONLY) != 0) {
                hex_edit->set_editable(false);
            } else {
                hex_edit->connect("text_submitted", Callable(this, "_on_hex_text_submitted").bind(prop_name));
            }
            return hex_edit;
        }
    }

    HBoxContainer *container = memnew(HBoxContainer);

    SpinBox *spinbox = memnew(SpinBox);
    spinbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    spinbox->set_step(p_is_float ? 0.001 : 1.0);
    spinbox->set_allow_greater(true);
    spinbox->set_allow_lesser(true);

    if (p_value.get_type() != Variant::NIL) {
        spinbox->set_value(static_cast<double>(p_value));
    }

    if (hint_str.begins_with("suffix:")) {
        spinbox->set_suffix(" " + hint_str.trim_prefix("suffix:"));
    }

    spinbox->connect("value_changed", Callable(this, "_on_spinbox_value_changed").bind(prop_name));
    container->add_child(spinbox);

    if (!p_is_float && hint_str.contains("hex")) {
        LineEdit *hex_view = memnew(LineEdit);
        hex_view->set_custom_minimum_size(Vector2(80.0f, 0.0f));
        const uint64_t val = (p_value.get_type() != Variant::NIL) ? static_cast<uint64_t>(p_value) : 0ULL;
        hex_view->set_text("0x" + String::num_uint64(val, 16));
        hex_view->connect("text_submitted", Callable(this, "_on_hex_text_submitted").bind(prop_name));
        container->add_child(hex_view);
    }

    if (p_is_float && hint_str.contains("f64")) {
        Label *f64_tag = memnew(Label);
        f64_tag->set_text("[f64]");
        f64_tag->set_modulate(Color(0.5f, 0.8f, 1.0f));
        container->add_child(f64_tag);
    }

    return container;
}

Control *RuntimeInspector::_create_enum_dropdown(const Dictionary &p_prop, const Variant &p_value) {
    OptionButton *ob = memnew(OptionButton);
    if (p_prop.has("hint_string")) {
        const String hint_str = p_prop["hint_string"];
        const PackedStringArray options = hint_str.split(",");
        for (int64_t i = 0; i < options.size(); ++i) {
            const String option = options[i];
            if (option.contains(":")) {
                const PackedStringArray parts = option.split(":");
                ob->add_item(parts[0], static_cast<int32_t>(parts[1].to_int()));
            } else {
                ob->add_item(option, static_cast<int32_t>(i));
            }
        }
    }

    if (p_value.get_type() != Variant::NIL) {
        const int target_id = static_cast<int>(p_value);
        const int item_idx = ob->get_item_index(target_id);
        if (item_idx != -1) {
            ob->select(item_idx);
        }
    }

    const StringName prop_name = p_prop["name"];
    // Bind the OptionButton pointer so the callback can extract the true ID
    ob->connect("item_selected", Callable(this, "_on_option_item_selected").bind(prop_name, ob));
    return ob;
}

Control *RuntimeInspector::_create_bitfield_edit(const Dictionary &p_prop, const Variant &p_value) {
    HBoxContainer *hbox = memnew(HBoxContainer);
    const StringName prop_name = p_prop["name"];
    const int current_mask = (p_value.get_type() != Variant::NIL) ? static_cast<int>(p_value) : 0;

    int bit_count = 8;
    const String hint_str = p_prop.has("hint_string") ? String(p_prop["hint_string"]) : "";
    if (hint_str.begins_with("bitfield:")) {
        bit_count = static_cast<int>(hint_str.trim_prefix("bitfield:").to_int());
    } else if (p_prop.has("hint") && static_cast<int>(p_prop["hint"]) == PROPERTY_HINT_FLAGS) {
        const PackedStringArray flags = hint_str.split(",");
        bit_count = static_cast<int>(flags.size());
    }

    for (int i = 0; i < bit_count; ++i) {
        CheckBox *cb = memnew(CheckBox);
        cb->set_tooltip_text(String("Bit ") + String::num_int64(i));
        cb->set_pressed((current_mask & (1 << i)) != 0);
        cb->connect("toggled", Callable(this, "_on_bitfield_toggled").bind(prop_name, i, current_mask));
        hbox->add_child(cb);
    }
    return hbox;
}

Control *RuntimeInspector::_create_vector_edit(const Dictionary &p_prop, const Variant &p_value, int p_dimensions, bool p_is_integer) {
    HBoxContainer *hbox = memnew(HBoxContainer);
    const StringName prop_name = p_prop["name"];
    const String hint_str = p_prop.has("hint_string") ? String(p_prop["hint_string"]) : "";

    Variant current_vec = p_value;
    if (current_vec.get_type() == Variant::NIL) {
        if (p_is_integer) {
            if (p_dimensions == 2) {
                current_vec = Variant(Vector2i(0, 0));
            } else if (p_dimensions == 3) {
                current_vec = Variant(Vector3i(0, 0, 0));
            } else {
                current_vec = Variant(Vector4i(0, 0, 0, 0));
            }
        } else {
            if (p_dimensions == 2) {
                current_vec = Variant(Vector2(0.0f, 0.0f));
            } else if (p_dimensions == 3) {
                current_vec = Variant(Vector3(0.0f, 0.0f, 0.0f));
            } else {
                current_vec = Variant(Vector4(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }
    }

    const bool is_simd = hint_str.contains("simd");
    const char *cartesian_axes[] = { "X", "Y", "Z", "W" };
    const char *simd_lanes[] = { "L0", "L1", "L2", "L3" };
    const char **labels = is_simd ? simd_lanes : cartesian_axes;

    for (int i = 0; i < p_dimensions; ++i) {
        SpinBox *comp_spin = memnew(SpinBox);
        comp_spin->set_step(p_is_integer ? 1.0 : 0.001);
        comp_spin->set_allow_greater(true);
        comp_spin->set_allow_lesser(true);
        comp_spin->set_prefix(String(labels[i]) + ": ");
        comp_spin->set_h_size_flags(Control::SIZE_EXPAND_FILL);

        const Variant::Type vec_type = current_vec.get_type();
        if (vec_type == Variant::VECTOR2I) {
            comp_spin->set_value(static_cast<double>(static_cast<Vector2i>(current_vec)[i]));
        } else if (vec_type == Variant::VECTOR3I) {
            comp_spin->set_value(static_cast<double>(static_cast<Vector3i>(current_vec)[i]));
        } else if (vec_type == Variant::VECTOR4I) {
            comp_spin->set_value(static_cast<double>(static_cast<Vector4i>(current_vec)[i]));
        } else if (p_dimensions == 2) {
            comp_spin->set_value(static_cast<double>(static_cast<Vector2>(current_vec)[i]));
        } else if (p_dimensions == 3) {
            comp_spin->set_value(static_cast<double>(static_cast<Vector3>(current_vec)[i]));
        } else if (p_dimensions == 4) {
            comp_spin->set_value(static_cast<double>(static_cast<Vector4>(current_vec)[i]));
        }

        comp_spin->connect("value_changed", Callable(this, "_on_vector_component_changed").bind(prop_name, i, current_vec));
        hbox->add_child(comp_spin);
    }
    return hbox;
}

Control *RuntimeInspector::_create_color_edit(const Dictionary &p_prop, const Variant &p_value) {
    ColorPickerButton *cp = memnew(ColorPickerButton);
    if (p_value.get_type() != Variant::NIL) {
        cp->set_pick_color(static_cast<Color>(p_value));
    } else {
        cp->set_pick_color(Color(1.0f, 1.0f, 1.0f, 1.0f));
    }
    const StringName prop_name = p_prop["name"];
    cp->connect("color_changed", Callable(this, "_on_color_changed").bind(prop_name));
    return cp;
}

Control *RuntimeInspector::_create_packed_color_edit(const Dictionary &p_prop, const Variant &p_value) {
    ColorPickerButton *cp = memnew(ColorPickerButton);
    const uint32_t packed_hex = (p_value.get_type() != Variant::NIL) ? static_cast<uint32_t>(static_cast<int>(p_value)) : 0xFFFFFFFFu;

    const float r = static_cast<float>((packed_hex >> 24) & 0xFFu) / 255.0f;
    const float g = static_cast<float>((packed_hex >> 16) & 0xFFu) / 255.0f;
    const float b = static_cast<float>((packed_hex >> 8) & 0xFFu) / 255.0f;
    const float a = static_cast<float>(packed_hex & 0xFFu) / 255.0f;

    cp->set_pick_color(Color(r, g, b, a));

    const StringName prop_name = p_prop["name"];
    cp->connect("color_changed", Callable(this, "_on_packed_color_changed").bind(prop_name));
    return cp;
}

Control *RuntimeInspector::_create_resource_picker(const Dictionary &p_prop, const Variant &p_value) {
    Button *pick_btn = memnew(Button);
    const StringName prop_name = p_prop["name"];
    const String hint_str = p_prop.has("hint_string") ? String(p_prop["hint_string"]) : "";

    // Set button label based on currently loaded resource or schema type
    if (p_value.get_type() == Variant::OBJECT) {
        Object *obj = p_value.operator Object *();
        Ref<Resource> res = Object::cast_to<Resource>(obj);
        if (res.is_valid() && !res->get_path().is_empty()) {
            pick_btn->set_text(res->get_path().get_file());
            pick_btn->set_tooltip_text(res->get_path());
        } else if (Object::cast_to<Image>(obj)) {
            Ref<Image> img = Object::cast_to<Image>(obj);
            pick_btn->set_text(vformat("[Image %dx%d]", img->get_width(), img->get_height()));
        } else {
            pick_btn->set_text("[Resource Loaded]");
        }
    } else {
        pick_btn->set_text(hint_str.is_empty() ? "[Assign Resource]" : vformat("[Assign %s]", hint_str));
    }

    pick_btn->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    pick_btn->connect("pressed", Callable(this, "_on_resource_picker_pressed").bind(prop_name, hint_str, pick_btn));

    return pick_btn;
}

Control *RuntimeInspector::_create_struct_edit(const Dictionary &p_prop, const Variant &p_value) {
    VBoxContainer *struct_vbox = memnew(VBoxContainer);
    const StringName base_prop_name = p_prop["name"];

    Label *title_lbl = memnew(Label);
    title_lbl->set_text(String(base_prop_name).capitalize() + " (Struct)");
    title_lbl->set_modulate(Color(0.8f, 0.8f, 0.8f));
    struct_vbox->add_child(title_lbl);

    if (!p_prop.has("struct_properties")) {
        Label *error_lbl = memnew(Label);
        error_lbl->set_text("[Missing struct_properties schema]");
        struct_vbox->add_child(error_lbl);
        return struct_vbox;
    }

    const Array struct_schema = p_prop["struct_properties"];
    Dictionary struct_val;
    if (p_value.get_type() == Variant::DICTIONARY) {
        struct_val = p_value;
    }

    MarginContainer *margin = memnew(MarginContainer);
    margin->add_theme_constant_override("margin_left", 15);
    VBoxContainer *fields_vbox = memnew(VBoxContainer);

    for (int64_t j = 0; j < struct_schema.size(); ++j) {
        const Dictionary sub_prop = struct_schema[j];
        const String sub_name = sub_prop["name"];

        Dictionary path_prop = sub_prop.duplicate();
        path_prop["name"] = String(base_prop_name) + "/" + sub_name;

        const Variant sub_val = struct_val.has(sub_name) ? struct_val[sub_name] : Variant();

        HBoxContainer *row = memnew(HBoxContainer);
        Label *label = memnew(Label);
        label->set_text(sub_name.capitalize());
        label->set_custom_minimum_size(Vector2(120.0f, 0.0f));
        row->add_child(label);

        Control *input_control = _create_control_for_property(path_prop, sub_val);
        if (input_control) {
            input_control->set_h_size_flags(Control::SIZE_EXPAND_FILL);
            row->add_child(input_control);
        }
        fields_vbox->add_child(row);
    }

    margin->add_child(fields_vbox);
    struct_vbox->add_child(margin);

    return struct_vbox;
}

Control *RuntimeInspector::_create_array_edit(const Dictionary &p_prop, const Variant &p_value) {
    VBoxContainer *vbox = memnew(VBoxContainer);
    const StringName base_prop_name = p_prop["name"];

    Label *title_lbl = memnew(Label);
    title_lbl->set_text(String(base_prop_name).capitalize() + " (Array)");
    title_lbl->set_modulate(Color(0.8f, 0.8f, 0.8f));
    vbox->add_child(title_lbl);

    if (p_prop.has("struct_properties")) {
        const Array struct_schema = p_prop["struct_properties"];
        const Array current_array = (p_value.get_type() == Variant::ARRAY) ? static_cast<Array>(p_value) : Array();

        for (int64_t i = 0; i < current_array.size(); ++i) {
            VBoxContainer *element_vbox = memnew(VBoxContainer);

            HSeparator *sep = memnew(HSeparator);
            element_vbox->add_child(sep);

            HBoxContainer *header = memnew(HBoxContainer);
            Label *idx_lbl = memnew(Label);
            idx_lbl->set_text(String("Element ") + String::num_int64(i));
            idx_lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
            header->add_child(idx_lbl);

            Button *remove_btn = memnew(Button);
            remove_btn->set_text("X");
            remove_btn->connect("pressed", Callable(this, "_on_array_element_removed").bind(base_prop_name, static_cast<int>(i)));
            header->add_child(remove_btn);

            element_vbox->add_child(header);

            Dictionary element_val;
            if (current_array[i].get_type() == Variant::DICTIONARY) {
                element_val = current_array[i];
            }

            Dictionary pseudo_struct_prop;
            pseudo_struct_prop["name"] = String(base_prop_name) + "/" + String::num_int64(i);
            pseudo_struct_prop["struct_properties"] = struct_schema;

            Control *struct_control = _create_struct_edit(pseudo_struct_prop, element_val);
            if (struct_control) {
                // Strip the redundant title generated by _create_struct_edit
                Node *struct_title = struct_control->get_child(0);
                if (struct_title) {
                    struct_title->queue_free();
                }
                element_vbox->add_child(struct_control);
            }

            MarginContainer *margin = memnew(MarginContainer);
            margin->add_theme_constant_override("margin_left", 15);
            margin->add_child(element_vbox);
            vbox->add_child(margin);
        }

        Button *add_btn = memnew(Button);
        add_btn->set_text("Add Element");
        add_btn->connect("pressed", Callable(this, "_on_array_element_added").bind(base_prop_name, struct_schema));
        vbox->add_child(add_btn);
    } else {
        Button *add_btn = memnew(Button);
        add_btn->set_text("Edit Array...");
        vbox->add_child(add_btn);
    }

    return vbox;
}

// --- Signal Interceptors ---

void RuntimeInspector::_on_array_element_added(const StringName &p_array_name, const Array &p_schema) {
    (void)p_schema;
    Array arr;
    if (cached_state.has(p_array_name) && cached_state[p_array_name].get_type() == Variant::ARRAY) {
        arr = static_cast<Array>(cached_state[p_array_name]).duplicate(true);
    }

    arr.push_back(Dictionary());

    cached_state[p_array_name] = arr;
    emit_signal("property_changed", p_array_name, arr);
}

void RuntimeInspector::_on_array_element_removed(const StringName &p_array_name, int p_index) {
    if (cached_state.has(p_array_name) && cached_state[p_array_name].get_type() == Variant::ARRAY) {
        Array arr = static_cast<Array>(cached_state[p_array_name]).duplicate(true);
        if (p_index >= 0 && p_index < arr.size()) {
            arr.remove_at(p_index);
            cached_state[p_array_name] = arr;
            emit_signal("property_changed", p_array_name, arr);
        }
    }
}

void RuntimeInspector::_on_bool_toggled(bool p_pressed, const StringName &p_prop_name) {
    _emit_property_changed(p_prop_name, p_pressed);
}

void RuntimeInspector::_on_spinbox_value_changed(double p_value, const StringName &p_prop_name) {
    _emit_property_changed(p_prop_name, p_value);
}

void RuntimeInspector::_on_hex_text_submitted(const String &p_text, const StringName &p_prop_name) {
    const String trimmed = p_text.strip_edges();
    uint64_t val = 0u;
    if (trimmed.begins_with("0x") || trimmed.begins_with("0X")) {
        const String clean_text = trimmed.substr(2);
        if (!clean_text.is_valid_hex_number(false)) {
            return;
        }
        val = static_cast<uint64_t>(clean_text.hex_to_int());
    } else if (trimmed.is_valid_int()) {
        val = static_cast<uint64_t>(trimmed.to_int());
    } else if (trimmed.is_valid_hex_number(false)) {
        val = static_cast<uint64_t>(trimmed.hex_to_int());
    } else {
        return;
    }
    _emit_property_changed(p_prop_name, static_cast<int64_t>(val));
}

void RuntimeInspector::_on_option_item_selected(int p_index, const StringName &p_prop_name, Object *p_btn) {
    OptionButton *ob = Object::cast_to<OptionButton>(p_btn);
    if (!ob) {
        return;
    }

    const int actual_id = ob->get_item_id(p_index);
    _emit_property_changed(p_prop_name, actual_id);
}

void RuntimeInspector::_on_bitfield_toggled(bool p_pressed, const StringName &p_prop_name, int p_bit_index, int p_current_mask) {
    const Variant latest = _get_cached_or_fallback(p_prop_name, p_current_mask);
    int new_mask = (latest.get_type() != Variant::NIL) ? static_cast<int>(latest) : p_current_mask;
    if (p_pressed) {
        new_mask |= (1 << p_bit_index);
    } else {
        new_mask &= ~(1 << p_bit_index);
    }
    _emit_property_changed(p_prop_name, new_mask);
}

void RuntimeInspector::_on_vector_component_changed(double p_value, const StringName &p_prop_name, int p_component, Variant p_current_vector) {
    Variant new_vec = _get_cached_or_fallback(p_prop_name, p_current_vector);
    if (new_vec.get_type() == Variant::NIL) {
        new_vec = p_current_vector;
    }

    const float fval = static_cast<float>(p_value);
    const int32_t ival = static_cast<int32_t>(std::llround(p_value));

    switch (new_vec.get_type()) {
        case Variant::VECTOR2: {
            Vector2 v = new_vec;
            v[p_component] = fval;
            new_vec = v;
            break;
        }
        case Variant::VECTOR2I: {
            Vector2i v = new_vec;
            v[p_component] = ival;
            new_vec = v;
            break;
        }
        case Variant::VECTOR3: {
            Vector3 v = new_vec;
            v[p_component] = fval;
            new_vec = v;
            break;
        }
        case Variant::VECTOR3I: {
            Vector3i v = new_vec;
            v[p_component] = ival;
            new_vec = v;
            break;
        }
        case Variant::VECTOR4: {
            Vector4 v = new_vec;
            v[p_component] = fval;
            new_vec = v;
            break;
        }
        case Variant::VECTOR4I: {
            Vector4i v = new_vec;
            v[p_component] = ival;
            new_vec = v;
            break;
        }
        default:
            break;
    }

    _emit_property_changed(p_prop_name, new_vec);
}

void RuntimeInspector::_on_color_changed(const Color &p_color, const StringName &p_prop_name) {
    _emit_property_changed(p_prop_name, p_color);
}

void RuntimeInspector::_on_packed_color_changed(const Color &p_color, const StringName &p_prop_name) {
    const uint32_t r = static_cast<uint32_t>(p_color.r * 255.0f) & 0xFFu;
    const uint32_t g = static_cast<uint32_t>(p_color.g * 255.0f) & 0xFFu;
    const uint32_t b = static_cast<uint32_t>(p_color.b * 255.0f) & 0xFFu;
    const uint32_t a = static_cast<uint32_t>(p_color.a * 255.0f) & 0xFFu;

    const uint32_t packed_hex = (r << 24) | (g << 16) | (b << 8) | a;
    _emit_property_changed(p_prop_name, static_cast<int64_t>(packed_hex));
}

void RuntimeInspector::_on_resource_picker_pressed(const StringName &p_prop_name, const String &p_hint_string, Button *p_button) {
    _show_asset_picker(p_prop_name, p_hint_string, p_button);
}

void RuntimeInspector::_show_asset_picker(const StringName &p_prop_name, const String &p_hint_string, Button *p_button) {
    IdeamAssetPicker *picker = memnew(IdeamAssetPicker);
    picker->configure_for_resource_type(StringName(p_hint_string), p_prop_name);
    picker->set_enabled_sources(IdeamAssetPicker::SOURCE_ALL);
    picker->set_selection_mode(IdeamAssetPicker::SELECT_SINGLE_ASSET);

    picker->connect("asset_selected", Callable(this, "_on_asset_selected").bind(p_hint_string, p_button, picker));
    picker->connect("close_requested", Callable(picker, "queue_free"));
    picker->connect("canceled", Callable(picker, "queue_free"));

    add_child(picker);
    picker->open_picker();
}

void RuntimeInspector::_on_asset_selected(const Dictionary &p_result, const String &p_hint_string, Button *p_button, Object *p_picker) {
    const StringName prop_name = p_result.get("context_tag", StringName());
    const String path = p_result.get("path", String());
    Variant loaded_val;

    const Variant direct_res = p_result.get("resource", Variant());
    if (direct_res.get_type() == Variant::OBJECT && direct_res.operator Object *() != nullptr) {
        if (p_hint_string == "Image") {
            if (auto *tex = Object::cast_to<Texture2D>(direct_res.operator Object *())) {
                loaded_val = tex->get_image();
            } else {
                loaded_val = direct_res;
            }
        } else {
            loaded_val = direct_res;
        }
    } else if (!path.is_empty()) {
        if (p_hint_string == "Image") {
            Ref<Image> img = Image::load_from_file(path);
            if (img.is_valid() && !img->is_empty()) {
                loaded_val = img;
            } else {
                Ref<Resource> res = ResourceLoader::get_singleton()->load(path);
                if (res.is_valid()) {
                    Ref<Texture2D> tex = Object::cast_to<Texture2D>(res.ptr());
                    if (tex.is_valid()) {
                        loaded_val = tex->get_image();
                    } else {
                        loaded_val = res;
                    }
                }
            }
        } else {
            loaded_val = ResourceLoader::get_singleton()->load(path);
        }
    }

    if (loaded_val.get_type() != Variant::NIL && loaded_val.operator Object *() != nullptr) {
        if (p_button) {
            String display_label = path.is_empty() ? String() : path.get_file();
            if (display_label.is_empty()) {
                if (auto *res = Object::cast_to<Resource>(loaded_val.operator Object *())) {
                    display_label = res->get_name().is_empty() ? res->get_class() : res->get_name();
                }
            }
            p_button->set_text(display_label);
            p_button->set_tooltip_text(path.is_empty() ? display_label : path);
        }
        _emit_property_changed(prop_name, loaded_val);
    } else {
        UtilityFunctions::printerr(vformat("[RuntimeInspector] Failed to load resource from: %s", path));
    }

    if (auto *picker_node = Object::cast_to<Node>(p_picker)) {
        picker_node->queue_free();
    }
}

void RuntimeInspector::_emit_property_changed(const StringName &p_prop_name, const Variant &p_value) {
    const String prop_str = p_prop_name;

    // Path Resolution: Intercept nested struct/array updates via dynamic token parsing
    if (prop_str.contains("/")) {
        const PackedStringArray parts = prop_str.split("/");
        if (parts.size() < 2) {
            return;
        }

        const StringName root_name = parts[0];
        if (!cached_state.has(root_name)) {
            return;
        }

        const Variant current_node = cached_state[root_name].duplicate(true);
        Array node_chain;
        node_chain.push_back(current_node);

        // Traverse down the hierarchy, pushing copies onto the stack
        for (int64_t i = 1; i < parts.size() - 1; ++i) {
            const Variant parent = node_chain[i - 1];
            const String token = parts[i];

            if (parent.get_type() == Variant::ARRAY) {
                const Array arr = parent;
                const int64_t idx = token.to_int();
                if (idx >= 0 && idx < arr.size()) {
                    node_chain.push_back(arr[idx].duplicate(true));
                } else {
                    return;
                }
            } else if (parent.get_type() == Variant::DICTIONARY) {
                const Dictionary dict = parent;
                if (dict.has(token)) {
                    node_chain.push_back(dict[token].duplicate(true));
                } else {
                    node_chain.push_back(Dictionary());
                }
            } else {
                return;
            }
        }

        // Apply mutation to the leaf
        Variant leaf = node_chain[node_chain.size() - 1];
        const String leaf_token = parts[parts.size() - 1];

        if (leaf.get_type() == Variant::ARRAY) {
            Array arr = leaf;
            const int64_t idx = leaf_token.to_int();
            if (idx >= 0 && idx < arr.size()) {
                arr[idx] = p_value;
            }
            leaf = arr;
        } else if (leaf.get_type() == Variant::DICTIONARY) {
            Dictionary dict = leaf;
            dict[leaf_token] = p_value;
            leaf = dict;
        } else {
            Dictionary dict;
            dict[leaf_token] = p_value;
            leaf = dict;
        }

        // Reconstruct the chain from leaf to root
        Variant mutated_child = leaf;
        for (int64_t i = node_chain.size() - 2; i >= 0; --i) {
            Variant parent = node_chain[i];
            const String token = parts[i + 1];

            if (parent.get_type() == Variant::ARRAY) {
                Array arr = parent;
                arr[token.to_int()] = mutated_child;
                parent = arr;
            } else if (parent.get_type() == Variant::DICTIONARY) {
                Dictionary dict = parent;
                dict[token] = mutated_child;
                parent = dict;
            }
            mutated_child = parent;
        }

        cached_state[root_name] = mutated_child;
        emit_signal("property_changed", root_name, mutated_child);
        return;
    }

    // Live Object/Node mutation bridge (VR Editor & Runtime Undo/Redo)
    if (inspected_object_id_.is_valid()) {
        if (Object *target = ObjectDB::get_instance(inspected_object_id_)) {
            const Variant old_val = target->get(p_prop_name);
            if (undo_redo_.is_valid()) {
                undo_redo_->create_action(String("Edit ") + String(p_prop_name));
                undo_redo_->add_do_property(target, p_prop_name, p_value);
                undo_redo_->add_undo_property(target, p_prop_name, old_val);
                undo_redo_->commit_action();
            } else {
                target->set(p_prop_name, p_value);
            }
        }
    }

    // Standard flat property routing
    cached_state[p_prop_name] = p_value;
    emit_signal("property_changed", p_prop_name, p_value);
}

void RuntimeInspector::inspect_object(Object *p_target, const Ref<IdeamUndoRedo> &p_undo_redo) {
    undo_redo_ = p_undo_redo;
    if (!p_target) {
        inspected_object_id_ = ObjectID();
        clear_inspector();
        return;
    }

    inspected_object_id_ = ObjectID(p_target->get_instance_id());
    const TypedArray<Dictionary> raw_props = p_target->get_property_list();
    Array filtered_props;
    Dictionary state;

    for (int64_t i = 0; i < raw_props.size(); ++i) {
        const Dictionary p = raw_props[i];
        const int64_t usage = p.has("usage") ? static_cast<int64_t>(p["usage"]) : 0;
        if ((usage & PROPERTY_USAGE_EDITOR) == 0) {
            continue;
        }
        if ((usage & (PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP)) != 0) {
            continue;
        }

        const String name = p.has("name") ? String(p["name"]) : String();
        if (name.is_empty() || name == "script" || name.begins_with("_") || name.begins_with("metadata/_")) {
            continue;
        }

        const int64_t vtype = p.has("type") ? static_cast<int64_t>(p["type"]) : Variant::NIL;
        if (vtype == Variant::NIL) {
            continue;
        }

        filtered_props.push_back(p);
        state[StringName(name)] = p_target->get(StringName(name));
    }

    build_inspector(filtered_props, state, Variant::NIL);
}

} // namespace ideam::godot_ext

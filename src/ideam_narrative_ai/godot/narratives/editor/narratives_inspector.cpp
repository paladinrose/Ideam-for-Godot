#include "godot/narratives/editor/narratives_inspector.h"

#ifdef TOOLS_ENABLED

#include "godot/narratives/ideam_narratives_plugin.h"
#include "godot/narratives/ui/narratives_composer.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

// ============================================================================
// NarremeTagListEditorProperty
// ============================================================================

void NarremeTagListEditorProperty::_bind_methods() {
    using namespace godot;
    ClassDB::bind_method(D_METHOD("_on_add_existing_pressed"), &NarremeTagListEditorProperty::_on_add_existing_pressed);
    ClassDB::bind_method(D_METHOD("_on_create_new_pressed"), &NarremeTagListEditorProperty::_on_create_new_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_title_submitted", "text"), &NarremeTagListEditorProperty::_on_new_title_submitted);
    ClassDB::bind_method(D_METHOD("_on_remove_id_pressed", "id"), &NarremeTagListEditorProperty::_on_remove_id_pressed);
    ClassDB::bind_method(D_METHOD("_on_create_metadata_pressed"), &NarremeTagListEditorProperty::_on_create_metadata_pressed);
    ClassDB::bind_method(D_METHOD("_on_source_changed"), &NarremeTagListEditorProperty::_on_source_changed);
}

void NarremeTagListEditorProperty::_notification(int p_what) {
    if (p_what == NOTIFICATION_EXIT_TREE) {
        _disconnect_signal_listeners();
    }
}

void NarremeTagListEditorProperty::setup(bool p_is_groups) {
    is_groups_ = p_is_groups;
    set_clip_contents(true);
    _build_ui();
}

void NarremeTagListEditorProperty::_build_ui() {
    if (root_box_) return;

    root_box_ = memnew(godot::VBoxContainer);
    root_box_->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    root_box_->add_theme_constant_override("separation", 4);
    add_child(root_box_);
    set_bottom_editor(root_box_);

    tags_box_ = memnew(godot::VBoxContainer);
    tags_box_->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    tags_box_->add_theme_constant_override("separation", 3);
    root_box_->add_child(tags_box_);

    no_metadata_row_ = memnew(godot::HBoxContainer);
    no_metadata_row_->add_theme_constant_override("separation", 6);
    root_box_->add_child(no_metadata_row_);

    no_metadata_label_ = memnew(godot::Label);
    no_metadata_label_->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    no_metadata_label_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    no_metadata_label_->add_theme_color_override("font_color", godot::Color(0.82f, 0.78f, 0.60f));
    no_metadata_label_->set_text("Assign a NarrativeMetadataResource to manage by title.");
    no_metadata_row_->add_child(no_metadata_label_);

    create_metadata_btn_ = memnew(godot::Button);
    create_metadata_btn_->set_text("Create Metadata");
    create_metadata_btn_->connect("pressed", godot::Callable(this, "_on_create_metadata_pressed"));
    no_metadata_row_->add_child(create_metadata_btn_);

    picker_row_ = memnew(godot::HBoxContainer);
    picker_row_->add_theme_constant_override("separation", 4);
    root_box_->add_child(picker_row_);

    existing_dropdown_ = memnew(godot::OptionButton);
    existing_dropdown_->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    picker_row_->add_child(existing_dropdown_);

    add_existing_btn_ = memnew(godot::Button);
    add_existing_btn_->set_text("Add");
    add_existing_btn_->connect("pressed", godot::Callable(this, "_on_add_existing_pressed"));
    picker_row_->add_child(add_existing_btn_);

    create_row_ = memnew(godot::HBoxContainer);
    create_row_->add_theme_constant_override("separation", 4);
    root_box_->add_child(create_row_);

    new_title_edit_ = memnew(godot::LineEdit);
    new_title_edit_->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    new_title_edit_->set_placeholder(is_groups_ ? "New narrative group title..." : "New trait title...");
    new_title_edit_->connect("text_submitted", godot::Callable(this, "_on_new_title_submitted"));
    create_row_->add_child(new_title_edit_);

    create_btn_ = memnew(godot::Button);
    create_btn_->set_text("+ Create & Add");
    create_btn_->connect("pressed", godot::Callable(this, "_on_create_new_pressed"));
    create_row_->add_child(create_btn_);
}

void NarremeTagListEditorProperty::_disconnect_signal_listeners() {
    const godot::Callable cb(this, "_on_source_changed");
    if (!bound_narreme_id_.is_null()) {
        if (godot::Object *obj = godot::ObjectDB::get_instance(bound_narreme_id_)) {
            if (obj->is_connected("changed", cb)) {
                obj->disconnect("changed", cb);
            }
        }
        bound_narreme_id_ = godot::ObjectID();
    }
    if (bound_metadata_.is_valid()) {
        if (bound_metadata_->is_connected("changed", cb)) {
            bound_metadata_->disconnect("changed", cb);
        }
        bound_metadata_.unref();
    }
}

void NarremeTagListEditorProperty::_sync_signal_listeners(Narreme *p_narreme) {
    const godot::Callable cb(this, "_on_source_changed");
    const godot::ObjectID target_id = p_narreme ? godot::ObjectID(p_narreme->get_instance_id()) : godot::ObjectID();

    if (bound_narreme_id_ != target_id) {
        if (!bound_narreme_id_.is_null()) {
            if (godot::Object *prev = godot::ObjectDB::get_instance(bound_narreme_id_)) {
                if (prev->is_connected("changed", cb)) {
                    prev->disconnect("changed", cb);
                }
            }
        }
        bound_narreme_id_ = target_id;
        if (p_narreme && !p_narreme->is_connected("changed", cb)) {
            p_narreme->connect("changed", cb, godot::Object::CONNECT_DEFERRED);
        }
    }

    const godot::Ref<NarrativeMetadataResource> next_meta =
        p_narreme ? p_narreme->get_metadata() : godot::Ref<NarrativeMetadataResource>();
    if (bound_metadata_ != next_meta) {
        if (bound_metadata_.is_valid() && bound_metadata_->is_connected("changed", cb)) {
            bound_metadata_->disconnect("changed", cb);
        }
        bound_metadata_ = next_meta;
        if (bound_metadata_.is_valid() && !bound_metadata_->is_connected("changed", cb)) {
            bound_metadata_->connect("changed", cb, godot::Object::CONNECT_DEFERRED);
        }
    }
}

godot::PackedInt32Array NarremeTagListEditorProperty::_read_current_ids() {
    godot::Object *obj = get_edited_object();
    if (!obj) return godot::PackedInt32Array();
    const godot::Variant val = obj->get(get_edited_property());
    if (val.get_type() == godot::Variant::PACKED_INT32_ARRAY) {
        return val;
    }
    return godot::PackedInt32Array();
}

void NarremeTagListEditorProperty::_commit_ids(const godot::PackedInt32Array &p_ids) {
    updating_ = true;
    emit_changed(get_edited_property(), p_ids);
    updating_ = false;
    _update_property();
}

void NarremeTagListEditorProperty::_update_property() {
    if (updating_) return;
    _build_ui();

    updating_ = true;
    Narreme *narreme = godot::Object::cast_to<Narreme>(get_edited_object());
    _sync_signal_listeners(narreme);

    while (tags_box_->get_child_count() > 0) {
        godot::Node *child = tags_box_->get_child(0);
        tags_box_->remove_child(child);
        child->queue_free();
    }

    const godot::PackedInt32Array ids = _read_current_ids();
    for (int64_t i = 0; i < ids.size(); ++i) {
        const int32_t id = ids[i];
        godot::HBoxContainer *row = memnew(godot::HBoxContainer);
        row->add_theme_constant_override("separation", 6);
        tags_box_->add_child(row);

        godot::String label_text;
        bool resolved = false;
        if (bound_metadata_.is_valid()) {
            const godot::String title = is_groups_
                ? bound_metadata_->get_group_title(id)
                : bound_metadata_->get_trait_title(id);
            if (!title.is_empty()) {
                label_text = title + godot::String("  (#") + godot::String::num_int64(id) + godot::String(")");
                resolved   = true;
            }
        }
        if (!resolved) {
            label_text = godot::String("#") + godot::String::num_int64(id) + godot::String(" (unmapped)");
        }

        godot::Label *lbl = memnew(godot::Label);
        lbl->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        lbl->set_text(label_text);
        if (!resolved) {
            lbl->add_theme_color_override("font_color", godot::Color(0.85f, 0.58f, 0.45f));
        }
        row->add_child(lbl);

        godot::Button *remove_btn = memnew(godot::Button);
        remove_btn->set_text("x");
        remove_btn->set_tooltip_text("Remove");
        remove_btn->connect("pressed", godot::Callable(this, "_on_remove_id_pressed").bind(id));
        row->add_child(remove_btn);
    }

    if (ids.is_empty()) {
        godot::Label *empty_lbl = memnew(godot::Label);
        empty_lbl->set_text(is_groups_ ? "(No narrative groups assigned)" : "(No traits assigned)");
        empty_lbl->add_theme_color_override("font_color", godot::Color(0.62f, 0.65f, 0.72f));
        tags_box_->add_child(empty_lbl);
    }

    const bool has_meta = bound_metadata_.is_valid();
    no_metadata_row_->set_visible(!has_meta);
    picker_row_->set_visible(has_meta);
    create_row_->set_visible(has_meta);

    if (has_meta) {
        existing_dropdown_->clear();
        const godot::PackedInt32Array all_ids = is_groups_
            ? bound_metadata_->get_all_group_ids()
            : bound_metadata_->get_all_trait_ids();

        for (int64_t i = 0; i < all_ids.size(); ++i) {
            const int32_t candidate_id = all_ids[i];
            bool already_assigned      = false;
            for (int64_t j = 0; j < ids.size(); ++j) {
                if (ids[j] == candidate_id) {
                    already_assigned = true;
                    break;
                }
            }
            if (already_assigned) continue;
            const godot::String title = is_groups_
                ? bound_metadata_->get_group_title(candidate_id)
                : bound_metadata_->get_trait_title(candidate_id);
            existing_dropdown_->add_item(title, candidate_id);
        }

        const bool any_available = existing_dropdown_->get_item_count() > 0;
        existing_dropdown_->set_disabled(!any_available);
        add_existing_btn_->set_disabled(!any_available);
        if (!any_available) {
            existing_dropdown_->add_item(
                is_groups_ ? "(All groups assigned or table empty)" : "(All traits assigned or table empty)",
                -1
            );
            existing_dropdown_->set_disabled(true);
        }
    }

    updating_ = false;
}

void NarremeTagListEditorProperty::_on_add_existing_pressed() {
    if (!existing_dropdown_ || existing_dropdown_->get_item_count() == 0) return;
    const int32_t selected_id = existing_dropdown_->get_selected_id();
    if (selected_id < 0) return;

    godot::PackedInt32Array ids = _read_current_ids();
    for (int64_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == selected_id) return;
    }
    ids.append(selected_id);
    _commit_ids(ids);
}

void NarremeTagListEditorProperty::_on_create_new_pressed() {
    if (!new_title_edit_) return;
    _on_new_title_submitted(new_title_edit_->get_text());
}

void NarremeTagListEditorProperty::_on_new_title_submitted(const godot::String &p_text) {
    if (bound_metadata_.is_null()) return;
    const godot::String clean = p_text.strip_edges();
    if (clean.is_empty()) return;

    const int32_t id = is_groups_
        ? bound_metadata_->get_or_add_group(clean)
        : bound_metadata_->get_or_add_trait(clean);
    if (new_title_edit_) {
        new_title_edit_->clear();
    }
    if (id < 0) return;

    godot::PackedInt32Array ids = _read_current_ids();
    for (int64_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == id) {
            _update_property();
            return;
        }
    }
    ids.append(id);
    _commit_ids(ids);
}

void NarremeTagListEditorProperty::_on_remove_id_pressed(int32_t p_id) {
    godot::PackedInt32Array ids = _read_current_ids();
    godot::PackedInt32Array filtered;
    bool changed = false;
    for (int64_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == p_id) {
            changed = true;
            continue;
        }
        filtered.append(ids[i]);
    }
    if (changed) {
        _commit_ids(filtered);
    }
}

void NarremeTagListEditorProperty::_on_create_metadata_pressed() {
    Narreme *narreme = godot::Object::cast_to<Narreme>(get_edited_object());
    if (!narreme) return;
    godot::Ref<NarrativeMetadataResource> meta;
    meta.instantiate();
    updating_ = true;
    emit_changed("metadata", meta);
    updating_ = false;
    if (narreme->get_metadata().is_null()) {
        narreme->set_metadata(meta);
    }
    _update_property();
}

void NarremeTagListEditorProperty::_on_source_changed() {
    if (!updating_ && is_inside_tree()) {
        _update_property();
    }
}

// ============================================================================
// NarrativesInspector
// ============================================================================

void NarrativesInspector::_bind_methods() {
    using namespace godot;
    ClassDB::bind_method(D_METHOD("_on_open_in_composer_pressed"), &NarrativesInspector::_on_open_in_composer_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &NarrativesInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *NarrativesInspector::get_undo_redo() const {
    return IdeamNarrativesPlugin::get_static_undo_redo();
}

bool NarrativesInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) return false;
    return godot::Object::cast_to<Narreme>(p_object) != nullptr ||
           godot::Object::cast_to<NarrativeMetadataResource>(p_object) != nullptr ||
           godot::Object::cast_to<Relationship>(p_object) != nullptr ||
           godot::Object::cast_to<GameplayConditionBase>(p_object) != nullptr ||
           godot::Object::cast_to<Plot_Event>(p_object) != nullptr;
}

void NarrativesInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) return;

    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    godot::Ref<IdeamUndoRedo> ur = IdeamNarrativesPlugin::create_undo_redo_wrapper();
    if (auto *nar = godot::Object::cast_to<Narrative>(p_object)) {
        nar->propagate_undo_redo(ur);
    } else if (auto *narreme = godot::Object::cast_to<Narreme>(p_object)) {
        narreme->set_undo_redo(ur);
    } else if (auto *meta = godot::Object::cast_to<NarrativeMetadataResource>(p_object)) {
        meta->set_undo_redo(ur);
    } else if (auto *rel = godot::Object::cast_to<Relationship>(p_object)) {
        rel->set_undo_redo(ur);
    } else if (auto *inc_cond = godot::Object::cast_to<Incident_Condition>(p_object)) {
        inc_cond->set_undo_redo(ur);
    } else if (auto *gp_cond = godot::Object::cast_to<GameplayConditionBase>(p_object)) {
        gp_cond->set_undo_redo(ur);
    } else if (auto *pe = godot::Object::cast_to<Plot_Event>(p_object)) {
        pe->set_undo_redo(ur);
    }

    current_object_id_ = godot::ObjectID(p_object->get_instance_id());

    godot::PanelContainer *panel = memnew(godot::PanelContainer);
    godot::Ref<godot::StyleBoxFlat> style;
    style.instantiate();
    style->set_bg_color(godot::Color(0.12f, 0.11f, 0.16f, 0.95f));
    style->set_border_color(godot::Color(0.46f, 0.36f, 0.64f, 0.85f));
    style->set_border_width_all(1);
    style->set_corner_radius_all(5);
    style->set_content_margin_all(8);
    panel->add_theme_stylebox_override("panel", style);
    domain_tool::stamp_ui_selector(panel, "narratives.inspector.header");

    godot::VBoxContainer *vbox = memnew(godot::VBoxContainer);
    vbox->add_theme_constant_override("separation", 4);
    panel->add_child(vbox);

    godot::HBoxContainer *top_row = memnew(godot::HBoxContainer);
    vbox->add_child(top_row);

    godot::Label *title_lbl = memnew(godot::Label);
    title_lbl->set_text("IdeamNarratives — Narreme & Semantics Inspector");
    title_lbl->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    title_lbl->add_theme_color_override("font_color", godot::Color(0.84f, 0.76f, 1.0f));
    top_row->add_child(title_lbl);

    godot::Button *open_btn = memnew(godot::Button);
    open_btn->set_text("Open in Composer");
    open_btn->set_tooltip_text("Open this resource in the Narratives Composer window");
    domain_tool::stamp_ui_selector(open_btn, "narratives.inspector.open_composer_btn");
    open_btn->connect("pressed", godot::Callable(this, "_on_open_in_composer_pressed"));
    top_row->add_child(open_btn);

    godot::Button *help_btn = memnew(godot::Button);
    help_btn->set_text("?");
    help_btn->set_tooltip_text("Open IdeamTutorials help for this Narreme");
    domain_tool::stamp_ui_selector(help_btn, "narratives.inspector.help_btn");
    help_btn->connect("pressed", godot::Callable(this, "_on_help_pressed"));
    top_row->add_child(help_btn);

    godot::Label *summary_lbl = memnew(godot::Label);
    summary_lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    summary_lbl->add_theme_color_override("font_color", godot::Color(0.80f, 0.82f, 0.88f));
    vbox->add_child(summary_lbl);
    summary_label_id_ = godot::ObjectID(summary_lbl->get_instance_id());

    add_custom_control(panel);
    _refresh_summary_panel();
}

bool NarrativesInspector::_parse_property(
    godot::Object *p_object,
    godot::Variant::Type p_type,
    const godot::String &p_name,
    godot::PropertyHint p_hint_type,
    const godot::String &p_hint_string,
    godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
    bool p_wide
) {
    (void)p_hint_type;
    (void)p_hint_string;
    (void)p_usage_flags;
    (void)p_wide;

    if (godot::Object::cast_to<Narreme>(p_object) != nullptr &&
        p_type == godot::Variant::PACKED_INT32_ARRAY &&
        (p_name == "traits" || p_name == "narrative_groups")) {
        NarremeTagListEditorProperty *prop = memnew(NarremeTagListEditorProperty);
        prop->setup(p_name == "narrative_groups");
        add_property_editor(p_name, prop);
        return true;
    }

    return false;
}

void NarrativesInspector::_refresh_summary_panel() {
    if (current_object_id_.is_null() || summary_label_id_.is_null()) {
        return;
    }
    godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_);
    godot::Label *lbl  = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_));
    if (!obj || !lbl) {
        return;
    }

    auto format_sem_tags = [](const godot::Ref<SemanticTagSetResource> &p_tags) -> godot::String {
        if (!p_tags.is_valid()) return "Untagged";
        return godot::String::num_int64(p_tags->get_nuclear_popcount()) + godot::String(" nuclear / ") +
               godot::String::num_int64(p_tags->get_peripheral_popcount()) + godot::String(" peripheral semes");
    };

    if (const auto *loc = godot::Object::cast_to<Location>(obj)) {
        lbl->set_text(
            godot::String("Location: ") + (loc->get_official_name().is_empty() ? godot::String("<Unnamed>") : loc->get_official_name()) +
            godot::String("  |  Connections: ") + godot::String::num_int64(loc->get_connection_count()) +
            godot::String("  |  Characters: ") + godot::String::num_int64(loc->get_characters().size()) +
            godot::String("  |  Props: ") + godot::String::num_int64(loc->get_props().size()) +
            godot::String("  |  Semantics: ") + format_sem_tags(loc->get_semantic_tags())
        );
    } else if (const auto *ch = godot::Object::cast_to<Character>(obj)) {
        lbl->set_text(
            godot::String("Character: ") + (ch->get_official_name().is_empty() ? godot::String("<Unnamed>") : ch->get_official_name()) +
            godot::String("  |  Relationships: ") + godot::String::num_int64(ch->get_relationships().size()) +
            godot::String("  |  Goals: ") + godot::String::num_int64(ch->get_goals().size()) +
            godot::String("  |  Semantics: ") + format_sem_tags(ch->get_semantic_tags())
        );
    } else if (const auto *inc = godot::Object::cast_to<Incident>(obj)) {
        const godot::String frame_str = inc->get_semantic_frame().is_valid()
            ? godot::String(inc->get_semantic_frame()->get_frame_name())
            : godot::String("None");
        lbl->set_text(
            godot::String("Incident: ") + (inc->get_official_name().is_empty() ? godot::String("<Unnamed>") : inc->get_official_name()) +
            godot::String("  |  Conditions: ") + godot::String::num_int64(inc->get_conditions().size()) +
            godot::String("  |  FrameNet: ") + frame_str +
            godot::String("  |  Semantics: ") + format_sem_tags(inc->get_semantic_tags())
        );
    } else if (const auto *nar = godot::Object::cast_to<Narrative>(obj)) {
        lbl->set_text(
            godot::String("Narrative: ") + (nar->get_official_name().is_empty() ? godot::String("<Unnamed>") : nar->get_official_name()) +
            godot::String("  |  Chars/Roles: ") + godot::String::num_int64(nar->get_characters().size()) + godot::String("/") + godot::String::num_int64(nar->get_roles().size()) +
            godot::String("  |  Locs/Places: ") + godot::String::num_int64(nar->get_locations().size()) + godot::String("/") + godot::String::num_int64(nar->get_places().size()) +
            godot::String("  |  Plots/Stories: ") + godot::String::num_int64(nar->get_plots().size()) + godot::String("/") + godot::String::num_int64(nar->get_stories().size())
        );
    } else if (const auto *narreme = godot::Object::cast_to<Narreme>(obj)) {
        lbl->set_text(
            narreme->get_class_name_str() + godot::String(": ") +
            (narreme->get_official_name().is_empty() ? godot::String("<Unnamed>") : narreme->get_official_name()) +
            godot::String("  |  Semantics: ") + format_sem_tags(narreme->get_semantic_tags())
        );
    } else if (const auto *meta = godot::Object::cast_to<NarrativeMetadataResource>(obj)) {
        lbl->set_text(
            godot::String("Narrative Metadata: Traits (") +
            godot::String::num_int64(meta->get_trait_count()) +
            godot::String(")  |  Narrative Groups (") +
            godot::String::num_int64(meta->get_group_count()) +
            godot::String(")")
        );
    } else if (const auto *narcon = godot::Object::cast_to<Narrative_Condition>(obj)) {
        const godot::String key_str = narcon->get_semantic_predicate_key() != godot::StringName()
            ? godot::String(narcon->get_semantic_predicate_key())
            : godot::String("Unbound");
        lbl->set_text(
            godot::String("Condition: \"") + narcon->format_sentence() + godot::String("\"  |  Key: ") + key_str
        );
    } else if (const auto *rel = godot::Object::cast_to<Relationship>(obj)) {
        lbl->set_text(
            godot::String("Relationship: ") + (rel->get_title().is_empty() ? godot::String("<Untitled>") : rel->get_title()) +
            godot::String("  |  Semantics: ") + format_sem_tags(rel->get_semantic_tags())
        );
    } else if (const auto *pe = godot::Object::cast_to<Plot_Event>(obj)) {
        lbl->set_text(
            godot::String("Plot Event: ") + (pe->get_title().is_empty() ? godot::String("<Untitled>") : pe->get_title())
        );
    }
}

void NarrativesInspector::_on_open_in_composer_pressed() {
    if (current_object_id_.is_null()) return;
    if (godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_)) {
        if (auto *res = godot::Object::cast_to<godot::Resource>(obj)) {
            NarrativesComposer::open_narrative_resource(godot::Ref<godot::Resource>(res));
        }
    }
}

void NarrativesInspector::_on_help_pressed() {
    godot::StringName topic_id("IdeamNarratives");
    godot::Dictionary ctx;
    if (!current_object_id_.is_null()) {
        if (godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_)) {
            ctx["object_class"] = obj->get_class();
            if (const auto *narreme = godot::Object::cast_to<Narreme>(obj)) {
                topic_id = narreme->get_help_topic_id();
            } else {
                topic_id = godot::StringName(obj->get_class());
            }
        }
    }
    ToolRegistry::get_singleton().dispatch_help_request(topic_id, "narratives.inspector.header", ctx);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

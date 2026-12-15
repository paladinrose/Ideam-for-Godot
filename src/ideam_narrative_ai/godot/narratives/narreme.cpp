#include "godot/narratives/narreme.h"
#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/core/class_db.hpp>

#include <cmath>
#include <unordered_set>

namespace ideam::godot_ext {

void Narreme::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &Narreme::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &Narreme::get_undo_redo);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "undo_redo", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE),
        "set_undo_redo",
        "get_undo_redo"
    );

    ClassDB::bind_method(D_METHOD("set_official_name", "official_name"), &Narreme::set_official_name);
    ClassDB::bind_method(D_METHOD("get_official_name"), &Narreme::get_official_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "official_name"), "set_official_name", "get_official_name");

    ClassDB::bind_method(D_METHOD("set_traits", "traits"), &Narreme::set_traits);
    ClassDB::bind_method(D_METHOD("get_traits"), &Narreme::get_traits);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "traits", PROPERTY_HINT_ARRAY_TYPE, "String"), "set_traits", "get_traits");

    ClassDB::bind_method(D_METHOD("set_narrative_groups", "narrative_groups"), &Narreme::set_narrative_groups);
    ClassDB::bind_method(D_METHOD("get_narrative_groups"), &Narreme::get_narrative_groups);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "narrative_groups", PROPERTY_HINT_ARRAY_TYPE, "String"), "set_narrative_groups", "get_narrative_groups");

    ClassDB::bind_method(D_METHOD("set_affinity", "affinity"), &Narreme::set_affinity);
    ClassDB::bind_method(D_METHOD("get_affinity"), &Narreme::get_affinity);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR4, "affinity"), "set_affinity", "get_affinity");

    ClassDB::bind_method(D_METHOD("set_semantic_tags", "semantic_tags"), &Narreme::set_semantic_tags);
    ClassDB::bind_method(D_METHOD("get_semantic_tags"), &Narreme::get_semantic_tags);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "semantic_tags", PROPERTY_HINT_RESOURCE_TYPE, "SemanticTagSetResource"),
        "set_semantic_tags",
        "get_semantic_tags"
    );
    ClassDB::bind_method(D_METHOD("get_or_create_semantic_tags"), &Narreme::get_or_create_semantic_tags);

    ClassDB::bind_method(D_METHOD("set_help_topic_id", "topic_id"), &Narreme::set_help_topic_id);
    ClassDB::bind_method(D_METHOD("get_help_topic_id"), &Narreme::get_help_topic_id);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "help_topic_id"), "set_help_topic_id", "get_help_topic_id");

    ClassDB::bind_method(D_METHOD("initialize"), &Narreme::initialize);
    ClassDB::bind_method(D_METHOD("score_similarity", "other"), &Narreme::score_similarity);
    ClassDB::bind_method(
        D_METHOD("get_narrative_condition_descriptors", "narreme"),
        &Narreme::get_narrative_condition_descriptors,
        DEFVAL(nullptr)
    );
    ClassDB::bind_method(
        D_METHOD("get_narrative_conditions", "narreme"),
        &Narreme::get_narrative_conditions,
        DEFVAL(nullptr)
    );
    ClassDB::bind_method(
        D_METHOD("describe_narrative_condition", "condition_id", "narreme"),
        &Narreme::describe_narrative_condition,
        DEFVAL(nullptr)
    );
    ClassDB::bind_method(
        D_METHOD("find_condition_id_by_key", "canonical_key", "narreme"),
        &Narreme::find_condition_id_by_key,
        DEFVAL(nullptr)
    );
    ClassDB::bind_method(
        D_METHOD("check_narrative_condition", "condition_id", "conditional_narreme"),
        &Narreme::check_narrative_condition,
        DEFVAL(nullptr)
    );
    ClassDB::bind_method(D_METHOD("get_class_name_str"), &Narreme::get_class_name_str);

    ADD_SIGNAL(MethodInfo("ready"));
}

void Narreme::initialize() {
    IdeamResourceRegistry::ensure_stable_id(this);
    if (_is_ready) return;
    _is_ready = true;
    emit_signal("ready");
}

void Narreme::set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    undo_redo_ = p_undo_redo;
    if (semantic_tags_.is_valid()) {
        semantic_tags_->set_undo_redo(p_undo_redo);
    }
}

void Narreme::set_official_name(const godot::String &p_name) {
    if (official_name == p_name) return;
    official_name = p_name;
    emit_changed();
}

void Narreme::set_traits(const godot::TypedArray<godot::String> &p_traits) {
    traits = p_traits;
    emit_changed();
}

void Narreme::set_narrative_groups(const godot::TypedArray<godot::String> &p_groups) {
    narrative_groups = p_groups;
    emit_changed();
}

void Narreme::set_affinity(const godot::Vector4 &p_affinity) {
    if (affinity == p_affinity) return;
    affinity = p_affinity;
    emit_changed();
}

void Narreme::set_semantic_tags(const godot::Ref<SemanticTagSetResource> &p_tags) {
    if (semantic_tags_ == p_tags) return;
    semantic_tags_ = p_tags;
    if (semantic_tags_.is_valid() && undo_redo_.is_valid()) {
        semantic_tags_->set_undo_redo(undo_redo_);
    }
    emit_changed();
}

godot::Ref<SemanticTagSetResource> Narreme::get_or_create_semantic_tags() {
    if (!semantic_tags_.is_valid()) {
        semantic_tags_.instantiate();
        if (undo_redo_.is_valid()) {
            semantic_tags_->set_undo_redo(undo_redo_);
        }
        emit_changed();
    }
    return semantic_tags_;
}

void Narreme::set_help_topic_id(const godot::StringName &p_topic_id) {
    if (help_topic_id_ == p_topic_id) return;
    help_topic_id_ = p_topic_id;
    emit_changed();
}

godot::StringName Narreme::get_help_topic_id() const {
    if (help_topic_id_ != godot::StringName()) {
        return help_topic_id_;
    }
    return godot::StringName(get_class_name_str());
}

godot::Dictionary Narreme::make_condition_descriptor(
    int p_id,
    const godot::String &p_canonical_key,
    const godot::String &p_display_fragment,
    const godot::String &p_frame_name,
    const godot::String &p_subject_role,
    const godot::String &p_object_role,
    const godot::PackedStringArray &p_semantic_tags,
    bool p_requires_object,
    const godot::String &p_expected_object_class
) {
    godot::Dictionary d;
    d["id"]                    = p_id;
    d["canonical_key"]         = p_canonical_key;
    d["display_fragment"]      = p_display_fragment;
    d["frame_name"]            = p_frame_name;
    d["subject_role"]          = p_subject_role;
    d["object_role"]           = p_object_role;
    d["semantic_tags"]         = p_semantic_tags;
    d["requires_object"]       = p_requires_object;
    d["expected_object_class"] = p_expected_object_class;
    return d;
}

int Narreme::score_similarity(Narreme *p_other) const {
    if (!p_other) return 100000;

    int discrepancy = 0;

    for (int i = 0; i < p_other->traits.size(); ++i) {
        if (!traits.has(p_other->traits[i])) {
            discrepancy += 1;
        }
    }
    for (int i = 0; i < p_other->narrative_groups.size(); ++i) {
        if (!narrative_groups.has(p_other->narrative_groups[i])) {
            discrepancy += 1;
        }
    }

    const godot::Vector4 diff = (affinity - p_other->affinity).abs();
    discrepancy += static_cast<int>(std::lround(diff.x + diff.y + diff.z + diff.w));
    return discrepancy;
}

godot::TypedArray<godot::Dictionary> Narreme::get_narrative_condition_descriptors(Narreme *p_narreme) const {
    (void)p_narreme;
    return godot::TypedArray<godot::Dictionary>();
}

godot::Array Narreme::get_narrative_conditions(Narreme *p_narreme) const {
    const godot::TypedArray<godot::Dictionary> descs = get_narrative_condition_descriptors(p_narreme);
    godot::Array out;
    out.resize(descs.size());
    for (int i = 0; i < descs.size(); ++i) {
        const godot::Dictionary d = descs[i];
        out[i]                    = d.get("display_fragment", godot::String());
    }
    return out;
}

godot::Dictionary Narreme::describe_narrative_condition(int p_condition_id, Narreme *p_narreme) const {
    const godot::TypedArray<godot::Dictionary> descs = get_narrative_condition_descriptors(p_narreme);
    for (int i = 0; i < descs.size(); ++i) {
        const godot::Dictionary d = descs[i];
        if (static_cast<int>(d.get("id", -1)) == p_condition_id) {
            return d;
        }
    }
    return godot::Dictionary();
}

int Narreme::find_condition_id_by_key(const godot::StringName &p_canonical_key, Narreme *p_narreme) const {
    const godot::String key_str(p_canonical_key);
    if (key_str.is_empty()) return -1;
    const godot::TypedArray<godot::Dictionary> descs = get_narrative_condition_descriptors(p_narreme);
    for (int i = 0; i < descs.size(); ++i) {
        const godot::Dictionary d = descs[i];
        if (godot::String(d.get("canonical_key", "")) == key_str) {
            return static_cast<int>(d.get("id", -1));
        }
    }
    return -1;
}

NarremeConditionStatus Narreme::check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme) const {
    (void)p_condition_id;
    (void)p_conditional_narreme;
    return NarremeConditionStatus::UNKNOWN;
}

godot::String Narreme::get_class_name_str() const {
    return "Narreme";
}

} // namespace ideam::godot_ext

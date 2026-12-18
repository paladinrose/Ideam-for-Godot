#include "godot/narratives/narreme.h"
#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/core/class_db.hpp>

#include <cmath>
#include <unordered_set>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::PackedInt32Array deduplicate_ids(const godot::PackedInt32Array &p_ids) {
    godot::PackedInt32Array out;
    std::unordered_set<int32_t> seen;
    seen.reserve(static_cast<size_t>(p_ids.size()));
    for (int64_t i = 0; i < p_ids.size(); ++i) {
        const int32_t id = p_ids[i];
        if (id >= 0 && seen.insert(id).second) {
            out.append(id);
        }
    }
    return out;
}

[[nodiscard]] bool has_id_in_packed(const godot::PackedInt32Array &p_ids, int32_t p_id) {
    if (p_id < 0) return false;
    for (int64_t i = 0; i < p_ids.size(); ++i) {
        if (p_ids[i] == p_id) return true;
    }
    return false;
}

bool add_id_to_packed(godot::PackedInt32Array &r_ids, int32_t p_id) {
    if (p_id < 0 || has_id_in_packed(r_ids, p_id)) return false;
    r_ids.append(p_id);
    return true;
}

bool remove_id_from_packed(godot::PackedInt32Array &r_ids, int32_t p_id) {
    for (int64_t i = 0; i < r_ids.size(); ++i) {
        if (r_ids[i] == p_id) {
            r_ids.remove_at(i);
            return true;
        }
    }
    return false;
}

[[nodiscard]] godot::PackedStringArray resolve_names_impl(
    const godot::PackedInt32Array &p_ids,
    const godot::Ref<NarrativeMetadataResource> &p_metadata,
    bool p_is_group
) {
    godot::PackedStringArray names;
    if (p_metadata.is_null()) return names;
    for (int64_t i = 0; i < p_ids.size(); ++i) {
        const godot::String title = p_is_group
            ? p_metadata->get_group_title(p_ids[i])
            : p_metadata->get_trait_title(p_ids[i]);
        if (!title.is_empty()) {
            names.append(title);
        }
    }
    return names;
}

[[nodiscard]] bool matches_entry_from_impl(
    const godot::PackedInt32Array &p_local_ids,
    const godot::Ref<NarrativeMetadataResource> &p_local_metadata,
    int32_t p_other_id,
    const godot::Ref<NarrativeMetadataResource> &p_other_metadata,
    bool p_is_group
) {
    if (p_other_id < 0) return false;
    // Fast path: identical table reference (or both null).
    if (p_local_metadata == p_other_metadata) {
        return has_id_in_packed(p_local_ids, p_other_id);
    }
    // Cross-table fallback: resolve other's ID to its title and look up in local metadata.
    if (p_local_metadata.is_null() || p_other_metadata.is_null()) {
        return false;
    }
    const godot::String title = p_is_group
        ? p_other_metadata->get_group_title(p_other_id)
        : p_other_metadata->get_trait_title(p_other_id);
    if (title.is_empty()) {
        return false;
    }
    const int32_t local_id = p_is_group
        ? p_local_metadata->find_group_id(title)
        : p_local_metadata->find_trait_id(title);
    return local_id >= 0 && has_id_in_packed(p_local_ids, local_id);
}

} // namespace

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

    ClassDB::bind_method(D_METHOD("set_metadata", "metadata"), &Narreme::set_metadata);
    ClassDB::bind_method(D_METHOD("get_metadata"), &Narreme::get_metadata);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "metadata", PROPERTY_HINT_RESOURCE_TYPE, "NarrativeMetadataResource"),
        "set_metadata",
        "get_metadata"
    );

    ClassDB::bind_method(D_METHOD("set_traits", "traits"), &Narreme::set_traits);
    ClassDB::bind_method(D_METHOD("get_traits"), &Narreme::get_traits);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "traits"), "set_traits", "get_traits");

    ClassDB::bind_method(D_METHOD("set_narrative_groups", "narrative_groups"), &Narreme::set_narrative_groups);
    ClassDB::bind_method(D_METHOD("get_narrative_groups"), &Narreme::get_narrative_groups);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "narrative_groups"), "set_narrative_groups", "get_narrative_groups");

    ClassDB::bind_method(D_METHOD("add_trait_id", "trait_id"), &Narreme::add_trait_id);
    ClassDB::bind_method(D_METHOD("remove_trait_id", "trait_id"), &Narreme::remove_trait_id);
    ClassDB::bind_method(D_METHOD("has_trait_id", "trait_id"), &Narreme::has_trait_id);
    ClassDB::bind_method(D_METHOD("add_trait_by_name", "title"), &Narreme::add_trait_by_name);
    ClassDB::bind_method(D_METHOD("remove_trait_by_name", "title"), &Narreme::remove_trait_by_name);
    ClassDB::bind_method(D_METHOD("has_trait_by_name", "title"), &Narreme::has_trait_by_name);
    ClassDB::bind_method(D_METHOD("get_trait_names"), &Narreme::get_trait_names);

    ClassDB::bind_method(D_METHOD("add_narrative_group_id", "group_id"), &Narreme::add_narrative_group_id);
    ClassDB::bind_method(D_METHOD("remove_narrative_group_id", "group_id"), &Narreme::remove_narrative_group_id);
    ClassDB::bind_method(D_METHOD("has_narrative_group_id", "group_id"), &Narreme::has_narrative_group_id);
    ClassDB::bind_method(D_METHOD("add_narrative_group_by_name", "title"), &Narreme::add_narrative_group_by_name);
    ClassDB::bind_method(D_METHOD("remove_narrative_group_by_name", "title"), &Narreme::remove_narrative_group_by_name);
    ClassDB::bind_method(D_METHOD("has_narrative_group_by_name", "title"), &Narreme::has_narrative_group_by_name);
    ClassDB::bind_method(D_METHOD("get_narrative_group_names"), &Narreme::get_narrative_group_names);

    ClassDB::bind_method(D_METHOD("matches_trait_from", "other_trait_id", "other_metadata"), &Narreme::matches_trait_from);
    ClassDB::bind_method(D_METHOD("matches_narrative_group_from", "other_group_id", "other_metadata"), &Narreme::matches_narrative_group_from);
    ClassDB::bind_method(D_METHOD("count_shared_traits", "other"), &Narreme::count_shared_traits);
    ClassDB::bind_method(D_METHOD("count_shared_narrative_groups", "other"), &Narreme::count_shared_narrative_groups);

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
    if (metadata_.is_valid()) {
        metadata_->set_undo_redo(p_undo_redo);
    }
}

void Narreme::set_official_name(const godot::String &p_name) {
    if (official_name == p_name) return;
    official_name = p_name;
    emit_changed();
}

void Narreme::set_metadata(const godot::Ref<NarrativeMetadataResource> &p_metadata) {
    if (metadata_ == p_metadata) return;
    metadata_ = p_metadata;
    if (metadata_.is_valid() && undo_redo_.is_valid()) {
        metadata_->set_undo_redo(undo_redo_);
    }
    emit_changed();
}

void Narreme::set_traits(const godot::PackedInt32Array &p_traits) {
    traits = deduplicate_ids(p_traits);
    emit_changed();
}

void Narreme::set_narrative_groups(const godot::PackedInt32Array &p_groups) {
    narrative_groups = deduplicate_ids(p_groups);
    emit_changed();
}

bool Narreme::add_trait_id(int32_t p_trait_id) {
    if (!add_id_to_packed(traits, p_trait_id)) return false;
    emit_changed();
    return true;
}

bool Narreme::remove_trait_id(int32_t p_trait_id) {
    if (!remove_id_from_packed(traits, p_trait_id)) return false;
    emit_changed();
    return true;
}

bool Narreme::has_trait_id(int32_t p_trait_id) const {
    return has_id_in_packed(traits, p_trait_id);
}

int32_t Narreme::add_trait_by_name(const godot::String &p_title) {
    if (metadata_.is_null()) return -1;
    const int32_t id = metadata_->get_or_add_trait(p_title);
    if (id >= 0) {
        add_trait_id(id);
    }
    return id;
}

bool Narreme::remove_trait_by_name(const godot::String &p_title) {
    if (metadata_.is_null()) return false;
    const int32_t id = metadata_->find_trait_id(p_title);
    return (id >= 0) ? remove_trait_id(id) : false;
}

bool Narreme::has_trait_by_name(const godot::String &p_title) const {
    if (metadata_.is_null()) return false;
    const int32_t id = metadata_->find_trait_id(p_title);
    return id >= 0 && has_trait_id(id);
}

godot::PackedStringArray Narreme::get_trait_names() const {
    return resolve_names_impl(traits, metadata_, false);
}

bool Narreme::add_narrative_group_id(int32_t p_group_id) {
    if (!add_id_to_packed(narrative_groups, p_group_id)) return false;
    emit_changed();
    return true;
}

bool Narreme::remove_narrative_group_id(int32_t p_group_id) {
    if (!remove_id_from_packed(narrative_groups, p_group_id)) return false;
    emit_changed();
    return true;
}

bool Narreme::has_narrative_group_id(int32_t p_group_id) const {
    return has_id_in_packed(narrative_groups, p_group_id);
}

int32_t Narreme::add_narrative_group_by_name(const godot::String &p_title) {
    if (metadata_.is_null()) return -1;
    const int32_t id = metadata_->get_or_add_group(p_title);
    if (id >= 0) {
        add_narrative_group_id(id);
    }
    return id;
}

bool Narreme::remove_narrative_group_by_name(const godot::String &p_title) {
    if (metadata_.is_null()) return false;
    const int32_t id = metadata_->find_group_id(p_title);
    return (id >= 0) ? remove_narrative_group_id(id) : false;
}

bool Narreme::has_narrative_group_by_name(const godot::String &p_title) const {
    if (metadata_.is_null()) return false;
    const int32_t id = metadata_->find_group_id(p_title);
    return id >= 0 && has_narrative_group_id(id);
}

godot::PackedStringArray Narreme::get_narrative_group_names() const {
    return resolve_names_impl(narrative_groups, metadata_, true);
}

bool Narreme::matches_trait_from(
    int32_t p_other_trait_id,
    const godot::Ref<NarrativeMetadataResource> &p_other_metadata
) const {
    return matches_entry_from_impl(traits, metadata_, p_other_trait_id, p_other_metadata, false);
}

bool Narreme::matches_narrative_group_from(
    int32_t p_other_group_id,
    const godot::Ref<NarrativeMetadataResource> &p_other_metadata
) const {
    return matches_entry_from_impl(narrative_groups, metadata_, p_other_group_id, p_other_metadata, true);
}

int32_t Narreme::count_shared_traits(Narreme *p_other) const {
    if (!p_other) return 0;
    int32_t shared = 0;
    for (int64_t i = 0; i < p_other->traits.size(); ++i) {
        if (matches_trait_from(p_other->traits[i], p_other->metadata_)) {
            ++shared;
        }
    }
    return shared;
}

int32_t Narreme::count_shared_narrative_groups(Narreme *p_other) const {
    if (!p_other) return 0;
    int32_t shared = 0;
    for (int64_t i = 0; i < p_other->narrative_groups.size(); ++i) {
        if (matches_narrative_group_from(p_other->narrative_groups[i], p_other->metadata_)) {
            ++shared;
        }
    }
    return shared;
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

    for (int64_t i = 0; i < p_other->traits.size(); ++i) {
        if (!matches_trait_from(p_other->traits[i], p_other->metadata_)) {
            discrepancy += 1;
        }
    }
    for (int64_t i = 0; i < p_other->narrative_groups.size(); ++i) {
        if (!matches_narrative_group_from(p_other->narrative_groups[i], p_other->metadata_)) {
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

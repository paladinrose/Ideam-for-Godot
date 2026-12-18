#include "godot/narratives/narrative_metadata_resource.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::String trim_title(const godot::String &p_title) {
    return p_title.strip_edges();
}

[[nodiscard]] std::string normalize_key(const godot::String &p_title) {
    const godot::String norm = p_title.strip_edges().to_lower();
    return std::string(norm.utf8().get_data());
}

void rebuild_cache_impl(
    const godot::Dictionary &p_table,
    std::unordered_map<std::string, int32_t> &r_map,
    int32_t &r_next_id,
    bool &r_dirty
) {
    r_map.clear();
    const godot::Array keys = p_table.keys();
    int32_t max_id          = -1;
    for (int i = 0; i < keys.size(); ++i) {
        const godot::Variant &k = keys[i];
        if (k.get_type() != godot::Variant::INT) continue;
        const int32_t id = static_cast<int32_t>(static_cast<int64_t>(k));
        max_id           = std::max(max_id, id);
        const godot::String title = p_table[k];
        const std::string key_str = normalize_key(title);
        if (!key_str.empty()) {
            r_map[key_str] = id;
        }
    }
    if (r_next_id <= max_id) {
        r_next_id = max_id + 1;
    }
    r_dirty = false;
}

std::vector<int32_t> sorted_ids_impl(const godot::Dictionary &p_table) {
    std::vector<int32_t> ids;
    const godot::Array keys = p_table.keys();
    ids.reserve(static_cast<size_t>(keys.size()));
    for (int i = 0; i < keys.size(); ++i) {
        const godot::Variant &k = keys[i];
        if (k.get_type() == godot::Variant::INT) {
            ids.push_back(static_cast<int32_t>(static_cast<int64_t>(k)));
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

godot::PackedInt32Array get_all_ids_impl(const godot::Dictionary &p_table) {
    const std::vector<int32_t> ids = sorted_ids_impl(p_table);
    godot::PackedInt32Array out;
    out.resize(static_cast<int64_t>(ids.size()));
    for (size_t i = 0; i < ids.size(); ++i) {
        out.set(static_cast<int64_t>(i), ids[i]);
    }
    return out;
}

godot::PackedStringArray get_all_titles_impl(const godot::Dictionary &p_table) {
    const std::vector<int32_t> ids = sorted_ids_impl(p_table);
    godot::PackedStringArray out;
    out.resize(static_cast<int64_t>(ids.size()));
    for (size_t i = 0; i < ids.size(); ++i) {
        out.set(static_cast<int64_t>(i), godot::String(p_table.get(ids[i], godot::String())));
    }
    return out;
}

int32_t add_entry_impl(
    godot::Dictionary &r_table,
    std::unordered_map<std::string, int32_t> &r_map,
    int32_t &r_next_id,
    bool &r_dirty,
    const godot::String &p_title,
    bool &r_added
) {
    r_added                 = false;
    const godot::String clean = trim_title(p_title);
    if (clean.is_empty()) {
        return -1;
    }
    if (r_dirty) {
        rebuild_cache_impl(r_table, r_map, r_next_id, r_dirty);
    }
    const std::string key = normalize_key(clean);
    if (auto it = r_map.find(key); it != r_map.end()) {
        return it->second;
    }
    while (r_table.has(r_next_id)) {
        ++r_next_id;
    }
    const int32_t id = r_next_id++;
    r_table[id]      = clean;
    r_map[key]       = id;
    r_added          = true;
    return id;
}

bool remove_entry_impl(
    godot::Dictionary &r_table,
    std::unordered_map<std::string, int32_t> &r_map,
    bool &r_dirty,
    int32_t p_id
) {
    if (!r_table.has(p_id)) {
        return false;
    }
    const godot::String old_title = r_table[p_id];
    r_table.erase(p_id);
    if (!r_dirty) {
        r_map.erase(normalize_key(old_title));
    }
    return true;
}

bool rename_entry_impl(
    godot::Dictionary &r_table,
    std::unordered_map<std::string, int32_t> &r_map,
    int32_t &r_next_id,
    bool &r_dirty,
    int32_t p_id,
    const godot::String &p_new_title
) {
    if (!r_table.has(p_id)) {
        return false;
    }
    const godot::String clean = trim_title(p_new_title);
    if (clean.is_empty()) {
        return false;
    }
    if (r_dirty) {
        rebuild_cache_impl(r_table, r_map, r_next_id, r_dirty);
    }
    const godot::String old_title = r_table[p_id];
    const std::string old_key     = normalize_key(old_title);
    const std::string new_key     = normalize_key(clean);
    if (auto it = r_map.find(new_key); it != r_map.end() && it->second != p_id) {
        return false;
    }
    if (old_title == clean) {
        return false;
    }
    r_map.erase(old_key);
    r_table[p_id]  = clean;
    r_map[new_key] = p_id;
    return true;
}

} // namespace

void NarrativeMetadataResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &NarrativeMetadataResource::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &NarrativeMetadataResource::get_undo_redo);

    ClassDB::bind_method(D_METHOD("set_traits_table", "traits_table"), &NarrativeMetadataResource::set_traits_table);
    ClassDB::bind_method(D_METHOD("get_traits_table"), &NarrativeMetadataResource::get_traits_table);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "traits_table"), "set_traits_table", "get_traits_table");

    ClassDB::bind_method(D_METHOD("set_next_trait_id", "next_trait_id"), &NarrativeMetadataResource::set_next_trait_id);
    ClassDB::bind_method(D_METHOD("get_next_trait_id"), &NarrativeMetadataResource::get_next_trait_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "next_trait_id", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_next_trait_id", "get_next_trait_id");

    ClassDB::bind_method(D_METHOD("set_groups_table", "groups_table"), &NarrativeMetadataResource::set_groups_table);
    ClassDB::bind_method(D_METHOD("get_groups_table"), &NarrativeMetadataResource::get_groups_table);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "groups_table"), "set_groups_table", "get_groups_table");

    ClassDB::bind_method(D_METHOD("set_next_group_id", "next_group_id"), &NarrativeMetadataResource::set_next_group_id);
    ClassDB::bind_method(D_METHOD("get_next_group_id"), &NarrativeMetadataResource::get_next_group_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "next_group_id", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_next_group_id", "get_next_group_id");

    ClassDB::bind_method(D_METHOD("add_trait", "title"), &NarrativeMetadataResource::add_trait);
    ClassDB::bind_method(D_METHOD("remove_trait", "id"), &NarrativeMetadataResource::remove_trait);
    ClassDB::bind_method(D_METHOD("rename_trait", "id", "new_title"), &NarrativeMetadataResource::rename_trait);
    ClassDB::bind_method(D_METHOD("has_trait_id", "id"), &NarrativeMetadataResource::has_trait_id);
    ClassDB::bind_method(D_METHOD("get_trait_title", "id"), &NarrativeMetadataResource::get_trait_title);
    ClassDB::bind_method(D_METHOD("find_trait_id", "title"), &NarrativeMetadataResource::find_trait_id);
    ClassDB::bind_method(D_METHOD("get_or_add_trait", "title"), &NarrativeMetadataResource::get_or_add_trait);
    ClassDB::bind_method(D_METHOD("get_all_trait_ids"), &NarrativeMetadataResource::get_all_trait_ids);
    ClassDB::bind_method(D_METHOD("get_all_trait_titles"), &NarrativeMetadataResource::get_all_trait_titles);
    ClassDB::bind_method(D_METHOD("get_trait_count"), &NarrativeMetadataResource::get_trait_count);

    ClassDB::bind_method(D_METHOD("add_group", "title"), &NarrativeMetadataResource::add_group);
    ClassDB::bind_method(D_METHOD("remove_group", "id"), &NarrativeMetadataResource::remove_group);
    ClassDB::bind_method(D_METHOD("rename_group", "id", "new_title"), &NarrativeMetadataResource::rename_group);
    ClassDB::bind_method(D_METHOD("has_group_id", "id"), &NarrativeMetadataResource::has_group_id);
    ClassDB::bind_method(D_METHOD("get_group_title", "id"), &NarrativeMetadataResource::get_group_title);
    ClassDB::bind_method(D_METHOD("find_group_id", "title"), &NarrativeMetadataResource::find_group_id);
    ClassDB::bind_method(D_METHOD("get_or_add_group", "title"), &NarrativeMetadataResource::get_or_add_group);
    ClassDB::bind_method(D_METHOD("get_all_group_ids"), &NarrativeMetadataResource::get_all_group_ids);
    ClassDB::bind_method(D_METHOD("get_all_group_titles"), &NarrativeMetadataResource::get_all_group_titles);
    ClassDB::bind_method(D_METHOD("get_group_count"), &NarrativeMetadataResource::get_group_count);
}

void NarrativeMetadataResource::_rebuild_trait_cache_if_needed() const {
    if (!trait_cache_dirty_) return;
    int32_t next_id = next_trait_id_;
    rebuild_cache_impl(traits_table_, trait_title_to_id_, next_id, trait_cache_dirty_);
    const_cast<NarrativeMetadataResource *>(this)->next_trait_id_ = next_id;
}

void NarrativeMetadataResource::_rebuild_group_cache_if_needed() const {
    if (!group_cache_dirty_) return;
    int32_t next_id = next_group_id_;
    rebuild_cache_impl(groups_table_, group_title_to_id_, next_id, group_cache_dirty_);
    const_cast<NarrativeMetadataResource *>(this)->next_group_id_ = next_id;
}

void NarrativeMetadataResource::set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    undo_redo_ = p_undo_redo;
}

void NarrativeMetadataResource::set_traits_table(const godot::Dictionary &p_table) {
    traits_table_      = p_table;
    trait_cache_dirty_ = true;
    emit_changed();
}

void NarrativeMetadataResource::set_next_trait_id(int32_t p_next_id) {
    next_trait_id_ = std::max<int32_t>(0, p_next_id);
}

void NarrativeMetadataResource::set_groups_table(const godot::Dictionary &p_table) {
    groups_table_      = p_table;
    group_cache_dirty_ = true;
    emit_changed();
}

void NarrativeMetadataResource::set_next_group_id(int32_t p_next_id) {
    next_group_id_ = std::max<int32_t>(0, p_next_id);
}

int32_t NarrativeMetadataResource::add_trait(const godot::String &p_title) {
    bool added = false;
    const int32_t id = add_entry_impl(
        traits_table_, trait_title_to_id_, next_trait_id_, trait_cache_dirty_, p_title, added
    );
    if (added) {
        emit_changed();
    }
    return id;
}

bool NarrativeMetadataResource::remove_trait(int32_t p_id) {
    const bool removed = remove_entry_impl(traits_table_, trait_title_to_id_, trait_cache_dirty_, p_id);
    if (removed) {
        emit_changed();
    }
    return removed;
}

bool NarrativeMetadataResource::rename_trait(int32_t p_id, const godot::String &p_new_title) {
    const bool renamed = rename_entry_impl(
        traits_table_, trait_title_to_id_, next_trait_id_, trait_cache_dirty_, p_id, p_new_title
    );
    if (renamed) {
        emit_changed();
    }
    return renamed;
}

bool NarrativeMetadataResource::has_trait_id(int32_t p_id) const {
    return traits_table_.has(p_id);
}

godot::String NarrativeMetadataResource::get_trait_title(int32_t p_id) const {
    return traits_table_.get(p_id, godot::String());
}

int32_t NarrativeMetadataResource::find_trait_id(const godot::String &p_title) const {
    const std::string key = normalize_key(p_title);
    if (key.empty()) return -1;
    _rebuild_trait_cache_if_needed();
    if (auto it = trait_title_to_id_.find(key); it != trait_title_to_id_.end()) {
        return it->second;
    }
    return -1;
}

int32_t NarrativeMetadataResource::get_or_add_trait(const godot::String &p_title) {
    return add_trait(p_title);
}

godot::PackedInt32Array NarrativeMetadataResource::get_all_trait_ids() const {
    return get_all_ids_impl(traits_table_);
}

godot::PackedStringArray NarrativeMetadataResource::get_all_trait_titles() const {
    return get_all_titles_impl(traits_table_);
}

int32_t NarrativeMetadataResource::get_trait_count() const {
    return static_cast<int32_t>(traits_table_.size());
}

int32_t NarrativeMetadataResource::add_group(const godot::String &p_title) {
    bool added = false;
    const int32_t id = add_entry_impl(
        groups_table_, group_title_to_id_, next_group_id_, group_cache_dirty_, p_title, added
    );
    if (added) {
        emit_changed();
    }
    return id;
}

bool NarrativeMetadataResource::remove_group(int32_t p_id) {
    const bool removed = remove_entry_impl(groups_table_, group_title_to_id_, group_cache_dirty_, p_id);
    if (removed) {
        emit_changed();
    }
    return removed;
}

bool NarrativeMetadataResource::rename_group(int32_t p_id, const godot::String &p_new_title) {
    const bool renamed = rename_entry_impl(
        groups_table_, group_title_to_id_, next_group_id_, group_cache_dirty_, p_id, p_new_title
    );
    if (renamed) {
        emit_changed();
    }
    return renamed;
}

bool NarrativeMetadataResource::has_group_id(int32_t p_id) const {
    return groups_table_.has(p_id);
}

godot::String NarrativeMetadataResource::get_group_title(int32_t p_id) const {
    return groups_table_.get(p_id, godot::String());
}

int32_t NarrativeMetadataResource::find_group_id(const godot::String &p_title) const {
    const std::string key = normalize_key(p_title);
    if (key.empty()) return -1;
    _rebuild_group_cache_if_needed();
    if (auto it = group_title_to_id_.find(key); it != group_title_to_id_.end()) {
        return it->second;
    }
    return -1;
}

int32_t NarrativeMetadataResource::get_or_add_group(const godot::String &p_title) {
    return add_group(p_title);
}

godot::PackedInt32Array NarrativeMetadataResource::get_all_group_ids() const {
    return get_all_ids_impl(groups_table_);
}

godot::PackedStringArray NarrativeMetadataResource::get_all_group_titles() const {
    return get_all_titles_impl(groups_table_);
}

int32_t NarrativeMetadataResource::get_group_count() const {
    return static_cast<int32_t>(groups_table_.size());
}

} // namespace ideam::godot_ext

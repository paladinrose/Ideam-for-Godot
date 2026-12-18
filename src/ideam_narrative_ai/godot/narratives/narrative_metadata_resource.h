#pragma once

/**
 * @file narrative_metadata_resource.h
 * @brief Reusable lookup-table `Resource` mapping stable monotonic `int32_t` IDs to titles
 *        for `Narreme` traits and narrative groups (strictly acyclic — zero references to `Narreme`).
 */

#include "export.h"

#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>

namespace ideam::godot_ext {

/**
 * @brief Shared metadata lookup resource holding monotonic ID -> title tables for Traits and Narrative Groups.
 *
 * Designed to be shared across collections of `Narreme` assets without back-references,
 * preventing cyclic resource serialization while enabling fast integer-ID matching and
 * case-insensitive title normalization across tables.
 */
class IDEAM_NARRATIVE_AI_API NarrativeMetadataResource : public godot::Resource {
    GDCLASS(NarrativeMetadataResource, godot::Resource)

private:
    godot::Dictionary traits_table_;
    int32_t next_trait_id_ = 0;

    godot::Dictionary groups_table_;
    int32_t next_group_id_ = 0;

    godot::Ref<IdeamUndoRedo> undo_redo_;

    mutable std::unordered_map<std::string, int32_t> trait_title_to_id_;
    mutable bool trait_cache_dirty_ = true;

    mutable std::unordered_map<std::string, int32_t> group_title_to_id_;
    mutable bool group_cache_dirty_ = true;

    void _rebuild_trait_cache_if_needed() const;
    void _rebuild_group_cache_if_needed() const;

protected:
    static void _bind_methods();

public:
    NarrativeMetadataResource() = default;
    ~NarrativeMetadataResource() override = default;

    /** @brief Assigns an optional `IdeamUndoRedo` history tracker. */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    void set_traits_table(const godot::Dictionary &p_table);
    [[nodiscard]] godot::Dictionary get_traits_table() const { return traits_table_; }

    void set_next_trait_id(int32_t p_next_id);
    [[nodiscard]] int32_t get_next_trait_id() const { return next_trait_id_; }

    void set_groups_table(const godot::Dictionary &p_table);
    [[nodiscard]] godot::Dictionary get_groups_table() const { return groups_table_; }

    void set_next_group_id(int32_t p_next_id);
    [[nodiscard]] int32_t get_next_group_id() const { return next_group_id_; }

    // -------------------------------------------------------------------------
    // Traits lookup API
    // -------------------------------------------------------------------------

    /** @brief Adds a new trait title (or returns existing ID if already registered). Returns `-1` if empty. */
    int32_t add_trait(const godot::String &p_title);
    /** @brief Removes trait ID `p_id` without recycling its numeric ID. */
    bool remove_trait(int32_t p_id);
    /** @brief Renames existing trait `p_id` to `p_new_title` if non-empty and non-colliding. */
    bool rename_trait(int32_t p_id, const godot::String &p_new_title);
    [[nodiscard]] bool has_trait_id(int32_t p_id) const;
    [[nodiscard]] godot::String get_trait_title(int32_t p_id) const;
    [[nodiscard]] int32_t find_trait_id(const godot::String &p_title) const;
    int32_t get_or_add_trait(const godot::String &p_title);
    [[nodiscard]] godot::PackedInt32Array get_all_trait_ids() const;
    [[nodiscard]] godot::PackedStringArray get_all_trait_titles() const;
    [[nodiscard]] int32_t get_trait_count() const;

    // -------------------------------------------------------------------------
    // Narrative Groups lookup API
    // -------------------------------------------------------------------------

    /** @brief Adds a new group title (or returns existing ID if already registered). Returns `-1` if empty. */
    int32_t add_group(const godot::String &p_title);
    /** @brief Removes group ID `p_id` without recycling its numeric ID. */
    bool remove_group(int32_t p_id);
    /** @brief Renames existing group `p_id` to `p_new_title` if non-empty and non-colliding. */
    bool rename_group(int32_t p_id, const godot::String &p_new_title);
    [[nodiscard]] bool has_group_id(int32_t p_id) const;
    [[nodiscard]] godot::String get_group_title(int32_t p_id) const;
    [[nodiscard]] int32_t find_group_id(const godot::String &p_title) const;
    int32_t get_or_add_group(const godot::String &p_title);
    [[nodiscard]] godot::PackedInt32Array get_all_group_ids() const;
    [[nodiscard]] godot::PackedStringArray get_all_group_titles() const;
    [[nodiscard]] int32_t get_group_count() const;
};

} // namespace ideam::godot_ext

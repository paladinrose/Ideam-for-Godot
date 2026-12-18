#pragma once

/**
 * @file location.h
 * @brief Spatial `Narreme` (Location / Place) tracking occupants and directed graph reachability.
 */

#include "export.h"

#include "godot/narratives/narreme.h"
#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

class Character;
class Prop;

/**
 * @brief Spatial node (or symbolic Place) containing Characters, Props, and directed connections.
 */
class IDEAM_NARRATIVE_AI_API Location : public Narreme {
    GDCLASS(Location, Narreme)

protected:
    static void _bind_methods();

private:
    godot::TypedArray<IdeamResourceLink> character_links;
    godot::TypedArray<IdeamResourceLink> prop_links;
    godot::TypedArray<IdeamResourceLink> connected_location_links;

    void _insert_character_at_direct(int p_index, const godot::Ref<Character> &p_character);
    void _remove_character_at_direct(int p_index);
    void _insert_prop_at_direct(int p_index, const godot::Ref<Prop> &p_prop);
    void _remove_prop_at_direct(int p_index);
    void _insert_connected_location_at_direct(int p_index, const godot::Ref<Location> &p_target);
    void _remove_connected_location_at_direct(int p_index);
    void _remove_connected_location_direct(const godot::Ref<Location> &p_target);

public:
    Location();
    ~Location() override;

    void initialize() override;

    void set_character_links(const godot::TypedArray<IdeamResourceLink> &p_links);
    [[nodiscard]] godot::TypedArray<IdeamResourceLink> get_character_links() const;

    void set_characters(const godot::TypedArray<Character> &p_characters);
    [[nodiscard]] godot::TypedArray<Character> get_characters() const;

    void set_prop_links(const godot::TypedArray<IdeamResourceLink> &p_links);
    [[nodiscard]] godot::TypedArray<IdeamResourceLink> get_prop_links() const;

    void set_props(const godot::TypedArray<Prop> &p_props);
    [[nodiscard]] godot::TypedArray<Prop> get_props() const;

    void set_connected_location_links(const godot::TypedArray<IdeamResourceLink> &p_links);
    [[nodiscard]] godot::TypedArray<IdeamResourceLink> get_connected_location_links() const;

    void set_connected_locations(const godot::TypedArray<Location> &p_locations);
    [[nodiscard]] godot::TypedArray<Location> get_connected_locations() const;

    // Character containment
    int character_entrance(const godot::Ref<Character> &character);
    [[nodiscard]] int get_character_id(const godot::Ref<Character> &character) const;
    [[nodiscard]] bool has_character(const godot::Ref<Character> &character) const;
    bool character_exit(const godot::Ref<Character> &character);
    bool character_exit_at(int character_ID);

    // Prop containment
    int prop_entrance(const godot::Ref<Prop> &prop);
    [[nodiscard]] int get_prop_id(const godot::Ref<Prop> &prop) const;
    [[nodiscard]] bool has_prop(const godot::Ref<Prop> &prop) const;
    bool prop_exit(const godot::Ref<Prop> &prop);
    bool prop_exit_at(int prop_ID);

    // Directed graph topology & BFS pathfinding
    int connect_location(const godot::Ref<Location> &target, bool bidirectional = false);
    bool disconnect_location(const godot::Ref<Location> &target, bool bidirectional = false);
    bool disconnect_location_at(int connection_id);
    [[nodiscard]] int get_connected_location_id(const godot::Ref<Location> &target) const;
    [[nodiscard]] bool is_connected_to(const godot::Ref<Location> &target) const;
    [[nodiscard]] bool has_connections() const;
    [[nodiscard]] int get_connection_count() const;

    [[nodiscard]] godot::TypedArray<Location> find_path_to(const godot::Ref<Location> &target, int max_depth = 64) const;
    [[nodiscard]] bool has_path_to(const godot::Ref<Location> &target, int max_depth = 64) const;
    [[nodiscard]] int get_distance_to(const godot::Ref<Location> &target, int max_depth = 64) const;
    [[nodiscard]] godot::TypedArray<Location> get_reachable_locations(int max_depth = 64) const;

    // Condition overrides
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_narrative_condition_descriptors(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] godot::Array get_narrative_conditions(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] NarremeConditionStatus check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme = nullptr) const override;
    [[nodiscard]] godot::String get_class_name_str() const override;
};

} // namespace ideam::godot_ext

#pragma once

/**
 * @file character.h
 * @brief Character / Role `Narreme` holding spatial location, possessions, relationships, and plot goals.
 */

#include "export.h"

#include "godot/narratives/narreme.h"
#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

class Location;
class Plot;
class Prop;
class Relationship;

/**
 * @brief Interactive agent (or symbolic Role) within a `Narrative`.
 */
class IDEAM_NARRATIVE_AI_API Character : public Narreme {
    GDCLASS(Character, Narreme)

protected:
    static void _bind_methods();

private:
    godot::Ref<IdeamResourceLink> current_location_link;
    godot::TypedArray<IdeamResourceLink> possession_links;
    godot::TypedArray<Relationship> relationships;
    godot::TypedArray<IdeamResourceLink> goal_links;

    void _apply_location_direct(const godot::Ref<Location> &p_new_location);
    void _insert_possession_at_direct(int p_index, const godot::Ref<Prop> &p_prop);
    void _remove_possession_at_direct(int p_index);
    void _insert_goal_at_direct(int p_index, const godot::Ref<Plot> &p_goal);
    void _remove_goal_at_direct(int p_index);
    void _insert_relationship_at_direct(int p_index, const godot::Ref<Relationship> &p_relationship);
    void _remove_relationship_at_direct(int p_index);
    void _set_relationship_relation_direct(int p_id, const godot::Ref<Narreme> &p_new_relation);
    void _set_relationship_title_direct(int p_id, const godot::String &p_new_title);

public:
    Character();
    ~Character() override;

    void initialize() override;

    void set_current_location_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_current_location_link() const;

    void set_current_location(const godot::Ref<Location> &p_location);
    [[nodiscard]] godot::Ref<Location> get_current_location() const;

    void set_possession_links(const godot::TypedArray<IdeamResourceLink> &p_links);
    [[nodiscard]] godot::TypedArray<IdeamResourceLink> get_possession_links() const;

    void set_possessions(const godot::TypedArray<Prop> &p_possessions);
    [[nodiscard]] godot::TypedArray<Prop> get_possessions() const;

    void set_relationships(const godot::TypedArray<Relationship> &p_relationships);
    [[nodiscard]] godot::TypedArray<Relationship> get_relationships() const;

    void set_goal_links(const godot::TypedArray<IdeamResourceLink> &p_links);
    [[nodiscard]] godot::TypedArray<IdeamResourceLink> get_goal_links() const;

    void set_goals(const godot::TypedArray<Plot> &p_goals);
    [[nodiscard]] godot::TypedArray<Plot> get_goals() const;

    // Location management
    void enter_location(const godot::Ref<Location> &newLocation);
    void leave_current_location();

    // Possession management
    int take_possession(const godot::Ref<Prop> &possession);
    [[nodiscard]] int get_possession_id(const godot::Ref<Prop> &possession) const;
    [[nodiscard]] bool has_possession_of(const godot::Ref<Prop> &possession) const;
    void lose_possession(const godot::Ref<Prop> &possession);
    void lose_possession_at(int id);

    // Goal management
    int set_goal(const godot::Ref<Plot> &goal);
    [[nodiscard]] int get_goal_id(const godot::Ref<Plot> &goal) const;
    [[nodiscard]] bool has_goal(const godot::Ref<Plot> &goal) const;
    void remove_goal(const godot::Ref<Plot> &goal);
    void remove_goal_at(int goal_ID);
    int check_goal_status(const godot::Ref<Plot> &goal);
    int check_goal_status_at(int goal_ID);
    void goal_success(int goal_ID);
    void goal_fail(int goal_ID);

    // Relationship management
    int begin_relationship(const godot::Ref<Narreme> &relation, const godot::String &title);
    bool end_relationship(const godot::Ref<Relationship> &relationship);
    bool end_relationship_at(int id);
    bool change_relation(int id, const godot::Ref<Narreme> &newRelation);
    bool change_relationship(int id, const godot::String &newTitle);
    [[nodiscard]] int get_relationship_id(const godot::String &title) const;
    [[nodiscard]] godot::TypedArray<int> get_relation_ids(const godot::Ref<Narreme> &target) const;

    // Condition overrides
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_narrative_condition_descriptors(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] godot::Array get_narrative_conditions(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] NarremeConditionStatus check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme = nullptr) const override;
    [[nodiscard]] godot::String get_class_name_str() const override;
};

} // namespace ideam::godot_ext

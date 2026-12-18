#pragma once

/**
 * @file prop.h
 * @brief Object / Symbol `Narreme` representing physical items and their possessor/location state.
 */

#include "export.h"

#include "godot/narratives/narreme.h"
#include "godot/narratives/narremes/character.h"
#include "godot/utilities/ideam_resource_link.h"

namespace ideam::godot_ext {

class Location;

/**
 * @brief Physical item or symbolic object owned by a `Character` or placed at a `Location`.
 */
class IDEAM_NARRATIVE_AI_API Prop : public Narreme {
    GDCLASS(Prop, Narreme)

protected:
    static void _bind_methods();

private:
    godot::Ref<IdeamResourceLink> possessor_link;
    godot::Ref<IdeamResourceLink> current_location_link;

    void _apply_possessor_direct(const godot::Ref<Character> &p_new_possessor, bool p_as_lost = false);
    void _apply_location_direct(const godot::Ref<Location> &p_new_location);

public:
    Prop();
    ~Prop() override;

    void initialize() override;

    void set_possessor_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_possessor_link() const;

    void set_possessor(const godot::Ref<Character> &p_possessor);
    [[nodiscard]] godot::Ref<Character> get_possessor() const;

    void set_current_location_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_current_location_link() const;

    void set_current_location(const godot::Ref<Location> &p_location);
    [[nodiscard]] godot::Ref<Location> get_current_location() const;

    void taken_by(const godot::Ref<Character> &new_possessor);
    void released_by(const godot::Ref<Character> &old_possessor);
    void become_lost();
    void found_by(const godot::Ref<Character> &finder);

    void enter_location(const godot::Ref<Location> &new_location);
    void leave_current_location();

    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_narrative_condition_descriptors(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] godot::Array get_narrative_conditions(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] NarremeConditionStatus check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme = nullptr) const override;
    [[nodiscard]] godot::String get_class_name_str() const override;
};

} // namespace ideam::godot_ext

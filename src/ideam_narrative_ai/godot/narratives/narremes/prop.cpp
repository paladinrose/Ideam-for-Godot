#include "godot/narratives/narremes/prop.h"

#include "godot/narratives/narremes/character.h"
#include "godot/narratives/narremes/location.h"
#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>

namespace ideam::godot_ext {

void Prop::_bind_methods() {
    using namespace godot;

    IdeamResourceRegistry::register_property_link_type("Prop", "possessor", "Character");

    ClassDB::bind_method(D_METHOD("set_possessor_link", "possessor"), &Prop::set_possessor_link);
    ClassDB::bind_method(D_METHOD("get_possessor_link"), &Prop::get_possessor_link);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "possessor", PROPERTY_HINT_RESOURCE_TYPE, "IdeamResourceLink"), "set_possessor_link", "get_possessor_link");

    ClassDB::bind_method(D_METHOD("set_possessor", "possessor"), &Prop::set_possessor);
    ClassDB::bind_method(D_METHOD("get_possessor"), &Prop::get_possessor);

    IdeamResourceRegistry::register_property_link_type("Prop", "current_location", "Location");

    ClassDB::bind_method(D_METHOD("set_current_location_link", "current_location"), &Prop::set_current_location_link);
    ClassDB::bind_method(D_METHOD("get_current_location_link"), &Prop::get_current_location_link);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "current_location", PROPERTY_HINT_RESOURCE_TYPE, "IdeamResourceLink"), "set_current_location_link", "get_current_location_link");

    ClassDB::bind_method(D_METHOD("set_current_location", "current_location"), &Prop::set_current_location);
    ClassDB::bind_method(D_METHOD("get_current_location"), &Prop::get_current_location);

    ClassDB::bind_method(D_METHOD("taken_by", "new_possessor"), &Prop::taken_by);
    ClassDB::bind_method(D_METHOD("released_by", "old_possessor"), &Prop::released_by);
    ClassDB::bind_method(D_METHOD("become_lost"), &Prop::become_lost);
    ClassDB::bind_method(D_METHOD("found_by", "finder"), &Prop::found_by);
    ClassDB::bind_method(D_METHOD("enter_location", "new_location"), &Prop::enter_location);
    ClassDB::bind_method(D_METHOD("leave_current_location"), &Prop::leave_current_location);

    ADD_SIGNAL(MethodInfo("taken", PropertyInfo(Variant::OBJECT, "takenBy", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("released", PropertyInfo(Variant::OBJECT, "releasedBy", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("became_lost"));
    ADD_SIGNAL(MethodInfo("found", PropertyInfo(Variant::OBJECT, "foundBy", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("location_entered", PropertyInfo(Variant::OBJECT, "new_location", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
    ADD_SIGNAL(MethodInfo("location_exited", PropertyInfo(Variant::OBJECT, "previous_location", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
}

Prop::Prop() = default;
Prop::~Prop() = default;

void Prop::initialize() {
    Narreme::initialize();
}

void Prop::set_possessor_link(const godot::Ref<IdeamResourceLink> &p_link) {
    if (possessor_link == p_link) return;
    possessor_link = p_link;
    if (possessor_link.is_valid() && godot::String(possessor_link->get_expected_class()).is_empty()) {
        possessor_link->set_expected_class("Character");
    }
    emit_changed();
}
godot::Ref<IdeamResourceLink> Prop::get_possessor_link() const { return possessor_link; }

void Prop::set_possessor(const godot::Ref<Character> &p_possessor) {
    if (p_possessor.is_valid()) {
        possessor_link = IdeamResourceLink::from_resource(p_possessor, "Character");
    } else {
        possessor_link.unref();
    }
    emit_changed();
}
godot::Ref<Character> Prop::get_possessor() const {
    return possessor_link.is_valid() ? possessor_link->resolve_as<Character>() : godot::Ref<Character>();
}

void Prop::set_current_location_link(const godot::Ref<IdeamResourceLink> &p_link) {
    if (current_location_link == p_link) return;
    current_location_link = p_link;
    if (current_location_link.is_valid() && godot::String(current_location_link->get_expected_class()).is_empty()) {
        current_location_link->set_expected_class("Location");
    }
    emit_changed();
}
godot::Ref<IdeamResourceLink> Prop::get_current_location_link() const { return current_location_link; }

void Prop::set_current_location(const godot::Ref<Location> &p_location) {
    if (p_location.is_valid()) {
        current_location_link = IdeamResourceLink::from_resource(p_location, "Location");
    } else {
        current_location_link.unref();
    }
    emit_changed();
}
godot::Ref<Location> Prop::get_current_location() const {
    return current_location_link.is_valid() ? current_location_link->resolve_as<Location>() : godot::Ref<Location>();
}

void Prop::_apply_possessor_direct(const godot::Ref<Character> &p_new_possessor, bool p_as_lost) {
    const godot::Ref<Character> old_possessor = get_possessor();
    if (!p_new_possessor.is_valid()) {
        possessor_link.unref();
        if (old_possessor.is_valid()) emit_signal("released", old_possessor);
        if (p_as_lost) emit_signal("became_lost");
    } else if (!old_possessor.is_valid()) {
        possessor_link = IdeamResourceLink::from_resource(p_new_possessor, "Character");
        emit_signal("found", p_new_possessor);
    } else if (old_possessor != p_new_possessor) {
        possessor_link = IdeamResourceLink::from_resource(p_new_possessor, "Character");
        emit_signal("taken", p_new_possessor);
    }
    emit_changed();
}

void Prop::_apply_location_direct(const godot::Ref<Location> &p_new_location) {
    const godot::Ref<Location> old_loc = get_current_location();
    if (p_new_location == old_loc) return;
    if (old_loc.is_valid()) {
        current_location_link.unref();
        emit_signal("location_exited", old_loc);
    }
    if (p_new_location.is_valid()) {
        current_location_link = IdeamResourceLink::from_resource(p_new_location, "Location");
        emit_signal("location_entered", p_new_location);
    } else {
        current_location_link.unref();
    }
    emit_changed();
}

void Prop::taken_by(const godot::Ref<Character> &new_possessor) {
    const godot::Ref<Character> cur_possessor = get_possessor();
    if (!cur_possessor.is_valid()) {
        found_by(new_possessor);
        return;
    }
    if (cur_possessor == new_possessor) return;
    if (_can_record_undo()) {
        undo_redo_->create_action("Prop Taken By Character");
        undo_redo_->add_do_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(new_possessor, false));
        undo_redo_->add_undo_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(cur_possessor, false));
        undo_redo_->commit_action();
    } else {
        _apply_possessor_direct(new_possessor, false);
    }
}

void Prop::released_by(const godot::Ref<Character> &old_possessor) {
    const godot::Ref<Character> cur_possessor = get_possessor();
    if (old_possessor != cur_possessor || !cur_possessor.is_valid()) return;
    if (_can_record_undo()) {
        undo_redo_->create_action("Prop Released By Character");
        undo_redo_->add_do_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(godot::Ref<Character>(), false));
        undo_redo_->add_undo_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(old_possessor, false));
        undo_redo_->commit_action();
    } else {
        _apply_possessor_direct(godot::Ref<Character>(), false);
    }
}

void Prop::become_lost() {
    if (_can_record_undo()) {
        const godot::Ref<Character> old_possessor = get_possessor();
        undo_redo_->create_action("Prop Become Lost");
        undo_redo_->add_do_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(godot::Ref<Character>(), true));
        undo_redo_->add_undo_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(old_possessor, false));
        undo_redo_->commit_action();
    } else {
        _apply_possessor_direct(godot::Ref<Character>(), true);
    }
}

void Prop::found_by(const godot::Ref<Character> &finder) {
    if (_can_record_undo()) {
        const godot::Ref<Character> old_possessor = get_possessor();
        undo_redo_->create_action("Prop Found By Character");
        undo_redo_->add_do_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(finder, false));
        undo_redo_->add_undo_method(callable_mp(this, &Prop::_apply_possessor_direct).bind(old_possessor, !old_possessor.is_valid()));
        undo_redo_->commit_action();
    } else {
        _apply_possessor_direct(finder, false);
    }
}

void Prop::enter_location(const godot::Ref<Location> &new_location) {
    const godot::Ref<Location> old_location = get_current_location();
    if (new_location == old_location) return;
    if (_can_record_undo()) {
        undo_redo_->create_action("Prop Enter Location");
        undo_redo_->add_do_method(callable_mp(this, &Prop::_apply_location_direct).bind(new_location));
        undo_redo_->add_undo_method(callable_mp(this, &Prop::_apply_location_direct).bind(old_location));
        undo_redo_->commit_action();
    } else {
        _apply_location_direct(new_location);
    }
}

void Prop::leave_current_location() {
    const godot::Ref<Location> old_location = get_current_location();
    if (!old_location.is_valid()) return;
    if (_can_record_undo()) {
        undo_redo_->create_action("Prop Leave Location");
        undo_redo_->add_do_method(callable_mp(this, &Prop::_apply_location_direct).bind(godot::Ref<Location>()));
        undo_redo_->add_undo_method(callable_mp(this, &Prop::_apply_location_direct).bind(old_location));
        undo_redo_->commit_action();
    } else {
        _apply_location_direct(godot::Ref<Location>());
    }
}

godot::TypedArray<godot::Dictionary> Prop::get_narrative_condition_descriptors(Narreme *p_narreme) const {
    godot::TypedArray<godot::Dictionary> out;
    auto make_tags = [](std::initializer_list<const char *> p_list) {
        godot::PackedStringArray tags;
        for (const char *t : p_list) tags.append(godot::String(t));
        return tags;
    };

    if (p_narreme != nullptr) {
        const godot::String class_name = p_narreme->get_class_name_str();
        if (class_name == "Character") {
            out.append(make_condition_descriptor(0, "prop.possessed_by", "is possessed by", "Possession", "Possession", "Owner", make_tags({"possession", "ownership", "prop"}), true, "Character"));
            out.append(make_condition_descriptor(1, "prop.co_located_with_character", "is at the same location as", "Locative_relation", "Figure", "Ground", make_tags({"spatial", "co_location", "prop"}), true, "Character"));
        } else if (class_name == "Prop") {
            out.append(make_condition_descriptor(0, "prop.is_same", "is", "Identity", "Entity", "Compare_entity", make_tags({"identity", "prop"}), true, "Prop"));
            out.append(make_condition_descriptor(1, "prop.shares_possessor_with", "has the same possessor as", "Possession", "Possession", "Co_possession", make_tags({"possession", "ownership", "shared"}), true, "Prop"));
            out.append(make_condition_descriptor(2, "prop.co_located_with_prop", "is at the same location as", "Locative_relation", "Figure", "Ground", make_tags({"spatial", "co_location", "prop"}), true, "Prop"));
        } else if (class_name == "Location") {
            out.append(make_condition_descriptor(0, "prop.located_at", "is at", "Locative_relation", "Figure", "Ground", make_tags({"spatial", "location", "prop"}), true, "Location"));
        }
    } else {
        out.append(make_condition_descriptor(0, "prop.is_lost", "is lost", "Possession", "Possession", "", make_tags({"possession", "lost", "unlocated"}), false));
        out.append(make_condition_descriptor(1, "prop.has_possessor", "has possessor", "Possession", "Possession", "", make_tags({"possession", "ownership"}), false));
        out.append(make_condition_descriptor(2, "prop.is_somewhere", "is somewhere", "Locative_relation", "Figure", "", make_tags({"spatial", "location"}), false));
    }
    return out;
}

godot::Array Prop::get_narrative_conditions(Narreme *p_narreme) const {
    return Narreme::get_narrative_conditions(p_narreme);
}

NarremeConditionStatus Prop::check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme) const {
    if (p_conditional_narreme) {
        const godot::String class_name = p_conditional_narreme->get_class_name_str();
        if (class_name == "Character") {
            Character *conditional_character = godot::Object::cast_to<Character>(p_conditional_narreme);
            if (!conditional_character) return NarremeConditionStatus::UNKNOWN;
            if (p_condition_id == 0) {
                const bool matches = possessor_link.is_valid()
                        && possessor_link->matches_resource(godot::Ref<Character>(conditional_character));
                return matches ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            }
            if (p_condition_id == 1) return (conditional_character->get_current_location() == get_current_location()) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
        } else if (class_name == "Prop") {
            Prop *conditional_prop = godot::Object::cast_to<Prop>(p_conditional_narreme);
            if (!conditional_prop) return NarremeConditionStatus::UNKNOWN;
            if (p_condition_id == 0) return (conditional_prop == this) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            if (p_condition_id == 1) return (conditional_prop->get_possessor() == get_possessor()) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            if (p_condition_id == 2) return (conditional_prop->get_current_location() == get_current_location()) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
        } else if (class_name == "Location") {
            const godot::Ref<Location> conditional_location(godot::Object::cast_to<Location>(p_conditional_narreme));
            if (!conditional_location.is_valid()) return NarremeConditionStatus::UNKNOWN;
            if (p_condition_id == 0) {
                const bool matches = current_location_link.is_valid()
                        && current_location_link->matches_resource(conditional_location);
                return matches ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            }
        }
    } else {
        switch (p_condition_id) {
            case 0: return (!get_possessor().is_valid() && !get_current_location().is_valid()) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 1: return (get_possessor().is_valid()) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 2: return (get_current_location().is_valid()) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
        }
    }
    return NarremeConditionStatus::UNKNOWN;
}

godot::String Prop::get_class_name_str() const {
    return "Prop";
}

} // namespace ideam::godot_ext

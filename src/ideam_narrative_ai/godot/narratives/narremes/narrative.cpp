#include "godot/narratives/narremes/narrative.h"

#include "godot/narratives/helpers/narrative_condition.h"
#include "godot/narratives/helpers/plot_event.h"
#include "godot/narratives/helpers/relationship.h"
#include "godot/narratives/narremes/character.h"
#include "godot/narratives/narremes/incident.h"
#include "godot/narratives/narremes/location.h"
#include "godot/narratives/narremes/plot.h"
#include "godot/narratives/narremes/prop.h"
#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>

namespace ideam::godot_ext {

namespace {

template <typename T>
void register_roster_items(
    const godot::TypedArray<T> &p_arr,
    const godot::Ref<NarrativeMetadataResource> &p_default_metadata = godot::Ref<NarrativeMetadataResource>()
) {
    for (int i = 0; i < p_arr.size(); ++i) {
        const godot::Ref<T> item = p_arr[i];
        if (item.is_valid()) {
            IdeamResourceRegistry::register_resource(item);
            if (p_default_metadata.is_valid() && item->get_metadata().is_null()) {
                item->set_metadata(p_default_metadata);
            }
        }
    }
}

template <typename T>
void propagate_metadata_to_item(
    const godot::Ref<T> &p_item,
    const godot::Ref<NarrativeMetadataResource> &p_metadata,
    bool p_overwrite = false
) {
    if (p_metadata.is_null() || p_item.is_null()) return;
    if (p_overwrite || p_item->get_metadata().is_null()) {
        p_item->set_metadata(p_metadata);
    }
}

template <typename T>
void apply_metadata_to_roster_items(
    const godot::TypedArray<T> &p_arr,
    const godot::Ref<NarrativeMetadataResource> &p_metadata,
    bool p_overwrite = false
) {
    if (p_metadata.is_null()) return;
    for (int i = 0; i < p_arr.size(); ++i) {
        propagate_metadata_to_item(godot::Ref<T>(p_arr[i]), p_metadata, p_overwrite);
    }
}

template <typename T>
godot::TypedArray<godot::String> gather_names_impl(const godot::TypedArray<T> &p_arr) {
    godot::TypedArray<godot::String> names;
    for (int i = 0; i < p_arr.size(); ++i) {
        const godot::Ref<T> item = p_arr[i];
        if (item.is_valid()) names.append(item->get_official_name());
    }
    return names;
}

template <typename T>
int get_item_id_impl(const godot::TypedArray<T> &p_arr, const godot::Ref<T> &p_item) {
    for (int i = 0; i < p_arr.size(); ++i) {
        if (godot::Ref<T>(p_arr[i]) == p_item) return i;
    }
    return -1;
}

godot::TypedArray<int> find_slots_filling_literal(const godot::TypedArray<int> &p_assignments, int p_literal_id) {
    godot::TypedArray<int> out;
    for (int i = 0; i < p_assignments.size(); ++i) {
        if (static_cast<int>(p_assignments[i]) == p_literal_id) out.append(i);
    }
    return out;
}

bool is_index_masked(const godot::TypedArray<int> &p_mask, int p_idx) {
    for (int i = 0; i < p_mask.size(); ++i) {
        if (static_cast<int>(p_mask[i]) == p_idx) return true;
    }
    return false;
}

} // namespace

void Narrative::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_begin_narrative_on_ready", "begin_narrative_on_ready"), &Narrative::set_begin_narrative_on_ready);
    ClassDB::bind_method(D_METHOD("get_begin_narrative_on_ready"), &Narrative::get_begin_narrative_on_ready);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "begin_narrative_on_ready"), "set_begin_narrative_on_ready", "get_begin_narrative_on_ready");

    ClassDB::bind_method(D_METHOD("set_characters", "characters"), &Narrative::set_characters);
    ClassDB::bind_method(D_METHOD("get_characters"), &Narrative::get_characters);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "characters", PROPERTY_HINT_ARRAY_TYPE, "Character"), "set_characters", "get_characters");
    ClassDB::bind_method(D_METHOD("set_roles", "roles"), &Narrative::set_roles);
    ClassDB::bind_method(D_METHOD("get_roles"), &Narrative::get_roles);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "roles", PROPERTY_HINT_ARRAY_TYPE, "Character"), "set_roles", "get_roles");
    ClassDB::bind_method(D_METHOD("set_role_assignments", "role_assignments"), &Narrative::set_role_assignments);
    ClassDB::bind_method(D_METHOD("get_role_assignments"), &Narrative::get_role_assignments);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "role_assignments", PROPERTY_HINT_ARRAY_TYPE, "int"), "set_role_assignments", "get_role_assignments");

    ClassDB::bind_method(D_METHOD("set_props", "props"), &Narrative::set_props);
    ClassDB::bind_method(D_METHOD("get_props"), &Narrative::get_props);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "props", PROPERTY_HINT_ARRAY_TYPE, "Prop"), "set_props", "get_props");
    ClassDB::bind_method(D_METHOD("set_symbols", "symbols"), &Narrative::set_symbols);
    ClassDB::bind_method(D_METHOD("get_symbols"), &Narrative::get_symbols);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "symbols", PROPERTY_HINT_ARRAY_TYPE, "Prop"), "set_symbols", "get_symbols");
    ClassDB::bind_method(D_METHOD("set_symbol_assignments", "symbol_assignments"), &Narrative::set_symbol_assignments);
    ClassDB::bind_method(D_METHOD("get_symbol_assignments"), &Narrative::get_symbol_assignments);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "symbol_assignments", PROPERTY_HINT_ARRAY_TYPE, "int"), "set_symbol_assignments", "get_symbol_assignments");

    ClassDB::bind_method(D_METHOD("set_locations", "locations"), &Narrative::set_locations);
    ClassDB::bind_method(D_METHOD("get_locations"), &Narrative::get_locations);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "locations", PROPERTY_HINT_ARRAY_TYPE, "Location"), "set_locations", "get_locations");
    ClassDB::bind_method(D_METHOD("set_places", "places"), &Narrative::set_places);
    ClassDB::bind_method(D_METHOD("get_places"), &Narrative::get_places);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "places", PROPERTY_HINT_ARRAY_TYPE, "Location"), "set_places", "get_places");
    ClassDB::bind_method(D_METHOD("set_place_assignments", "place_assignments"), &Narrative::set_place_assignments);
    ClassDB::bind_method(D_METHOD("get_place_assignments"), &Narrative::get_place_assignments);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "place_assignments", PROPERTY_HINT_ARRAY_TYPE, "int"), "set_place_assignments", "get_place_assignments");

    ClassDB::bind_method(D_METHOD("set_incidents", "incidents"), &Narrative::set_incidents);
    ClassDB::bind_method(D_METHOD("get_incidents"), &Narrative::get_incidents);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "incidents", PROPERTY_HINT_ARRAY_TYPE, "Incident"), "set_incidents", "get_incidents");
    ClassDB::bind_method(D_METHOD("set_moments", "moments"), &Narrative::set_moments);
    ClassDB::bind_method(D_METHOD("get_moments"), &Narrative::get_moments);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "moments", PROPERTY_HINT_ARRAY_TYPE, "Incident"), "set_moments", "get_moments");
    ClassDB::bind_method(D_METHOD("set_moment_assignments", "moment_assignments"), &Narrative::set_moment_assignments);
    ClassDB::bind_method(D_METHOD("get_moment_assignments"), &Narrative::get_moment_assignments);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "moment_assignments", PROPERTY_HINT_ARRAY_TYPE, "int"), "set_moment_assignments", "get_moment_assignments");

    ClassDB::bind_method(D_METHOD("set_plots", "plots"), &Narrative::set_plots);
    ClassDB::bind_method(D_METHOD("get_plots"), &Narrative::get_plots);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "plots", PROPERTY_HINT_ARRAY_TYPE, "Plot"), "set_plots", "get_plots");
    ClassDB::bind_method(D_METHOD("set_stories", "stories"), &Narrative::set_stories);
    ClassDB::bind_method(D_METHOD("get_stories"), &Narrative::get_stories);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "stories", PROPERTY_HINT_ARRAY_TYPE, "Plot"), "set_stories", "get_stories");
    ClassDB::bind_method(D_METHOD("set_story_assignments", "story_assignments"), &Narrative::set_story_assignments);
    ClassDB::bind_method(D_METHOD("get_story_assignments"), &Narrative::get_story_assignments);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "story_assignments", PROPERTY_HINT_ARRAY_TYPE, "int"), "set_story_assignments", "get_story_assignments");

    ClassDB::bind_method(D_METHOD("setup_narrative"), &Narrative::setup_narrative);
    ClassDB::bind_method(D_METHOD("begin_narrative"), &Narrative::begin_narrative);
    ClassDB::bind_method(D_METHOD("end_narrative"), &Narrative::end_narrative);
    ClassDB::bind_method(D_METHOD("get_symbolic_forms"), &Narrative::get_symbolic_forms);
    ClassDB::bind_method(D_METHOD("get_symbolic_lists"), &Narrative::get_symbolic_lists);
    ClassDB::bind_method(D_METHOD("find_literal_from_symbolic", "narreme"), &Narrative::find_literal_from_symbolic);
    ClassDB::bind_method(D_METHOD("find_narreme_from_symbolic_relationship", "relationship"), &Narrative::find_narreme_from_symbolic_relationship);
    ClassDB::bind_method(D_METHOD("path_has_changed", "node"), &Narrative::path_has_changed);

    ClassDB::bind_method(D_METHOD("propagate_undo_redo", "undo_redo"), &Narrative::propagate_undo_redo);
    ClassDB::bind_method(D_METHOD("find_symbolic_from_literal", "narreme"), &Narrative::find_symbolic_from_literal);
    ClassDB::bind_method(D_METHOD("get_all_narremes", "filter", "class_filter"), &Narrative::get_all_narremes, DEFVAL(FILTER_ALL), DEFVAL(String()));
    ClassDB::bind_method(D_METHOD("is_narreme_symbolic", "narreme"), &Narrative::is_narreme_symbolic);
    ClassDB::bind_method(D_METHOD("is_narreme_literal", "narreme"), &Narrative::is_narreme_literal);

    ClassDB::bind_method(D_METHOD("convert_character_to_role", "character_id"), &Narrative::convert_character_to_role);
    ClassDB::bind_method(D_METHOD("convert_role_to_character", "role_id"), &Narrative::convert_role_to_character);
    ClassDB::bind_method(D_METHOD("convert_prop_to_symbol", "prop_id"), &Narrative::convert_prop_to_symbol);
    ClassDB::bind_method(D_METHOD("convert_symbol_to_prop", "symbol_id"), &Narrative::convert_symbol_to_prop);
    ClassDB::bind_method(D_METHOD("convert_location_to_place", "location_id"), &Narrative::convert_location_to_place);
    ClassDB::bind_method(D_METHOD("convert_place_to_location", "place_id"), &Narrative::convert_place_to_location);
    ClassDB::bind_method(D_METHOD("convert_incident_to_moment", "incident_id"), &Narrative::convert_incident_to_moment);
    ClassDB::bind_method(D_METHOD("convert_moment_to_incident", "moment_id"), &Narrative::convert_moment_to_incident);
    ClassDB::bind_method(D_METHOD("convert_plot_to_story", "plot_id"), &Narrative::convert_plot_to_story);
    ClassDB::bind_method(D_METHOD("convert_story_to_plot", "story_id"), &Narrative::convert_story_to_plot);
    ClassDB::bind_method(D_METHOD("convert_to_symbolic", "narreme"), &Narrative::convert_to_symbolic);
    ClassDB::bind_method(D_METHOD("convert_to_literal", "narreme"), &Narrative::convert_to_literal);

    ClassDB::bind_method(D_METHOD("instantiate_character_from_role", "role_id", "new_name", "auto_fill", "replace_type"), &Narrative::instantiate_character_from_role, DEFVAL(String()), DEFVAL(true), DEFVAL(REPLACE_SYMBOLIC));
    ClassDB::bind_method(D_METHOD("instantiate_prop_from_symbol", "symbol_id", "new_name", "auto_fill", "replace_type"), &Narrative::instantiate_prop_from_symbol, DEFVAL(String()), DEFVAL(true), DEFVAL(REPLACE_SYMBOLIC));
    ClassDB::bind_method(D_METHOD("instantiate_location_from_place", "place_id", "new_name", "auto_fill", "replace_type"), &Narrative::instantiate_location_from_place, DEFVAL(String()), DEFVAL(true), DEFVAL(REPLACE_SYMBOLIC));
    ClassDB::bind_method(D_METHOD("instantiate_incident_from_moment", "moment_id", "new_name", "auto_fill", "replace_type"), &Narrative::instantiate_incident_from_moment, DEFVAL(String()), DEFVAL(true), DEFVAL(REPLACE_SYMBOLIC));
    ClassDB::bind_method(D_METHOD("instantiate_plot_from_story", "story_id", "new_name", "auto_fill", "replace_type"), &Narrative::instantiate_plot_from_story, DEFVAL(String()), DEFVAL(true), DEFVAL(REPLACE_SYMBOLIC));
    ClassDB::bind_method(D_METHOD("instantiate_literal_from_symbolic", "symbolic", "new_name", "auto_fill"), &Narrative::instantiate_literal_from_symbolic, DEFVAL(String()), DEFVAL(true));

    ClassDB::bind_method(D_METHOD("gather_character_names"), &Narrative::gather_character_names);
    ClassDB::bind_method(D_METHOD("add_character", "new_character"), &Narrative::add_character);
    ClassDB::bind_method(D_METHOD("get_character_id", "character"), &Narrative::get_character_id);
    ClassDB::bind_method(D_METHOD("has_character", "character"), &Narrative::has_character);
    ClassDB::bind_method(D_METHOD("remove_character", "character"), &Narrative::remove_character);
    ClassDB::bind_method(D_METHOD("remove_character_at", "character_ID"), &Narrative::remove_character_at);
    ClassDB::bind_method(D_METHOD("get_all_roles_character_is_filling", "character_ID"), &Narrative::get_all_roles_character_is_filling);
    ClassDB::bind_method(D_METHOD("gather_role_names"), &Narrative::gather_role_names);
    ClassDB::bind_method(D_METHOD("add_role", "new_role"), &Narrative::add_role);
    ClassDB::bind_method(D_METHOD("get_role_id", "role"), &Narrative::get_role_id);
    ClassDB::bind_method(D_METHOD("has_role", "role"), &Narrative::has_role);
    ClassDB::bind_method(D_METHOD("remove_role", "role"), &Narrative::remove_role);
    ClassDB::bind_method(D_METHOD("remove_role_at", "role_ID"), &Narrative::remove_role_at);
    ClassDB::bind_method(D_METHOD("get_best_fit_character_for_role", "role_ID", "character_mask", "best_fit"), &Narrative::get_best_fit_character_for_role);
    ClassDB::bind_method(D_METHOD("fill_role", "role_ID", "character_ID", "replace_type"), &Narrative::fill_role);
    ClassDB::bind_method(D_METHOD("vacate_role", "role_ID"), &Narrative::vacate_role);

    ClassDB::bind_method(D_METHOD("gather_prop_names"), &Narrative::gather_prop_names);
    ClassDB::bind_method(D_METHOD("add_prop", "new_prop"), &Narrative::add_prop);
    ClassDB::bind_method(D_METHOD("get_prop_id", "prop"), &Narrative::get_prop_id);
    ClassDB::bind_method(D_METHOD("has_prop", "prop"), &Narrative::has_prop);
    ClassDB::bind_method(D_METHOD("remove_prop", "prop"), &Narrative::remove_prop);
    ClassDB::bind_method(D_METHOD("remove_prop_at", "prop_ID"), &Narrative::remove_prop_at);
    ClassDB::bind_method(D_METHOD("get_all_symbols_prop_is_filling", "prop_ID"), &Narrative::get_all_symbols_prop_is_filling);
    ClassDB::bind_method(D_METHOD("gather_symbol_names"), &Narrative::gather_symbol_names);
    ClassDB::bind_method(D_METHOD("add_symbol", "new_symbol"), &Narrative::add_symbol);
    ClassDB::bind_method(D_METHOD("get_symbol_id", "symbol"), &Narrative::get_symbol_id);
    ClassDB::bind_method(D_METHOD("has_symbol", "symbol"), &Narrative::has_symbol);
    ClassDB::bind_method(D_METHOD("remove_symbol", "symbol"), &Narrative::remove_symbol);
    ClassDB::bind_method(D_METHOD("remove_symbol_at", "symbol_ID"), &Narrative::remove_symbol_at);
    ClassDB::bind_method(D_METHOD("get_best_fit_prop_for_symbol", "symbol_ID", "prop_mask", "best_fit"), &Narrative::get_best_fit_prop_for_symbol);
    ClassDB::bind_method(D_METHOD("fill_symbol", "symbol_ID", "prop_ID", "replace_type"), &Narrative::fill_symbol);
    ClassDB::bind_method(D_METHOD("vacate_symbol", "symbol_ID"), &Narrative::vacate_symbol);

    ClassDB::bind_method(D_METHOD("gather_location_names"), &Narrative::gather_location_names);
    ClassDB::bind_method(D_METHOD("add_location", "new_location"), &Narrative::add_location);
    ClassDB::bind_method(D_METHOD("get_location_id", "location"), &Narrative::get_location_id);
    ClassDB::bind_method(D_METHOD("has_location", "location"), &Narrative::has_location);
    ClassDB::bind_method(D_METHOD("remove_location", "location"), &Narrative::remove_location);
    ClassDB::bind_method(D_METHOD("remove_location_at", "location_ID"), &Narrative::remove_location_at);
    ClassDB::bind_method(D_METHOD("get_all_places_location_is_filling", "location_ID"), &Narrative::get_all_places_location_is_filling);
    ClassDB::bind_method(D_METHOD("gather_place_names"), &Narrative::gather_place_names);
    ClassDB::bind_method(D_METHOD("add_place", "new_place"), &Narrative::add_place);
    ClassDB::bind_method(D_METHOD("get_place_id", "place"), &Narrative::get_place_id);
    ClassDB::bind_method(D_METHOD("has_place", "place"), &Narrative::has_place);
    ClassDB::bind_method(D_METHOD("remove_place", "place"), &Narrative::remove_place);
    ClassDB::bind_method(D_METHOD("remove_place_at", "place_ID"), &Narrative::remove_place_at);
    ClassDB::bind_method(D_METHOD("get_best_fit_location_for_place", "place_ID", "location_mask", "best_fit"), &Narrative::get_best_fit_location_for_place);
    ClassDB::bind_method(D_METHOD("fill_place", "place_ID", "location_ID", "replace_type"), &Narrative::fill_place);
    ClassDB::bind_method(D_METHOD("vacate_place", "place_ID"), &Narrative::vacate_place);

    ClassDB::bind_method(D_METHOD("gather_incident_names"), &Narrative::gather_incident_names);
    ClassDB::bind_method(D_METHOD("add_incident", "new_incident"), &Narrative::add_incident);
    ClassDB::bind_method(D_METHOD("get_incident_id", "incident"), &Narrative::get_incident_id);
    ClassDB::bind_method(D_METHOD("has_incident", "incident"), &Narrative::has_incident);
    ClassDB::bind_method(D_METHOD("remove_incident", "incident"), &Narrative::remove_incident);
    ClassDB::bind_method(D_METHOD("remove_incident_at", "incident_ID"), &Narrative::remove_incident_at);
    ClassDB::bind_method(D_METHOD("get_all_moments_incident_is_filling", "incident_ID"), &Narrative::get_all_moments_incident_is_filling);
    ClassDB::bind_method(D_METHOD("gather_moment_names"), &Narrative::gather_moment_names);
    ClassDB::bind_method(D_METHOD("add_moment", "new_moment"), &Narrative::add_moment);
    ClassDB::bind_method(D_METHOD("get_moment_id", "moment"), &Narrative::get_moment_id);
    ClassDB::bind_method(D_METHOD("has_moment", "moment"), &Narrative::has_moment);
    ClassDB::bind_method(D_METHOD("remove_moment", "moment"), &Narrative::remove_moment);
    ClassDB::bind_method(D_METHOD("remove_moment_at", "moment_ID"), &Narrative::remove_moment_at);
    ClassDB::bind_method(D_METHOD("get_best_fit_incident_for_moment", "moment_ID", "incident_mask", "best_fit"), &Narrative::get_best_fit_incident_for_moment);
    ClassDB::bind_method(D_METHOD("fill_moment", "moment_ID", "incident_ID", "replace_type"), &Narrative::fill_moment);
    ClassDB::bind_method(D_METHOD("vacate_moment", "moment_ID"), &Narrative::vacate_moment);

    ClassDB::bind_method(D_METHOD("gather_plot_names"), &Narrative::gather_plot_names);
    ClassDB::bind_method(D_METHOD("add_plot", "new_plot"), &Narrative::add_plot);
    ClassDB::bind_method(D_METHOD("get_plot_id", "plot"), &Narrative::get_plot_id);
    ClassDB::bind_method(D_METHOD("has_plot", "plot"), &Narrative::has_plot);
    ClassDB::bind_method(D_METHOD("remove_plot", "plot"), &Narrative::remove_plot);
    ClassDB::bind_method(D_METHOD("remove_plot_at", "plot_ID"), &Narrative::remove_plot_at);
    ClassDB::bind_method(D_METHOD("get_all_storys_plot_is_filling", "plot_ID"), &Narrative::get_all_storys_plot_is_filling);
    ClassDB::bind_method(D_METHOD("gather_story_names"), &Narrative::gather_story_names);
    ClassDB::bind_method(D_METHOD("add_story", "new_story"), &Narrative::add_story);
    ClassDB::bind_method(D_METHOD("get_story_id", "story"), &Narrative::get_story_id);
    ClassDB::bind_method(D_METHOD("has_story", "story"), &Narrative::has_story);
    ClassDB::bind_method(D_METHOD("remove_story", "story"), &Narrative::remove_story);
    ClassDB::bind_method(D_METHOD("remove_story_at", "story_ID"), &Narrative::remove_story_at);
    ClassDB::bind_method(D_METHOD("get_best_fit_plot_for_story", "story_ID", "plot_mask", "best_fit"), &Narrative::get_best_fit_plot_for_story);
    ClassDB::bind_method(D_METHOD("fill_story", "story_ID", "plot_ID", "replace_type"), &Narrative::fill_story);
    ClassDB::bind_method(D_METHOD("vacate_story", "story_ID"), &Narrative::vacate_story);

    ClassDB::bind_method(D_METHOD("apply_default_metadata_to_roster", "overwrite"), &Narrative::apply_default_metadata_to_roster, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("_apply_roster_snapshot", "snapshot"), &Narrative::_apply_roster_snapshot);

    BIND_ENUM_CONSTANT(FIT_BASIC);
    BIND_ENUM_CONSTANT(FIT_SYMBOLIC);
    BIND_ENUM_CONSTANT(FIT_LITERAL);
    BIND_ENUM_CONSTANT(FIT_THOROUGH);
    BIND_ENUM_CONSTANT(REPLACE_SYMBOLIC);
    BIND_ENUM_CONSTANT(REPLACE_LITERAL);
    BIND_ENUM_CONSTANT(REPLACE_THOROUGH);
    BIND_ENUM_CONSTANT(FILTER_ALL);
    BIND_ENUM_CONSTANT(FILTER_LITERAL_ONLY);
    BIND_ENUM_CONSTANT(FILTER_SYMBOLIC_ONLY);

    ADD_SIGNAL(MethodInfo("narrative_begun"));
    ADD_SIGNAL(MethodInfo("narrative_ended"));
    ADD_SIGNAL(MethodInfo("roster_changed"));

    ADD_SIGNAL(MethodInfo("character_added", PropertyInfo(Variant::OBJECT, "character", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("character_removed", PropertyInfo(Variant::OBJECT, "character", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("role_added", PropertyInfo(Variant::OBJECT, "role", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("role_removed", PropertyInfo(Variant::OBJECT, "role", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("role_filled", PropertyInfo(Variant::OBJECT, "role", PROPERTY_HINT_RESOURCE_TYPE, "Character"), PropertyInfo(Variant::OBJECT, "character", PROPERTY_HINT_RESOURCE_TYPE, "Character")));
    ADD_SIGNAL(MethodInfo("role_vacated", PropertyInfo(Variant::OBJECT, "role", PROPERTY_HINT_RESOURCE_TYPE, "Character"), PropertyInfo(Variant::OBJECT, "character", PROPERTY_HINT_RESOURCE_TYPE, "Character")));

    ADD_SIGNAL(MethodInfo("prop_added", PropertyInfo(Variant::OBJECT, "prop", PROPERTY_HINT_RESOURCE_TYPE, "Prop")));
    ADD_SIGNAL(MethodInfo("prop_removed", PropertyInfo(Variant::OBJECT, "prop", PROPERTY_HINT_RESOURCE_TYPE, "Prop")));
    ADD_SIGNAL(MethodInfo("symbol_added", PropertyInfo(Variant::OBJECT, "symbol", PROPERTY_HINT_RESOURCE_TYPE, "Prop")));
    ADD_SIGNAL(MethodInfo("symbol_removed", PropertyInfo(Variant::OBJECT, "symbol", PROPERTY_HINT_RESOURCE_TYPE, "Prop")));
    ADD_SIGNAL(MethodInfo("symbol_filled", PropertyInfo(Variant::OBJECT, "symbol", PROPERTY_HINT_RESOURCE_TYPE, "Prop"), PropertyInfo(Variant::OBJECT, "prop", PROPERTY_HINT_RESOURCE_TYPE, "Prop")));
    ADD_SIGNAL(MethodInfo("symbol_vacated", PropertyInfo(Variant::OBJECT, "symbol", PROPERTY_HINT_RESOURCE_TYPE, "Prop"), PropertyInfo(Variant::OBJECT, "prop", PROPERTY_HINT_RESOURCE_TYPE, "Prop")));

    ADD_SIGNAL(MethodInfo("location_added", PropertyInfo(Variant::OBJECT, "location", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
    ADD_SIGNAL(MethodInfo("location_removed", PropertyInfo(Variant::OBJECT, "location", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
    ADD_SIGNAL(MethodInfo("place_added", PropertyInfo(Variant::OBJECT, "place", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
    ADD_SIGNAL(MethodInfo("place_removed", PropertyInfo(Variant::OBJECT, "place", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
    ADD_SIGNAL(MethodInfo("place_filled", PropertyInfo(Variant::OBJECT, "place", PROPERTY_HINT_RESOURCE_TYPE, "Location"), PropertyInfo(Variant::OBJECT, "location", PROPERTY_HINT_RESOURCE_TYPE, "Location")));
    ADD_SIGNAL(MethodInfo("place_vacated", PropertyInfo(Variant::OBJECT, "place", PROPERTY_HINT_RESOURCE_TYPE, "Location"), PropertyInfo(Variant::OBJECT, "location", PROPERTY_HINT_RESOURCE_TYPE, "Location")));

    ADD_SIGNAL(MethodInfo("incident_added", PropertyInfo(Variant::OBJECT, "incident", PROPERTY_HINT_RESOURCE_TYPE, "Incident")));
    ADD_SIGNAL(MethodInfo("incident_removed", PropertyInfo(Variant::OBJECT, "incident", PROPERTY_HINT_RESOURCE_TYPE, "Incident")));
    ADD_SIGNAL(MethodInfo("moment_added", PropertyInfo(Variant::OBJECT, "moment", PROPERTY_HINT_RESOURCE_TYPE, "Incident")));
    ADD_SIGNAL(MethodInfo("moment_removed", PropertyInfo(Variant::OBJECT, "moment", PROPERTY_HINT_RESOURCE_TYPE, "Incident")));
    ADD_SIGNAL(MethodInfo("moment_filled", PropertyInfo(Variant::OBJECT, "moment", PROPERTY_HINT_RESOURCE_TYPE, "Incident"), PropertyInfo(Variant::OBJECT, "incident", PROPERTY_HINT_RESOURCE_TYPE, "Incident")));
    ADD_SIGNAL(MethodInfo("moment_vacated", PropertyInfo(Variant::OBJECT, "moment", PROPERTY_HINT_RESOURCE_TYPE, "Incident"), PropertyInfo(Variant::OBJECT, "incident", PROPERTY_HINT_RESOURCE_TYPE, "Incident")));

    ADD_SIGNAL(MethodInfo("plot_added", PropertyInfo(Variant::OBJECT, "plot", PROPERTY_HINT_RESOURCE_TYPE, "Plot")));
    ADD_SIGNAL(MethodInfo("plot_removed", PropertyInfo(Variant::OBJECT, "plot", PROPERTY_HINT_RESOURCE_TYPE, "Plot")));
    ADD_SIGNAL(MethodInfo("story_added", PropertyInfo(Variant::OBJECT, "story", PROPERTY_HINT_RESOURCE_TYPE, "Plot")));
    ADD_SIGNAL(MethodInfo("story_removed", PropertyInfo(Variant::OBJECT, "story", PROPERTY_HINT_RESOURCE_TYPE, "Plot")));
    ADD_SIGNAL(MethodInfo("story_filled", PropertyInfo(Variant::OBJECT, "story", PROPERTY_HINT_RESOURCE_TYPE, "Plot"), PropertyInfo(Variant::OBJECT, "plot", PROPERTY_HINT_RESOURCE_TYPE, "Plot")));
    ADD_SIGNAL(MethodInfo("story_vacated", PropertyInfo(Variant::OBJECT, "story", PROPERTY_HINT_RESOURCE_TYPE, "Plot"), PropertyInfo(Variant::OBJECT, "plot", PROPERTY_HINT_RESOURCE_TYPE, "Plot")));
}

Narrative::Narrative() = default;
Narrative::~Narrative() = default;

void Narrative::initialize() {
    Narreme::initialize();
    const godot::Ref<NarrativeMetadataResource> default_meta = get_metadata();
    register_roster_items(characters, default_meta);
    register_roster_items(roles, default_meta);
    register_roster_items(props, default_meta);
    register_roster_items(symbols, default_meta);
    register_roster_items(locations, default_meta);
    register_roster_items(places, default_meta);
    register_roster_items(incidents, default_meta);
    register_roster_items(moments, default_meta);
    register_roster_items(plots, default_meta);
    register_roster_items(stories, default_meta);
    setup_narrative();
    if (begin_narrative_on_ready && !godot::Engine::get_singleton()->is_editor_hint()) {
        begin_narrative();
    }
}

void Narrative::set_metadata(const godot::Ref<NarrativeMetadataResource> &p_metadata) {
    Narreme::set_metadata(p_metadata);
    if (p_metadata.is_valid()) {
        apply_default_metadata_to_roster(false);
    }
}

void Narrative::apply_default_metadata_to_roster(bool p_overwrite) {
    const godot::Ref<NarrativeMetadataResource> default_meta = get_metadata();
    if (default_meta.is_null()) return;
    apply_metadata_to_roster_items(characters, default_meta, p_overwrite);
    apply_metadata_to_roster_items(roles, default_meta, p_overwrite);
    apply_metadata_to_roster_items(props, default_meta, p_overwrite);
    apply_metadata_to_roster_items(symbols, default_meta, p_overwrite);
    apply_metadata_to_roster_items(locations, default_meta, p_overwrite);
    apply_metadata_to_roster_items(places, default_meta, p_overwrite);
    apply_metadata_to_roster_items(incidents, default_meta, p_overwrite);
    apply_metadata_to_roster_items(moments, default_meta, p_overwrite);
    apply_metadata_to_roster_items(plots, default_meta, p_overwrite);
    apply_metadata_to_roster_items(stories, default_meta, p_overwrite);
}

void Narrative::set_begin_narrative_on_ready(bool p_val) { begin_narrative_on_ready = p_val; }
bool Narrative::get_begin_narrative_on_ready() const { return begin_narrative_on_ready; }
void Narrative::set_characters(const godot::TypedArray<Character> &p_arr) { characters = p_arr; register_roster_items(characters, get_metadata()); }
godot::TypedArray<Character> Narrative::get_characters() const { return characters; }
void Narrative::set_roles(const godot::TypedArray<Character> &p_arr) { roles = p_arr; register_roster_items(roles, get_metadata()); }
godot::TypedArray<Character> Narrative::get_roles() const { return roles; }
void Narrative::set_role_assignments(const godot::TypedArray<int> &p_arr) { role_assignments = p_arr; }
godot::TypedArray<int> Narrative::get_role_assignments() const { return role_assignments; }

void Narrative::set_props(const godot::TypedArray<Prop> &p_arr) { props = p_arr; register_roster_items(props, get_metadata()); }
godot::TypedArray<Prop> Narrative::get_props() const { return props; }
void Narrative::set_symbols(const godot::TypedArray<Prop> &p_arr) { symbols = p_arr; register_roster_items(symbols, get_metadata()); }
godot::TypedArray<Prop> Narrative::get_symbols() const { return symbols; }
void Narrative::set_symbol_assignments(const godot::TypedArray<int> &p_arr) { symbol_assignments = p_arr; }
godot::TypedArray<int> Narrative::get_symbol_assignments() const { return symbol_assignments; }

void Narrative::set_locations(const godot::TypedArray<Location> &p_arr) { locations = p_arr; register_roster_items(locations, get_metadata()); }
godot::TypedArray<Location> Narrative::get_locations() const { return locations; }
void Narrative::set_places(const godot::TypedArray<Location> &p_arr) { places = p_arr; register_roster_items(places, get_metadata()); }
godot::TypedArray<Location> Narrative::get_places() const { return places; }
void Narrative::set_place_assignments(const godot::TypedArray<int> &p_arr) { place_assignments = p_arr; }
godot::TypedArray<int> Narrative::get_place_assignments() const { return place_assignments; }

void Narrative::set_incidents(const godot::TypedArray<Incident> &p_arr) { incidents = p_arr; register_roster_items(incidents, get_metadata()); }
godot::TypedArray<Incident> Narrative::get_incidents() const { return incidents; }
void Narrative::set_moments(const godot::TypedArray<Incident> &p_arr) { moments = p_arr; register_roster_items(moments, get_metadata()); }
godot::TypedArray<Incident> Narrative::get_moments() const { return moments; }
void Narrative::set_moment_assignments(const godot::TypedArray<int> &p_arr) { moment_assignments = p_arr; }
godot::TypedArray<int> Narrative::get_moment_assignments() const { return moment_assignments; }

void Narrative::set_plots(const godot::TypedArray<Plot> &p_arr) { plots = p_arr; register_roster_items(plots, get_metadata()); }
godot::TypedArray<Plot> Narrative::get_plots() const { return plots; }
void Narrative::set_stories(const godot::TypedArray<Plot> &p_arr) { stories = p_arr; register_roster_items(stories, get_metadata()); }
godot::TypedArray<Plot> Narrative::get_stories() const { return stories; }
void Narrative::set_story_assignments(const godot::TypedArray<int> &p_arr) { story_assignments = p_arr; }
godot::TypedArray<int> Narrative::get_story_assignments() const { return story_assignments; }

void Narrative::setup_narrative() {}

void Narrative::begin_narrative() { emit_signal("narrative_begun"); }
void Narrative::end_narrative() { emit_signal("narrative_ended"); }

godot::TypedArray<godot::String> Narrative::get_symbolic_forms() const {
    godot::TypedArray<godot::String> forms;
    forms.append("role");
    forms.append("symbol");
    forms.append("place");
    forms.append("moment");
    forms.append("story");
    return forms;
}

godot::TypedArray<godot::String> Narrative::get_symbolic_lists() const {
    godot::TypedArray<godot::String> lists;
    lists.append("roles");
    lists.append("symbols");
    lists.append("places");
    lists.append("moments");
    lists.append("stories");
    return lists;
}

godot::Ref<Narreme> Narrative::find_literal_from_symbolic(const godot::Ref<Narreme> &p_narreme) const {
    if (!p_narreme.is_valid()) return nullptr;
    const godot::String cls = p_narreme->get_class_name_str();
    auto scan = [&](const auto &p_syms, const godot::TypedArray<int> &p_assigns, const auto &p_lits) -> godot::Ref<Narreme> {
        for (int i = 0; i < p_syms.size(); ++i) {
            if (godot::Ref<Narreme>(p_syms[i]) == p_narreme) {
                if (i < p_assigns.size()) {
                    const int idx = static_cast<int>(p_assigns[i]);
                    if (idx >= 0 && idx < p_lits.size()) return p_lits[idx];
                }
                return nullptr;
            }
        }
        return nullptr;
    };

    if (cls == "Character") return scan(roles, role_assignments, characters);
    if (cls == "Prop")      return scan(symbols, symbol_assignments, props);
    if (cls == "Location")  return scan(places, place_assignments, locations);
    if (cls == "Incident")  return scan(moments, moment_assignments, incidents);
    if (cls == "Plot")      return scan(stories, story_assignments, plots);
    return nullptr;
}

godot::Ref<Narreme> Narrative::find_narreme_from_symbolic_relationship(const godot::Ref<Relationship> &p_rel) const {
    if (!p_rel.is_valid() || !p_rel->get_relation().is_valid()) return nullptr;
    const godot::String title = p_rel->get_title();
    const godot::String cls   = p_rel->get_relation()->get_class_name_str();
    auto scan = [&](const auto &p_syms, const godot::TypedArray<int> &p_assigns, const auto &p_lits) -> godot::Ref<Narreme> {
        for (int i = 0; i < p_syms.size(); ++i) {
            const godot::Ref<Narreme> sym = p_syms[i];
            if (sym.is_valid() && sym->get_official_name() == title) {
                if (i < p_assigns.size()) {
                    const int idx = static_cast<int>(p_assigns[i]);
                    if (idx >= 0 && idx < p_lits.size()) return p_lits[idx];
                }
                return nullptr;
            }
        }
        return nullptr;
    };

    if (cls == "Character") return scan(roles, role_assignments, characters);
    if (cls == "Prop")      return scan(symbols, symbol_assignments, props);
    if (cls == "Location")  return scan(places, place_assignments, locations);
    if (cls == "Incident")  return scan(moments, moment_assignments, incidents);
    if (cls == "Plot")      return scan(stories, story_assignments, plots);
    return nullptr;
}

void Narrative::path_has_changed(const godot::Ref<Narreme> &node) { (void)node; }

void Narrative::_sweep_relationships_for_fill(
    const godot::Ref<Narreme> &p_symbolic,
    const godot::Ref<Narreme> &p_current_literal,
    const godot::Ref<Narreme> &p_new_literal,
    NarrativeReplacement p_replace_type
) {
    const godot::String sym_name = p_symbolic.is_valid() ? p_symbolic->get_official_name() : godot::String();
    for (int i = 0; i < characters.size(); ++i) {
        const godot::Ref<Character> ch = characters[i];
        if (!ch.is_valid()) continue;
        const godot::TypedArray<Relationship> rels = ch->get_relationships();
        for (int r = 0; r < rels.size(); ++r) {
            godot::Ref<Relationship> rel = rels[r];
            if (!rel.is_valid()) continue;
            const bool match_lit = (p_current_literal.is_valid() && rel->get_relation() == p_current_literal);
            const bool match_sym = (rel->get_title() == sym_name || rel->get_relation() == p_symbolic);
            if ((p_replace_type == REPLACE_LITERAL && match_lit) ||
                (p_replace_type == REPLACE_SYMBOLIC && match_sym) ||
                (p_replace_type == REPLACE_THOROUGH && (match_lit || match_sym))) {
                rel->set_relation(p_new_literal);
            }
        }
    }
}

void Narrative::_sweep_conditions_for_fill(
    const godot::Ref<Narreme> &p_symbolic,
    const godot::Ref<Narreme> &p_current_literal,
    const godot::Ref<Narreme> &p_new_literal,
    const char *p_expected_class,
    NarrativeReplacement p_replace_type
) {
    for (int i = 0; i < incidents.size(); ++i) {
        const godot::Ref<Incident> inc = incidents[i];
        if (!inc.is_valid()) continue;
        const godot::TypedArray<GameplayConditionBase> conds = inc->get_conditions();
        for (int j = 0; j < conds.size(); ++j) {
            godot::Ref<Narrative_Condition> nc = conds[j];
            if (!nc.is_valid()) continue;

            if (p_replace_type == REPLACE_LITERAL || (p_replace_type == REPLACE_THOROUGH && p_current_literal.is_valid())) {
                if (p_current_literal.is_valid()) {
                    if (nc->get_subject() == p_current_literal) nc->set_subject(p_new_literal);
                    if (nc->get_object() == p_current_literal) nc->set_object(p_new_literal);
                }
            }
            if (p_replace_type == REPLACE_SYMBOLIC || (p_replace_type == REPLACE_THOROUGH && !p_current_literal.is_valid())) {
                if (nc->get_subject_is_symbolic() && nc->get_subject() == p_symbolic) {
                    nc->set_subject(p_new_literal);
                    nc->set_subject_is_symbolic(false);
                }
                const godot::Ref<Narreme> obj = nc->get_object();
                if (nc->get_object_is_symbolic() && obj.is_valid() && obj->get_class_name_str() == p_expected_class) {
                    nc->set_object(p_new_literal);
                    nc->set_object_is_symbolic(false);
                }
            }
        }
    }
}

void Narrative::_sweep_relationships_for_vacate(
    const godot::Ref<Narreme> &p_symbolic,
    const godot::Ref<Narreme> &p_current_literal
) {
    const godot::String sym_name = p_symbolic.is_valid() ? p_symbolic->get_official_name() : godot::String();
    for (int i = 0; i < characters.size(); ++i) {
        const godot::Ref<Character> ch = characters[i];
        if (!ch.is_valid()) continue;
        const godot::TypedArray<Relationship> rels = ch->get_relationships();
        for (int r = 0; r < rels.size(); ++r) {
            godot::Ref<Relationship> rel = rels[r];
            if (!rel.is_valid()) continue;
            if (rel->get_relation() == p_current_literal || rel->get_title() == sym_name) {
                rel->set_relation(nullptr);
            }
        }
    }
}

void Narrative::_sweep_conditions_for_vacate(const godot::Ref<Narreme> &p_current_literal) {
    for (int i = 0; i < incidents.size(); ++i) {
        const godot::Ref<Incident> inc = incidents[i];
        if (!inc.is_valid()) continue;
        const godot::TypedArray<GameplayConditionBase> conds = inc->get_conditions();
        for (int j = 0; j < conds.size(); ++j) {
            godot::Ref<Narrative_Condition> nc = conds[j];
            if (!nc.is_valid()) continue;
            if (nc->get_subject() == p_current_literal) nc->set_subject(nullptr);
            if (nc->get_object() == p_current_literal) nc->set_object(nullptr);
        }
    }
}

// ============================================================================
// CHARACTER & ROLE ROSTERS
// ============================================================================

godot::TypedArray<godot::String> Narrative::gather_character_names() const { return gather_names_impl(characters); }
int Narrative::get_character_id(const godot::Ref<Character> &c) const { return get_item_id_impl(characters, c); }
bool Narrative::has_character(const godot::Ref<Character> &c) const { return get_character_id(c) >= 0; }
godot::TypedArray<int> Narrative::get_all_roles_character_is_filling(int id) const { return find_slots_filling_literal(role_assignments, id); }
void Narrative::gather_roles() {}
godot::TypedArray<godot::String> Narrative::gather_role_names() const { return gather_names_impl(roles); }
int Narrative::get_role_id(const godot::Ref<Character> &r) const { return get_item_id_impl(roles, r); }
bool Narrative::has_role(const godot::Ref<Character> &r) const { return get_role_id(r) >= 0; }

int Narrative::add_character(const godot::Ref<Character> &p_char) {
    IdeamResourceRegistry::register_resource(p_char);
    propagate_metadata_to_item(p_char, get_metadata());
    int id = get_character_id(p_char);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = characters.size();
        characters.append(p_char);
        emit_signal("character_added", p_char);
        _record_roster_undo("Add Character to Narrative", before);
    }
    return id;
}

bool Narrative::remove_character(const godot::Ref<Character> &p_char) {
    const int id = get_character_id(p_char);
    return (id >= 0) ? remove_character_at(id) : false;
}

bool Narrative::remove_character_at(int p_id) {
    if (p_id < 0 || p_id >= characters.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Character> removed = characters[p_id];
    const godot::TypedArray<int> slots  = get_all_roles_character_is_filling(p_id);
    for (int i = 0; i < slots.size(); ++i) vacate_role(static_cast<int>(slots[i]));
    characters.remove_at(p_id);
    _shift_assignments_after_literal_removal(role_assignments, p_id);
    emit_signal("character_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Character from Narrative", before);
    return true;
}

int Narrative::add_role(const godot::Ref<Character> &p_role) {
    IdeamResourceRegistry::register_resource(p_role);
    propagate_metadata_to_item(p_role, get_metadata());
    int id = get_role_id(p_role);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = roles.size();
        roles.append(p_role);
        role_assignments.append(-1);
        emit_signal("role_added", p_role);
        _record_roster_undo("Add Role to Narrative", before);
    }
    return id;
}

bool Narrative::remove_role(const godot::Ref<Character> &p_role) { return remove_role_at(get_role_id(p_role)); }

bool Narrative::remove_role_at(int p_id) {
    if (p_id < 0 || p_id >= roles.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Character> removed = roles[p_id];
    if (p_id < role_assignments.size() && static_cast<int>(role_assignments[p_id]) >= 0) vacate_role(p_id);
    roles.remove_at(p_id);
    role_assignments.remove_at(p_id);
    emit_signal("role_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Role from Narrative", before);
    return true;
}

int Narrative::get_best_fit_character_for_role(int p_role_id, const godot::TypedArray<int> &p_mask, BestNarrativeFit p_fit) {
    if (p_role_id < 0 || p_role_id >= roles.size()) return -1;
    const godot::Ref<Character> role_to_fill = roles[p_role_id];
    if (!role_to_fill.is_valid()) return -1;

    int best_score = 100000;
    int best_ID    = -1;

    for (int c = 0; c < characters.size(); ++c) {
        const godot::Ref<Character> ch = characters[c];
        if (!ch.is_valid() || is_index_masked(p_mask, c)) continue;

        int score = ch->score_similarity(role_to_fill.ptr());
        if (p_fit == FIT_LITERAL || p_fit == FIT_THOROUGH) {
            if (role_to_fill->get_current_location() != ch->get_current_location()) {
                if (p_fit == FIT_LITERAL) {
                    score += 1;
                } else {
                    const int place_ID = get_place_id(role_to_fill->get_current_location());
                    if (place_ID >= 0 && place_ID < place_assignments.size() && static_cast<int>(place_assignments[place_ID]) >= 0) {
                        if (godot::Ref<Location>(locations[static_cast<int>(place_assignments[place_ID])]) != ch->get_current_location()) score += 1;
                    }
                }
            }
        } else if (p_fit == FIT_SYMBOLIC) {
            const godot::Ref<Location> role_loc = role_to_fill->get_current_location();
            if (role_loc.is_valid()) {
                const int place_ID = get_place_id(role_loc);
                if (place_ID >= 0 && place_ID < place_assignments.size() && static_cast<int>(place_assignments[place_ID]) >= 0) {
                    if (godot::Ref<Location>(locations[static_cast<int>(place_assignments[place_ID])]) != ch->get_current_location()) score += 1;
                }
            } else if (ch->get_current_location().is_valid()) {
                score += 1;
            }
        }

        if (p_fit != FIT_BASIC) {
            const godot::TypedArray<Relationship> role_rels = role_to_fill->get_relationships();
            const godot::TypedArray<Relationship> char_rels = ch->get_relationships();
            for (int r = 0; r < role_rels.size(); ++r) {
                const godot::Ref<Relationship> rrel = role_rels[r];
                if (!rrel.is_valid()) continue;
                bool has_title = false, has_narreme = false;
                for (int cr = 0; cr < char_rels.size(); ++cr) {
                    const godot::Ref<Relationship> crel = char_rels[cr];
                    if (crel.is_valid() && crel->get_title() == rrel->get_title()) {
                        has_title = true;
                        if (p_fit == FIT_LITERAL) {
                            has_narreme = (rrel->get_relation().is_valid() && rrel->get_relation() == crel->get_relation()) ||
                                          (!rrel->get_relation().is_valid() && !crel->get_relation().is_valid());
                        } else if (p_fit == FIT_SYMBOLIC) {
                            if (rrel->get_relation().is_valid()) {
                                const godot::Ref<Narreme> rn = find_narreme_from_symbolic_relationship(rrel);
                                has_narreme                  = (rn.is_valid() && rn == crel->get_relation());
                            } else if (!crel->get_relation().is_valid()) {
                                has_narreme = true;
                            }
                        } else {
                            if (rrel->get_relation().is_valid()) {
                                if (rrel->get_relation() == crel->get_relation()) {
                                    has_narreme = true;
                                } else {
                                    const godot::Ref<Narreme> rn = find_narreme_from_symbolic_relationship(rrel);
                                    has_narreme = (rn.is_valid() && rn == crel->get_relation()) || (!rn.is_valid() && !crel->get_relation().is_valid());
                                }
                            } else if (!crel->get_relation().is_valid()) {
                                has_narreme = true;
                            }
                        }
                        break;
                    }
                }
                if (!has_title) score += 2;
                if (!has_narreme) score += 1;
            }

            const godot::TypedArray<Prop> role_pos = role_to_fill->get_possessions();
            const godot::TypedArray<Prop> char_pos = ch->get_possessions();
            for (int p = 0; p < role_pos.size(); ++p) {
                const godot::Ref<Prop> rp = role_pos[p];
                if (!rp.is_valid()) continue;
                godot::Ref<Prop> sym_prop;
                if (p_fit == FIT_SYMBOLIC || p_fit == FIT_THOROUGH) {
                    const int sid = get_symbol_id(rp);
                    if (sid >= 0 && sid < symbol_assignments.size() && static_cast<int>(symbol_assignments[sid]) >= 0) {
                        sym_prop = props[static_cast<int>(symbol_assignments[sid])];
                    }
                }
                bool found = false;
                for (int cp = 0; cp < char_pos.size(); ++cp) {
                    const godot::Ref<Prop> cpr = char_pos[cp];
                    if (cpr.is_valid() && (((p_fit == FIT_LITERAL || p_fit == FIT_THOROUGH) && rp == cpr) ||
                                           ((p_fit == FIT_SYMBOLIC || p_fit == FIT_THOROUGH) && sym_prop == cpr))) {
                        found = true;
                        break;
                    }
                }
                if (!found) score += 1;
            }

            const godot::TypedArray<Plot> role_goals = role_to_fill->get_goals();
            const godot::TypedArray<Plot> char_goals = ch->get_goals();
            for (int g = 0; g < role_goals.size(); ++g) {
                const godot::Ref<Plot> rg = role_goals[g];
                if (!rg.is_valid()) continue;
                godot::Ref<Plot> goal_story;
                if (p_fit == FIT_SYMBOLIC || p_fit == FIT_THOROUGH) {
                    const int stid = get_story_id(rg);
                    if (stid >= 0 && stid < story_assignments.size() && static_cast<int>(story_assignments[stid]) >= 0) {
                        goal_story = plots[static_cast<int>(story_assignments[stid])];
                    }
                }
                bool found = false;
                for (int cg = 0; cg < char_goals.size(); ++cg) {
                    const godot::Ref<Plot> cgo = char_goals[cg];
                    if (cgo.is_valid() && (((p_fit == FIT_LITERAL || p_fit == FIT_THOROUGH) && cgo == rg) ||
                                           ((p_fit == FIT_SYMBOLIC || p_fit == FIT_THOROUGH) && cgo == goal_story))) {
                        found = true;
                        break;
                    }
                }
                if (!found) score += 1;
            }
        }
        if (score < best_score) {
            best_score = score;
            best_ID    = c;
        }
    }
    return best_ID;
}

bool Narrative::fill_role(int p_role_id, int p_char_id, NarrativeReplacement p_replace_type) {
    if (p_role_id < 0 || p_role_id >= roles.size() || p_char_id < 0 || p_char_id >= characters.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Character> role     = roles[p_role_id];
    const godot::Ref<Character> new_char = characters[p_char_id];
    if (!role.is_valid() || !new_char.is_valid()) return false;

    godot::Ref<Character> cur_char;
    if (p_role_id < role_assignments.size() && static_cast<int>(role_assignments[p_role_id]) >= 0) {
        cur_char = characters[static_cast<int>(role_assignments[p_role_id])];
    }
    _sweep_relationships_for_fill(role, cur_char, new_char, p_replace_type);
    _sweep_conditions_for_fill(role, cur_char, new_char, "Character", p_replace_type);

    if (cur_char.is_valid()) emit_signal("role_vacated", role, cur_char);
    if (p_role_id >= role_assignments.size()) role_assignments.resize(p_role_id + 1);
    role_assignments[p_role_id] = p_char_id;
    emit_signal("role_filled", role, new_char);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Fill Role", before);
    return true;
}

bool Narrative::vacate_role(int p_role_id) {
    if (p_role_id < 0 || p_role_id >= role_assignments.size() || static_cast<int>(role_assignments[p_role_id]) < 0) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Character> role     = roles[p_role_id];
    const godot::Ref<Character> cur_char = characters[static_cast<int>(role_assignments[p_role_id])];
    if (!role.is_valid() || !cur_char.is_valid()) return false;

    _sweep_relationships_for_vacate(role, cur_char);
    _sweep_conditions_for_vacate(cur_char);
    role_assignments[p_role_id] = -1;
    undo_redo_suppressed_       = guard.previous_value;
    _record_roster_undo("Vacate Role", before);
    return true;
}

// ============================================================================
// PROP & SYMBOL ROSTERS
// ============================================================================

godot::TypedArray<godot::String> Narrative::gather_prop_names() const { return gather_names_impl(props); }
int Narrative::get_prop_id(const godot::Ref<Prop> &p) const { return get_item_id_impl(props, p); }
bool Narrative::has_prop(const godot::Ref<Prop> &p) const { return get_prop_id(p) >= 0; }
godot::TypedArray<int> Narrative::get_all_symbols_prop_is_filling(int id) const { return find_slots_filling_literal(symbol_assignments, id); }
void Narrative::gather_symbols() {}
godot::TypedArray<godot::String> Narrative::gather_symbol_names() const { return gather_names_impl(symbols); }
int Narrative::get_symbol_id(const godot::Ref<Prop> &s) const { return get_item_id_impl(symbols, s); }
bool Narrative::has_symbol(const godot::Ref<Prop> &s) const { return get_symbol_id(s) >= 0; }

int Narrative::add_prop(const godot::Ref<Prop> &p_prop) {
    IdeamResourceRegistry::register_resource(p_prop);
    propagate_metadata_to_item(p_prop, get_metadata());
    int id = get_prop_id(p_prop);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = props.size();
        props.append(p_prop);
        emit_signal("prop_added", p_prop);
        _record_roster_undo("Add Prop to Narrative", before);
    }
    return id;
}

bool Narrative::remove_prop(const godot::Ref<Prop> &p_prop) {
    const int id = get_prop_id(p_prop);
    return (id >= 0) ? remove_prop_at(id) : false;
}

bool Narrative::remove_prop_at(int p_id) {
    if (p_id < 0 || p_id >= props.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Prop> removed    = props[p_id];
    const godot::TypedArray<int> slots = get_all_symbols_prop_is_filling(p_id);
    for (int i = 0; i < slots.size(); ++i) vacate_symbol(static_cast<int>(slots[i]));
    props.remove_at(p_id);
    _shift_assignments_after_literal_removal(symbol_assignments, p_id);
    emit_signal("prop_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Prop from Narrative", before);
    return true;
}

int Narrative::add_symbol(const godot::Ref<Prop> &p_sym) {
    IdeamResourceRegistry::register_resource(p_sym);
    propagate_metadata_to_item(p_sym, get_metadata());
    int id = get_symbol_id(p_sym);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = symbols.size();
        symbols.append(p_sym);
        symbol_assignments.append(-1);
        emit_signal("symbol_added", p_sym);
        _record_roster_undo("Add Symbol to Narrative", before);
    }
    return id;
}

bool Narrative::remove_symbol(const godot::Ref<Prop> &p_sym) { return remove_symbol_at(get_symbol_id(p_sym)); }

bool Narrative::remove_symbol_at(int p_id) {
    if (p_id < 0 || p_id >= symbols.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Prop> removed = symbols[p_id];
    if (p_id < symbol_assignments.size() && static_cast<int>(symbol_assignments[p_id]) >= 0) vacate_symbol(p_id);
    symbols.remove_at(p_id);
    symbol_assignments.remove_at(p_id);
    emit_signal("symbol_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Symbol from Narrative", before);
    return true;
}

int Narrative::get_best_fit_prop_for_symbol(int p_sym_id, const godot::TypedArray<int> &p_mask, BestNarrativeFit p_fit) {
    if (p_sym_id < 0 || p_sym_id >= symbols.size()) return -1;
    const godot::Ref<Prop> sym = symbols[p_sym_id];
    if (!sym.is_valid()) return -1;

    int best_score = 100000;
    int best_ID    = -1;
    for (int c = 0; c < props.size(); ++c) {
        const godot::Ref<Prop> prop = props[c];
        if (!prop.is_valid() || is_index_masked(p_mask, c)) continue;
        int score = prop->score_similarity(sym.ptr());

        if (p_fit == FIT_LITERAL) {
            if (sym->get_current_location() != prop->get_current_location()) score += 1;
            if (sym->get_possessor() != prop->get_possessor()) score += 1;
        } else if (p_fit == FIT_SYMBOLIC || p_fit == FIT_THOROUGH) {
            if (p_fit == FIT_SYMBOLIC && !sym->get_current_location().is_valid()) {
                if (prop->get_current_location().is_valid()) score += 1;
            } else if (p_fit == FIT_SYMBOLIC || sym->get_current_location() != prop->get_current_location()) {
                const int pid = get_place_id(sym->get_current_location());
                if (pid >= 0 && pid < place_assignments.size() && static_cast<int>(place_assignments[pid]) >= 0) {
                    if (godot::Ref<Location>(locations[static_cast<int>(place_assignments[pid])]) != prop->get_current_location()) score += 1;
                }
            }
            if (p_fit == FIT_SYMBOLIC || sym->get_possessor() != prop->get_possessor()) {
                const int rid = get_role_id(sym->get_possessor());
                if (rid >= 0 && rid < role_assignments.size() && static_cast<int>(role_assignments[rid]) >= 0) {
                    if (godot::Ref<Character>(characters[static_cast<int>(role_assignments[rid])]) != prop->get_possessor()) score += 1;
                }
            }
        }
        if (score < best_score) {
            best_score = score;
            best_ID    = c;
        }
    }
    return best_ID;
}

bool Narrative::fill_symbol(int p_sym_id, int p_prop_id, NarrativeReplacement p_replace_type) {
    if (p_sym_id < 0 || p_sym_id >= symbols.size() || p_prop_id < 0 || p_prop_id >= props.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Prop> sym      = symbols[p_sym_id];
    const godot::Ref<Prop> new_prop = props[p_prop_id];
    if (!sym.is_valid() || !new_prop.is_valid()) return false;

    godot::Ref<Prop> cur_prop;
    if (p_sym_id < symbol_assignments.size() && static_cast<int>(symbol_assignments[p_sym_id]) >= 0) {
        cur_prop = props[static_cast<int>(symbol_assignments[p_sym_id])];
    }
    if ((p_replace_type == REPLACE_LITERAL || p_replace_type == REPLACE_THOROUGH) && cur_prop.is_valid()) {
        _sweep_relationships_for_fill(sym, cur_prop, new_prop, REPLACE_LITERAL);
        _sweep_conditions_for_fill(sym, cur_prop, new_prop, "Prop", REPLACE_LITERAL);
    }
    if (p_replace_type == REPLACE_SYMBOLIC || p_replace_type == REPLACE_THOROUGH) {
        _sweep_relationships_for_fill(sym, cur_prop, new_prop, REPLACE_SYMBOLIC);
        _sweep_conditions_for_fill(sym, cur_prop, new_prop, "Prop", REPLACE_SYMBOLIC);
    }

    if (cur_prop.is_valid()) emit_signal("symbol_vacated", sym, cur_prop);
    if (p_sym_id >= symbol_assignments.size()) symbol_assignments.resize(p_sym_id + 1);
    symbol_assignments[p_sym_id] = p_prop_id;
    emit_signal("symbol_filled", sym, new_prop);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Fill Symbol", before);
    return true;
}

bool Narrative::vacate_symbol(int p_sym_id) {
    if (p_sym_id < 0 || p_sym_id >= symbol_assignments.size() || static_cast<int>(symbol_assignments[p_sym_id]) < 0) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Prop> sym      = symbols[p_sym_id];
    const godot::Ref<Prop> cur_prop = props[static_cast<int>(symbol_assignments[p_sym_id])];
    if (!sym.is_valid() || !cur_prop.is_valid()) return false;

    _sweep_relationships_for_vacate(sym, cur_prop);
    _sweep_conditions_for_vacate(cur_prop);
    symbol_assignments[p_sym_id] = -1;
    undo_redo_suppressed_        = guard.previous_value;
    _record_roster_undo("Vacate Symbol", before);
    return true;
}

// ============================================================================
// LOCATION & PLACE ROSTERS
// ============================================================================

godot::TypedArray<godot::String> Narrative::gather_location_names() const { return gather_names_impl(locations); }
int Narrative::get_location_id(const godot::Ref<Location> &l) const { return get_item_id_impl(locations, l); }
bool Narrative::has_location(const godot::Ref<Location> &l) const { return get_location_id(l) >= 0; }
godot::TypedArray<int> Narrative::get_all_places_location_is_filling(int id) const { return find_slots_filling_literal(place_assignments, id); }
void Narrative::gather_places() {}
godot::TypedArray<godot::String> Narrative::gather_place_names() const { return gather_names_impl(places); }
int Narrative::get_place_id(const godot::Ref<Location> &p) const { return get_item_id_impl(places, p); }
bool Narrative::has_place(const godot::Ref<Location> &p) const { return get_place_id(p) >= 0; }

int Narrative::add_location(const godot::Ref<Location> &p_loc) {
    IdeamResourceRegistry::register_resource(p_loc);
    propagate_metadata_to_item(p_loc, get_metadata());
    int id = get_location_id(p_loc);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = locations.size();
        locations.append(p_loc);
        emit_signal("location_added", p_loc);
        _record_roster_undo("Add Location to Narrative", before);
    }
    return id;
}

bool Narrative::remove_location(const godot::Ref<Location> &p_loc) {
    const int id = get_location_id(p_loc);
    return (id >= 0) ? remove_location_at(id) : false;
}

bool Narrative::remove_location_at(int p_id) {
    if (p_id < 0 || p_id >= locations.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Location> removed = locations[p_id];
    const godot::TypedArray<int> slots = get_all_places_location_is_filling(p_id);
    for (int i = 0; i < slots.size(); ++i) vacate_place(static_cast<int>(slots[i]));
    locations.remove_at(p_id);
    _shift_assignments_after_literal_removal(place_assignments, p_id);
    emit_signal("location_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Location from Narrative", before);
    return true;
}

int Narrative::add_place(const godot::Ref<Location> &p_place) {
    IdeamResourceRegistry::register_resource(p_place);
    propagate_metadata_to_item(p_place, get_metadata());
    int id = get_place_id(p_place);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = places.size();
        places.append(p_place);
        place_assignments.append(-1);
        emit_signal("place_added", p_place);
        _record_roster_undo("Add Place to Narrative", before);
    }
    return id;
}

bool Narrative::remove_place(const godot::Ref<Location> &p_place) { return remove_place_at(get_place_id(p_place)); }

bool Narrative::remove_place_at(int p_id) {
    if (p_id < 0 || p_id >= places.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Location> removed = places[p_id];
    if (p_id < place_assignments.size() && static_cast<int>(place_assignments[p_id]) >= 0) vacate_place(p_id);
    places.remove_at(p_id);
    place_assignments.remove_at(p_id);
    emit_signal("place_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Place from Narrative", before);
    return true;
}

int Narrative::get_best_fit_location_for_place(int p_place_id, const godot::TypedArray<int> &p_mask, BestNarrativeFit p_fit) {
    (void)p_fit;
    if (p_place_id < 0 || p_place_id >= places.size()) return -1;
    const godot::Ref<Location> place = places[p_place_id];
    if (!place.is_valid()) return -1;
    int best_score = 100000;
    int best_ID    = -1;
    for (int l = 0; l < locations.size(); ++l) {
        const godot::Ref<Location> loc = locations[l];
        if (!loc.is_valid() || is_index_masked(p_mask, l)) continue;
        const int score = loc->score_similarity(place.ptr());
        if (score < best_score) {
            best_score = score;
            best_ID    = l;
        }
    }
    return best_ID;
}

bool Narrative::fill_place(int p_place_id, int p_loc_id, NarrativeReplacement p_replace_type) {
    if (p_place_id < 0 || p_place_id >= places.size() || p_loc_id < 0 || p_loc_id >= locations.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Location> place   = places[p_place_id];
    const godot::Ref<Location> new_loc = locations[p_loc_id];
    if (!place.is_valid() || !new_loc.is_valid()) return false;

    godot::Ref<Location> cur_loc;
    if (p_place_id < place_assignments.size() && static_cast<int>(place_assignments[p_place_id]) >= 0) {
        cur_loc = locations[static_cast<int>(place_assignments[p_place_id])];
    }

    if ((p_replace_type == REPLACE_LITERAL || p_replace_type == REPLACE_THOROUGH) && cur_loc.is_valid()) {
        for (int i = 0; i < characters.size(); ++i) {
            const godot::Ref<Character> ch = characters[i];
            if (ch.is_valid() && ch->get_current_location() == cur_loc) ch->enter_location(new_loc);
        }
        for (int i = 0; i < props.size(); ++i) {
            const godot::Ref<Prop> pr = props[i];
            if (pr.is_valid() && pr->get_current_location() == cur_loc) pr->enter_location(new_loc);
        }
        _sweep_relationships_for_fill(place, cur_loc, new_loc, REPLACE_LITERAL);
        _sweep_conditions_for_fill(place, cur_loc, new_loc, "Location", REPLACE_LITERAL);
    }
    if (p_replace_type == REPLACE_SYMBOLIC || p_replace_type == REPLACE_THOROUGH) {
        _sweep_relationships_for_fill(place, cur_loc, new_loc, REPLACE_SYMBOLIC);
        _sweep_conditions_for_fill(place, cur_loc, new_loc, "Location", REPLACE_SYMBOLIC);
    }

    if (cur_loc.is_valid()) emit_signal("place_vacated", place, cur_loc);
    if (p_place_id >= place_assignments.size()) place_assignments.resize(p_place_id + 1);
    place_assignments[p_place_id] = p_loc_id;
    emit_signal("place_filled", place, new_loc);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Fill Place", before);
    return true;
}

bool Narrative::vacate_place(int p_place_id) {
    if (p_place_id < 0 || p_place_id >= place_assignments.size() || static_cast<int>(place_assignments[p_place_id]) < 0) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Location> place   = places[p_place_id];
    const godot::Ref<Location> cur_loc = locations[static_cast<int>(place_assignments[p_place_id])];
    if (!place.is_valid() || !cur_loc.is_valid()) return false;

    for (int i = 0; i < characters.size(); ++i) {
        const godot::Ref<Character> ch = characters[i];
        if (ch.is_valid() && ch->get_current_location() == cur_loc) ch->leave_current_location();
    }
    for (int i = 0; i < props.size(); ++i) {
        const godot::Ref<Prop> pr = props[i];
        if (pr.is_valid() && pr->get_current_location() == cur_loc) pr->leave_current_location();
    }
    _sweep_relationships_for_vacate(place, cur_loc);
    _sweep_conditions_for_vacate(cur_loc);
    place_assignments[p_place_id] = -1;
    undo_redo_suppressed_         = guard.previous_value;
    _record_roster_undo("Vacate Place", before);
    return true;
}

// ============================================================================
// INCIDENT & MOMENT ROSTERS
// ============================================================================

godot::TypedArray<godot::String> Narrative::gather_incident_names() const { return gather_names_impl(incidents); }
int Narrative::get_incident_id(const godot::Ref<Incident> &i) const { return get_item_id_impl(incidents, i); }
bool Narrative::has_incident(const godot::Ref<Incident> &i) const { return get_incident_id(i) >= 0; }
godot::TypedArray<int> Narrative::get_all_moments_incident_is_filling(int id) const { return find_slots_filling_literal(moment_assignments, id); }
void Narrative::gather_moments() {}
godot::TypedArray<godot::String> Narrative::gather_moment_names() const { return gather_names_impl(moments); }
int Narrative::get_moment_id(const godot::Ref<Incident> &m) const { return get_item_id_impl(moments, m); }
bool Narrative::has_moment(const godot::Ref<Incident> &m) const { return get_moment_id(m) >= 0; }

int Narrative::add_incident(const godot::Ref<Incident> &p_inc) {
    IdeamResourceRegistry::register_resource(p_inc);
    propagate_metadata_to_item(p_inc, get_metadata());
    int id = get_incident_id(p_inc);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = incidents.size();
        incidents.append(p_inc);
        emit_signal("incident_added", p_inc);
        _record_roster_undo("Add Incident to Narrative", before);
    }
    return id;
}

bool Narrative::remove_incident(const godot::Ref<Incident> &p_inc) {
    const int id = get_incident_id(p_inc);
    return (id >= 0) ? remove_incident_at(id) : false;
}

bool Narrative::remove_incident_at(int p_id) {
    if (p_id < 0 || p_id >= incidents.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Incident> removed = incidents[p_id];
    const godot::TypedArray<int> slots = get_all_moments_incident_is_filling(p_id);
    for (int i = 0; i < slots.size(); ++i) vacate_moment(static_cast<int>(slots[i]));
    incidents.remove_at(p_id);
    _shift_assignments_after_literal_removal(moment_assignments, p_id);
    emit_signal("incident_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Incident from Narrative", before);
    return true;
}

int Narrative::add_moment(const godot::Ref<Incident> &p_mom) {
    IdeamResourceRegistry::register_resource(p_mom);
    propagate_metadata_to_item(p_mom, get_metadata());
    int id = get_moment_id(p_mom);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = moments.size();
        moments.append(p_mom);
        moment_assignments.append(-1);
        emit_signal("moment_added", p_mom);
        _record_roster_undo("Add Moment to Narrative", before);
    }
    return id;
}

bool Narrative::remove_moment(const godot::Ref<Incident> &p_mom) { return remove_moment_at(get_moment_id(p_mom)); }

bool Narrative::remove_moment_at(int p_id) {
    if (p_id < 0 || p_id >= moments.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Incident> removed = moments[p_id];
    if (p_id < moment_assignments.size() && static_cast<int>(moment_assignments[p_id]) >= 0) vacate_moment(p_id);
    moments.remove_at(p_id);
    moment_assignments.remove_at(p_id);
    emit_signal("moment_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Moment from Narrative", before);
    return true;
}

int Narrative::get_best_fit_incident_for_moment(int p_mom_id, const godot::TypedArray<int> &p_mask, BestNarrativeFit p_fit) {
    if (p_mom_id < 0 || p_mom_id >= moments.size()) return -1;
    const godot::Ref<Incident> moment = moments[p_mom_id];
    if (!moment.is_valid()) return -1;

    int best_score = 100000;
    int best_ID    = -1;
    for (int i = 0; i < incidents.size(); ++i) {
        const godot::Ref<Incident> inc = incidents[i];
        if (!inc.is_valid() || is_index_masked(p_mask, i)) continue;
        int score = inc->score_similarity(moment.ptr());
        if (p_fit != FIT_BASIC) {
            const godot::TypedArray<GameplayConditionBase> m_conds = moment->get_conditions();
            const godot::TypedArray<GameplayConditionBase> i_conds = inc->get_conditions();
            for (int mc = 0; mc < m_conds.size(); ++mc) {
                const godot::Ref<Narrative_Condition> mnc = m_conds[mc];
                if (!mnc.is_valid()) continue;
                bool matched = false;
                for (int ic = 0; ic < i_conds.size(); ++ic) {
                    const godot::Ref<Narrative_Condition> inc_c = i_conds[ic];
                    if (inc_c.is_valid() && inc_c->get_condition() == mnc->get_condition()) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) score += 1;
            }
        }
        if (score < best_score) {
            best_score = score;
            best_ID    = i;
        }
    }
    return best_ID;
}

bool Narrative::fill_moment(int p_mom_id, int p_inc_id, NarrativeReplacement p_replace_type) {
    if (p_mom_id < 0 || p_mom_id >= moments.size() || p_inc_id < 0 || p_inc_id >= incidents.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Incident> moment  = moments[p_mom_id];
    const godot::Ref<Incident> new_inc = incidents[p_inc_id];
    if (!moment.is_valid() || !new_inc.is_valid()) return false;

    godot::Ref<Incident> cur_inc;
    if (p_mom_id < moment_assignments.size() && static_cast<int>(moment_assignments[p_mom_id]) >= 0) {
        cur_inc = incidents[static_cast<int>(moment_assignments[p_mom_id])];
    }

    auto sweep_plot_events = [&](const godot::Ref<Incident> &p_match_inc, const godot::String &p_match_title) {
        for (int i = 0; i < plots.size(); ++i) {
            const godot::Ref<Plot> pl = plots[i];
            if (!pl.is_valid()) continue;
            const godot::TypedArray<Plot_Event> pes = pl->get_plot_events();
            for (int pe = 0; pe < pes.size(); ++pe) {
                godot::Ref<Plot_Event> ev = pes[pe];
                if (!ev.is_valid()) continue;
                if ((p_match_inc.is_valid() && ev->get_incident() == p_match_inc) ||
                    (!p_match_title.is_empty() && ev->get_title() == p_match_title)) {
                    ev->set_incident(new_inc);
                }
            }
        }
    };

    if ((p_replace_type == REPLACE_LITERAL || p_replace_type == REPLACE_THOROUGH) && cur_inc.is_valid()) {
        _sweep_relationships_for_fill(moment, cur_inc, new_inc, REPLACE_LITERAL);
        _sweep_conditions_for_fill(moment, cur_inc, new_inc, "Incident", REPLACE_LITERAL);
        sweep_plot_events(cur_inc, godot::String());
    }
    if (p_replace_type == REPLACE_SYMBOLIC || p_replace_type == REPLACE_THOROUGH) {
        _sweep_relationships_for_fill(moment, cur_inc, new_inc, REPLACE_SYMBOLIC);
        _sweep_conditions_for_fill(moment, cur_inc, new_inc, "Incident", REPLACE_SYMBOLIC);
        sweep_plot_events(moment, moment->get_official_name());
    }

    if (cur_inc.is_valid()) emit_signal("moment_vacated", moment, cur_inc);
    if (p_mom_id >= moment_assignments.size()) moment_assignments.resize(p_mom_id + 1);
    moment_assignments[p_mom_id] = p_inc_id;
    emit_signal("moment_filled", moment, new_inc);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Fill Moment", before);
    return true;
}

bool Narrative::vacate_moment(int p_mom_id) {
    if (p_mom_id < 0 || p_mom_id >= moment_assignments.size() || static_cast<int>(moment_assignments[p_mom_id]) < 0) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Incident> moment  = moments[p_mom_id];
    const godot::Ref<Incident> cur_inc = incidents[static_cast<int>(moment_assignments[p_mom_id])];
    if (!moment.is_valid() || !cur_inc.is_valid()) return false;

    _sweep_relationships_for_vacate(moment, cur_inc);
    _sweep_conditions_for_vacate(cur_inc);
    for (int i = 0; i < plots.size(); ++i) {
        const godot::Ref<Plot> pl = plots[i];
        if (!pl.is_valid()) continue;
        const godot::TypedArray<Plot_Event> pes = pl->get_plot_events();
        for (int pe = 0; pe < pes.size(); ++pe) {
            godot::Ref<Plot_Event> ev = pes[pe];
            if (ev.is_valid() && (ev->get_incident() == cur_inc || ev->get_title() == moment->get_official_name())) {
                ev->set_incident(nullptr);
            }
        }
    }
    moment_assignments[p_mom_id] = -1;
    undo_redo_suppressed_        = guard.previous_value;
    _record_roster_undo("Vacate Moment", before);
    return true;
}

// ============================================================================
// PLOT & STORY ROSTERS
// ============================================================================

godot::TypedArray<godot::String> Narrative::gather_plot_names() const { return gather_names_impl(plots); }
int Narrative::get_plot_id(const godot::Ref<Plot> &p) const { return get_item_id_impl(plots, p); }
bool Narrative::has_plot(const godot::Ref<Plot> &p) const { return get_plot_id(p) >= 0; }
godot::TypedArray<int> Narrative::get_all_storys_plot_is_filling(int id) const { return find_slots_filling_literal(story_assignments, id); }
void Narrative::gather_stories() {}
godot::TypedArray<godot::String> Narrative::gather_story_names() const { return gather_names_impl(stories); }
int Narrative::get_story_id(const godot::Ref<Plot> &s) const { return get_item_id_impl(stories, s); }
bool Narrative::has_story(const godot::Ref<Plot> &s) const { return get_story_id(s) >= 0; }

int Narrative::add_plot(const godot::Ref<Plot> &p_plot) {
    IdeamResourceRegistry::register_resource(p_plot);
    propagate_metadata_to_item(p_plot, get_metadata());
    int id = get_plot_id(p_plot);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = plots.size();
        plots.append(p_plot);
        emit_signal("plot_added", p_plot);
        _record_roster_undo("Add Plot to Narrative", before);
    }
    return id;
}

bool Narrative::remove_plot(const godot::Ref<Plot> &p_plot) {
    const int id = get_plot_id(p_plot);
    return (id >= 0) ? remove_plot_at(id) : false;
}

bool Narrative::remove_plot_at(int p_id) {
    if (p_id < 0 || p_id >= plots.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Plot> removed    = plots[p_id];
    const godot::TypedArray<int> slots = get_all_storys_plot_is_filling(p_id);
    for (int i = 0; i < slots.size(); ++i) vacate_story(static_cast<int>(slots[i]));
    plots.remove_at(p_id);
    _shift_assignments_after_literal_removal(story_assignments, p_id);
    emit_signal("plot_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Plot from Narrative", before);
    return true;
}

int Narrative::add_story(const godot::Ref<Plot> &p_story) {
    IdeamResourceRegistry::register_resource(p_story);
    propagate_metadata_to_item(p_story, get_metadata());
    int id = get_story_id(p_story);
    if (id < 0) {
        const godot::Dictionary before = _capture_roster_snapshot();
        id = stories.size();
        stories.append(p_story);
        story_assignments.append(-1);
        emit_signal("story_added", p_story);
        _record_roster_undo("Add Story to Narrative", before);
    }
    return id;
}

bool Narrative::remove_story(const godot::Ref<Plot> &p_story) { return remove_story_at(get_story_id(p_story)); }

bool Narrative::remove_story_at(int p_id) {
    if (p_id < 0 || p_id >= stories.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Plot> removed = stories[p_id];
    if (p_id < story_assignments.size() && static_cast<int>(story_assignments[p_id]) >= 0) vacate_story(p_id);
    stories.remove_at(p_id);
    story_assignments.remove_at(p_id);
    emit_signal("story_removed", removed);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Remove Story from Narrative", before);
    return true;
}

int Narrative::get_best_fit_plot_for_story(int p_story_id, const godot::TypedArray<int> &p_mask, BestNarrativeFit p_fit) {
    if (p_story_id < 0 || p_story_id >= stories.size()) return -1;
    const godot::Ref<Plot> story = stories[p_story_id];
    if (!story.is_valid()) return -1;

    int best_score = 100000;
    int best_ID    = -1;
    for (int p = 0; p < plots.size(); ++p) {
        const godot::Ref<Plot> pl = plots[p];
        if (!pl.is_valid() || is_index_masked(p_mask, p)) continue;
        int score = pl->score_similarity(story.ptr());
        if (p_fit != FIT_BASIC) {
            const godot::TypedArray<Plot_Event> s_evs = story->get_plot_events();
            const godot::TypedArray<Plot_Event> p_evs = pl->get_plot_events();
            for (int se = 0; se < s_evs.size(); ++se) {
                const godot::Ref<Plot_Event> sev = s_evs[se];
                if (!sev.is_valid()) continue;
                bool matched = false;
                for (int pe = 0; pe < p_evs.size(); ++pe) {
                    const godot::Ref<Plot_Event> pev = p_evs[pe];
                    if (pev.is_valid() && pev->get_requirement() == sev->get_requirement()) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) score += 1;
            }
        }
        if (score < best_score) {
            best_score = score;
            best_ID    = p;
        }
    }
    return best_ID;
}

bool Narrative::fill_story(int p_story_id, int p_plot_id, NarrativeReplacement p_replace_type) {
    if (p_story_id < 0 || p_story_id >= stories.size() || p_plot_id < 0 || p_plot_id >= plots.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Plot> story    = stories[p_story_id];
    const godot::Ref<Plot> new_plot = plots[p_plot_id];
    if (!story.is_valid() || !new_plot.is_valid()) return false;

    godot::Ref<Plot> cur_plot;
    if (p_story_id < story_assignments.size() && static_cast<int>(story_assignments[p_story_id]) >= 0) {
        cur_plot = plots[static_cast<int>(story_assignments[p_story_id])];
    }

    if ((p_replace_type == REPLACE_LITERAL || p_replace_type == REPLACE_THOROUGH) && cur_plot.is_valid()) {
        for (int i = 0; i < characters.size(); ++i) {
            const godot::Ref<Character> ch = characters[i];
            if (!ch.is_valid()) continue;
            const godot::TypedArray<Plot> cgoals = ch->get_goals();
            for (int g = 0; g < cgoals.size(); ++g) {
                if (godot::Ref<Plot>(cgoals[g]) == cur_plot) {
                    ch->remove_goal(cur_plot);
                    ch->set_goal(new_plot);
                }
            }
        }
        _sweep_relationships_for_fill(story, cur_plot, new_plot, REPLACE_LITERAL);
        _sweep_conditions_for_fill(story, cur_plot, new_plot, "Plot", REPLACE_LITERAL);
    }
    if (p_replace_type == REPLACE_SYMBOLIC || p_replace_type == REPLACE_THOROUGH) {
        _sweep_relationships_for_fill(story, cur_plot, new_plot, REPLACE_SYMBOLIC);
        _sweep_conditions_for_fill(story, cur_plot, new_plot, "Plot", REPLACE_SYMBOLIC);
    }

    if (cur_plot.is_valid()) emit_signal("story_vacated", story, cur_plot);
    if (p_story_id >= story_assignments.size()) story_assignments.resize(p_story_id + 1);
    story_assignments[p_story_id] = p_plot_id;
    emit_signal("story_filled", story, new_plot);
    undo_redo_suppressed_ = guard.previous_value;
    _record_roster_undo("Fill Story", before);
    return true;
}

bool Narrative::vacate_story(int p_story_id) {
    if (p_story_id < 0 || p_story_id >= story_assignments.size() || static_cast<int>(story_assignments[p_story_id]) < 0) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    ScopedNarremeUndoSuppress guard(undo_redo_suppressed_);
    const godot::Ref<Plot> story    = stories[p_story_id];
    const godot::Ref<Plot> cur_plot = plots[static_cast<int>(story_assignments[p_story_id])];
    if (!story.is_valid() || !cur_plot.is_valid()) return false;

    for (int i = 0; i < characters.size(); ++i) {
        const godot::Ref<Character> ch = characters[i];
        if (!ch.is_valid()) continue;
        const godot::TypedArray<Plot> cgoals = ch->get_goals();
        for (int g = 0; g < cgoals.size(); ++g) {
            if (godot::Ref<Plot>(cgoals[g]) == cur_plot) ch->remove_goal(cur_plot);
        }
    }
    _sweep_relationships_for_vacate(story, cur_plot);
    _sweep_conditions_for_vacate(cur_plot);
    story_assignments[p_story_id] = -1;
    undo_redo_suppressed_         = guard.previous_value;
    _record_roster_undo("Vacate Story", before);
    return true;
}

// ============================================================================
// UNDO / REDO ROSTERS, QUERIES & INSTANTIATION
// ============================================================================

void Narrative::propagate_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    set_undo_redo(p_undo_redo);
    auto wire = [&](const auto &p_list) {
        for (int i = 0; i < p_list.size(); ++i) {
            auto item = p_list[i];
            if (item.get_type() == godot::Variant::OBJECT) {
                godot::Ref<Narreme> n = item;
                if (n.is_valid()) n->set_undo_redo(p_undo_redo);
            }
        }
    };
    wire(characters);
    wire(roles);
    for (const auto &list : {characters, roles}) {
        for (int i = 0; i < list.size(); ++i) {
            const godot::Ref<Character> c = list[i];
            if (!c.is_valid()) continue;
            const godot::TypedArray<Relationship> rels = c->get_relationships();
            for (int r = 0; r < rels.size(); ++r) {
                const godot::Ref<Relationship> rel = rels[r];
                if (rel.is_valid()) rel->set_undo_redo(p_undo_redo);
            }
        }
    }
    wire(props);
    wire(symbols);
    wire(locations);
    wire(places);
    wire(incidents);
    wire(moments);
    for (const auto &list : {incidents, moments}) {
        for (int i = 0; i < list.size(); ++i) {
            const godot::Ref<Incident> inc = list[i];
            if (!inc.is_valid()) continue;
            const godot::TypedArray<GameplayConditionBase> conds = inc->get_conditions();
            for (int k = 0; k < conds.size(); ++k) {
                const godot::Ref<GameplayConditionBase> cond = conds[k];
                if (cond.is_valid()) cond->set_undo_redo(p_undo_redo);
            }
        }
    }
    wire(plots);
    wire(stories);
    for (const auto &list : {plots, stories}) {
        for (int i = 0; i < list.size(); ++i) {
            const godot::Ref<Plot> pl = list[i];
            if (!pl.is_valid()) continue;
            const godot::TypedArray<Plot_Event> evs = pl->get_plot_events();
            for (int e = 0; e < evs.size(); ++e) {
                const godot::Ref<Plot_Event> ev = evs[e];
                if (ev.is_valid()) ev->set_undo_redo(p_undo_redo);
            }
        }
    }
}

godot::Dictionary Narrative::_capture_roster_snapshot() const {
    godot::Dictionary snap;
    snap["characters"]         = characters.duplicate();
    snap["roles"]              = roles.duplicate();
    snap["role_assignments"]   = role_assignments.duplicate();
    snap["props"]              = props.duplicate();
    snap["symbols"]            = symbols.duplicate();
    snap["symbol_assignments"] = symbol_assignments.duplicate();
    snap["locations"]          = locations.duplicate();
    snap["places"]             = places.duplicate();
    snap["place_assignments"]  = place_assignments.duplicate();
    snap["incidents"]          = incidents.duplicate();
    snap["moments"]            = moments.duplicate();
    snap["moment_assignments"] = moment_assignments.duplicate();
    snap["plots"]              = plots.duplicate();
    snap["stories"]            = stories.duplicate();
    snap["story_assignments"]  = story_assignments.duplicate();
    return snap;
}

void Narrative::_apply_roster_snapshot(const godot::Dictionary &p_snapshot) {
    if (p_snapshot.has("characters"))         characters         = p_snapshot["characters"].duplicate();
    if (p_snapshot.has("roles"))              roles              = p_snapshot["roles"].duplicate();
    if (p_snapshot.has("role_assignments"))   role_assignments   = p_snapshot["role_assignments"].duplicate();
    if (p_snapshot.has("props"))              props              = p_snapshot["props"].duplicate();
    if (p_snapshot.has("symbols"))            symbols            = p_snapshot["symbols"].duplicate();
    if (p_snapshot.has("symbol_assignments")) symbol_assignments = p_snapshot["symbol_assignments"].duplicate();
    if (p_snapshot.has("locations"))          locations          = p_snapshot["locations"].duplicate();
    if (p_snapshot.has("places"))             places             = p_snapshot["places"].duplicate();
    if (p_snapshot.has("place_assignments"))  place_assignments  = p_snapshot["place_assignments"].duplicate();
    if (p_snapshot.has("incidents"))          incidents          = p_snapshot["incidents"].duplicate();
    if (p_snapshot.has("moments"))            moments            = p_snapshot["moments"].duplicate();
    if (p_snapshot.has("moment_assignments")) moment_assignments = p_snapshot["moment_assignments"].duplicate();
    if (p_snapshot.has("plots"))              plots              = p_snapshot["plots"].duplicate();
    if (p_snapshot.has("stories"))            stories            = p_snapshot["stories"].duplicate();
    if (p_snapshot.has("story_assignments"))  story_assignments  = p_snapshot["story_assignments"].duplicate();
    emit_signal("roster_changed");
    emit_changed();
}

void Narrative::_record_roster_undo(const godot::String &p_action_name, const godot::Dictionary &p_before_snapshot) {
    if (!_can_record_undo()) {
        emit_signal("roster_changed");
        emit_changed();
        return;
    }
    const godot::Dictionary after_snapshot = _capture_roster_snapshot();
    undo_redo_->create_action(p_action_name);
    undo_redo_->add_do_method(callable_mp(this, &Narrative::_apply_roster_snapshot).bind(after_snapshot));
    undo_redo_->add_undo_method(callable_mp(this, &Narrative::_apply_roster_snapshot).bind(p_before_snapshot));
    undo_redo_->commit_action(false);
    emit_signal("roster_changed");
    emit_changed();
}

void Narrative::_shift_assignments_after_literal_removal(godot::TypedArray<int> &p_assignments, int p_removed_literal_id) {
    for (int i = 0; i < p_assignments.size(); ++i) {
        const int assigned = static_cast<int>(p_assignments[i]);
        if (assigned == p_removed_literal_id) p_assignments[i] = -1;
        else if (assigned > p_removed_literal_id) p_assignments[i] = assigned - 1;
    }
}

godot::Ref<Narreme> Narrative::find_symbolic_from_literal(const godot::Ref<Narreme> &p_narreme) const {
    if (!p_narreme.is_valid()) return nullptr;
    const godot::String cls = p_narreme->get_class_name_str();
    auto scan = [&](const godot::TypedArray<int> &p_assigns, const auto &p_syms, int p_lit_id) -> godot::Ref<Narreme> {
        if (p_lit_id < 0) return nullptr;
        for (int i = 0; i < p_assigns.size() && i < p_syms.size(); ++i) {
            if (static_cast<int>(p_assigns[i]) == p_lit_id) return p_syms[i];
        }
        return nullptr;
    };
    if (cls == "Character") return scan(role_assignments, roles, get_character_id(p_narreme));
    if (cls == "Prop")      return scan(symbol_assignments, symbols, get_prop_id(p_narreme));
    if (cls == "Location")  return scan(place_assignments, places, get_location_id(p_narreme));
    if (cls == "Incident")  return scan(moment_assignments, moments, get_incident_id(p_narreme));
    if (cls == "Plot")      return scan(story_assignments, stories, get_plot_id(p_narreme));
    return nullptr;
}

godot::TypedArray<Narreme> Narrative::get_all_narremes(NarremeFilterMode p_filter, const godot::String &p_class_filter) const {
    godot::TypedArray<Narreme> result;
    const bool inc_lit = (p_filter == FILTER_ALL || p_filter == FILTER_LITERAL_ONLY);
    const bool inc_sym = (p_filter == FILTER_ALL || p_filter == FILTER_SYMBOLIC_ONLY);
    auto append_valid = [&](const auto &p_arr) {
        for (int i = 0; i < p_arr.size(); ++i) {
            const godot::Ref<Narreme> n = p_arr[i];
            if (n.is_valid()) result.append(n);
        }
    };
    auto collect_pair = [&](const char *p_cls, const auto &p_lits, const auto &p_syms) {
        if (!p_class_filter.is_empty() && p_class_filter != p_cls) return;
        if (inc_lit) append_valid(p_lits);
        if (inc_sym) append_valid(p_syms);
    };
    collect_pair("Character", characters, roles);
    collect_pair("Prop", props, symbols);
    collect_pair("Location", locations, places);
    collect_pair("Incident", incidents, moments);
    collect_pair("Plot", plots, stories);
    return result;
}

bool Narrative::is_narreme_symbolic(const godot::Ref<Narreme> &p_narreme) const {
    if (!p_narreme.is_valid()) return false;
    const godot::String cls = p_narreme->get_class_name_str();
    if (cls == "Character") return has_role(p_narreme);
    if (cls == "Prop")      return has_symbol(p_narreme);
    if (cls == "Location")  return has_place(p_narreme);
    if (cls == "Incident")  return has_moment(p_narreme);
    if (cls == "Plot")      return has_story(p_narreme);
    return false;
}

bool Narrative::is_narreme_literal(const godot::Ref<Narreme> &p_narreme) const {
    if (!p_narreme.is_valid()) return false;
    const godot::String cls = p_narreme->get_class_name_str();
    if (cls == "Character") return has_character(p_narreme);
    if (cls == "Prop")      return has_prop(p_narreme);
    if (cls == "Location")  return has_location(p_narreme);
    if (cls == "Incident")  return has_incident(p_narreme);
    if (cls == "Plot")      return has_plot(p_narreme);
    return false;
}

bool Narrative::convert_character_to_role(int p_id) {
    if (p_id < 0 || p_id >= characters.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Character> target = characters[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_character_at(p_id); add_role(target); }
    _record_roster_undo("Convert Character to Role", before);
    return true;
}
bool Narrative::convert_role_to_character(int p_id) {
    if (p_id < 0 || p_id >= roles.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Character> target = roles[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_role_at(p_id); add_character(target); }
    _record_roster_undo("Convert Role to Character", before);
    return true;
}
bool Narrative::convert_prop_to_symbol(int p_id) {
    if (p_id < 0 || p_id >= props.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Prop> target = props[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_prop_at(p_id); add_symbol(target); }
    _record_roster_undo("Convert Prop to Symbol", before);
    return true;
}
bool Narrative::convert_symbol_to_prop(int p_id) {
    if (p_id < 0 || p_id >= symbols.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Prop> target = symbols[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_symbol_at(p_id); add_prop(target); }
    _record_roster_undo("Convert Symbol to Prop", before);
    return true;
}
bool Narrative::convert_location_to_place(int p_id) {
    if (p_id < 0 || p_id >= locations.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Location> target = locations[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_location_at(p_id); add_place(target); }
    _record_roster_undo("Convert Location to Place", before);
    return true;
}
bool Narrative::convert_place_to_location(int p_id) {
    if (p_id < 0 || p_id >= places.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Location> target = places[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_place_at(p_id); add_location(target); }
    _record_roster_undo("Convert Place to Location", before);
    return true;
}
bool Narrative::convert_incident_to_moment(int p_id) {
    if (p_id < 0 || p_id >= incidents.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Incident> target = incidents[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_incident_at(p_id); add_moment(target); }
    _record_roster_undo("Convert Incident to Moment", before);
    return true;
}
bool Narrative::convert_moment_to_incident(int p_id) {
    if (p_id < 0 || p_id >= moments.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Incident> target = moments[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_moment_at(p_id); add_incident(target); }
    _record_roster_undo("Convert Moment to Incident", before);
    return true;
}
bool Narrative::convert_plot_to_story(int p_id) {
    if (p_id < 0 || p_id >= plots.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Plot> target = plots[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_plot_at(p_id); add_story(target); }
    _record_roster_undo("Convert Plot to Story", before);
    return true;
}
bool Narrative::convert_story_to_plot(int p_id) {
    if (p_id < 0 || p_id >= stories.size()) return false;
    const godot::Dictionary before = _capture_roster_snapshot();
    const godot::Ref<Plot> target = stories[p_id];
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); remove_story_at(p_id); add_plot(target); }
    _record_roster_undo("Convert Story to Plot", before);
    return true;
}

bool Narrative::convert_to_symbolic(const godot::Ref<Narreme> &p_narreme) {
    if (!p_narreme.is_valid()) return false;
    const godot::String cls = p_narreme->get_class_name_str();
    if (cls == "Character") return convert_character_to_role(get_character_id(p_narreme));
    if (cls == "Prop")      return convert_prop_to_symbol(get_prop_id(p_narreme));
    if (cls == "Location")  return convert_location_to_place(get_location_id(p_narreme));
    if (cls == "Incident")  return convert_incident_to_moment(get_incident_id(p_narreme));
    if (cls == "Plot")      return convert_plot_to_story(get_plot_id(p_narreme));
    return false;
}

bool Narrative::convert_to_literal(const godot::Ref<Narreme> &p_narreme) {
    if (!p_narreme.is_valid()) return false;
    const godot::String cls = p_narreme->get_class_name_str();
    if (cls == "Character") return convert_role_to_character(get_role_id(p_narreme));
    if (cls == "Prop")      return convert_symbol_to_prop(get_symbol_id(p_narreme));
    if (cls == "Location")  return convert_place_to_location(get_place_id(p_narreme));
    if (cls == "Incident")  return convert_moment_to_incident(get_moment_id(p_narreme));
    if (cls == "Plot")      return convert_story_to_plot(get_story_id(p_narreme));
    return false;
}

godot::Ref<Character> Narrative::instantiate_character_from_role(int p_id, const godot::String &p_name, bool p_auto_fill, NarrativeReplacement p_rep) {
    if (p_id < 0 || p_id >= roles.size()) return nullptr;
    const godot::Ref<Character> role = roles[p_id];
    if (!role.is_valid()) return nullptr;
    const godot::Dictionary before = _capture_roster_snapshot();
    godot::Ref<Character> inst = role->duplicate(false);
    if (!inst.is_valid()) inst.instantiate();
    const godot::String base = role->get_official_name().is_empty() ? godot::String("Character") : role->get_official_name();
    inst->set_official_name(p_name.is_empty() ? (base + godot::String(" (Instance)")) : p_name);
    if (role->get_semantic_tags().is_valid()) inst->set_semantic_tags(role->get_semantic_tags()->duplicate(true));
    if (undo_redo_.is_valid()) inst->set_undo_redo(undo_redo_);
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); const int nid = add_character(inst); if (p_auto_fill && nid >= 0) fill_role(p_id, nid, p_rep); }
    _record_roster_undo("Instantiate Character from Role", before);
    return inst;
}

godot::Ref<Prop> Narrative::instantiate_prop_from_symbol(int p_id, const godot::String &p_name, bool p_auto_fill, NarrativeReplacement p_rep) {
    if (p_id < 0 || p_id >= symbols.size()) return nullptr;
    const godot::Ref<Prop> sym = symbols[p_id];
    if (!sym.is_valid()) return nullptr;
    const godot::Dictionary before = _capture_roster_snapshot();
    godot::Ref<Prop> inst = sym->duplicate(false);
    if (!inst.is_valid()) inst.instantiate();
    const godot::String base = sym->get_official_name().is_empty() ? godot::String("Prop") : sym->get_official_name();
    inst->set_official_name(p_name.is_empty() ? (base + godot::String(" (Instance)")) : p_name);
    if (sym->get_semantic_tags().is_valid()) inst->set_semantic_tags(sym->get_semantic_tags()->duplicate(true));
    if (undo_redo_.is_valid()) inst->set_undo_redo(undo_redo_);
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); const int nid = add_prop(inst); if (p_auto_fill && nid >= 0) fill_symbol(p_id, nid, p_rep); }
    _record_roster_undo("Instantiate Prop from Symbol", before);
    return inst;
}

godot::Ref<Location> Narrative::instantiate_location_from_place(int p_id, const godot::String &p_name, bool p_auto_fill, NarrativeReplacement p_rep) {
    if (p_id < 0 || p_id >= places.size()) return nullptr;
    const godot::Ref<Location> place = places[p_id];
    if (!place.is_valid()) return nullptr;
    const godot::Dictionary before = _capture_roster_snapshot();
    godot::Ref<Location> inst = place->duplicate(false);
    if (!inst.is_valid()) inst.instantiate();
    const godot::String base = place->get_official_name().is_empty() ? godot::String("Location") : place->get_official_name();
    inst->set_official_name(p_name.is_empty() ? (base + godot::String(" (Instance)")) : p_name);
    if (place->get_semantic_tags().is_valid()) inst->set_semantic_tags(place->get_semantic_tags()->duplicate(true));
    if (undo_redo_.is_valid()) inst->set_undo_redo(undo_redo_);
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); const int nid = add_location(inst); if (p_auto_fill && nid >= 0) fill_place(p_id, nid, p_rep); }
    _record_roster_undo("Instantiate Location from Place", before);
    return inst;
}

godot::Ref<Incident> Narrative::instantiate_incident_from_moment(int p_id, const godot::String &p_name, bool p_auto_fill, NarrativeReplacement p_rep) {
    if (p_id < 0 || p_id >= moments.size()) return nullptr;
    const godot::Ref<Incident> mom = moments[p_id];
    if (!mom.is_valid()) return nullptr;
    const godot::Dictionary before = _capture_roster_snapshot();
    godot::Ref<Incident> inst = mom->duplicate(false);
    if (!inst.is_valid()) inst.instantiate();
    const godot::String base = mom->get_official_name().is_empty() ? godot::String("Incident") : mom->get_official_name();
    inst->set_official_name(p_name.is_empty() ? (base + godot::String(" (Instance)")) : p_name);
    if (mom->get_semantic_tags().is_valid()) inst->set_semantic_tags(mom->get_semantic_tags()->duplicate(true));
    if (undo_redo_.is_valid()) inst->set_undo_redo(undo_redo_);
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); const int nid = add_incident(inst); if (p_auto_fill && nid >= 0) fill_moment(p_id, nid, p_rep); }
    _record_roster_undo("Instantiate Incident from Moment", before);
    return inst;
}

godot::Ref<Plot> Narrative::instantiate_plot_from_story(int p_id, const godot::String &p_name, bool p_auto_fill, NarrativeReplacement p_rep) {
    if (p_id < 0 || p_id >= stories.size()) return nullptr;
    const godot::Ref<Plot> story = stories[p_id];
    if (!story.is_valid()) return nullptr;
    const godot::Dictionary before = _capture_roster_snapshot();
    godot::Ref<Plot> inst = story->duplicate(false);
    if (!inst.is_valid()) inst.instantiate();
    const godot::String base = story->get_official_name().is_empty() ? godot::String("Plot") : story->get_official_name();
    inst->set_official_name(p_name.is_empty() ? (base + godot::String(" (Instance)")) : p_name);
    if (story->get_semantic_tags().is_valid()) inst->set_semantic_tags(story->get_semantic_tags()->duplicate(true));
    if (undo_redo_.is_valid()) inst->set_undo_redo(undo_redo_);
    { ScopedNarremeUndoSuppress guard(undo_redo_suppressed_); const int nid = add_plot(inst); if (p_auto_fill && nid >= 0) fill_story(p_id, nid, p_rep); }
    _record_roster_undo("Instantiate Plot from Story", before);
    return inst;
}

godot::Ref<Narreme> Narrative::instantiate_literal_from_symbolic(const godot::Ref<Narreme> &p_sym, const godot::String &p_name, bool p_auto_fill) {
    if (!p_sym.is_valid()) return nullptr;
    const godot::String cls = p_sym->get_class_name_str();
    if (cls == "Character") return instantiate_character_from_role(get_role_id(p_sym), p_name, p_auto_fill);
    if (cls == "Prop")      return instantiate_prop_from_symbol(get_symbol_id(p_sym), p_name, p_auto_fill);
    if (cls == "Location")  return instantiate_location_from_place(get_place_id(p_sym), p_name, p_auto_fill);
    if (cls == "Incident")  return instantiate_incident_from_moment(get_moment_id(p_sym), p_name, p_auto_fill);
    if (cls == "Plot")      return instantiate_plot_from_story(get_story_id(p_sym), p_name, p_auto_fill);
    return nullptr;
}

godot::TypedArray<godot::Dictionary> Narrative::get_narrative_condition_descriptors(Narreme *p_narreme) const {
    godot::TypedArray<godot::Dictionary> out;
    auto make_tags = [](std::initializer_list<const char *> p_list) {
        godot::PackedStringArray tags;
        for (const char *t : p_list) tags.append(godot::String(t));
        return tags;
    };
    if (p_narreme) {
        if (p_narreme->get_class_name_str() == "Narrative") {
            out.append(make_condition_descriptor(0, "narrative.is_same", "is", "Identity", "Entity", "Compare_entity", make_tags({"identity", "narrative"}), true, "Narrative"));
        }
    } else {
        out.append(make_condition_descriptor(0, "narrative.has_characters", "has characters", "Inclusion", "Total", "", make_tags({"narrative", "character", "literal"}), false));
        out.append(make_condition_descriptor(1, "narrative.has_roles",      "has roles",      "Inclusion", "Total", "", make_tags({"narrative", "character", "symbolic"}), false));
        out.append(make_condition_descriptor(2, "narrative.has_props",      "has props",      "Inclusion", "Total", "", make_tags({"narrative", "prop", "literal"}), false));
        out.append(make_condition_descriptor(3, "narrative.has_symbols",    "has symbols",    "Inclusion", "Total", "", make_tags({"narrative", "prop", "symbolic"}), false));
        out.append(make_condition_descriptor(4, "narrative.has_locations",  "has locations",  "Inclusion", "Total", "", make_tags({"narrative", "location", "literal"}), false));
        out.append(make_condition_descriptor(5, "narrative.has_places",     "has places",     "Inclusion", "Total", "", make_tags({"narrative", "location", "symbolic"}), false));
        out.append(make_condition_descriptor(6, "narrative.has_incidents",  "has incidents",  "Inclusion", "Total", "", make_tags({"narrative", "incident", "literal"}), false));
        out.append(make_condition_descriptor(7, "narrative.has_moments",    "has moments",    "Inclusion", "Total", "", make_tags({"narrative", "incident", "symbolic"}), false));
        out.append(make_condition_descriptor(8, "narrative.has_plots",      "has plots",      "Inclusion", "Total", "", make_tags({"narrative", "plot", "literal"}), false));
        out.append(make_condition_descriptor(9, "narrative.has_stories",    "has stories",    "Inclusion", "Total", "", make_tags({"narrative", "plot", "symbolic"}), false));
    }
    return out;
}

godot::Array Narrative::get_narrative_conditions(Narreme *p_narreme) const {
    return Narreme::get_narrative_conditions(p_narreme);
}

NarremeConditionStatus Narrative::check_narrative_condition(int p_id, Narreme *p_cond_narreme) const {
    if (p_cond_narreme) {
        if (p_cond_narreme->get_class_name_str() == "Narrative" && p_id == 0) {
            return (this == p_cond_narreme) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
        }
    } else {
        switch (p_id) {
            case 0: return (characters.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 1: return (roles.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 2: return (props.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 3: return (symbols.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 4: return (locations.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 5: return (places.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 6: return (incidents.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 7: return (moments.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 8: return (plots.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
            case 9: return (stories.size() > 0) ? NarremeConditionStatus::MET : NarremeConditionStatus::NOT_MET;
        }
    }
    return NarremeConditionStatus::UNKNOWN;
}

godot::String Narrative::get_class_name_str() const { return "Narrative"; }

} // namespace ideam::godot_ext

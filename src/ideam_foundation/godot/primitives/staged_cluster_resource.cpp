#include "godot/primitives/staged_cluster_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

void StagedClusterResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_cluster_name", "name"), &StagedClusterResource::set_cluster_name);
    ClassDB::bind_method(D_METHOD("get_cluster_name"), &StagedClusterResource::get_cluster_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "cluster_name"), "set_cluster_name", "get_cluster_name");

    ClassDB::bind_method(D_METHOD("set_phases", "phases"), &StagedClusterResource::set_phases);
    ClassDB::bind_method(D_METHOD("get_phases"), &StagedClusterResource::get_phases);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "phases"), "set_phases", "get_phases");

    ClassDB::bind_method(D_METHOD("set_spatial_zone", "zone"), &StagedClusterResource::set_spatial_zone);
    ClassDB::bind_method(D_METHOD("get_spatial_zone"), &StagedClusterResource::get_spatial_zone);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "spatial_zone", godot::PROPERTY_HINT_RESOURCE_TYPE, "SpatialZone"),
            "set_spatial_zone",
            "get_spatial_zone");

    ClassDB::bind_method(D_METHOD("set_elastic_cycle", "cycle"), &StagedClusterResource::set_elastic_cycle);
    ClassDB::bind_method(D_METHOD("get_elastic_cycle"), &StagedClusterResource::get_elastic_cycle);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "elastic_cycle", godot::PROPERTY_HINT_RESOURCE_TYPE, "ElasticCycleResource"),
            "set_elastic_cycle",
            "get_elastic_cycle");

    ClassDB::bind_method(
            D_METHOD("add_phase", "name", "socket_name", "payload_link", "hide_previous", "min_duration", "tags"),
            &StagedClusterResource::add_phase,
            DEFVAL(godot::StringName()),
            DEFVAL(godot::Ref<IdeamResourceLink>()),
            DEFVAL(true),
            DEFVAL(0.0f),
            DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("remove_phase", "name"), &StagedClusterResource::remove_phase);
    ClassDB::bind_method(D_METHOD("clear_phases"), &StagedClusterResource::clear_phases);
    ClassDB::bind_method(D_METHOD("get_phase_count"), &StagedClusterResource::get_phase_count);
    ClassDB::bind_method(D_METHOD("get_phase_names"), &StagedClusterResource::get_phase_names);
    ClassDB::bind_method(D_METHOD("get_phase_index", "name"), &StagedClusterResource::get_phase_index);
    ClassDB::bind_method(D_METHOD("get_phase_data", "index"), &StagedClusterResource::get_phase_data);

    ClassDB::bind_static_method(
            "StagedClusterResource",
            D_METHOD("create_causal_three_beat_preset"),
            &StagedClusterResource::create_causal_three_beat_preset);
}

void StagedClusterResource::set_cluster_name(const godot::String &p_name) { cluster_name_ = p_name; emit_changed(); }
void StagedClusterResource::set_phases(const godot::Array &p_phases) { phases_ = p_phases; emit_changed(); }
void StagedClusterResource::set_spatial_zone(const godot::Ref<SpatialZone> &p_zone) { spatial_zone_ = p_zone; emit_changed(); }
void StagedClusterResource::set_elastic_cycle(const godot::Ref<ElasticCycleResource> &p_cycle) { elastic_cycle_ = p_cycle; emit_changed(); }

void StagedClusterResource::add_phase(
        const godot::StringName &p_name,
        const godot::StringName &p_socket_name,
        const godot::Ref<IdeamResourceLink> &p_payload_link,
        bool p_hide_previous,
        float p_min_duration,
        const godot::PackedStringArray &p_tags) {
    godot::Dictionary entry;
    entry["name"] = p_name;
    entry["socket_name"] = p_socket_name;
    entry["payload_link"] = p_payload_link;
    entry["hide_previous"] = p_hide_previous;
    entry["min_duration"] = std::max(0.0f, p_min_duration);
    entry["tags"] = p_tags;

    const int idx = get_phase_index(p_name);
    if (idx >= 0) {
        phases_[idx] = entry;
    } else {
        phases_.push_back(entry);
    }
    emit_changed();
}

bool StagedClusterResource::remove_phase(const godot::StringName &p_name) {
    const int idx = get_phase_index(p_name);
    if (idx < 0) {
        return false;
    }
    phases_.remove_at(idx);
    emit_changed();
    return true;
}

void StagedClusterResource::clear_phases() {
    phases_.clear();
    emit_changed();
}

int StagedClusterResource::get_phase_count() const {
    return static_cast<int>(phases_.size());
}

godot::PackedStringArray StagedClusterResource::get_phase_names() const {
    godot::PackedStringArray out;
    out.resize(phases_.size());
    for (int i = 0; i < phases_.size(); ++i) {
        if (phases_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = phases_[i];
            out.set(i, godot::String(d.get("name", "")));
        }
    }
    return out;
}

int StagedClusterResource::get_phase_index(const godot::StringName &p_name) const {
    for (int i = 0; i < phases_.size(); ++i) {
        if (phases_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary d = phases_[i];
        if (godot::StringName(d.get("name", godot::StringName())) == p_name) {
            return i;
        }
    }
    return -1;
}

godot::Dictionary StagedClusterResource::get_phase_data(int p_index) const {
    if (p_index < 0 || p_index >= phases_.size() || phases_[p_index].get_type() != godot::Variant::DICTIONARY) {
        return godot::Dictionary();
    }
    const godot::Dictionary d = phases_[p_index];
    return d.duplicate(false);
}

godot::Ref<StagedClusterResource> StagedClusterResource::create_causal_three_beat_preset() {
    godot::Ref<StagedClusterResource> res;
    res.instantiate();
    res->cluster_name_ = "Causal Three-Beat Vignette";

    godot::Dictionary setup;
    setup["name"] = godot::StringName("Setup");
    setup["socket_name"] = godot::StringName("SetupSocket");
    setup["payload_link"] = godot::Ref<IdeamResourceLink>();
    setup["hide_previous"] = true;
    setup["min_duration"] = 0.0f;
    setup["tags"] = godot::PackedStringArray();
    res->phases_.push_back(setup);

    godot::Dictionary trigger;
    trigger["name"] = godot::StringName("Trigger");
    trigger["socket_name"] = godot::StringName("TriggerSocket");
    trigger["payload_link"] = godot::Ref<IdeamResourceLink>();
    trigger["hide_previous"] = true;
    trigger["min_duration"] = 0.0f;
    trigger["tags"] = godot::PackedStringArray();
    res->phases_.push_back(trigger);

    godot::Dictionary aftermath;
    aftermath["name"] = godot::StringName("Aftermath");
    aftermath["socket_name"] = godot::StringName("AftermathSocket");
    aftermath["payload_link"] = godot::Ref<IdeamResourceLink>();
    aftermath["hide_previous"] = true;
    aftermath["min_duration"] = 0.0f;
    aftermath["tags"] = godot::PackedStringArray();
    res->phases_.push_back(aftermath);

    godot::Ref<SpatialZone> zone;
    zone.instantiate();
    zone->set_zone_name("Vignette Stage Apron");
    zone->set_channel_mask(SpatialZone::CHANNEL_EXCLUSION | SpatialZone::CHANNEL_VISUAL);
    zone->set_radius(2.5f);
    res->spatial_zone_ = zone;

    return res;
}

} // namespace ideam::godot_ext

#include "godot/primitives/ui/primitive_staging_inspector_control.h"

#include "godot/primitives/elastic_cycle_resource.h"
#include "godot/primitives/perturbation_profile_resource.h"
#include "godot/primitives/spatial_stratification_resource.h"
#include "godot/primitives/spatial_zone.h"
#include "godot/primitives/staged_cluster_resource.h"
#include "godot/primitives/surface_accumulation_profile.h"

namespace ideam::godot_ext {

PrimitiveStagingInspectorControl::PrimitiveStagingInspectorControl() {
    domain_tool::stamp_ui_selector(this, "primitives.staging_inspector");
    domain_tool::attach_help_topic(this, godot::StringName("PrimitiveStagingInspector"));
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
    _ensure_ui();
}

void PrimitiveStagingInspectorControl::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_target_resource", "resource"), &PrimitiveStagingInspectorControl::set_target_resource);
    ClassDB::bind_method(D_METHOD("get_target_resource"), &PrimitiveStagingInspectorControl::get_target_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "target_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "Resource"), "set_target_resource", "get_target_resource");

    ClassDB::bind_method(D_METHOD("refresh_view"), &PrimitiveStagingInspectorControl::refresh_view);
    ClassDB::bind_method(D_METHOD("get_summary_text"), &PrimitiveStagingInspectorControl::get_summary_text);

    ADD_SIGNAL(godot::MethodInfo("asset_modified", PropertyInfo(Variant::OBJECT, "resource")));
}

godot::PackedStringArray PrimitiveStagingInspectorControl::get_domain_semantic_tags() const {
    godot::PackedStringArray tags;
    tags.push_back("tier1");
    tags.push_back("spatial");
    tags.push_back("staging");
    tags.push_back("elastic_cycle");
    return tags;
}

void PrimitiveStagingInspectorControl::_ensure_ui() {
    if (title_label_) return;
    title_label_ = memnew(godot::Label);
    title_label_->set_text("Spatial / Staging Inspector");
    add_child(title_label_);

    summary_label_ = memnew(godot::Label);
    summary_label_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
    summary_label_->set_text("No resource bound.");
    add_child(summary_label_);

    refresh_button_ = memnew(godot::Button);
    refresh_button_->set_text("Refresh");
    refresh_button_->connect("pressed", godot::Callable(this, "refresh_view"));
    add_child(refresh_button_);
}

void PrimitiveStagingInspectorControl::bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context) {
    tool_context_ = p_context;
    set_target_resource(p_asset);
}

void PrimitiveStagingInspectorControl::set_target_resource(const godot::Ref<godot::Resource> &p_resource) {
    target_resource_ = p_resource;
    refresh_view();
}

void PrimitiveStagingInspectorControl::refresh_view() {
    _ensure_ui();
    if (auto *zone = godot::Object::cast_to<SpatialZone>(target_resource_.ptr())) {
        title_label_->set_text("Zone: " + zone->get_zone_name());
        summary_label_->set_text(
                "priority=" + godot::String::num_int64(zone->get_priority()) +
                " mask=" + godot::String::num_int64(zone->get_channel_mask()) +
                " radius=" + godot::String::num(zone->get_radius(), 2));
    } else if (auto *strat = godot::Object::cast_to<SpatialStratificationResource>(target_resource_.ptr())) {
        title_label_->set_text("Stratification: " + strat->get_stratification_name());
        summary_label_->set_text(godot::String::num_int64(strat->get_band_count()) + " bands");
    } else if (auto *pert = godot::Object::cast_to<PerturbationProfileResource>(target_resource_.ptr())) {
        title_label_->set_text("Perturbation: " + pert->get_profile_name());
        summary_label_->set_text("intensity=" + godot::String::num(pert->get_intensity(), 2));
    } else if (auto *acc = godot::Object::cast_to<SurfaceAccumulationProfile>(target_resource_.ptr())) {
        title_label_->set_text("Accumulation: " + acc->get_profile_name());
        summary_label_->set_text(godot::String::num_int64(acc->get_layer_count()) + " layers");
    } else if (auto *cyc = godot::Object::cast_to<ElasticCycleResource>(target_resource_.ptr())) {
        title_label_->set_text("Elastic Cycle: " + cyc->get_cycle_name());
        summary_label_->set_text(
                "phase=" + godot::String::num_int64(cyc->get_current_phase()) +
                " sensitivity=" + godot::String::num(cyc->get_interrupt_sensitivity(), 2));
    } else if (auto *cluster = godot::Object::cast_to<StagedClusterResource>(target_resource_.ptr())) {
        title_label_->set_text("Staged Cluster: " + cluster->get_cluster_name());
        summary_label_->set_text(godot::String::num_int64(cluster->get_phase_count()) + " phases");
    } else {
        title_label_->set_text("Spatial / Staging Inspector");
        summary_label_->set_text("No spatial, staging, weathering, or elastic cycle resource bound.");
    }
}

godot::String PrimitiveStagingInspectorControl::get_summary_text() const {
    return summary_label_ ? summary_label_->get_text() : godot::String();
}

} // namespace ideam::godot_ext

#include "godot/narratives/narratives_registration.h"

#include "godot/narratives/data_oriented_narrative.h"
#include "godot/narratives/helpers/causal_condition.h"
#include "godot/narratives/helpers/incident_condition.h"
#include "godot/narratives/helpers/narrative_condition.h"
#include "godot/narratives/helpers/plot_event.h"
#include "godot/narratives/helpers/relationship.h"
#include "godot/narratives/narrative_task_host.h"
#include "godot/narratives/narratives_task_registration.h"
#include "godot/narratives/narreme.h"
#include "godot/narratives/narremes/character.h"
#include "godot/narratives/narremes/incident.h"
#include "godot/narratives/narremes/location.h"
#include "godot/narratives/narremes/narrative.h"
#include "godot/narratives/narremes/plot.h"
#include "godot/narratives/narremes/prop.h"
#include "godot/narratives/ui/location_map.h"
#include "godot/narratives/ui/narrative_condition_field.h"
#include "godot/narratives/ui/narrative_control.h"
#include "godot/narratives/ui/narratives_composer.h"
#include "godot/narratives/ui/plot_outliner.h"
#include "godot/narratives/ui/relationship_map.h"

#ifdef TOOLS_ENABLED
#include "godot/narratives/editor/narratives_inspector.h"
#include "godot/narratives/ideam_narratives_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_narratives_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        // Core Narreme & Condition Bases
        GDREGISTER_CLASS(Narreme);
        GDREGISTER_CLASS(Incident_Condition);

        // Narrative Helper Resources
        GDREGISTER_CLASS(Narrative_Condition);
        GDREGISTER_CLASS(Causal_Condition);
        GDREGISTER_CLASS(Plot_Event);
        GDREGISTER_CLASS(Relationship);

        // Concrete Narremes & Master Narrative Resource
        GDREGISTER_CLASS(Character);
        GDREGISTER_CLASS(Prop);
        GDREGISTER_CLASS(Location);
        GDREGISTER_CLASS(Incident);
        GDREGISTER_CLASS(Plot);
        GDREGISTER_CLASS(Narrative);

        // DOD Bridge & SceneTree Task Host
        GDREGISTER_CLASS(DataOrientedNarrative);
        GDREGISTER_CLASS(NarrativeTaskHost);

        // Runtime / Composer DomainTools
        GDREGISTER_CLASS(NarrativeControl);
        GDREGISTER_CLASS(NarrativeConditionField);
        GDREGISTER_CLASS(LocationMap);
        GDREGISTER_CLASS(RelationshipMap);
        GDREGISTER_CLASS(PlotOutliner);
        GDREGISTER_CLASS(NarrativesComposer);

        register_narratives_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(NarrativesInspector);
        GDREGISTER_CLASS(IdeamNarrativesPlugin);
        godot::EditorPlugins::add_by_type<IdeamNarrativesPlugin>();
    }
#endif
}

void unregister_narratives_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_narratives_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamNarrativesPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext

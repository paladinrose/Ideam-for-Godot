#include "godot/procedural_generation/procedural_generation_registration.h"

#include "godot/procedural_generation/analysis_rule.h"
#include "godot/procedural_generation/data_oriented_procedural_generation.h"
#include "godot/procedural_generation/generation_rule.h"
#include "godot/procedural_generation/procedural_generation_task_host.h"
#include "godot/procedural_generation/procedural_generation_task_registration.h"
#include "godot/procedural_generation/procedural_generator_resource.h"
#include "godot/procedural_generation/procedural_pattern.h"
#include "godot/procedural_generation/procedural_patterner.h"
#include "godot/procedural_generation/ui/procedural_composer.h"

#ifdef TOOLS_ENABLED
#include "godot/procedural_generation/editor/procedural_generator_inspector_base.h"
#include "godot/procedural_generation/ideam_procedural_generation_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_procedural_generation_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(AnalysisRule);
        GDREGISTER_CLASS(AnalysisStyle);
        GDREGISTER_CLASS(GenerationRule);
        GDREGISTER_CLASS(ProceduralGeneratorResource);
        GDREGISTER_CLASS(ProceduralGenerationHost);
        GDREGISTER_CLASS(ProceduralPattern);
        GDREGISTER_CLASS(ProceduralPatterner);
        GDREGISTER_CLASS(DataOrientedProceduralGeneration);
        GDREGISTER_CLASS(ProceduralGenerationTaskHost);
        GDREGISTER_CLASS(ProceduralComposer);

        register_procedural_generation_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(ProceduralGeneratorInspectorBase);
        GDREGISTER_CLASS(IdeamProceduralGenerationPlugin);
    }
#endif
}

void unregister_procedural_generation_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_procedural_generation_task_domain();
    }
}

} // namespace ideam::godot_ext

#include "godot/quantum_darwinism/quantum_darwinism_registration.h"

#include "godot/quantum_darwinism/data_oriented_quantum_darwinism.h"
#include "godot/quantum_darwinism/quantum_darwinism_channel_spec.h"
#include "godot/quantum_darwinism/quantum_darwinism_generator_resource.h"
#include "godot/quantum_darwinism/quantum_darwinism_stabilizer_resource.h"
#include "godot/quantum_darwinism/quantum_darwinism_task_host.h"
#include "godot/quantum_darwinism/quantum_darwinism_task_registration.h"
#include "godot/quantum_darwinism/ui/pointer_state_horizon_visualizer.h"

#ifdef TOOLS_ENABLED
#include "godot/quantum_darwinism/editor/quantum_darwinism_inspector.h"
#include "godot/quantum_darwinism/ideam_quantum_darwinism_plugin.h"
#endif

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_quantum_darwinism_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(QuantumDarwinismChannelSpec);
        GDREGISTER_CLASS(QuantumDarwinismCouplingRule);
        GDREGISTER_CLASS(QuantumDarwinismGeneratorResource);
        GDREGISTER_CLASS(QuantumDarwinismGeneratorNode);
        GDREGISTER_CLASS(QuantumDarwinismStabilizerResource);
        GDREGISTER_CLASS(QuantumDarwinismStabilizerNode);
        GDREGISTER_CLASS(DataOrientedQuantumDarwinism);
        GDREGISTER_CLASS(QuantumDarwinismTaskHost);
        GDREGISTER_CLASS(PointerStateHorizonVisualizer);

        register_quantum_darwinism_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(QuantumDarwinismInspector);
        GDREGISTER_CLASS(IdeamQuantumDarwinismPlugin);
    }
#endif
}

void unregister_quantum_darwinism_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        unregister_quantum_darwinism_task_domain();
    }
}

} // namespace ideam::godot_ext

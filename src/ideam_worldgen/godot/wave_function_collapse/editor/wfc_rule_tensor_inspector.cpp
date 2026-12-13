#ifdef TOOLS_ENABLED

#include "godot/wave_function_collapse/editor/wfc_rule_tensor_inspector.h"

#include "godot/wave_function_collapse/wfc_rule_tensor_resource.h"

namespace ideam::godot_ext {

void WFCRuleTensorInspector::_bind_methods() {}

bool WFCRuleTensorInspector::_can_handle(godot::Object *p_object) const {
    if (p_object == nullptr) {
        return false;
    }
    return godot::Object::cast_to<WFCRuleTensorResource>(p_object) != nullptr ||
           godot::Object::cast_to<WFCSolverNode>(p_object) != nullptr;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

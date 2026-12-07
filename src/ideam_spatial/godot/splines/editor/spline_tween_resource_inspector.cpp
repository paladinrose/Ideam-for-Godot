#ifdef TOOLS_ENABLED

#include "godot/splines/editor/spline_tween_resource_inspector.h"

#include "godot/splines/ui/spline_tweener.h"
#include "godot/splines/ui/spline_tweener_control.h"

#include <godot_cpp/core/object.hpp>

namespace ideam::godot_ext {

bool SplineTweenResourceInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) return false;
    return godot::Object::cast_to<SplineTweenResource>(p_object) != nullptr ||
           godot::Object::cast_to<SplineTweener>(p_object) != nullptr;
}

godot::Control *SplineTweenResourceInspector::_create_inspector_control(godot::Object *p_object) {
    if (SplineTweener *tweener_node = godot::Object::cast_to<SplineTweener>(p_object)) {
        SplineTweenerControl *ctrl = memnew(SplineTweenerControl);
        ctrl->set_bound_tweener_node(tweener_node);
        return ctrl;
    }
    if (SplineTweenResource *tween_res = godot::Object::cast_to<SplineTweenResource>(p_object)) {
        SplineTweenerControl *ctrl = memnew(SplineTweenerControl);
        ctrl->set_tween_resource(godot::Ref<SplineTweenResource>(tween_res));
        return ctrl;
    }
    return nullptr;
}

bool SplineTweenResourceInspector::_is_managed_property(
    godot::Object *p_object,
    const godot::String &p_name
) const {
    (void)p_object;
    return p_name == "tracks";
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

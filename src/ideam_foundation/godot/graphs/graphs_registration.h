#pragma once

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void register_graphs_types(godot::ModuleInitializationLevel p_level);
void unregister_graphs_types(godot::ModuleInitializationLevel p_level);

} // namespace ideam::godot_ext

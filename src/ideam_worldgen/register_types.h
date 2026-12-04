#pragma once

/**
 * @file register_types.h
 * @brief GDExtension module lifecycle entry points for ideam_worldgen.
 */

#include <godot_cpp/core/class_db.hpp>

void initialize_ideam_worldgen_module(godot::ModuleInitializationLevel p_level);
void uninitialize_ideam_worldgen_module(godot::ModuleInitializationLevel p_level);

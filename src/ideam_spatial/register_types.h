#pragma once

/**
 * @file register_types.h
 * @brief GDExtension module lifecycle entry points for ideam_spatial.
 */

#include <godot_cpp/core/class_db.hpp>

void initialize_ideam_spatial_module(godot::ModuleInitializationLevel p_level);
void uninitialize_ideam_spatial_module(godot::ModuleInitializationLevel p_level);

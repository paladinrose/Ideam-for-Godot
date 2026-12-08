#pragma once

/**
 * @file character_hierarchy_synchronizer.h
 * @brief Transparent Scene Tree Reconciliation Engine (`CharacterHierarchySynchronizer`)
 *        in `src/ideam_spatial/godot/characters/`.
 *
 * Reconciles visible, scene-owned (`Scaffold/`, `Topology/`, `Features/`, `Rig/`) child
 * subtrees under `LoomisCharacterNode3D` in-place with `ideam_managed_id` metadata tags so
 * user-attached custom children are never destroyed on rebuild.
 */

#include "export.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/node3d.hpp>

namespace ideam::godot_ext {

class LoomisCharacterNode3D;

/**
 * @brief Reconciles managed SceneTree sub-hierarchies under `LoomisCharacterNode3D` in place.
 */
class IDEAM_SPATIAL_API CharacterHierarchySynchronizer {
public:
    static constexpr const char *META_MANAGED_ID = "ideam_managed_id";

    static void synchronize(
        LoomisCharacterNode3D *p_owner_node,
        const godot::Ref<godot::ArrayMesh> &p_mesh,
        const godot::Ref<godot::Material> &p_material_override
    );

    static void clear_managed_nodes(LoomisCharacterNode3D *p_owner_node);

private:
    static void _assign_scene_owner(godot::Node *p_owner_root, godot::Node *p_child);
    static godot::Node *_find_managed_child(godot::Node *p_parent, const godot::String &p_managed_id);
};

} // namespace ideam::godot_ext

#include "godot/characters/character_hierarchy_synchronizer.h"

#include "godot/characters/loomis_character_node_3d.h"
#include "godot/design/bio_containers_3d.h"
#include "godot/design/container_3d.h"
#include "godot/design/socket_3d.h"
#include "godot/design/symmetrical_container_3d.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ideam::godot_ext {

namespace {

inline godot::Transform3D glm4_to_gd(const glm::mat4 &m) noexcept {
    godot::Basis b;
    b.set_column(0, godot::Vector3(m[0][0], m[0][1], m[0][2]));
    b.set_column(1, godot::Vector3(m[1][0], m[1][1], m[1][2]));
    b.set_column(2, godot::Vector3(m[2][0], m[2][1], m[2][2]));
    return godot::Transform3D(b, godot::Vector3(m[3][0], m[3][1], m[3][2]));
}

inline void prune_orphaned_managed_children(
    godot::Node *p_parent,
    const std::unordered_set<std::string> &p_active_ids
) {
    if (!p_parent) return;
    std::vector<godot::Node *> to_remove;
    for (int i = 0; i < p_parent->get_child_count(); ++i) {
        godot::Node *ch = p_parent->get_child(i);
        if (ch && ch->has_meta(CharacterHierarchySynchronizer::META_MANAGED_ID)) {
            const godot::String mid = ch->get_meta(CharacterHierarchySynchronizer::META_MANAGED_ID);
            const std::string key(mid.utf8().get_data());
            if (!p_active_ids.contains(key)) {
                to_remove.push_back(ch);
            }
        }
    }
    for (godot::Node *orphan : to_remove) {
        p_parent->remove_child(orphan);
        memdelete(orphan);
    }
}

} // namespace

void CharacterHierarchySynchronizer::_assign_scene_owner(godot::Node *p_owner_root, godot::Node *p_child) {
    if (!p_owner_root || !p_child) return;
    if (godot::Engine::get_singleton()->is_editor_hint() && p_owner_root->is_inside_tree()) {
        if (godot::SceneTree *tree = p_owner_root->get_tree()) {
            if (godot::Node *edited_root = tree->get_edited_scene_root()) {
                if ((edited_root == p_owner_root || edited_root->is_ancestor_of(p_owner_root)) &&
                    edited_root->is_ancestor_of(p_child)) {
                    p_child->set_owner(edited_root);
                }
            }
        }
    }
}

godot::Node *CharacterHierarchySynchronizer::_find_managed_child(
    godot::Node *p_parent,
    const godot::String &p_managed_id
) {
    if (!p_parent) return nullptr;
    const int n = p_parent->get_child_count();
    for (int i = 0; i < n; ++i) {
        godot::Node *ch = p_parent->get_child(i);
        if (ch && ch->has_meta(META_MANAGED_ID)) {
            if (godot::String(ch->get_meta(META_MANAGED_ID)) == p_managed_id) {
                return ch;
            }
        }
    }
    return nullptr;
}

void CharacterHierarchySynchronizer::synchronize(
    LoomisCharacterNode3D *p_owner_node,
    const godot::Ref<godot::ArrayMesh> &p_mesh,
    const godot::Ref<godot::Material> &p_material_override
) {
    if (!p_owner_node) return;
    auto inst = p_owner_node->get_character_resource();
    if (inst.is_null() || inst->get_body_plan().is_null()) {
        clear_managed_nodes(p_owner_node);
        return;
    }

    auto plan = inst->get_body_plan();
    const auto evaluated = inst->get_core_instance().evaluate_stack(plan->get_core_plan(), 3u);
    const bool details_enabled = inst->get_details_enabled();

    std::unordered_map<uint32_t, const core::ScaffoldNodeEntry *> scaffold_map;
    for (const auto &sn : evaluated.evaluated_scaffold.nodes()) {
        scaffold_map[sn.node_id] = &sn;
    }

    auto *scaffold_root = godot::Object::cast_to<ProportionContainer3D>(
        _find_managed_child(p_owner_node, "scaffold_root")
    );
    if (!scaffold_root) {
        scaffold_root = memnew(ProportionContainer3D);
        scaffold_root->set_name("Scaffold");
        scaffold_root->set_meta(META_MANAGED_ID, godot::String("scaffold_root"));
        scaffold_root->set_auto_refit_children(false);
        p_owner_node->add_child(scaffold_root);
    }
    _assign_scene_owner(p_owner_node, scaffold_root);

    if (plan->get_base_scaffold().is_valid() && plan->get_base_scaffold()->get_ruler_graph().is_valid()) {
        scaffold_root->set_ruler_graph(plan->get_base_scaffold()->get_ruler_graph());
    }

    const bool use_sym_container = evaluated.evaluated_scaffold.is_bilateral_symmetry_enabled();
    godot::Node *socket_parent = scaffold_root;
    SymmetricalContainer3D *sym_root = nullptr;
    std::unordered_set<std::string> active_scaffold_root_ids;

    if (use_sym_container) {
        active_scaffold_root_ids.insert("scaffold_sym_root");
        sym_root = godot::Object::cast_to<SymmetricalContainer3D>(
            _find_managed_child(scaffold_root, "scaffold_sym_root")
        );
        if (!sym_root) {
            sym_root = memnew(SymmetricalContainer3D);
            sym_root->set_name("BilateralSymmetry");
            sym_root->set_meta(META_MANAGED_ID, godot::String("scaffold_sym_root"));
            sym_root->set_auto_refit_children(false);
            scaffold_root->add_child(sym_root);
        }
        _assign_scene_owner(p_owner_node, sym_root);

        const int sym_axis = static_cast<int>(evaluated.evaluated_scaffold.get_symmetry_axis());
        sym_root->set_symmetry_mode(static_cast<SymmetryContainerMode>(sym_axis));
        sym_root->set_symmetry_locked(!details_enabled);
        socket_parent = sym_root;
    }

    std::unordered_set<std::string> active_socket_ids;
    std::unordered_map<uint32_t, godot::String> socket_names_by_id;
    std::unordered_map<uint32_t, godot::String> subcontainer_names_by_id;

    for (const auto &sn : evaluated.evaluated_scaffold.nodes()) {
        const std::string id_str = "scaffold_socket_" + std::to_string(sn.node_id);
        active_socket_ids.insert(id_str);
        if (!use_sym_container) {
            active_scaffold_root_ids.insert(id_str);
        }
        const godot::String managed_id = godot::String::utf8(id_str.c_str());

        auto *sock = godot::Object::cast_to<Socket3D>(_find_managed_child(socket_parent, managed_id));
        if (!sock) {
            sock = memnew(Socket3D);
            const godot::String node_name = sn.name.empty()
                ? (godot::String("Joint_") + godot::String::num_int64(sn.node_id))
                : (godot::String::utf8(sn.name.c_str()) + godot::String("_Socket"));
            sock->set_name(node_name);
            sock->set_meta(META_MANAGED_ID, managed_id);
            socket_parent->add_child(sock);
        }
        _assign_scene_owner(p_owner_node, sock);
        socket_names_by_id[sn.node_id] = sock->get_name();

        sock->set_transform(glm4_to_gd(sn.world_transform));
        sock->set_clearance_extents(godot::Vector3(
            sn.evaluated_half_extents.x,
            sn.evaluated_half_extents.y,
            sn.evaluated_half_extents.z
        ));
        sock->set_physics_binding_mode(static_cast<int>(sn.socket.physics_binding_mode));
        sock->set_joint_limit_lower(sn.socket.joint_limit_lower);
        sock->set_joint_limit_upper(sn.socket.joint_limit_upper);

        std::unordered_set<std::string> active_sub_ids;
        if (sn.container_role == core::ScaffoldContainerRole::CONTAINER_ROLE_RADIAL) {
            const std::string sub_id_str = "scaffold_radial_" + std::to_string(sn.node_id);
            active_sub_ids.insert(sub_id_str);
            const godot::String sub_mid = godot::String::utf8(sub_id_str.c_str());
            auto *rad = godot::Object::cast_to<RadialContainer3D>(_find_managed_child(sock, sub_mid));
            if (!rad) {
                rad = memnew(RadialContainer3D);
                const godot::String base_name = sn.name.empty()
                    ? (godot::String("Radial_") + godot::String::num_int64(sn.node_id))
                    : (godot::String::utf8(sn.name.c_str()) + godot::String("_Radial"));
                rad->set_name(base_name);
                rad->set_meta(META_MANAGED_ID, sub_mid);
                sock->add_child(rad);
            }
            _assign_scene_owner(p_owner_node, rad);
            const bool is_right = core::is_right_side_name(sn.name);
            rad->set_auto_refit_children(false);
            if (sn.radial_radius > 0.0f) {
                rad->set_radius(static_cast<real_t>(sn.radial_radius));
            }
            rad->set_arc_angle_degrees(static_cast<real_t>(sn.radial_arc_deg));
            rad->set_start_angle_degrees(static_cast<real_t>(
                is_right ? (180.0f - sn.radial_start_deg) : sn.radial_start_deg
            ));
            rad->set_mirror_arc_direction(is_right);
            rad->set_auto_refit_children(true);
            subcontainer_names_by_id[sn.node_id] = rad->get_name();
        } else if (sn.container_role == core::ScaffoldContainerRole::CONTAINER_ROLE_CHAIN) {
            const std::string sub_id_str = "scaffold_chain_" + std::to_string(sn.node_id);
            active_sub_ids.insert(sub_id_str);
            const godot::String sub_mid = godot::String::utf8(sub_id_str.c_str());
            auto *chain = godot::Object::cast_to<ChainContainer3D>(_find_managed_child(sock, sub_mid));
            if (!chain) {
                chain = memnew(ChainContainer3D);
                const godot::String base_name = sn.name.empty()
                    ? (godot::String("Chain_") + godot::String::num_int64(sn.node_id))
                    : (godot::String::utf8(sn.name.c_str()) + godot::String("_Chain"));
                chain->set_name(base_name);
                chain->set_meta(META_MANAGED_ID, sub_mid);
                sock->add_child(chain);
            }
            _assign_scene_owner(p_owner_node, chain);
            subcontainer_names_by_id[sn.node_id] = chain->get_name();
        } else if (sn.container_role == core::ScaffoldContainerRole::CONTAINER_ROLE_BRANCHING) {
            const std::string sub_id_str = "scaffold_branch_" + std::to_string(sn.node_id);
            active_sub_ids.insert(sub_id_str);
            const godot::String sub_mid = godot::String::utf8(sub_id_str.c_str());
            auto *branch = godot::Object::cast_to<BranchingContainer3D>(_find_managed_child(sock, sub_mid));
            if (!branch) {
                branch = memnew(BranchingContainer3D);
                const godot::String base_name = sn.name.empty()
                    ? (godot::String("Branch_") + godot::String::num_int64(sn.node_id))
                    : (godot::String::utf8(sn.name.c_str()) + godot::String("_Branch"));
                branch->set_name(base_name);
                branch->set_meta(META_MANAGED_ID, sub_mid);
                sock->add_child(branch);
            }
            _assign_scene_owner(p_owner_node, branch);
            subcontainer_names_by_id[sn.node_id] = branch->get_name();
        }
        prune_orphaned_managed_children(sock, active_sub_ids);
    }

    if (use_sym_container && sym_root) {
        prune_orphaned_managed_children(sym_root, active_socket_ids);
        for (const auto &sn : evaluated.evaluated_scaffold.nodes()) {
            if (sn.symmetry_pair_id != 0xFFFFFFFFu && sn.node_id < sn.symmetry_pair_id) {
                auto it_a = socket_names_by_id.find(sn.node_id);
                auto it_b = socket_names_by_id.find(sn.symmetry_pair_id);
                if (it_a != socket_names_by_id.end() && it_b != socket_names_by_id.end()) {
                    sym_root->register_symmetry_pair(it_a->second, it_b->second);
                }
                auto sub_a = subcontainer_names_by_id.find(sn.node_id);
                auto sub_b = subcontainer_names_by_id.find(sn.symmetry_pair_id);
                if (sub_a != subcontainer_names_by_id.end() && sub_b != subcontainer_names_by_id.end()) {
                    sym_root->register_symmetry_pair(sub_a->second, sub_b->second);
                }
            }
        }
    }
    prune_orphaned_managed_children(scaffold_root, active_scaffold_root_ids);

    auto *topology_root = godot::Object::cast_to<godot::Node3D>(_find_managed_child(p_owner_node, "topology_root"));
    if (!topology_root) {
        topology_root = memnew(godot::Node3D);
        topology_root->set_name("Topology");
        topology_root->set_meta(META_MANAGED_ID, godot::String("topology_root"));
        topology_root->set_visible(false);
        p_owner_node->add_child(topology_root);
    }
    _assign_scene_owner(p_owner_node, topology_root);

    const godot::Dictionary part_meshes = inst->build_part_array_meshes(p_owner_node->get_lod_level());
    const godot::Array part_keys = part_meshes.keys();
    std::unordered_set<std::string> active_part_ids;
    for (int64_t i = 0; i < part_keys.size(); ++i) {
        const uint32_t part_id = static_cast<uint32_t>(int64_t(part_keys[i]));
        const std::string id_str = "topology_part_" + std::to_string(part_id);
        active_part_ids.insert(id_str);
        const godot::String managed_id = godot::String::utf8(id_str.c_str());

        auto *part_mi = godot::Object::cast_to<godot::MeshInstance3D>(_find_managed_child(topology_root, managed_id));
        if (!part_mi) {
            part_mi = memnew(godot::MeshInstance3D);
            godot::String part_name = godot::String("Part_") + godot::String::num_int64(part_id);
            if (auto it = scaffold_map.find(part_id); it != scaffold_map.end() && !it->second->name.empty()) {
                part_name = godot::String::utf8(it->second->name.c_str()) + godot::String("_PartMesh");
            }
            part_mi->set_name(part_name);
            part_mi->set_meta(META_MANAGED_ID, managed_id);
            topology_root->add_child(part_mi);
        }
        _assign_scene_owner(p_owner_node, part_mi);

        godot::Ref<godot::ArrayMesh> pm = part_meshes[part_keys[i]];
        part_mi->set_mesh(pm);
        part_mi->set_material_override(p_material_override);
    }
    prune_orphaned_managed_children(topology_root, active_part_ids);

    auto *features_root = godot::Object::cast_to<godot::Node3D>(_find_managed_child(p_owner_node, "features_root"));
    if (!features_root) {
        features_root = memnew(godot::Node3D);
        features_root->set_name("Features");
        features_root->set_meta(META_MANAGED_ID, godot::String("features_root"));
        p_owner_node->add_child(features_root);
    }
    _assign_scene_owner(p_owner_node, features_root);

    std::unordered_map<uint32_t, std::vector<const core::EvaluatedLandmarkFrame *>> landmark_frame_map;
    for (const auto &lf : evaluated.landmark_frames) {
        landmark_frame_map[lf.landmark_id].push_back(&lf);
    }

    const auto &feature_overrides = inst->get_core_instance().detail_overrides().feature_overrides;

    std::unordered_set<std::string> active_feature_ids;
    for (const auto &feat : plan->get_core_plan().features()) {
        auto it = landmark_frame_map.find(feat.parent_landmark_id);
        if (it == landmark_frame_map.end() || it->second.empty()) continue;

        const size_t copy_count = (feat.symmetry == core::LayerSymmetryPolicy::SYM_NONE) ? 1u : it->second.size();
        for (size_t copy_idx = 0; copy_idx < copy_count; ++copy_idx) {
            const core::EvaluatedLandmarkFrame *lf = it->second[copy_idx];
            const bool is_mirrored = lf->is_mirrored_copy;

            const std::string id_str = (copy_idx == 0u)
                ? ("feature_anchor_" + std::to_string(feat.id))
                : ("feature_anchor_" + std::to_string(feat.id) + "_" + std::to_string(copy_idx));
            active_feature_ids.insert(id_str);
            const godot::String managed_id = godot::String::utf8(id_str.c_str());

            auto *anchor = godot::Object::cast_to<godot::Node3D>(_find_managed_child(features_root, managed_id));
            if (!anchor) {
                anchor = memnew(godot::Node3D);
                godot::String fname = feat.name.empty()
                    ? (godot::String("Feature_") + godot::String::num_int64(feat.id))
                    : godot::String::utf8(feat.name.c_str());
                if (copy_idx == 1u && feat.symmetry == core::LayerSymmetryPolicy::SYM_BILATERAL) {
                    fname += godot::String("_Mirror");
                } else if (copy_idx > 0u) {
                    fname += godot::String("_Copy") + godot::String::num_int64(static_cast<int64_t>(copy_idx));
                }
                fname += godot::String("_Anchor");
                anchor->set_name(fname);
                anchor->set_meta(META_MANAGED_ID, managed_id);
                features_root->add_child(anchor);
            }
            _assign_scene_owner(p_owner_node, anchor);

            glm::vec3 effective_offset = feat.local_offset_ntuv;
            if (details_enabled) {
                for (const auto &fo : feature_overrides) {
                    if (fo.feature_id == feat.id && fo.target_mirrored_copy == is_mirrored) {
                        effective_offset += fo.offset_delta_ntuv;
                    }
                }
            }

            const auto &wf = lf->world_frame;
            const glm::vec3 world_pos = wf.offset_point(
                effective_offset.x,
                effective_offset.y,
                effective_offset.z
            );

            godot::Basis frame_basis;
            frame_basis.set_column(0, godot::Vector3(wf.tangent_u.x, wf.tangent_u.y, wf.tangent_u.z));
            frame_basis.set_column(1, godot::Vector3(wf.tangent_v.x, wf.tangent_v.y, wf.tangent_v.z));
            frame_basis.set_column(2, godot::Vector3(wf.normal.x, wf.normal.y, wf.normal.z));
            anchor->set_transform(godot::Transform3D(
                frame_basis.orthonormalized(),
                godot::Vector3(world_pos.x, world_pos.y, world_pos.z)
            ));
        }
    }
    prune_orphaned_managed_children(features_root, active_feature_ids);

    auto *rig_root = godot::Object::cast_to<godot::Node3D>(_find_managed_child(p_owner_node, "rig_root"));
    if (!rig_root) {
        rig_root = memnew(godot::Node3D);
        rig_root->set_name("Rig");
        rig_root->set_meta(META_MANAGED_ID, godot::String("rig_root"));
        p_owner_node->add_child(rig_root);
    }
    _assign_scene_owner(p_owner_node, rig_root);

    auto *skel = godot::Object::cast_to<godot::Skeleton3D>(_find_managed_child(rig_root, "rig_skeleton"));
    if (!skel) {
        skel = memnew(godot::Skeleton3D);
        skel->set_name("CharacterSkeleton");
        skel->set_meta(META_MANAGED_ID, godot::String("rig_skeleton"));
        rig_root->add_child(skel);
    }
    _assign_scene_owner(p_owner_node, skel);

    const auto &bones = evaluated.skeleton_plan;
    const bool bone_count_changed = (skel->get_bone_count() != static_cast<int32_t>(bones.size()));
    if (bone_count_changed) {
        skel->clear_bones();
        for (const auto &b : bones) {
            const int32_t idx = skel->add_bone(godot::String::utf8(b.bone_name.c_str()));
            if (b.parent_bone_index >= 0 && b.parent_bone_index < idx) {
                skel->set_bone_parent(idx, b.parent_bone_index);
            }
        }
    }
    for (size_t i = 0; i < bones.size(); ++i) {
        const int32_t idx = static_cast<int32_t>(i);
        const godot::Transform3D rest = glm4_to_gd(bones[i].rest_local_transform);
        skel->set_bone_rest(idx, rest);
        skel->set_bone_pose_position(idx, rest.origin);
        skel->set_bone_pose_rotation(idx, rest.basis.get_rotation_quaternion());
    }

    auto *body_mesh_inst = godot::Object::cast_to<godot::MeshInstance3D>(_find_managed_child(rig_root, "rig_body_mesh"));
    if (!body_mesh_inst) {
        body_mesh_inst = memnew(godot::MeshInstance3D);
        body_mesh_inst->set_name("BodyMesh");
        body_mesh_inst->set_meta(META_MANAGED_ID, godot::String("rig_body_mesh"));
        rig_root->add_child(body_mesh_inst);
    }
    _assign_scene_owner(p_owner_node, body_mesh_inst);

    body_mesh_inst->set_mesh(p_mesh);
    body_mesh_inst->set_material_override(p_material_override);
    if (body_mesh_inst->is_inside_tree() && skel->is_inside_tree()) {
        body_mesh_inst->set_skeleton_path(body_mesh_inst->get_path_to(skel));
    }

    const godot::Ref<godot::ArrayMesh> apparel_mesh = p_owner_node->get_built_apparel_mesh();
    auto *apparel_inst = godot::Object::cast_to<godot::MeshInstance3D>(_find_managed_child(rig_root, "rig_apparel_mesh"));
    if (apparel_mesh.is_valid() && apparel_mesh->get_surface_count() > 0) {
        if (!apparel_inst) {
            apparel_inst = memnew(godot::MeshInstance3D);
            apparel_inst->set_name("ApparelMesh");
            apparel_inst->set_meta(META_MANAGED_ID, godot::String("rig_apparel_mesh"));
            rig_root->add_child(apparel_inst);
        }
        _assign_scene_owner(p_owner_node, apparel_inst);
        apparel_inst->set_mesh(apparel_mesh);
        if (apparel_inst->is_inside_tree() && skel->is_inside_tree()) {
            apparel_inst->set_skeleton_path(apparel_inst->get_path_to(skel));
        }
    } else if (apparel_inst) {
        rig_root->remove_child(apparel_inst);
        memdelete(apparel_inst);
    }
}

void CharacterHierarchySynchronizer::clear_managed_nodes(LoomisCharacterNode3D *p_owner_node) {
    if (!p_owner_node) return;
    std::vector<godot::Node *> managed;
    for (int i = 0; i < p_owner_node->get_child_count(); ++i) {
        godot::Node *ch = p_owner_node->get_child(i);
        if (ch && ch->has_meta(META_MANAGED_ID)) {
            managed.push_back(ch);
        }
    }
    for (godot::Node *m : managed) {
        p_owner_node->remove_child(m);
        memdelete(m);
    }
}

} // namespace ideam::godot_ext

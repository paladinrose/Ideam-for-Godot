#include "godot/project_tools/plugin_dependency_manifest.h"

#include "core/project_tools/plugin_dependency_graph.h"

#include <godot_cpp/core/class_db.hpp>

#include <initializer_list>
#include <string>
#include <unordered_map>
#include <vector>

using namespace godot;

namespace ideam::godot_ext {

namespace {

uint8_t encode_pack_id(const StringName &p_pack_id) {
    const String s(p_pack_id);
    if (s == "ideam_foundation") return 0u;
    if (s == "ideam_spatial") return 1u;
    if (s == "ideam_presentation") return 2u;
    if (s == "ideam_runtime_sim") return 3u;
    if (s == "ideam_worldgen") return 4u;
    if (s == "ideam_narrative_ai") return 5u;
    return 255u;
}

struct GraphSnapshot {
    std::vector<Ref<PluginDependencyEntry>> entries;
    std::vector<core::project_tools::PluginNodeStatePOD> nodes;
    std::vector<core::project_tools::PluginDependencyEdgePOD> edges;
    std::unordered_map<std::string, uint32_t> index_by_id;
};

GraphSnapshot build_graph_snapshot(
        const TypedArray<PluginDependencyEntry> &p_entries,
        const PackedStringArray &p_active_plugins) {
    GraphSnapshot snap;
    snap.entries.reserve(static_cast<size_t>(p_entries.size()));

    std::unordered_map<std::string, bool> active_set;
    for (int64_t i = 0; i < p_active_plugins.size(); ++i) {
        const String id = p_active_plugins[i];
        if (!id.is_empty()) {
            active_set[std::string(id.utf8().get_data())] = true;
        }
    }

    for (int64_t i = 0; i < p_entries.size(); ++i) {
        Ref<PluginDependencyEntry> entry = p_entries[i];
        if (entry.is_null() || String(entry->get_plugin_id()).is_empty()) {
            continue;
        }
        const std::string key(String(entry->get_plugin_id()).utf8().get_data());
        if (snap.index_by_id.contains(key)) {
            continue;
        }
        const uint32_t idx = static_cast<uint32_t>(snap.entries.size());
        snap.index_by_id.emplace(key, idx);
        snap.entries.push_back(entry);

        core::project_tools::PluginNodeStatePOD node{};
        node.plugin_index = idx;
        node.tier         = static_cast<uint8_t>(entry->get_tier() < 0 ? 0 : (entry->get_tier() > 3 ? 3 : entry->get_tier()));
        // Runtime-only domains without an editor plugin.cfg (e.g. IdeamMesh, IdeamAnimation,
        // IdeamPhysics, IdeamNavigation) are built into the unified extension and treated as Always Active.
        const bool always_active_runtime_domain = entry->get_addon_cfg_path().is_empty();
        node.active       = (always_active_runtime_domain || active_set.contains(key)) ? 1u : 0u;
        node.pack_id      = encode_pack_id(entry->get_pack_id());
        snap.nodes.push_back(node);
    }

    for (uint32_t idx = 0u; idx < static_cast<uint32_t>(snap.entries.size()); ++idx) {
        const Ref<PluginDependencyEntry> &entry = snap.entries[idx];
        const PackedStringArray req = entry->get_required_dependencies();
        for (int64_t j = 0; j < req.size(); ++j) {
            const std::string dep_key(req[j].utf8().get_data());
            if (auto it = snap.index_by_id.find(dep_key); it != snap.index_by_id.end()) {
                core::project_tools::PluginDependencyEdgePOD edge{};
                edge.plugin_index     = idx;
                edge.dependency_index = it->second;
                edge.is_optional      = 0u;
                snap.edges.push_back(edge);
            }
        }
        const PackedStringArray opt = entry->get_optional_dependencies();
        for (int64_t j = 0; j < opt.size(); ++j) {
            const std::string dep_key(opt[j].utf8().get_data());
            if (auto it = snap.index_by_id.find(dep_key); it != snap.index_by_id.end()) {
                core::project_tools::PluginDependencyEdgePOD edge{};
                edge.plugin_index     = idx;
                edge.dependency_index = it->second;
                edge.is_optional      = 1u;
                snap.edges.push_back(edge);
            }
        }
    }

    return snap;
}

PackedStringArray indices_to_ids(
        const std::vector<uint32_t> &p_indices,
        const std::vector<Ref<PluginDependencyEntry>> &p_entries) {
    PackedStringArray out;
    for (const uint32_t idx : p_indices) {
        if (static_cast<size_t>(idx) < p_entries.size()) {
            out.push_back(String(p_entries[idx]->get_plugin_id()));
        }
    }
    return out;
}

String join_ids(const PackedStringArray &p_ids) {
    String joined;
    for (int64_t i = 0; i < p_ids.size(); ++i) {
        if (i > 0) {
            joined += ", ";
        }
        joined += p_ids[i];
    }
    return joined;
}

Ref<PluginDependencyEntry> make_entry(
        const char *p_plugin_id,
        const char *p_display_name,
        const char *p_editor_class,
        const char *p_pack_id,
        int32_t p_tier,
        std::initializer_list<const char *> p_required = {},
        std::initializer_list<const char *> p_optional = {},
        const char *p_addon_cfg_path = "") {
    Ref<PluginDependencyEntry> entry;
    entry.instantiate();
    entry->set_plugin_id(StringName(p_plugin_id));
    entry->set_display_name(String(p_display_name));
    entry->set_editor_plugin_class(StringName(p_editor_class));
    entry->set_pack_id(StringName(p_pack_id));
    entry->set_tier(p_tier);
    if (p_addon_cfg_path != nullptr && p_addon_cfg_path[0] != '\0') {
        entry->set_addon_cfg_path(String(p_addon_cfg_path));
    }

    PackedStringArray req;
    for (const char *dep : p_required) {
        req.push_back(String(dep));
    }
    entry->set_required_dependencies(req);

    PackedStringArray opt;
    for (const char *dep : p_optional) {
        opt.push_back(String(dep));
    }
    entry->set_optional_dependencies(opt);
    return entry;
}

} // namespace

// ============================================================================
// PluginDependencyEntry
// ============================================================================

void PluginDependencyEntry::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_plugin_id", "id"), &PluginDependencyEntry::set_plugin_id);
    ClassDB::bind_method(D_METHOD("get_plugin_id"), &PluginDependencyEntry::get_plugin_id);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "plugin_id"), "set_plugin_id", "get_plugin_id");

    ClassDB::bind_method(D_METHOD("set_display_name", "name"), &PluginDependencyEntry::set_display_name);
    ClassDB::bind_method(D_METHOD("get_display_name"), &PluginDependencyEntry::get_display_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "display_name"), "set_display_name", "get_display_name");

    ClassDB::bind_method(
            D_METHOD("set_editor_plugin_class", "class_name"),
            &PluginDependencyEntry::set_editor_plugin_class);
    ClassDB::bind_method(D_METHOD("get_editor_plugin_class"), &PluginDependencyEntry::get_editor_plugin_class);
    ADD_PROPERTY(
            PropertyInfo(Variant::STRING_NAME, "editor_plugin_class"),
            "set_editor_plugin_class",
            "get_editor_plugin_class");

    ClassDB::bind_method(D_METHOD("set_pack_id", "pack_id"), &PluginDependencyEntry::set_pack_id);
    ClassDB::bind_method(D_METHOD("get_pack_id"), &PluginDependencyEntry::get_pack_id);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "pack_id"), "set_pack_id", "get_pack_id");

    ClassDB::bind_method(D_METHOD("set_tier", "tier"), &PluginDependencyEntry::set_tier);
    ClassDB::bind_method(D_METHOD("get_tier"), &PluginDependencyEntry::get_tier);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "tier", PROPERTY_HINT_RANGE, "0,3,1"), "set_tier", "get_tier");

    ClassDB::bind_method(D_METHOD("set_addon_cfg_path", "path"), &PluginDependencyEntry::set_addon_cfg_path);
    ClassDB::bind_method(D_METHOD("get_addon_cfg_path"), &PluginDependencyEntry::get_addon_cfg_path);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "addon_cfg_path"), "set_addon_cfg_path", "get_addon_cfg_path");

    ClassDB::bind_method(
            D_METHOD("set_required_dependencies", "deps"),
            &PluginDependencyEntry::set_required_dependencies);
    ClassDB::bind_method(D_METHOD("get_required_dependencies"), &PluginDependencyEntry::get_required_dependencies);
    ADD_PROPERTY(
            PropertyInfo(Variant::PACKED_STRING_ARRAY, "required_dependencies"),
            "set_required_dependencies",
            "get_required_dependencies");

    ClassDB::bind_method(
            D_METHOD("set_optional_dependencies", "deps"),
            &PluginDependencyEntry::set_optional_dependencies);
    ClassDB::bind_method(D_METHOD("get_optional_dependencies"), &PluginDependencyEntry::get_optional_dependencies);
    ADD_PROPERTY(
            PropertyInfo(Variant::PACKED_STRING_ARRAY, "optional_dependencies"),
            "set_optional_dependencies",
            "get_optional_dependencies");

    ClassDB::bind_method(D_METHOD("to_dictionary"), &PluginDependencyEntry::to_dictionary);
    ClassDB::bind_static_method(
            "PluginDependencyEntry",
            D_METHOD("from_dictionary", "dict"),
            &PluginDependencyEntry::from_dictionary);
}

Dictionary PluginDependencyEntry::to_dictionary() const {
    Dictionary d;
    d["plugin_id"]             = String(plugin_id_);
    d["display_name"]          = display_name_;
    d["editor_plugin_class"]   = String(editor_plugin_class_);
    d["pack_id"]               = String(pack_id_);
    d["tier"]                  = tier_;
    d["addon_cfg_path"]        = addon_cfg_path_;
    d["required_dependencies"] = required_dependencies_;
    d["optional_dependencies"] = optional_dependencies_;
    return d;
}

Ref<PluginDependencyEntry> PluginDependencyEntry::from_dictionary(const Dictionary &p_dict) {
    Ref<PluginDependencyEntry> entry;
    entry.instantiate();
    if (p_dict.has("plugin_id")) entry->set_plugin_id(StringName(String(p_dict["plugin_id"])));
    if (p_dict.has("display_name")) entry->set_display_name(p_dict["display_name"]);
    if (p_dict.has("editor_plugin_class")) {
        entry->set_editor_plugin_class(StringName(String(p_dict["editor_plugin_class"])));
    }
    if (p_dict.has("pack_id")) entry->set_pack_id(StringName(String(p_dict["pack_id"])));
    if (p_dict.has("tier")) entry->set_tier(int32_t(p_dict["tier"]));
    if (p_dict.has("addon_cfg_path")) entry->set_addon_cfg_path(p_dict["addon_cfg_path"]);
    if (p_dict.has("required_dependencies")) entry->set_required_dependencies(p_dict["required_dependencies"]);
    if (p_dict.has("optional_dependencies")) entry->set_optional_dependencies(p_dict["optional_dependencies"]);
    return entry;
}

// ============================================================================
// PluginDependencyManifest
// ============================================================================

void PluginDependencyManifest::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_entries", "entries"), &PluginDependencyManifest::set_entries);
    ClassDB::bind_method(D_METHOD("get_entries"), &PluginDependencyManifest::get_entries);
    ADD_PROPERTY(
            PropertyInfo(Variant::ARRAY, "entries", PROPERTY_HINT_ARRAY_TYPE, "PluginDependencyEntry"),
            "set_entries",
            "get_entries");

    ClassDB::bind_method(D_METHOD("register_entry", "entry"), &PluginDependencyManifest::register_entry);
    ClassDB::bind_method(D_METHOD("unregister_entry", "plugin_id"), &PluginDependencyManifest::unregister_entry);
    ClassDB::bind_method(D_METHOD("find_entry", "plugin_id"), &PluginDependencyManifest::find_entry);
    ClassDB::bind_method(
            D_METHOD("find_entry_by_editor_class", "class_name"),
            &PluginDependencyManifest::find_entry_by_editor_class);
    ClassDB::bind_method(D_METHOD("get_all_plugin_ids"), &PluginDependencyManifest::get_all_plugin_ids);
    ClassDB::bind_method(
            D_METHOD("get_topological_enable_order"),
            &PluginDependencyManifest::get_topological_enable_order);
    ClassDB::bind_method(
            D_METHOD("plan_enable_cascade", "plugin_id", "active_plugins"),
            &PluginDependencyManifest::plan_enable_cascade);
    ClassDB::bind_method(
            D_METHOD("plan_disable_cascade", "plugin_id", "active_plugins"),
            &PluginDependencyManifest::plan_disable_cascade);
    ClassDB::bind_method(
            D_METHOD("audit_active_plugins", "active_plugins"),
            &PluginDependencyManifest::audit_active_plugins);

    ClassDB::bind_static_method(
            "PluginDependencyManifest",
            D_METHOD("create_default_manifest"),
            &PluginDependencyManifest::create_default_manifest);
}

void PluginDependencyManifest::register_entry(const Ref<PluginDependencyEntry> &p_entry) {
    if (p_entry.is_null() || String(p_entry->get_plugin_id()).is_empty()) {
        return;
    }
    for (int64_t i = 0; i < entries_.size(); ++i) {
        Ref<PluginDependencyEntry> existing = entries_[i];
        if (existing.is_valid() && existing->get_plugin_id() == p_entry->get_plugin_id()) {
            entries_[i] = p_entry;
            emit_changed();
            return;
        }
    }
    entries_.append(p_entry);
    emit_changed();
}

void PluginDependencyManifest::unregister_entry(const StringName &p_plugin_id) {
    for (int64_t i = entries_.size() - 1; i >= 0; --i) {
        Ref<PluginDependencyEntry> existing = entries_[i];
        if (existing.is_valid() && existing->get_plugin_id() == p_plugin_id) {
            entries_.remove_at(i);
            emit_changed();
        }
    }
}

Ref<PluginDependencyEntry> PluginDependencyManifest::find_entry(const StringName &p_plugin_id) const {
    for (int64_t i = 0; i < entries_.size(); ++i) {
        Ref<PluginDependencyEntry> existing = entries_[i];
        if (existing.is_valid() && existing->get_plugin_id() == p_plugin_id) {
            return existing;
        }
    }
    return Ref<PluginDependencyEntry>();
}

Ref<PluginDependencyEntry> PluginDependencyManifest::find_entry_by_editor_class(
        const StringName &p_class_name) const {
    for (int64_t i = 0; i < entries_.size(); ++i) {
        Ref<PluginDependencyEntry> existing = entries_[i];
        if (existing.is_valid() && existing->get_editor_plugin_class() == p_class_name) {
            return existing;
        }
    }
    return Ref<PluginDependencyEntry>();
}

PackedStringArray PluginDependencyManifest::get_all_plugin_ids() const {
    PackedStringArray ids;
    for (int64_t i = 0; i < entries_.size(); ++i) {
        Ref<PluginDependencyEntry> entry = entries_[i];
        if (entry.is_valid() && !String(entry->get_plugin_id()).is_empty()) {
            ids.push_back(String(entry->get_plugin_id()));
        }
    }
    return ids;
}

PackedStringArray PluginDependencyManifest::get_topological_enable_order() const {
    const GraphSnapshot snap = build_graph_snapshot(entries_, PackedStringArray());
    const core::project_tools::TopologicalOrderResult topo =
            core::project_tools::topological_sort_plugins(snap.nodes, snap.edges);
    return indices_to_ids(topo.order, snap.entries);
}

Dictionary PluginDependencyManifest::plan_enable_cascade(
        const StringName &p_plugin_id,
        const PackedStringArray &p_active_plugins) const {
    Dictionary plan;
    const String target_id(p_plugin_id);
    plan["plugin_id"]        = target_id;
    plan["missing_required"] = PackedStringArray();
    plan["missing_optional"] = PackedStringArray();
    plan["enable_order"]     = PackedStringArray();
    plan["has_warnings"]     = false;
    plan["warning_message"]  = String();

    const GraphSnapshot snap = build_graph_snapshot(entries_, p_active_plugins);
    const std::string key(target_id.utf8().get_data());
    auto it = snap.index_by_id.find(key);
    if (it == snap.index_by_id.end()) {
        return plan;
    }

    const core::project_tools::EnableCascadeResult res =
            core::project_tools::compute_enable_closure(it->second, snap.nodes, snap.edges);
    const PackedStringArray missing_req = indices_to_ids(res.missing_required, snap.entries);
    const PackedStringArray missing_opt = indices_to_ids(res.missing_optional, snap.entries);
    const PackedStringArray order       = indices_to_ids(res.enable_order, snap.entries);

    plan["missing_required"] = missing_req;
    plan["missing_optional"] = missing_opt;
    plan["enable_order"]     = order;

    if (!missing_req.is_empty()) {
        plan["has_warnings"] = true;
        plan["warning_message"] = String("Plugin '") + target_id +
                String("' requires inactive prerequisite(s): ") + join_ids(missing_req) + String(".");
    }
    return plan;
}

Dictionary PluginDependencyManifest::plan_disable_cascade(
        const StringName &p_plugin_id,
        const PackedStringArray &p_active_plugins) const {
    Dictionary plan;
    const String target_id(p_plugin_id);
    plan["plugin_id"]           = target_id;
    plan["affected_dependents"] = PackedStringArray();
    plan["soft_dependents"]     = PackedStringArray();
    plan["has_warnings"]        = false;
    plan["warning_message"]     = String();

    const GraphSnapshot snap = build_graph_snapshot(entries_, p_active_plugins);
    const std::string key(target_id.utf8().get_data());
    auto it = snap.index_by_id.find(key);
    if (it == snap.index_by_id.end()) {
        return plan;
    }

    const core::project_tools::DisableCascadeResult res =
            core::project_tools::compute_disable_cascade(it->second, snap.nodes, snap.edges);
    const PackedStringArray affected = indices_to_ids(res.affected_dependents, snap.entries);
    const PackedStringArray soft     = indices_to_ids(res.soft_dependents, snap.entries);

    plan["affected_dependents"] = affected;
    plan["soft_dependents"]     = soft;

    if (!affected.is_empty()) {
        plan["has_warnings"] = true;
        plan["warning_message"] = String("Disabling '") + target_id +
                String("' breaks active dependent plugin(s): ") + join_ids(affected) + String(".");
    }
    return plan;
}

Dictionary PluginDependencyManifest::audit_active_plugins(const PackedStringArray &p_active_plugins) const {
    const GraphSnapshot snap = build_graph_snapshot(entries_, p_active_plugins);
    const std::vector<core::project_tools::ActiveAuditEntry> violations =
            core::project_tools::validate_active_set(snap.nodes, snap.edges);

    Array missing_deps;
    PackedStringArray warnings;
    for (const auto &v : violations) {
        const String plugin_id = String(snap.entries[v.plugin_index]->get_plugin_id());
        const String dep_id    = String(snap.entries[v.missing_dependency_index]->get_plugin_id());

        Dictionary item;
        item["plugin_id"]             = plugin_id;
        item["missing_dependency_id"] = dep_id;
        missing_deps.append(item);
        warnings.push_back(
                String("Active plugin '") + plugin_id + String("' requires inactive plugin '") + dep_id + String("'."));
    }

    Dictionary report;
    report["valid"]                = violations.empty();
    report["missing_dependencies"] = missing_deps;
    report["warnings"]             = warnings;
    return report;
}

Ref<PluginDependencyManifest> PluginDependencyManifest::create_default_manifest() {
    Ref<PluginDependencyManifest> manifest;
    manifest.instantiate();

    // Tier 0 — ideam_foundation
    manifest->register_entry(make_entry("IdeamProjectTools", "Ideam Project Tools", "IdeamProjectPlugin", "ideam_foundation", 0, {}, {}, "res://addons/ideam_project_tools/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamMemory", "Ideam Memory", "IdeamMemoryPlugin", "ideam_foundation", 0, {}, {}, "res://addons/ideam_memory/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamGraphs", "Ideam Graphs", "IdeamGraphsPlugin", "ideam_foundation", 0, {"IdeamMemory"}, {}, "res://addons/ideam_graphs/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamTasks", "Ideam Tasks", "IdeamTasksPlugin", "ideam_foundation", 0, {"IdeamMemory", "IdeamGraphs"}, {}, "res://addons/ideam_tasks/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamVR", "Ideam XR/VR", "IdeamVRPlugin", "ideam_foundation", 0, {}, {}, "res://addons/ideam_vr/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamTutorials", "Ideam Tutorials", "IdeamTutorialsPlugin", "ideam_foundation", 0, {}, {}, "res://addons/ideam_tutorials/plugin.cfg"));

    // Tier 1 — ideam_spatial
    manifest->register_entry(make_entry("IdeamMesh", "Ideam Mesh", "IdeamMeshPlugin", "ideam_spatial", 1, {"IdeamMemory", "IdeamTasks"}));
    manifest->register_entry(make_entry("IdeamGeometry", "Ideam Geometry", "IdeamGeometryPlugin", "ideam_spatial", 1, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_geometry/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamSplines", "Ideam Splines", "IdeamSplinesPlugin", "ideam_spatial", 1, {"IdeamMesh", "IdeamGeometry"}, {}, "res://addons/ideam_splines/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamSurfaces", "Ideam Surfaces", "IdeamSurfacesPlugin", "ideam_spatial", 1, {"IdeamMesh", "IdeamGeometry", "IdeamSplines"}, {}, "res://addons/ideam_surfaces/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamTiles", "Ideam Tiles", "IdeamTilesPlugin", "ideam_spatial", 1, {"IdeamGeometry", "IdeamSplines"}, {}, "res://addons/ideam_tiles/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamImages", "Ideam Images", "IdeamImagesPlugin", "ideam_spatial", 1, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_images/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamAnimation", "Ideam Animation", "IdeamAnimationPlugin", "ideam_spatial", 1, {"IdeamMemory", "IdeamTasks"}));
    manifest->register_entry(make_entry("IdeamDesign", "Ideam Design", "IdeamDesignPlugin", "ideam_spatial", 1, {"IdeamMesh", "IdeamGeometry", "IdeamSplines", "IdeamSurfaces"}, {}, "res://addons/ideam_design/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamCharacters", "Ideam Characters", "IdeamCharactersPlugin", "ideam_spatial", 1, {"IdeamDesign", "IdeamAnimation", "IdeamSplines", "IdeamSurfaces"}, {}, "res://addons/ideam_characters/plugin.cfg"));

    // Tier 2 — ideam_presentation
    manifest->register_entry(make_entry("IdeamMaterials", "Ideam Materials", "IdeamMaterialsPlugin", "ideam_presentation", 2, {}, {"IdeamImages"}, "res://addons/ideam_materials/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamLighting", "Ideam Lighting", "IdeamLightingPlugin", "ideam_presentation", 2, {}, {}, "res://addons/ideam_lighting/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamCinematography", "Ideam Cinematography", "IdeamCinematographyPlugin", "ideam_presentation", 2, {}, {"IdeamSplines"}, "res://addons/ideam_cinematography/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamVFX", "Ideam VFX", "IdeamVfxPlugin", "ideam_presentation", 2, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_vfx/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamAudio", "Ideam Audio", "IdeamAudioPlugin", "ideam_presentation", 2, {}, {"IdeamMesh"}, "res://addons/ideam_audio/plugin.cfg"));

    // Tier 2 — ideam_runtime_sim
    manifest->register_entry(make_entry("IdeamPhysics", "Ideam Physics", "IdeamPhysicsPlugin", "ideam_runtime_sim", 2, {"IdeamMemory", "IdeamTasks"}));
    manifest->register_entry(make_entry("IdeamGames", "Ideam Games", "IdeamGamesPlugin", "ideam_runtime_sim", 2, {"IdeamPhysics"}, {}, "res://addons/ideam_games/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamNavigation", "Ideam Navigation", "IdeamNavigationPlugin", "ideam_runtime_sim", 2, {"IdeamMemory", "IdeamTasks"}));
    manifest->register_entry(make_entry("IdeamNetworking", "Ideam Networking", "IdeamNetworkingPlugin", "ideam_runtime_sim", 2, {"IdeamMemory"}, {}, "res://addons/ideam_networking/plugin.cfg"));

    // Tier 2 — ideam_worldgen
    manifest->register_entry(make_entry("IdeamProceduralGeneration", "Ideam Procedural Generation", "IdeamProceduralGenerationPlugin", "ideam_worldgen", 2, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_procedural_generation/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamWaveFunctionCollapse", "Ideam Wave Function Collapse", "IdeamWaveFunctionCollapsePlugin", "ideam_worldgen", 2, {"IdeamProceduralGeneration"}, {}, "res://addons/ideam_wave_function_collapse/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamGeomorphology", "Ideam Geomorphology", "IdeamGeomorphologyPlugin", "ideam_worldgen", 2, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_geomorphology/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamClimatology", "Ideam Climatology", "IdeamClimatologyPlugin", "ideam_worldgen", 2, {"IdeamGeomorphology"}, {}, "res://addons/ideam_climatology/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamEcology", "Ideam Ecology", "IdeamEcologyPlugin", "ideam_worldgen", 2, {"IdeamGeomorphology", "IdeamClimatology"}, {}, "res://addons/ideam_ecology/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamCymatics", "Ideam Cymatics", "IdeamCymaticsPlugin", "ideam_worldgen", 2, {}, {"IdeamAudio"}, "res://addons/ideam_cymatics/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamQuantumDarwinism", "Ideam Quantum Darwinism", "IdeamQuantumDarwinismPlugin", "ideam_worldgen", 2, {"IdeamProceduralGeneration", "IdeamWaveFunctionCollapse"}, {}, "res://addons/ideam_quantum_darwinism/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamWorldStreaming", "Ideam World Streaming", "IdeamWorldStreamingPlugin", "ideam_worldgen", 2, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_world_streaming/plugin.cfg"));

    // Tier 3 — ideam_narrative_ai
    manifest->register_entry(make_entry("IdeamLinguistics", "Ideam Linguistics", "IdeamLinguisticsPlugin", "ideam_narrative_ai", 3, {"IdeamMemory"}, {}, "res://addons/ideam_linguistics/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamMinds", "Ideam Minds", "IdeamMindsPlugin", "ideam_narrative_ai", 3, {"IdeamMemory", "IdeamTasks"}, {}, "res://addons/ideam_minds/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamNarratives", "Ideam Narratives", "IdeamNarrativesPlugin", "ideam_narrative_ai", 3, {"IdeamLinguistics", "IdeamGames"}, {}, "res://addons/ideam_narratives/plugin.cfg"));
    manifest->register_entry(make_entry("IdeamCommunications", "Ideam Communications", "IdeamCommunicationsPlugin", "ideam_narrative_ai", 3, {"IdeamLinguistics", "IdeamMinds", "IdeamGames"}, {"IdeamSplines"}, "res://addons/ideam_communications/plugin.cfg"));

    return manifest;
}

} // namespace ideam::godot_ext

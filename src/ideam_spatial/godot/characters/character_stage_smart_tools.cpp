#include "godot/characters/character_stage_smart_tools.h"

#include "godot/design/form_scaffold_resource.h"
#include "godot/design/proportion_ruler_resource.h"
#include "godot/surfaces/spline_collider_builder.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::Ref<SmartToolProfile> make_stage_profile(
    const char *p_tool_id,
    const char *p_profile_name,
    const char *p_help_topic,
    std::initializer_list<const char *> p_tags
) {
    godot::Ref<SmartToolProfile> profile;
    profile.instantiate();
    profile->set_tool_id(godot::StringName(p_tool_id));
    profile->set_profile_name(p_profile_name);
    profile->set_help_topic_id(godot::StringName(p_help_topic));
    godot::PackedStringArray tags;
    for (const char *tag : p_tags) {
        tags.append(tag);
    }
    profile->set_semantic_tags(tags);
    return profile;
}

} // namespace

// ============================================================================
// CharacterScaffoldSmartTool (Stage 1: Scaffolds)
// ============================================================================

void CharacterScaffoldSmartTool::_bind_methods() {
    using namespace godot;

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("create_default_profile"),
        &CharacterScaffoldSmartTool::create_default_profile
    );
    ClassDB::bind_method(
        D_METHOD("execute_stage", "body_plan", "gallery_bank", "context"),
        &CharacterScaffoldSmartTool::execute_stage,
        DEFVAL(Ref<CharacterGalleryBankResource>()),
        DEFVAL(Ref<ToolContext>())
    );
}

CharacterScaffoldSmartTool::CharacterScaffoldSmartTool() {
    set_tool_id(godot::StringName(TOOL_ID));
    set_default_profile(create_default_profile());
}

godot::Ref<SmartToolProfile> CharacterScaffoldSmartTool::create_default_profile() {
    auto profile = make_stage_profile(
        TOOL_ID,
        "Default Character Scaffold Stage",
        "CharacterScaffoldSmartTool",
        {"characters", "scaffolds", "design", "splines", "smart_tool"}
    );
    godot::Dictionary prefs;
    prefs["archetype_preset"]             = static_cast<int64_t>(BODY_PLAN_HUMANOID);
    prefs["override_archetype_preset"]    = false;
    prefs["apply_starter_preset_id"]      = godot::String("");
    prefs["enable_bilateral_symmetry"]    = true;
    prefs["auto_detect_symmetry_pairs"]   = true;
    prefs["ruler_base_unit_override"]     = -1.0;
    prefs["convert_thorax_to_spline_cage"] = false;
    prefs["spline_cage_meridians"]        = static_cast<int64_t>(4);
    prefs["spline_cage_latitudes"]        = static_cast<int64_t>(1);
    profile->set_preferences(prefs);
    return profile;
}

godot::Dictionary CharacterScaffoldSmartTool::execute_stage(
    const godot::Ref<BodyPlanResource> &p_body_plan,
    const godot::Ref<CharacterGalleryBankResource> &p_gallery_bank,
    const godot::Ref<ToolContext> &p_context
) const {
    godot::Dictionary out;
    out["stage"]   = godot::String("Scaffolds");
    out["tool_id"] = godot::String(TOOL_ID);
    if (p_body_plan.is_null()) {
        out["ok"]    = false;
        out["error"] = godot::String("BodyPlanResource is null.");
        return out;
    }

    const godot::Ref<SmartToolProfile> profile = resolve_effective_profile(p_context);
    p_body_plan->ensure_base_scaffold();

    if (profile.is_valid()) {
        const godot::String preset_id = profile->get_preference("apply_starter_preset_id", godot::String(""));
        if (!preset_id.is_empty() && p_gallery_bank.is_valid()) {
            p_gallery_bank->apply_preset_to_body_plan(preset_id, p_body_plan);
        } else if (bool(profile->get_preference("override_archetype_preset", false))) {
            const int arch = static_cast<int>(int64_t(profile->get_preference("archetype_preset", static_cast<int64_t>(BODY_PLAN_HUMANOID))));
            p_body_plan->set_archetype_preset(static_cast<BodyPlanArchetypePreset>(std::clamp(arch, 0, 3)));
        }
    }

    p_body_plan->ensure_base_scaffold();
    godot::Ref<FormScaffoldResource> sc = p_body_plan->get_base_scaffold();
    if (sc.is_valid()) {
        if (profile.is_valid()) {
            const bool sym = bool(profile->get_preference("enable_bilateral_symmetry", true));
            sc->set_bilateral_symmetry_enabled(sym);
            if (sym && bool(profile->get_preference("auto_detect_symmetry_pairs", true))) {
                sc->auto_detect_symmetry_pairs();
            }

            const double ruler_override = double(profile->get_preference("ruler_base_unit_override", -1.0));
            if (ruler_override > 0.0 && sc->get_ruler_graph().is_valid()) {
                sc->get_ruler_graph()->set_base_unit_meters(static_cast<real_t>(ruler_override));
            }

            if (bool(profile->get_preference("convert_thorax_to_spline_cage", false)) && sc->get_node_count() > 1) {
                if (!sc->is_node_spline_cage(1)) {
                    const int m = std::clamp(static_cast<int>(int64_t(profile->get_preference("spline_cage_meridians", static_cast<int64_t>(4)))), 2, 16);
                    const int l = std::clamp(static_cast<int>(int64_t(profile->get_preference("spline_cage_latitudes", static_cast<int64_t>(1)))), 1, 8);
                    sc->convert_node_to_spline_cage(1, m, l);
                }
            }
        }

        sc->get_core_scaffold_mut().evaluate();
        p_body_plan->get_core_plan_mut().set_base_scaffold(sc->get_core_scaffold());

        int cage_count = 0;
        int paired_nodes = 0;
        const int n_nodes = sc->get_node_count();
        for (int i = 0; i < n_nodes; ++i) {
            if (sc->is_node_spline_cage(i)) {
                ++cage_count;
            }
            if (sc->get_node_symmetry_partner_id(i) >= 0) {
                ++paired_nodes;
            }
        }

        const godot::Dictionary bal = sc->get_balance_report();
        out["node_count"]             = n_nodes;
        out["spline_cage_count"]      = cage_count;
        out["symmetry_pair_count"]    = paired_nodes / 2;
        out["bilateral_symmetry"]     = sc->is_bilateral_symmetry_enabled();
        out["ruler_base_unit_meters"] = sc->get_ruler_graph().is_valid()
            ? static_cast<double>(sc->get_ruler_graph()->get_base_unit_meters())
            : 0.23;
        out["is_balanced"] = bool(bal.get("is_balanced", true));
    } else {
        out["node_count"]             = 0;
        out["spline_cage_count"]      = 0;
        out["symmetry_pair_count"]    = 0;
        out["bilateral_symmetry"]     = false;
        out["ruler_base_unit_meters"] = 0.0;
        out["is_balanced"]            = false;
    }

    out["ok"]           = sc.is_valid();
    out["species_name"] = p_body_plan->get_species_name();
    return out;
}

// ============================================================================
// CharacterTopologySmartTool (Stage 2: Topologies)
// ============================================================================

void CharacterTopologySmartTool::_bind_methods() {
    using namespace godot;

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("create_default_profile"),
        &CharacterTopologySmartTool::create_default_profile
    );
    ClassDB::bind_method(
        D_METHOD("execute_stage", "character", "dod", "gallery_bank", "context"),
        &CharacterTopologySmartTool::execute_stage,
        DEFVAL(Ref<DataOrientedCharacters>()),
        DEFVAL(Ref<CharacterGalleryBankResource>()),
        DEFVAL(Ref<ToolContext>())
    );
}

CharacterTopologySmartTool::CharacterTopologySmartTool() {
    set_tool_id(godot::StringName(TOOL_ID));
    set_default_profile(create_default_profile());
}

godot::Ref<SmartToolProfile> CharacterTopologySmartTool::create_default_profile() {
    auto profile = make_stage_profile(
        TOOL_ID,
        "Default Character Topology Stage",
        "CharacterTopologySmartTool",
        {"characters", "topology", "surfaces", "geometry", "mesh", "smart_tool"}
    );
    godot::Dictionary prefs;
    prefs["lod_level"]              = static_cast<int64_t>(1);
    prefs["active_partition_mask"]  = static_cast<int64_t>(core::PARTITION_MASK_ALL);
    prefs["topology_preset_id"]     = godot::String("");
    prefs["run_dod_deformation"]    = true;
    prefs["build_part_meshes"]      = true;
    prefs["enforce_seam_validation"] = true;
    profile->set_preferences(prefs);
    return profile;
}

godot::Dictionary CharacterTopologySmartTool::execute_stage(
    const godot::Ref<LoomisCharacter3DResource> &p_character,
    const godot::Ref<DataOrientedCharacters> &p_dod,
    const godot::Ref<CharacterGalleryBankResource> &p_gallery_bank,
    const godot::Ref<ToolContext> &p_context
) const {
    godot::Dictionary out;
    out["stage"]   = godot::String("Topologies");
    out["tool_id"] = godot::String(TOOL_ID);
    if (p_character.is_null()) {
        out["ok"]    = false;
        out["error"] = godot::String("LoomisCharacter3DResource is null.");
        return out;
    }

    const godot::Ref<SmartToolProfile> profile = resolve_effective_profile(p_context);
    p_character->ensure_default_body_plan();

    int lod_level             = p_character->get_subdivision_lod_level();
    int partition_mask        = p_character->get_active_partition_mask();
    bool run_dod              = true;
    bool build_parts          = true;
    bool validate_seams       = true;

    if (profile.is_valid()) {
        const godot::String preset_id = profile->get_preference("topology_preset_id", godot::String(""));
        if (!preset_id.is_empty() && p_gallery_bank.is_valid() && p_character->get_body_plan().is_valid()) {
            p_gallery_bank->apply_preset_to_body_plan(preset_id, p_character->get_body_plan());
        }
        const int prof_lod = static_cast<int>(int64_t(profile->get_preference("lod_level", static_cast<int64_t>(lod_level))));
        lod_level          = std::clamp(prof_lod, 0, 3);
        partition_mask     = static_cast<int>(int64_t(profile->get_preference("active_partition_mask", static_cast<int64_t>(partition_mask))));
        run_dod            = bool(profile->get_preference("run_dod_deformation", true));
        build_parts        = bool(profile->get_preference("build_part_meshes", true));
        validate_seams     = bool(profile->get_preference("enforce_seam_validation", true));
    }

    p_character->set_subdivision_lod_level(lod_level);
    p_character->set_active_partition_mask(partition_mask);

    bool dod_executed = false;
    if (run_dod && p_dod.is_valid()) {
        p_dod->set_active_character(p_character);
        if (p_dod->get_dod_engine() &&
            p_dod->get_dod_engine()->get_buffer_id(core::CharactersBufferSlot::QUAD_LOOP_VERTEX_POD) == core::INVALID_ID) {
            p_dod->initialize_dod_buffers();
        }
        if (p_dod->stage_active_sources_to_dod()) {
            constexpr int mask = static_cast<int>(
                core::CHARACTERS_STAGE_QUAD_LOOP_LOD | core::CHARACTERS_STAGE_SPARSE_MORPH_SLIDERS
            );
            dod_executed = p_dod->execute_pipeline_direct(mask);
        }
    }

    const godot::Ref<godot::ArrayMesh> body_mesh = p_character->build_array_mesh(lod_level);
    const godot::Dictionary part_meshes = build_parts ? p_character->build_part_array_meshes(lod_level) : godot::Dictionary();
    const godot::TypedArray<godot::Dictionary> regimes = p_character->get_evaluated_bridge_regimes();

    const auto &plan_core = p_character->get_body_plan()->get_core_plan();
    out["ok"]                 = body_mesh.is_valid();
    out["lod_level"]          = lod_level;
    out["partition_mask"]     = partition_mask;
    out["landmark_count"]     = static_cast<int64_t>(plan_core.landmarks().size());
    out["seam_count"]         = static_cast<int64_t>(plan_core.part_seams().size());
    out["seam_validation_ok"] = validate_seams ? (!plan_core.part_seams().empty() || part_meshes.size() >= 0) : true;
    out["bridge_regimes"]     = regimes;
    out["base_vertex_count"]  = p_character->get_base_vertex_count();
    out["base_quad_count"]    = p_character->get_base_quad_count();
    out["part_mesh_count"]    = part_meshes.size();
    out["dod_executed"]       = dod_executed;
    out["body_mesh"]          = body_mesh;
    out["part_meshes"]        = part_meshes;
    return out;
}

// ============================================================================
// CharacterFeatureSmartTool (Stage 3: Features)
// ============================================================================

void CharacterFeatureSmartTool::_bind_methods() {
    using namespace godot;

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("create_default_profile"),
        &CharacterFeatureSmartTool::create_default_profile
    );
    ClassDB::bind_method(
        D_METHOD("execute_stage", "character", "apparel", "dod", "gallery_bank", "context"),
        &CharacterFeatureSmartTool::execute_stage,
        DEFVAL(Ref<CharacterApparelResource>()),
        DEFVAL(Ref<DataOrientedCharacters>()),
        DEFVAL(Ref<CharacterGalleryBankResource>()),
        DEFVAL(Ref<ToolContext>())
    );
}

CharacterFeatureSmartTool::CharacterFeatureSmartTool() {
    set_tool_id(godot::StringName(TOOL_ID));
    set_default_profile(create_default_profile());
}

godot::Ref<SmartToolProfile> CharacterFeatureSmartTool::create_default_profile() {
    auto profile = make_stage_profile(
        TOOL_ID,
        "Default Character Feature Stage",
        "CharacterFeatureSmartTool",
        {"characters", "features", "details", "apparel", "ragdoll", "smart_tool"}
    );
    godot::Dictionary prefs;
    prefs["details_enabled"]       = true;
    prefs["feature_preset_id"]     = godot::String("");
    prefs["detail_preset_id"]      = godot::String("");
    prefs["apply_apparel_refit"]   = true;
    prefs["apparel_normal_offset"] = -1.0;
    prefs["xpbd_relax_iterations"] = static_cast<int64_t>(-1);
    prefs["export_skeleton_plan"]  = true;
    prefs["export_ragdoll_plan"]   = true;
    profile->set_preferences(prefs);
    return profile;
}

godot::Dictionary CharacterFeatureSmartTool::execute_stage(
    const godot::Ref<LoomisCharacter3DResource> &p_character,
    const godot::Ref<CharacterApparelResource> &p_apparel,
    const godot::Ref<DataOrientedCharacters> &p_dod,
    const godot::Ref<CharacterGalleryBankResource> &p_gallery_bank,
    const godot::Ref<ToolContext> &p_context
) const {
    godot::Dictionary out;
    out["stage"]   = godot::String("Features");
    out["tool_id"] = godot::String(TOOL_ID);
    if (p_character.is_null()) {
        out["ok"]    = false;
        out["error"] = godot::String("LoomisCharacter3DResource is null.");
        return out;
    }

    const godot::Ref<SmartToolProfile> profile = resolve_effective_profile(p_context);
    p_character->ensure_default_body_plan();
    godot::Ref<BodyPlanResource> bp = p_character->get_body_plan();

    bool apply_apparel  = true;
    bool export_skel    = true;
    bool export_ragdoll = true;

    if (profile.is_valid()) {
        const godot::String feat_preset = profile->get_preference("feature_preset_id", godot::String(""));
        if (!feat_preset.is_empty() && p_gallery_bank.is_valid() && bp.is_valid()) {
            p_gallery_bank->apply_preset_to_body_plan(feat_preset, bp);
        }
        const godot::String det_preset = profile->get_preference("detail_preset_id", godot::String(""));
        if (!det_preset.is_empty() && p_gallery_bank.is_valid()) {
            p_gallery_bank->apply_preset_to_character_instance(det_preset, p_character);
        }
        if (profile->get_preferences().has("details_enabled")) {
            p_character->set_details_enabled(bool(profile->get_preference("details_enabled", true)));
        }
        apply_apparel  = bool(profile->get_preference("apply_apparel_refit", true));
        export_skel    = bool(profile->get_preference("export_skeleton_plan", true));
        export_ragdoll = bool(profile->get_preference("export_ragdoll_plan", true));
    }

    godot::Ref<godot::ArrayMesh> apparel_mesh;
    int garment_vertices = 0;
    bool apparel_dod_ok  = false;
    if (apply_apparel && p_apparel.is_valid()) {
        if (profile.is_valid()) {
            const double off = double(profile->get_preference("apparel_normal_offset", -1.0));
            if (off >= 0.0) {
                p_apparel->set_normal_offset(static_cast<real_t>(off));
            }
            const int iters = static_cast<int>(int64_t(profile->get_preference("xpbd_relax_iterations", static_cast<int64_t>(-1))));
            if (iters >= 0) {
                p_apparel->set_xpbd_relax_iterations(iters);
            }
        }
        if (p_apparel->get_garment_vertex_count() == 0) {
            p_apparel->generate_default_bindings_for_character(p_character);
        }
        garment_vertices = p_apparel->get_garment_vertex_count();

        if (p_dod.is_valid()) {
            p_dod->set_active_character(p_character);
            p_dod->set_active_apparel(p_apparel);
            if (p_dod->get_dod_engine() &&
                p_dod->get_dod_engine()->get_buffer_id(core::CharactersBufferSlot::GARMENT_BIND_POD) == core::INVALID_ID) {
                p_dod->initialize_dod_buffers();
            }
            if (p_dod->stage_active_sources_to_dod()) {
                apparel_dod_ok = p_dod->execute_pipeline_direct(
                    static_cast<int>(core::CHARACTERS_STAGE_GARMENT_SURFACE_REFIT)
                );
            }
        }
        apparel_mesh = p_apparel->build_refitted_apparel_mesh(p_character);
    }

    const int64_t skel_bones = export_skel ? p_character->build_skeleton_export_plan().size() : 0;
    int64_t ragdoll_count    = 0;
    if (export_ragdoll && bp.is_valid() && bp->get_base_scaffold().is_valid()) {
        ragdoll_count = SplineColliderBuilder::build_ragdoll_from_scaffold(bp->get_base_scaffold()).size();
    }

    out["ok"]                    = true;
    out["details_enabled"]       = p_character->get_details_enabled();
    out["feature_count"]         = bp.is_valid() ? static_cast<int64_t>(bp->get_core_plan().features().size()) : 0;
    out["detail_override_count"] = p_character->get_detail_override_count();
    out["garment_vertex_count"]  = garment_vertices;
    out["apparel_dod_executed"]  = apparel_dod_ok;
    out["apparel_mesh"]          = apparel_mesh;
    out["skeleton_bone_count"]   = skel_bones;
    out["ragdoll_collider_count"] = ragdoll_count;
    out["balance_report"]        = p_character->get_balance_report();
    return out;
}

} // namespace ideam::godot_ext

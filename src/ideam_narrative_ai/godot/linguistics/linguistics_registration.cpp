#include "godot/linguistics/linguistics_registration.h"

#include "godot/linguistics/data_oriented_linguistics.h"
#include "godot/linguistics/lexicon_resource.h"
#include "godot/linguistics/linguistic_object_profiler.h"
#include "godot/linguistics/linguistics_task_host.h"
#include "godot/linguistics/linguistics_task_registration.h"
#include "godot/linguistics/metadata_linguistics_manager.h"
#include "godot/linguistics/semantic_prompt_parser.h"
#include "godot/linguistics/sememe_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/tutorials/tutorial_semantic_interface.h"

#ifdef TOOLS_ENABLED
#include "godot/linguistics/editor/linguistics_inspector.h"
#include "godot/linguistics/ideam_linguistics_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {

constexpr const char *RUNTIME_LINGUISTICS_PROVIDER      = "IdeamLinguisticsRuntime";
constexpr const char *LINGUISTICS_SEME_SERVICE_ID       = "ideam.linguistics.seme_extractor";
constexpr const char *LINGUISTICS_QUERY_SERVICE_ID      = "ideam.linguistics.query";

godot::Ref<LanguageAssetResource> g_shared_language_asset;
godot::Ref<SemanticPromptParser> g_shared_prompt_parser;
godot::Ref<LinguisticObjectProfiler> g_shared_object_profiler;

void ensure_runtime_services() {
    if (g_shared_language_asset.is_null()) {
        g_shared_language_asset.instantiate();
        g_shared_language_asset->populate_builtin_godot_and_wizard_vocabulary();
    }
    if (g_shared_prompt_parser.is_null()) {
        g_shared_prompt_parser.instantiate();
        g_shared_prompt_parser->set_language_asset(g_shared_language_asset);
    }
    if (g_shared_object_profiler.is_null()) {
        g_shared_object_profiler.instantiate();
        g_shared_object_profiler->set_prompt_parser(g_shared_prompt_parser);
    }
}

void release_runtime_services() {
    g_shared_object_profiler.unref();
    g_shared_prompt_parser.unref();
    g_shared_language_asset.unref();
}

class LinguisticsTutorialSemanticProvider final : public ITutorialSemanticProvider {
public:
    [[nodiscard]] godot::Dictionary compile_prompt_to_slm_constraints(
        const godot::String &p_prompt
    ) const override {
        ensure_runtime_services();
        return g_shared_prompt_parser->compile_prompt_to_slm_constraints(p_prompt, 0);
    }

    [[nodiscard]] godot::PackedStringArray tokenize_and_normalize_prompt(
        const godot::String &p_prompt
    ) const override {
        ensure_runtime_services();
        return g_shared_prompt_parser->tokenize_and_normalize_prompt(p_prompt);
    }

    [[nodiscard]] float score_prompt_similarity(
        const godot::String &p_prompt_a,
        const godot::String &p_prompt_b
    ) const override {
        ensure_runtime_services();
        return g_shared_prompt_parser->score_prompt_similarity(p_prompt_a, p_prompt_b);
    }
};

LinguisticsTutorialSemanticProvider g_tutorial_semantic_provider;

[[nodiscard]] godot::Dictionary pack_seme_masks_result(
    const godot::Ref<SemanticTagSetResource> &p_tag_set
) {
    godot::Dictionary d;
    if (p_tag_set.is_valid()) {
        d["nuclear_seme_mask_lo32"]    = p_tag_set->get_nuclear_seme_mask_lo32();
        d["peripheral_seme_mask_lo32"] = p_tag_set->get_peripheral_seme_mask_lo32();
    } else {
        d["nuclear_seme_mask_lo32"]    = int64_t{0};
        d["peripheral_seme_mask_lo32"] = int64_t{0};
    }
    return d;
}

} // namespace

void register_linguistics_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(SememeResource);
        GDREGISTER_CLASS(SemanticTagSetResource);
        GDREGISTER_CLASS(SemanticFrameResource);
        GDREGISTER_CLASS(GrammarRuleResource);
        GDREGISTER_CLASS(LexiconResource);
        GDREGISTER_CLASS(LanguageAssetResource);
        GDREGISTER_CLASS(SemanticPromptParser);
        GDREGISTER_CLASS(MetadataLinguisticsManager);
        GDREGISTER_CLASS(LinguisticObjectProfiler);
        GDREGISTER_CLASS(DataOrientedLinguistics);
        GDREGISTER_CLASS(LinguisticsTaskHost);

        register_linguistics_task_domain();

        auto &reg = ToolRegistry::get_singleton();

        // 1. Foundation tutorial semantic prompt provider ("tutorials.semantic_prompt_provider")
        ToolServiceHook tutorial_hook;
        tutorial_hook.service_id  = godot::StringName(TUTORIAL_SEMANTIC_SERVICE_ID);
        tutorial_hook.provider_id = godot::StringName(RUNTIME_LINGUISTICS_PROVIDER);
        tutorial_hook.priority    = 50;
        tutorial_hook.service_ptr = &g_tutorial_semantic_provider;
        tutorial_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            ensure_runtime_services();
            if (p_action == godot::StringName("compile_prompt_to_slm_constraints")) {
                const godot::String prompt = p_args.get("prompt", "");
                const int lect_id = static_cast<int>(static_cast<int64_t>(p_args.get("lect_id", 0)));
                return g_shared_prompt_parser->compile_prompt_to_slm_constraints(prompt, lect_id);
            }
            if (p_action == godot::StringName("tokenize_and_normalize_prompt")) {
                const godot::String prompt = p_args.get("prompt", "");
                return g_shared_prompt_parser->tokenize_and_normalize_prompt(prompt);
            }
            if (p_action == godot::StringName("score_prompt_similarity")) {
                const godot::String prompt_a = p_args.get("prompt_a", "");
                const godot::String prompt_b = p_args.get("prompt_b", "");
                return g_shared_prompt_parser->score_prompt_similarity(prompt_a, prompt_b);
            }
            return godot::Variant();
        };
        reg.register_service(std::move(tutorial_hook));

        // 2. Worldgen neutral seme extractor ("ideam.linguistics.seme_extractor")
        ToolServiceHook seme_hook;
        seme_hook.service_id  = godot::StringName(LINGUISTICS_SEME_SERVICE_ID);
        seme_hook.provider_id = godot::StringName(RUNTIME_LINGUISTICS_PROVIDER);
        seme_hook.priority    = 50;
        seme_hook.service_ptr = nullptr;
        seme_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("extract_from_tag_set")) {
                const godot::Variant res_var = p_args.get("resource", godot::Variant());
                if (res_var.get_type() == godot::Variant::OBJECT) {
                    godot::Object *obj = res_var;
                    if (const auto *tset = godot::Object::cast_to<SemanticTagSetResource>(obj)) {
                        return pack_seme_masks_result(godot::Ref<SemanticTagSetResource>(const_cast<SemanticTagSetResource *>(tset)));
                    }
                    if (const auto *sem = godot::Object::cast_to<SememeResource>(obj)) {
                        const godot::PackedInt64Array nuc = sem->get_nuclear_bitmask_words();
                        const godot::PackedInt64Array per = sem->get_peripheral_bitmask_words();
                        godot::Dictionary d;
                        d["nuclear_seme_mask_lo32"]    = nuc.is_empty() ? int64_t{0} : (nuc[0] & int64_t{0xFFFFFFFF});
                        d["peripheral_seme_mask_lo32"] = per.is_empty() ? int64_t{0} : (per[0] & int64_t{0xFFFFFFFF});
                        return d;
                    }
                }
                return pack_seme_masks_result(godot::Ref<SemanticTagSetResource>());
            }
            if (p_action == godot::StringName("extract_from_object")) {
                const godot::Variant obj_var = p_args.get("object", godot::Variant());
                if (obj_var.get_type() == godot::Variant::OBJECT) {
                    godot::Object *obj = obj_var;
                    if (obj) {
                        ensure_runtime_services();
                        return pack_seme_masks_result(g_shared_object_profiler->profile_object(obj, true));
                    }
                }
                return pack_seme_masks_result(godot::Ref<SemanticTagSetResource>());
            }
            return godot::Variant();
        };
        reg.register_service(std::move(seme_hook));

        // 3. Runtime IdeamLinguistics query service ("ideam.linguistics.query")
        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(LINGUISTICS_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_LINGUISTICS_PROVIDER);
        query_hook.priority    = 50;
        query_hook.service_ptr = nullptr;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            ensure_runtime_services();
            if (p_action == godot::StringName("compile_prompt_to_slm_constraints")) {
                const godot::String prompt = p_args.get("prompt", "");
                const int lect_id = static_cast<int>(static_cast<int64_t>(p_args.get("lect_id", 0)));
                return g_shared_prompt_parser->compile_prompt_to_slm_constraints(prompt, lect_id);
            }
            if (p_action == godot::StringName("tokenize_and_normalize_prompt")) {
                const godot::String prompt = p_args.get("prompt", "");
                return g_shared_prompt_parser->tokenize_and_normalize_prompt(prompt);
            }
            if (p_action == godot::StringName("score_prompt_similarity")) {
                const godot::String prompt_a = p_args.get("prompt_a", "");
                const godot::String prompt_b = p_args.get("prompt_b", "");
                return g_shared_prompt_parser->score_prompt_similarity(prompt_a, prompt_b);
            }
            if (p_action == godot::StringName("parse_prompt_to_semantic_frame")) {
                const godot::String prompt = p_args.get("prompt", "");
                return g_shared_prompt_parser->parse_prompt_to_semantic_frame(prompt);
            }
            return godot::Variant();
        };
        reg.register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(LinguisticsInspector);
        GDREGISTER_CLASS(IdeamLinguisticsPlugin);
        godot::EditorPlugins::add_by_type<IdeamLinguisticsPlugin>();
    }
#endif
}

void unregister_linguistics_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_LINGUISTICS_PROVIDER));
        release_runtime_services();
        unregister_linguistics_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamLinguisticsPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext

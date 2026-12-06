#include "godot/tutorials/copilot/tutorial_slm_bridge.h"

#include "godot/tools/tool_registry.h"
#include "godot/tutorials/tutorial_semantic_interface.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <string>
#include <unordered_set>

namespace ideam::godot_ext {

namespace {

godot::PackedStringArray fallback_tokenize_prompt(const godot::String &p_prompt) {
    godot::PackedStringArray out;
    const godot::String lower = p_prompt.to_lower();
    std::string current;
    const int len = lower.length();
    for (int i = 0; i < len; ++i) {
        const char32_t ch = lower[i];
        const bool is_alnum = (ch >= U'a' && ch <= U'z') || (ch >= U'0' && ch <= U'9');
        if (is_alnum) {
            current.push_back(static_cast<char>(ch));
        } else if (!current.empty()) {
            out.push_back(godot::String(current.c_str()));
            current.clear();
        }
    }
    if (!current.empty()) {
        out.push_back(godot::String(current.c_str()));
    }
    return out;
}

godot::Dictionary fallback_compile_constraints(const godot::String &p_prompt) {
    const godot::PackedStringArray tokens = fallback_tokenize_prompt(p_prompt);
    godot::Dictionary constraints;
    constraints["provider"] = "foundation_lexical_fallback";
    constraints["tokens"] = tokens;
    constraints["token_count"] = tokens.size();
    return constraints;
}

float fallback_score_similarity(const godot::String &p_prompt_a, const godot::String &p_prompt_b) {
    const godot::PackedStringArray tokens_a = fallback_tokenize_prompt(p_prompt_a);
    const godot::PackedStringArray tokens_b = fallback_tokenize_prompt(p_prompt_b);
    if (tokens_a.is_empty() || tokens_b.is_empty()) {
        return 0.0f;
    }

    std::unordered_set<std::string> set_a;
    set_a.reserve(static_cast<size_t>(tokens_a.size()));
    for (int i = 0; i < tokens_a.size(); ++i) {
        set_a.emplace(tokens_a[i].utf8().get_data());
    }

    std::unordered_set<std::string> set_b;
    set_b.reserve(static_cast<size_t>(tokens_b.size()));
    for (int i = 0; i < tokens_b.size(); ++i) {
        set_b.emplace(tokens_b[i].utf8().get_data());
    }

    size_t intersection = 0;
    for (const auto &tok : set_a) {
        if (set_b.find(tok) != set_b.end()) {
            ++intersection;
        }
    }
    const size_t union_sz = set_a.size() + set_b.size() - intersection;
    if (union_sz == 0) {
        return 0.0f;
    }
    return static_cast<float>(intersection) / static_cast<float>(union_sz);
}

const ITutorialSemanticProvider *resolve_registered_semantic_provider(const ToolServiceHook *&r_out_hook) {
    r_out_hook = ToolRegistry::get_singleton().find_service(godot::StringName(TUTORIAL_SEMANTIC_SERVICE_ID));
    if (r_out_hook && r_out_hook->service_ptr != nullptr) {
        return static_cast<const ITutorialSemanticProvider *>(r_out_hook->service_ptr);
    }
    return nullptr;
}

} // namespace

void TutorialSLMBridge::_bind_methods() {
    using namespace godot;

    ADD_SIGNAL(MethodInfo(
            "copilot_response_ready",
            PropertyInfo(Variant::DICTIONARY, "response")));

    ClassDB::bind_method(D_METHOD("set_context_indexer", "indexer"), &TutorialSLMBridge::set_context_indexer);
    ClassDB::bind_method(D_METHOD("get_context_indexer"), &TutorialSLMBridge::get_context_indexer);
    ClassDB::bind_method(D_METHOD("set_tool_dispatcher", "dispatcher"), &TutorialSLMBridge::set_tool_dispatcher);
    ClassDB::bind_method(D_METHOD("get_tool_dispatcher"), &TutorialSLMBridge::get_tool_dispatcher);
    ClassDB::bind_method(
            D_METHOD("set_semantic_provider_object", "provider"),
            &TutorialSLMBridge::set_semantic_provider_object);
    ClassDB::bind_method(
            D_METHOD("get_semantic_provider_object"),
            &TutorialSLMBridge::get_semantic_provider_object);

    ClassDB::bind_method(D_METHOD("set_slm_ipc_endpoint", "endpoint"), &TutorialSLMBridge::set_slm_ipc_endpoint);
    ClassDB::bind_method(D_METHOD("get_slm_ipc_endpoint"), &TutorialSLMBridge::get_slm_ipc_endpoint);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "slm_ipc_endpoint"), "set_slm_ipc_endpoint", "get_slm_ipc_endpoint");

    ClassDB::bind_method(D_METHOD("query_copilot", "user_prompt"), &TutorialSLMBridge::query_copilot);
}

TutorialSLMBridge::TutorialSLMBridge() {
    set_agent_id(godot::StringName("IdeamTutorialsCoPilot"));
    set_backend_kind(AGENT_BACKEND_OFFLINE_SEMEME);
    context_indexer_.instantiate();
    tool_dispatcher_.instantiate();
}

godot::Dictionary TutorialSLMBridge::query_copilot(const godot::String &p_user_prompt) {
    godot::Dictionary result;
    result["prompt"] = p_user_prompt;
    result["backend_kind"] = static_cast<int32_t>(get_backend_kind());

    const ToolServiceHook *service_hook = nullptr;
    const ITutorialSemanticProvider *service_provider = resolve_registered_semantic_provider(service_hook);

    // 1. Compile SLM constraints & normalized tokens through explicit provider, Tier 0 service hook, or lexical fallback.
    if (semantic_provider_object_.is_valid() &&
            semantic_provider_object_->has_method("compile_prompt_to_slm_constraints") &&
            semantic_provider_object_->has_method("tokenize_and_normalize_prompt")) {
        result["slm_constraints"] =
                semantic_provider_object_->call("compile_prompt_to_slm_constraints", p_user_prompt);
        result["tokens"] =
                semantic_provider_object_->call("tokenize_and_normalize_prompt", p_user_prompt);
    } else if (service_provider != nullptr) {
        result["slm_constraints"] = service_provider->compile_prompt_to_slm_constraints(p_user_prompt);
        result["tokens"] = service_provider->tokenize_and_normalize_prompt(p_user_prompt);
    } else if (service_hook != nullptr && service_hook->invoke) {
        godot::Dictionary args;
        args["prompt"] = p_user_prompt;
        const godot::Variant compiled =
                service_hook->invoke(godot::StringName("compile_prompt_to_slm_constraints"), args);
        const godot::Variant tokenized =
                service_hook->invoke(godot::StringName("tokenize_and_normalize_prompt"), args);
        result["slm_constraints"] = compiled.get_type() == godot::Variant::DICTIONARY
                ? godot::Dictionary(compiled)
                : fallback_compile_constraints(p_user_prompt);
        result["tokens"] = tokenized.get_type() == godot::Variant::PACKED_STRING_ARRAY
                ? godot::PackedStringArray(tokenized)
                : fallback_tokenize_prompt(p_user_prompt);
    } else {
        result["slm_constraints"] = fallback_compile_constraints(p_user_prompt);
        result["tokens"] = fallback_tokenize_prompt(p_user_prompt);
    }

    // 2. Match against indexed tutorials.
    if (context_indexer_.is_valid()) {
        const godot::Dictionary snapshot = context_indexer_->build_context_snapshot();
        result["context_snapshot"] = snapshot;

        const godot::Array tuts = snapshot.get("tutorials", godot::Array());
        float best_score = -1.0f;
        godot::String best_id;
        for (int i = 0; i < tuts.size(); ++i) {
            const godot::Dictionary td = tuts[i];
            const godot::String title = td.get("title", "");
            const godot::String desc = td.get("description", "");
            const godot::PackedStringArray tags = td.get("semantic_tags", godot::PackedStringArray());
            godot::String candidate = title + godot::String(" ") + desc;
            for (int t = 0; t < tags.size(); ++t) {
                candidate += godot::String(" ") + tags[t];
            }

            float score = 0.0f;
            if (semantic_provider_object_.is_valid() &&
                    semantic_provider_object_->has_method("score_prompt_similarity")) {
                score = static_cast<float>(
                        semantic_provider_object_->call("score_prompt_similarity", p_user_prompt, candidate));
            } else if (service_provider != nullptr) {
                score = service_provider->score_prompt_similarity(p_user_prompt, candidate);
            } else if (service_hook != nullptr && service_hook->invoke) {
                godot::Dictionary args;
                args["prompt_a"] = p_user_prompt;
                args["prompt_b"] = candidate;
                const godot::Variant invoked =
                        service_hook->invoke(godot::StringName("score_prompt_similarity"), args);
                score = invoked.get_type() == godot::Variant::NIL
                        ? fallback_score_similarity(p_user_prompt, candidate)
                        : static_cast<float>(invoked);
            } else {
                score = fallback_score_similarity(p_user_prompt, candidate);
            }

            if (score > best_score) {
                best_score = score;
                best_id = td.get("tutorial_id", "");
            }
        }
        if (!best_id.is_empty()) {
            result["matched_tutorial_id"] = best_id;
            result["match_score"] = best_score;
        }
    }

    emit_signal("copilot_response_ready", result);
    return result;
}

} // namespace ideam::godot_ext

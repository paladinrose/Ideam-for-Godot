#pragma once

/**
 * @file tutorial_slm_bridge.h
 * @brief Co-Pilot Layer neuro-symbolic bridge built atop Tier 5 `AgentToolBridge`.
 *
 * Resolves semantic prompt parsing without upward `linguistics` coupling via:
 * 1. An optional explicit `semantic_provider_object` (`RefCounted` duck-typed provider),
 * 2. A `ToolRegistry` service registered under `TUTORIAL_SEMANTIC_SERVICE_ID` (`ITutorialSemanticProvider`),
 * 3. A deterministic built-in lexical tokenization and Jaccard similarity fallback.
 *
 * @note Thread-safety: Queries `ToolRegistry`, `TutorialContextIndexer`, and emits Godot signals
 *       on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/agent/agent_tool_bridge.h"
#include "godot/tutorials/copilot/tutorial_context_indexer.h"
#include "godot/tutorials/copilot/tutorial_tool_dispatcher.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Co-pilot query bridge pairing `TutorialContextIndexer` with `TutorialToolDispatcher`.
 */
class IDEAM_FOUNDATION_API TutorialSLMBridge : public AgentToolBridge {
    GDCLASS(TutorialSLMBridge, AgentToolBridge)

private:
    godot::Ref<TutorialContextIndexer> context_indexer_;
    godot::Ref<TutorialToolDispatcher> tool_dispatcher_;
    godot::Ref<godot::RefCounted> semantic_provider_object_;
    godot::String slm_ipc_endpoint_;

protected:
    static void _bind_methods();

public:
    TutorialSLMBridge();
    ~TutorialSLMBridge() override = default;

    /** @brief Assigns the `TutorialContextIndexer` queried for tutorials and ecosystem state. */
    void set_context_indexer(const godot::Ref<TutorialContextIndexer> &p_indexer) { context_indexer_ = p_indexer; }
    /** @brief Returns the bound `TutorialContextIndexer`. */
    [[nodiscard]] godot::Ref<TutorialContextIndexer> get_context_indexer() const { return context_indexer_; }

    /** @brief Assigns the `TutorialToolDispatcher` executing reversible co-pilot actions. */
    void set_tool_dispatcher(const godot::Ref<TutorialToolDispatcher> &p_dispatcher) { tool_dispatcher_ = p_dispatcher; }
    /** @brief Returns the bound `TutorialToolDispatcher`. */
    [[nodiscard]] godot::Ref<TutorialToolDispatcher> get_tool_dispatcher() const { return tool_dispatcher_; }

    /** @brief Assigns an optional custom semantic provider object (e.g., `SemanticPromptParser`). */
    void set_semantic_provider_object(const godot::Ref<godot::RefCounted> &p_provider) {
        semantic_provider_object_ = p_provider;
    }
    /** @brief Returns the optional custom semantic provider object. */
    [[nodiscard]] godot::Ref<godot::RefCounted> get_semantic_provider_object() const {
        return semantic_provider_object_;
    }

    /** @brief Sets the optional GGUF/IPC SLM endpoint URI. */
    void set_slm_ipc_endpoint(const godot::String &p_endpoint) { slm_ipc_endpoint_ = p_endpoint; }
    /** @brief Returns the configured GGUF/IPC SLM endpoint URI. */
    [[nodiscard]] godot::String get_slm_ipc_endpoint() const { return slm_ipc_endpoint_; }

    /**
     * @brief Evaluates a natural-language user prompt against indexed tutorials and emits `copilot_response_ready`.
     * @param p_user_prompt Natural-language query from the user.
     * @return Response dictionary containing `prompt`, `backend_kind`, `slm_constraints`, `tokens`,
     *         `context_snapshot`, and best-matched tutorial metadata when available.
     */
    [[nodiscard]] godot::Dictionary query_copilot(const godot::String &p_user_prompt);
};

} // namespace ideam::godot_ext

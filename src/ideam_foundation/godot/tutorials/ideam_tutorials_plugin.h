#pragma once

/**
 * @file ideam_tutorials_plugin.h
 * @brief Godot EditorPlugin entry point for `IdeamTutorials`.
 *
 * Responsibilities:
 * - Announces `IdeamTutorials` active in `res://.ideam_registry.cfg`.
 * - Registers a `ToolHelpHandler` and `ToolDescriptor` in `ToolRegistry::get_singleton()` so
 *   pressing `?` or `F1` in any `ToolWorkspace` (or calling `ToolContext::request_help()`)
 *   opens matching tutorials in `TutorialChecklistDock` or spotlights requested controls.
 * - Exposes `Ideam/Tutorials Dock` under Godot's Project -> Tools menu.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); all calls must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/tutorials/copilot/tutorial_context_indexer.h"
#include "godot/tutorials/copilot/tutorial_slm_bridge.h"
#include "godot/tutorials/copilot/tutorial_tool_dispatcher.h"
#include "godot/tutorials/resources/tutorial_step_resource.h"
#include "godot/tutorials/ui/tutorial_checklist_dock.h"
#include "godot/tutorials/ui/tutorial_spotlight_overlay.h"

#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief EditorPlugin hosting the Tutorials Checklist Dock, Spotlight Overlay, and Co-Pilot services.
 */
class IDEAM_FOUNDATION_API IdeamTutorialsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamTutorialsPlugin, IdeamEditorPlugin)

private:
    static IdeamTutorialsPlugin *singleton_;

    godot::Ref<TutorialContextIndexer> context_indexer_;
    godot::Ref<TutorialToolDispatcher> tool_dispatcher_;
    godot::Ref<TutorialSLMBridge> slm_bridge_;
    TutorialChecklistDock *checklist_dock_       = nullptr;
    TutorialSpotlightOverlay *spotlight_overlay_ = nullptr;
    godot::Window *dock_window_                  = nullptr;

    void _ensure_services();
    void _ensure_dock_window();

protected:
    static void _bind_methods();

public:
    static constexpr const char *HELP_PROVIDER_ID = "IdeamTutorials";

    IdeamTutorialsPlugin();
    ~IdeamTutorialsPlugin() override;

    void _enter_tree() override;
    void _exit_tree() override;

    /** @brief Opens or focuses the floating `Ideam Tutorials` dock window. */
    void open_tutorials_dock();

    /**
     * @brief Handles Help / Tutorial requests routed through `ToolRegistry::dispatch_help_request()`.
     * @param p_tool_id Help topic or tool identifier.
     * @param p_ui_selector Optional UI selector to spotlight when no matching tutorial is registered.
     * @param p_context Optional context dictionary from the caller.
     * @return `true` when the request was handled.
     */
    bool handle_tool_help_request(
            const godot::StringName &p_tool_id,
            const godot::String &p_ui_selector,
            const godot::Dictionary &p_context);

    /** @brief Returns the owned `TutorialContextIndexer` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<TutorialContextIndexer> get_context_indexer();
    /** @brief Returns the owned `TutorialToolDispatcher` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<TutorialToolDispatcher> get_tool_dispatcher();
    /** @brief Returns the owned `TutorialSLMBridge` (lazily instantiated on demand). */
    [[nodiscard]] godot::Ref<TutorialSLMBridge> get_slm_bridge();

    /** @brief Internal handler for dock window close events. */
    void _on_dock_window_closed();
    /** @brief Internal handler forwarding dock spotlight button requests to `TutorialToolDispatcher`. */
    void _on_spotlight_step_requested(const godot::Ref<TutorialStepResource> &p_step);

    /** @brief Returns the active `IdeamTutorialsPlugin` singleton instance, or `nullptr`. */
    static IdeamTutorialsPlugin *get_singleton() { return singleton_; }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

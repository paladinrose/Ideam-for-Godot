#pragma once

/**
 * @file procedural_composer.h
 * @brief Tier 2 Orchestration Workspace (`ToolWorkspace`) unifying Procedural Generation,
 *        Wave Function Collapse, and Quantum Darwinism (`src/ideam_worldgen/godot/procedural_generation/ui/`).
 */

#include "export.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/resource.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Context-aware `ToolWorkspace` hosting Procedural Generation, WFC, and Quantum Darwinism tools.
 */
class IDEAM_WORLDGEN_API ProceduralComposer : public ToolWorkspace {
    GDCLASS(ProceduralComposer, ToolWorkspace)

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    godot::Button *execute_btn_ = nullptr;

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;

public:
    static constexpr const char *WORKSPACE_ID = "ProceduralComposer";

    ProceduralComposer();
    ~ProceduralComposer() override;

    void _ready() override;

    void _on_execute_pressed();

    /** @brief Returns the shared floating `ProceduralComposer` (or mounts inside `p_owner`). */
    static ProceduralComposer *get_or_create_shared_composer(godot::Control *p_owner = nullptr);
    /** @brief Opens `p_resource` inside `ProceduralComposer`. */
    static void open_procedural_resource(
        const godot::Ref<godot::Resource> &p_resource,
        godot::Control *p_owner = nullptr
    );
};

} // namespace ideam::godot_ext

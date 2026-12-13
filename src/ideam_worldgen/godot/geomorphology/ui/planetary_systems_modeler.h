#pragma once

/**
 * @file planetary_systems_modeler.h
 * @brief Tier 2 Orchestration Workspace (`ToolWorkspace`) unifying Geomorphology, Climatology,
 *        and Ecology (`src/ideam_worldgen/godot/geomorphology/ui/`).
 *
 * Sidebar Tabs:
 * - `Geomorphology`: `GeomorphologyTerrainResource`
 * - `Climatology`: `ClimatologyAtmosphereResource`
 * - `Ecology`: `EcologyBiosphereResource`
 *
 * Defaults to `UPDATE_EXPLICIT_TRIGGER` and exposes a `"Simulate / Step Active"` trigger
 * in the command bar.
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
 * @brief Context-aware `ToolWorkspace` hosting Geomorphology, Climatology, and Ecology authoring tools.
 */
class IDEAM_WORLDGEN_API PlanetarySystemsModeler : public ToolWorkspace {
    GDCLASS(PlanetarySystemsModeler, ToolWorkspace)

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    godot::Button *step_sim_btn_ = nullptr;

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;
    void _on_dirty_banner_action_pressed() override;

public:
    static constexpr const char *WORKSPACE_ID = "PlanetarySystemsModeler";

    PlanetarySystemsModeler();
    ~PlanetarySystemsModeler() override;

    void _ready() override;

    void _on_step_sim_pressed();

    /** @brief Returns the shared floating `PlanetarySystemsModeler` (or mounts inside `p_owner`). */
    static PlanetarySystemsModeler *get_or_create_shared_modeler(godot::Control *p_owner = nullptr);
    /** @brief Opens `p_resource` inside `PlanetarySystemsModeler`. */
    static void open_planetary_resource(
        const godot::Ref<godot::Resource> &p_resource,
        godot::Control *p_owner = nullptr
    );
};

} // namespace ideam::godot_ext

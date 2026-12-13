#pragma once

/**
 * @file pointer_state_horizon_visualizer.h
 * @brief Tier 1 `DomainTool` control (`src/ideam_worldgen/godot/quantum_darwinism/ui/`)
 *        for `IdeamQuantumDarwinism`.
 */

#include "export.h"
#include "godot/quantum_darwinism/quantum_darwinism_generator_resource.h"
#include "godot/quantum_darwinism/quantum_darwinism_stabilizer_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Interactive `DomainTool` control visualizing Quantum Darwinism channels,
 *        cross-channel couplings, outward wavefronts, and conflict horizon boxes.
 */
class IDEAM_WORLDGEN_API PointerStateHorizonVisualizer : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(PointerStateHorizonVisualizer, godot::VBoxContainer)

private:
    godot::Ref<QuantumDarwinismGeneratorResource> generator_res_;
    godot::Ref<QuantumDarwinismStabilizerResource> stabilizer_res_;
    godot::Ref<ToolContext> tool_context_;

    core::ProceduralEnvironment preview_env_;
    core::QuantumDarwinismSolver preview_solver_;
    bool preview_initialized_ = false;
    bool ui_built_            = false;

    // UI Widgets (lazily constructed in `_ready()`)
    godot::Label *header_label_       = nullptr;
    godot::Label *status_label_       = nullptr;
    godot::OptionButton *mode_option_ = nullptr;
    godot::Button *btn_run_           = nullptr;
    godot::Button *btn_step_          = nullptr;
    godot::Button *btn_reset_         = nullptr;
    godot::Button *btn_add_channel_   = nullptr;
    godot::Button *btn_add_coupling_  = nullptr;
    godot::Button *btn_help_          = nullptr;
    godot::ItemList *channel_list_    = nullptr;
    godot::ItemList *coupling_list_   = nullptr;
    godot::Tree *slot_wavefront_tree_ = nullptr;

    void _build_ui();
    void _ensure_preview_environment();
    void _refresh_ui();
    void _refresh_channel_and_coupling_lists();
    void _refresh_wavefront_tree();

protected:
    static void _bind_methods();

public:
    PointerStateHorizonVisualizer();
    ~PointerStateHorizonVisualizer() override = default;

    void _ready() override;

    // --- DomainToolInterface ---
    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;

    [[nodiscard]] godot::StringName get_domain_tool_id() const override {
        return godot::StringName("PointerStateHorizonVisualizer");
    }
    [[nodiscard]] godot::StringName get_domain_help_topic_id() const override {
        return godot::StringName("PointerStateHorizonVisualizer");
    }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    // --- UI Callbacks ---
    void _on_mode_selected(int p_index);
    void _on_run_pressed();
    void _on_step_pressed();
    void _on_reset_pressed();
    void _on_add_channel_pressed();
    void _on_add_coupling_pressed();
    void _on_help_pressed();
    void _on_resource_changed();
};

} // namespace ideam::godot_ext

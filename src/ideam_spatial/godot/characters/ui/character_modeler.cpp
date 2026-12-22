#include "godot/characters/ui/character_modeler.h"

#include "godot/characters/characters_undo_helper.h"
#include "godot/characters/ui/body_plan_authoring_control.h"
#include "godot/characters/ui/character_generator_control.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/h_split_container.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_interface.hpp>
#endif

using namespace godot;

namespace ideam::godot_ext {

uint64_t CharacterModeler::shared_instance_id_ = 0ULL;
uint64_t CharacterModeler::shared_window_id_   = 0ULL;

void CharacterModeler::_bind_methods() {
    ADD_SIGNAL(MethodInfo(
        "workflow_executed",
        PropertyInfo(Variant::OBJECT, "receipt", PROPERTY_HINT_RESOURCE_TYPE, "BridgeHandoffReceipt")
    ));

    ClassDB::bind_method(D_METHOD("set_modeler_mode", "mode"), &CharacterModeler::set_modeler_mode);
    ClassDB::bind_method(D_METHOD("get_modeler_mode"), &CharacterModeler::get_modeler_mode);
    ClassDB::bind_method(D_METHOD("set_active_gallery_bank", "bank"), &CharacterModeler::set_active_gallery_bank);
    ClassDB::bind_method(D_METHOD("get_active_gallery_bank"), &CharacterModeler::get_active_gallery_bank);
    ClassDB::bind_method(D_METHOD("set_workflow_orchestrator", "orchestrator"), &CharacterModeler::set_workflow_orchestrator);
    ClassDB::bind_method(D_METHOD("get_workflow_orchestrator"), &CharacterModeler::get_workflow_orchestrator);
    ClassDB::bind_method(D_METHOD("run_character_workflow"), &CharacterModeler::run_character_workflow);
    ClassDB::bind_method(D_METHOD("get_viewport_3d_host"), &CharacterModeler::get_viewport_3d_host);
    ClassDB::bind_method(D_METHOD("get_preview_node"), &CharacterModeler::get_preview_node);

    ClassDB::bind_method(D_METHOD("_on_mode_pressed", "mode"), &CharacterModeler::_on_mode_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_body_plan_pressed"), &CharacterModeler::_on_new_body_plan_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_character_pressed"), &CharacterModeler::_on_new_character_pressed);
    ClassDB::bind_method(D_METHOD("_on_new_gallery_bank_pressed"), &CharacterModeler::_on_new_gallery_bank_pressed);
    ClassDB::bind_method(D_METHOD("_on_run_pipeline_pressed"), &CharacterModeler::_on_run_pipeline_pressed);
    ClassDB::bind_method(D_METHOD("_on_spatial_mode_changed", "mode_id"), &CharacterModeler::_on_spatial_mode_changed);
    ClassDB::bind_method(D_METHOD("_on_spatial_toggle_changed", "toggle_id", "pressed"), &CharacterModeler::_on_spatial_toggle_changed);
    ClassDB::bind_method(D_METHOD("_on_preview_lod_changed", "lod_level"), &CharacterModeler::_on_preview_lod_changed);

    ClassDB::bind_static_method(
        "CharacterModeler",
        D_METHOD("open_character_resource", "resource", "owner"),
        &CharacterModeler::open_character_resource,
        DEFVAL(nullptr)
    );

    BIND_ENUM_CONSTANT(MODE_PLAN_AUTHORING);
    BIND_ENUM_CONSTANT(MODE_CHARACTER_GENERATOR);
}

CharacterModeler::CharacterModeler() {
    set_workspace_id(StringName(WORKSPACE_ID));
    set_help_topic_id(StringName("IdeamCharacters"));
}

CharacterModeler::~CharacterModeler() {
    if (IdeamViewport3DHost *host = _resolve_viewport_host()) {
        if (!host->get_parent() && !host->is_inside_tree()) {
            memdelete(host);
        }
    }
    viewport_3d_host_    = nullptr;
    viewport_3d_host_id_ = 0ULL;
    preview_node_        = nullptr;
    preview_node_id_     = 0ULL;
    gizmo_scaffold_.unref();
    gizmo_topology_.unref();
    gizmo_feature_.unref();
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

IdeamViewport3DHost *CharacterModeler::_resolve_viewport_host() const {
    if (viewport_3d_host_id_ == 0ULL) {
        return nullptr;
    }
    return Object::cast_to<IdeamViewport3DHost>(ObjectDB::get_instance(viewport_3d_host_id_));
}

LoomisCharacterNode3D *CharacterModeler::_resolve_preview_node() const {
    if (preview_node_id_ == 0ULL) {
        return nullptr;
    }
    return Object::cast_to<LoomisCharacterNode3D>(ObjectDB::get_instance(preview_node_id_));
}

IdeamViewport3DHost *CharacterModeler::get_viewport_3d_host() const {
    return _resolve_viewport_host();
}

LoomisCharacterNode3D *CharacterModeler::get_preview_node() const {
    return _resolve_preview_node();
}

void CharacterModeler::_ensure_workspace_resources() {
    if (active_gallery_bank_.is_null()) {
        active_gallery_bank_.instantiate();
    }
    if (workflow_orchestrator_.is_null()) {
        workflow_orchestrator_.instantiate();
        workflow_orchestrator_->set_workflow_profile(
            CharacterWorkflowOrchestrator::create_default_workflow_profile()
        );
    }
}

void CharacterModeler::_ready() {
    ToolWorkspace::_ready();

    ensure_sidebar_tab("Body Plans");
    ensure_sidebar_tab("Characters");
    ensure_sidebar_tab("Gallery Banks");
    ensure_sidebar_tab("Apparel");

    _ensure_workspace_resources();
    configure_theme_registry("res://addons/ideam/resources/character_modeler_theme_registry.tres");

    if (tool_context_.is_valid()) {
        tool_context_->set_undo_redo(characters::detail::resolve_characters_undo_redo());
    }

    _populate_command_bar(custom_actions_box_);
    _setup_spatial_studio();
    _sync_preview_character();
}

void CharacterModeler::_setup_spatial_studio() {
    // 1. Mount the 4-tool IdeamSpatialToolbar + pipeline readout into ToolWorkspace::ribbon_slot_
    if (ribbon_slot_ && !spatial_toolbar_) {
        auto *ribbon_row = memnew(HBoxContainer);
        ribbon_row->add_theme_constant_override("separation", 8);
        ribbon_slot_->add_child(ribbon_row);

        spatial_toolbar_ = memnew(IdeamSpatialToolbar);
        spatial_toolbar_->set_tool_context(tool_context_);
        spatial_toolbar_->add_mode_button(
            StringName("scaffolding"),
            "Scaffolding",
            "Tool 1: Manipulate Loomis proportions, ruler canon, and sockets.",
            "characters.modeler.toolbar.scaffolding"
        );
        spatial_toolbar_->add_mode_button(
            StringName("topology"),
            "Topology",
            "Tool 2: Edit bony landmarks and seamless part seams.",
            "characters.modeler.toolbar.topology"
        );
        spatial_toolbar_->add_mode_button(
            StringName("features"),
            "Features",
            "Tool 3: Hold Shift for feature anchors; Shift+Click to isolate.",
            "characters.modeler.toolbar.features"
        );
        spatial_toolbar_->add_separator();
        spatial_toolbar_->add_toggle_button(
            StringName("details"),
            "Details",
            "Tool 4: Non-destructive toggle for asymmetric overrides and surface detail deltas.",
            true,
            "characters.modeler.toolbar.details_toggle"
        );
        spatial_toolbar_->set_active_mode(StringName("scaffolding"), false);
        spatial_toolbar_->connect("mode_changed", Callable(this, "_on_spatial_mode_changed"));
        spatial_toolbar_->connect("toggle_changed", Callable(this, "_on_spatial_toggle_changed"));
        ribbon_row->add_child(spatial_toolbar_);

        workflow_status_lbl_ = memnew(Label);
        workflow_status_lbl_->set_text("Pipeline: Scaffolds -> Topologies -> Features (Ready)");
        workflow_status_lbl_->set_h_size_flags(SIZE_EXPAND_FILL);
        workflow_status_lbl_->add_theme_color_override("font_color", Color(0.76f, 0.88f, 1.0f));
        domain_tool::stamp_ui_selector(workflow_status_lbl_, "characters.modeler.workflow_status");
        ribbon_row->add_child(workflow_status_lbl_);

        if (dirty_banner_box_) {
            dirty_banner_box_->set_visible(false);
        }
        ribbon_slot_->set_visible(true);
    }

    // 2. Create reusable studio 3D SubViewport host with all 3 character gizmos
    IdeamViewport3DHost *live_host = _resolve_viewport_host();
    if (!live_host) {
        viewport_3d_host_    = memnew(IdeamViewport3DHost);
        viewport_3d_host_id_ = viewport_3d_host_->get_instance_id();
        viewport_3d_host_->set_custom_minimum_size(Vector2(360.0f, 360.0f));
        viewport_3d_host_->set_h_size_flags(SIZE_EXPAND_FILL);
        viewport_3d_host_->set_v_size_flags(SIZE_EXPAND_FILL);
        viewport_3d_host_->set_tool_context(tool_context_);

        preview_node_    = memnew(LoomisCharacterNode3D);
        preview_node_id_ = preview_node_->get_instance_id();
        preview_node_->set_name("StudioCharacterPreview");
        viewport_3d_host_->attach_preview_node(preview_node_, true);

        gizmo_scaffold_.instantiate();
        gizmo_scaffold_->set_tool_context(tool_context_);
        gizmo_scaffold_->set_active_tool_mode(StringName("scaffolding"));

        gizmo_topology_.instantiate();
        gizmo_topology_->set_tool_context(tool_context_);
        gizmo_topology_->set_active_tool_mode(StringName("scaffolding"));

        gizmo_feature_.instantiate();
        gizmo_feature_->set_tool_context(tool_context_);
        gizmo_feature_->set_active_tool_mode(StringName("scaffolding"));

        if (IdeamGizmoSession *session = viewport_3d_host_->get_gizmo_session()) {
            session->add_gizmo(gizmo_scaffold_);
            session->add_gizmo(gizmo_topology_);
            session->add_gizmo(gizmo_feature_);
        }
    }
}

void CharacterModeler::_sync_preview_character() {
    LoomisCharacterNode3D *preview = _resolve_preview_node();
    if (!preview) return;

    if (active_character_.is_valid()) {
        preview->set_character_resource(active_character_);
        if (spatial_toolbar_) {
            spatial_toolbar_->set_toggle_state(
                StringName("details"),
                active_character_->get_details_enabled(),
                false
            );
        }
    } else if (active_body_plan_.is_valid()) {
        Ref<LoomisCharacter3DResource> temp_inst;
        temp_inst.instantiate();
        temp_inst->set_body_plan(active_body_plan_);
        temp_inst->set_character_name(active_body_plan_->get_species_name() + String(" Preview"));
        preview->set_character_resource(temp_inst);
    }

    if (active_apparel_.is_valid()) {
        preview->set_primary_apparel(active_apparel_);
    }

    if (IdeamViewport3DHost *host = _resolve_viewport_host()) {
        if (host->get_gizmo_session()) {
            host->get_gizmo_session()->set_target_node(preview);
            host->get_gizmo_session()->rebuild_gizmos_now();
        }
    }
}

void CharacterModeler::_populate_command_bar(HBoxContainer *p_custom_actions) {
    if (!p_custom_actions || btn_mode_authoring_ != nullptr) return;

    auto add_mode_btn = [&](const char *p_label, const char *p_sel, ModelerMode p_mode) -> Button * {
        Button *b = memnew(Button);
        b->set_text(p_label);
        domain_tool::stamp_ui_selector(b, p_sel);
        b->connect("pressed", Callable(this, "_on_mode_pressed").bind(static_cast<int>(p_mode)));
        p_custom_actions->add_child(b);
        return b;
    };

    auto add_action_btn = [&](const char *p_label, const char *p_sel, const char *p_method) -> Button * {
        Button *b = memnew(Button);
        b->set_text(p_label);
        domain_tool::stamp_ui_selector(b, p_sel);
        b->connect("pressed", Callable(this, p_method));
        p_custom_actions->add_child(b);
        return b;
    };

    btn_mode_authoring_ = add_mode_btn("Plan Authoring",      "characters.modeler.mode_plan_authoring", MODE_PLAN_AUTHORING);
    btn_mode_generator_ = add_mode_btn("Character Generator", "characters.modeler.mode_generator",      MODE_CHARACTER_GENERATOR);
    btn_new_plan_       = add_action_btn("+ BodyPlan",        "characters.modeler.new_body_plan",       "_on_new_body_plan_pressed");
    btn_new_character_  = add_action_btn("+ Character",       "characters.modeler.new_character",       "_on_new_character_pressed");
    btn_new_bank_       = add_action_btn("+ Gallery Bank",    "characters.modeler.new_gallery_bank",    "_on_new_gallery_bank_pressed");
    btn_run_pipeline_   = add_action_btn("Run Pipeline",      "characters.modeler.run_pipeline",        "_on_run_pipeline_pressed");
}

Control *CharacterModeler::_create_domain_control_for_asset(const Ref<Resource> &p_asset) {
    if (!p_asset.is_valid()) return nullptr;
    _ensure_workspace_resources();

    Control *domain_ctrl = nullptr;

    if (Ref<BodyPlanResource> bp = p_asset; bp.is_valid()) {
        active_body_plan_ = bp;
        if (active_mode_ == MODE_CHARACTER_GENERATOR) {
            if (!active_character_.is_valid() || active_character_->get_body_plan() != bp) {
                active_character_.instantiate();
                active_character_->set_body_plan(bp);
                active_character_->set_character_name(bp->get_species_name() + String(" Instance"));
            }
            auto *gen = memnew(CharacterGeneratorControl);
            gen->set_gallery_bank(active_gallery_bank_);
            gen->bind_domain_asset(active_character_, tool_context_);
            gen->connect("lod_changed", Callable(this, "_on_preview_lod_changed"));
            domain_ctrl = gen;
        } else {
            auto *auth = memnew(BodyPlanAuthoringControl);
            auth->set_gallery_bank(active_gallery_bank_);
            auth->bind_domain_asset(bp, tool_context_);
            domain_ctrl = auth;
        }
    } else if (Ref<LoomisCharacter3DResource> ci = p_asset; ci.is_valid()) {
        active_character_ = ci;
        if (ci->get_body_plan().is_valid()) active_body_plan_ = ci->get_body_plan();
        if (active_mode_ == MODE_PLAN_AUTHORING && ci->get_body_plan().is_valid()) {
            auto *auth = memnew(BodyPlanAuthoringControl);
            auth->set_gallery_bank(active_gallery_bank_);
            auth->bind_domain_asset(ci->get_body_plan(), tool_context_);
            domain_ctrl = auth;
        } else {
            auto *gen = memnew(CharacterGeneratorControl);
            gen->set_gallery_bank(active_gallery_bank_);
            gen->bind_domain_asset(ci, tool_context_);
            gen->connect("lod_changed", Callable(this, "_on_preview_lod_changed"));
            domain_ctrl = gen;
        }
    } else if (Ref<CharacterGalleryBankResource> bank = p_asset; bank.is_valid()) {
        active_gallery_bank_ = bank;
        auto *auth = memnew(BodyPlanAuthoringControl);
        auth->set_gallery_bank(bank);
        if (active_body_plan_.is_valid()) auth->bind_domain_asset(active_body_plan_, tool_context_);
        else auth->bind_domain_asset(bank, tool_context_);
        domain_ctrl = auth;
    } else if (Ref<CharacterApparelResource> apparel = p_asset; apparel.is_valid()) {
        active_apparel_ = apparel;
        domain_ctrl = ToolWorkspace::_create_domain_control_for_asset(p_asset);
    } else {
        return ToolWorkspace::_create_domain_control_for_asset(p_asset);
    }

    if (!_resolve_viewport_host()) {
        _setup_spatial_studio();
    }

    _sync_preview_character();

    // Wrap domain control beside the shared live 3D studio viewport
    IdeamViewport3DHost *live_host = _resolve_viewport_host();
    if (live_host && domain_ctrl) {
        if (Node *old_parent = live_host->get_parent()) {
            old_parent->remove_child(live_host);
        }
        auto *split = memnew(HSplitContainer);
        split->set_h_size_flags(SIZE_EXPAND_FILL);
        split->set_v_size_flags(SIZE_EXPAND_FILL);
        split->add_child(live_host);
        split->add_child(domain_ctrl);
        return split;
    }

    return domain_ctrl;
}

void CharacterModeler::_on_active_asset_switched(const Ref<Resource> &p_asset) {
    if (Ref<BodyPlanResource> bp = p_asset; bp.is_valid()) {
        active_body_plan_ = bp;
    } else if (Ref<LoomisCharacter3DResource> ci = p_asset; ci.is_valid()) {
        active_character_ = ci;
        if (ci->get_body_plan().is_valid()) active_body_plan_ = ci->get_body_plan();
    } else if (Ref<CharacterGalleryBankResource> bank = p_asset; bank.is_valid()) {
        active_gallery_bank_ = bank;
    } else if (Ref<CharacterApparelResource> apparel = p_asset; apparel.is_valid()) {
        active_apparel_ = apparel;
    }
    _sync_preview_character();
}

void CharacterModeler::set_modeler_mode(ModelerMode p_mode) {
    if (active_mode_ == p_mode) return;
    active_mode_ = p_mode;
    _rebuild_active_view();
}

void CharacterModeler::set_active_gallery_bank(const Ref<CharacterGalleryBankResource> &p_bank) {
    if (p_bank.is_valid()) {
        active_gallery_bank_ = p_bank;
        _rebuild_active_view();
    }
}

void CharacterModeler::set_workflow_orchestrator(const Ref<CharacterWorkflowOrchestrator> &p_orchestrator) {
    workflow_orchestrator_ = p_orchestrator;
}

Ref<BridgeHandoffReceipt> CharacterModeler::run_character_workflow() {
    _ensure_workspace_resources();
    if (workflow_orchestrator_.is_null()) {
        return Ref<BridgeHandoffReceipt>();
    }

    if (active_body_plan_.is_null() && active_character_.is_null()) {
        active_body_plan_.instantiate();
        active_body_plan_->setup_loomis_humanoid_plan();
    }
    if (active_character_.is_null()) {
        active_character_.instantiate();
        if (active_body_plan_.is_valid()) {
            active_character_->set_body_plan(active_body_plan_);
            active_character_->set_character_name(active_body_plan_->get_species_name() + String(" Character"));
        } else {
            active_character_->ensure_default_body_plan();
            active_body_plan_ = active_character_->get_body_plan();
        }
    } else if (active_body_plan_.is_null()) {
        active_character_->ensure_default_body_plan();
        active_body_plan_ = active_character_->get_body_plan();
    }

    workflow_orchestrator_->set_body_plan(active_body_plan_);
    workflow_orchestrator_->set_character_resource(active_character_);
    workflow_orchestrator_->set_apparel_resource(active_apparel_);
    workflow_orchestrator_->set_gallery_bank(active_gallery_bank_);

    Ref<BridgeHandoffReceipt> receipt = workflow_orchestrator_->execute_workflow(tool_context_);
    _sync_preview_character();

    if (workflow_status_lbl_) {
        workflow_status_lbl_->set_text(
            String("Pipeline: 3 Stages (") +
            String::num_int64(workflow_orchestrator_->get_last_pipeline_wave_count()) +
            String(" waves, ") +
            String::num(workflow_orchestrator_->get_last_pipeline_tick_ms(), 2) +
            String(" ms)")
        );
    }

    emit_signal("workflow_executed", receipt);
    return receipt;
}

void CharacterModeler::_rebuild_active_view() {
    if (!active_asset_.is_valid()) return;
    for (auto &entry : open_assets_) {
        if (entry.asset == active_asset_) {
            if (IdeamViewport3DHost *host = _resolve_viewport_host(); host && host->get_parent()) {
                host->get_parent()->remove_child(host);
            }
            if (entry.domain_control) {
                if (entry.domain_control->get_parent()) {
                    entry.domain_control->get_parent()->remove_child(entry.domain_control);
                }
                entry.domain_control->queue_free();
                entry.domain_control = nullptr;
            }
            _show_asset_in_center(entry);
            break;
        }
    }
}

void CharacterModeler::_on_mode_pressed(int p_mode) {
    set_modeler_mode(static_cast<ModelerMode>(p_mode));
}

void CharacterModeler::_on_new_body_plan_pressed() {
    Ref<BodyPlanResource> bp;
    bp.instantiate();
    bp->set_species_name("Loomis Humanoid");
    active_mode_ = MODE_PLAN_AUTHORING;
    open_asset(bp, "Body Plans");
}

void CharacterModeler::_on_new_character_pressed() {
    if (!active_body_plan_.is_valid()) {
        active_body_plan_.instantiate();
    }
    Ref<LoomisCharacter3DResource> ci;
    ci.instantiate();
    ci->set_body_plan(active_body_plan_);
    ci->set_character_name(active_body_plan_->get_species_name() + String(" Character"));
    active_mode_ = MODE_CHARACTER_GENERATOR;
    open_asset(ci, "Characters");
}

void CharacterModeler::_on_new_gallery_bank_pressed() {
    Ref<CharacterGalleryBankResource> bank;
    bank.instantiate();
    active_gallery_bank_ = bank;
    active_mode_ = MODE_PLAN_AUTHORING;
    open_asset(bank, "Gallery Banks");
}

void CharacterModeler::_on_run_pipeline_pressed() {
    run_character_workflow();
}

void CharacterModeler::_on_spatial_mode_changed(const StringName &p_mode_id) {
    if (gizmo_scaffold_.is_valid()) gizmo_scaffold_->set_active_tool_mode(p_mode_id);
    if (gizmo_topology_.is_valid()) gizmo_topology_->set_active_tool_mode(p_mode_id);
    if (gizmo_feature_.is_valid()) gizmo_feature_->set_active_tool_mode(p_mode_id);
    if (IdeamViewport3DHost *host = _resolve_viewport_host()) {
        if (host->get_gizmo_session()) {
            host->get_gizmo_session()->rebuild_gizmos_now();
        }
    }
}

void CharacterModeler::_on_spatial_toggle_changed(const StringName &p_toggle_id, bool p_pressed) {
    LoomisCharacterNode3D *preview = _resolve_preview_node();
    if (p_toggle_id != StringName("details") || !preview) return;
    if (auto inst = preview->get_character_resource(); inst.is_valid()) {
        Ref<IdeamUndoRedo> ur = (tool_context_.is_valid() && tool_context_->get_undo_redo().is_valid())
            ? tool_context_->get_undo_redo()
            : characters::detail::resolve_characters_undo_redo();
        if (ur.is_valid()) {
            const bool old_val = inst->get_details_enabled();
            if (old_val != p_pressed) {
                ur->create_action(p_pressed ? "Enable Character Details" : "Disable Character Details");
                ur->add_do_method(inst.ptr(), "set_details_enabled", p_pressed);
                ur->add_undo_method(inst.ptr(), "set_details_enabled", old_val);
                ur->commit_action();
            }
        } else {
            inst->set_details_enabled(p_pressed);
        }
    }
}

void CharacterModeler::_on_preview_lod_changed(int p_lod_level) {
    if (LoomisCharacterNode3D *preview = _resolve_preview_node()) {
        preview->set_lod_level(p_lod_level);
    }
}

CharacterModeler *CharacterModeler::get_or_create_shared_modeler(Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = Object::cast_to<CharacterModeler>(p_owner->get_child(i))) {
                return existing;
            }
        }
        auto *embedded = memnew(CharacterModeler);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? Object::cast_to<CharacterModeler>(ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? Object::cast_to<Window>(ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    CharacterModeler *inst = memnew(CharacterModeler);
    Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam CharacterModeler",
        Vector2i(1280, 780)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

void CharacterModeler::open_character_resource(const Ref<Resource> &p_resource, Control *p_owner) {
    if (p_resource.is_null()) {
        return;
    }
    if (auto *modeler = get_or_create_shared_modeler(p_owner)) {
        modeler->open_asset(p_resource);
    }
}

} // namespace ideam::godot_ext

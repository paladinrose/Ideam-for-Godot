#ifdef TOOLS_ENABLED

#include "godot/materials/ui/materializer_workspace.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

namespace ideam::godot_ext {

uint64_t MaterializerWorkspace::shared_instance_id_ = 0ULL;
uint64_t MaterializerWorkspace::shared_window_id_   = 0ULL;

void MaterializerWorkspace::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_source_directory", "directory"), &MaterializerWorkspace::set_source_directory);
    ClassDB::bind_method(D_METHOD("get_source_directory"), &MaterializerWorkspace::get_source_directory);
    ADD_PROPERTY(
        PropertyInfo(Variant::STRING, "source_directory", PROPERTY_HINT_DIR),
        "set_source_directory",
        "get_source_directory"
    );

    ClassDB::bind_method(D_METHOD("set_destination_directory", "directory"), &MaterializerWorkspace::set_destination_directory);
    ClassDB::bind_method(D_METHOD("get_destination_directory"), &MaterializerWorkspace::get_destination_directory);
    ADD_PROPERTY(
        PropertyInfo(Variant::STRING, "destination_directory", PROPERTY_HINT_DIR),
        "set_destination_directory",
        "get_destination_directory"
    );

    ClassDB::bind_method(D_METHOD("set_materializer", "materializer"), &MaterializerWorkspace::set_materializer);
    ClassDB::bind_method(D_METHOD("get_materializer"), &MaterializerWorkspace::get_materializer);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "materializer", PROPERTY_HINT_RESOURCE_TYPE, "Materializer"),
        "set_materializer",
        "get_materializer"
    );

    ClassDB::bind_method(D_METHOD("run_materialize"), &MaterializerWorkspace::run_materialize);
    ClassDB::bind_method(D_METHOD("run_override_migration"), &MaterializerWorkspace::run_override_migration);
    ClassDB::bind_method(
        D_METHOD("ingest_manifest_from_images", "manifest"),
        &MaterializerWorkspace::ingest_manifest_from_images
    );

    ClassDB::bind_method(D_METHOD("_on_browse_source_pressed"), &MaterializerWorkspace::_on_browse_source_pressed);
    ClassDB::bind_method(D_METHOD("_on_browse_dest_pressed"), &MaterializerWorkspace::_on_browse_dest_pressed);
    ClassDB::bind_method(D_METHOD("_on_browse_migrate_pressed"), &MaterializerWorkspace::_on_browse_migrate_pressed);
    ClassDB::bind_method(D_METHOD("_on_dir_selected", "directory"), &MaterializerWorkspace::_on_dir_selected);
    ClassDB::bind_method(D_METHOD("_on_run_materialize_pressed"), &MaterializerWorkspace::_on_run_materialize_pressed);
    ClassDB::bind_method(D_METHOD("_on_run_migrate_pressed"), &MaterializerWorkspace::_on_run_migrate_pressed);
    ClassDB::bind_method(D_METHOD("_on_open_images_pressed"), &MaterializerWorkspace::_on_open_images_pressed);

    ADD_SIGNAL(MethodInfo("materialized_batch", PropertyInfo(Variant::DICTIONARY, "summary")));
    ADD_SIGNAL(MethodInfo("override_migration_completed", PropertyInfo(Variant::DICTIONARY, "summary")));
}

MaterializerWorkspace::MaterializerWorkspace() {
    set_workspace_id(godot::StringName(WORKSPACE_ID));
    set_help_topic_id(godot::StringName("IdeamMaterials"));
    set_auto_inspect_active_asset(true);
}

MaterializerWorkspace::~MaterializerWorkspace() {
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

void MaterializerWorkspace::_ready() {
    ToolWorkspace::_ready();

    if (materializer_.is_null()) {
        materializer_.instantiate();
    }

    ensure_sidebar_tab("Material Sets");
    ensure_sidebar_tab("Materials");
    set_chrome_visibility(true, false, true, false);

    if (tool_context_.is_valid()) {
        if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
                godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
            if (auto *ed_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr)) {
                tool_context_->set_editor_undo_redo(ed_ur);
            }
        }
    }

    _build_workspace_panel();
}

void MaterializerWorkspace::_populate_command_bar(godot::HBoxContainer *p_custom_actions) {
    if (!p_custom_actions || btn_open_images_ != nullptr) {
        return;
    }

    p_custom_actions->add_child(memnew(godot::VSeparator));

    btn_open_images_ = memnew(godot::Button);
    btn_open_images_->set_text("Open Image Processor");
    domain_tool::stamp_ui_selector(btn_open_images_, "materials.workspace.open_images");
    btn_open_images_->connect("pressed", godot::Callable(this, "_on_open_images_pressed"));
    p_custom_actions->add_child(btn_open_images_);
}

void MaterializerWorkspace::_build_workspace_panel() {
    if (main_panel_ != nullptr || !center_host_) {
        return;
    }

    if (empty_state_label_) {
        empty_state_label_->hide();
    }

    auto *margin = memnew(godot::MarginContainer);
    margin->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    margin->set_v_size_flags(godot::Control::SIZE_EXPAND_FILL);
    margin->add_theme_constant_override("margin_left", 12);
    margin->add_theme_constant_override("margin_right", 12);
    margin->add_theme_constant_override("margin_top", 10);
    margin->add_theme_constant_override("margin_bottom", 10);
    center_host_->add_child(margin);

    main_panel_ = memnew(godot::VBoxContainer);
    main_panel_->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
    main_panel_->set_v_size_flags(godot::Control::SIZE_EXPAND_FILL);
    main_panel_->add_theme_constant_override("separation", 8);
    margin->add_child(main_panel_);

    auto *hdr = memnew(godot::Label);
    hdr->set_text("Ideam Materializer — Batch PBR Scanner & ORM Packer");
    main_panel_->add_child(hdr);

    auto add_dir_row = [&](const char *p_label, godot::LineEdit *&r_edit, const godot::String &p_init, const char *p_slot) {
        auto *row = memnew(godot::HBoxContainer);
        row->add_theme_constant_override("separation", 6);
        auto *lbl = memnew(godot::Label);
        lbl->set_text(p_label);
        lbl->set_custom_minimum_size(godot::Vector2(150.0f, 0.0f));
        row->add_child(lbl);

        r_edit = memnew(godot::LineEdit);
        r_edit->set_text(p_init);
        r_edit->set_h_size_flags(godot::Control::SIZE_EXPAND_FILL);
        row->add_child(r_edit);

        auto *btn = memnew(godot::Button);
        btn->set_text("Browse...");
        btn->connect("pressed", godot::Callable(this, p_slot));
        row->add_child(btn);
        main_panel_->add_child(row);
    };

    add_dir_row("Source Textures:", source_edit_, source_directory_, "_on_browse_source_pressed");
    add_dir_row("Output Materials:", dest_edit_, destination_directory_, "_on_browse_dest_pressed");

    auto *opts = memnew(godot::HBoxContainer);
    opts->add_theme_constant_override("separation", 12);
    main_panel_->add_child(opts);

    recursive_chk_ = memnew(godot::CheckBox);
    recursive_chk_->set_text("Recursive");
    recursive_chk_->set_pressed(true);
    opts->add_child(recursive_chk_);

    combine_orm_chk_ = memnew(godot::CheckBox);
    combine_orm_chk_->set_text("Pack ORM");
    combine_orm_chk_->set_pressed(true);
    opts->add_child(combine_orm_chk_);

    invert_spec_chk_ = memnew(godot::CheckBox);
    invert_spec_chk_->set_text("Specular -> Roughness");
    invert_spec_chk_->set_pressed(true);
    opts->add_child(invert_spec_chk_);

    overwrite_chk_ = memnew(godot::CheckBox);
    overwrite_chk_->set_text("Overwrite Existing");
    overwrite_chk_->set_pressed(true);
    opts->add_child(overwrite_chk_);

    btn_run_materialize_ = memnew(godot::Button);
    btn_run_materialize_->set_text("Materialize Directory");
    domain_tool::stamp_ui_selector(btn_run_materialize_, "materials.workspace.materialize");
    btn_run_materialize_->connect("pressed", godot::Callable(this, "_on_run_materialize_pressed"));
    main_panel_->add_child(btn_run_materialize_);

    main_panel_->add_child(memnew(godot::HSeparator));

    auto *mig_hdr = memnew(godot::Label);
    mig_hdr->set_text("Scene Utility — Migrate material_override -> Surface Material");
    main_panel_->add_child(mig_hdr);

    add_dir_row("Scenes Folder:", migrate_edit_, migration_directory_, "_on_browse_migrate_pressed");

    auto *mig_opts = memnew(godot::HBoxContainer);
    mig_opts->add_theme_constant_override("separation", 10);
    main_panel_->add_child(mig_opts);

    auto *surf_lbl = memnew(godot::Label);
    surf_lbl->set_text("Surface Index:");
    mig_opts->add_child(surf_lbl);

    migrate_surface_spin_ = memnew(godot::SpinBox);
    migrate_surface_spin_->set_min(0);
    migrate_surface_spin_->set_max(64);
    migrate_surface_spin_->set_step(1);
    migrate_surface_spin_->set_value(0);
    mig_opts->add_child(migrate_surface_spin_);

    migrate_replace_chk_ = memnew(godot::CheckBox);
    migrate_replace_chk_->set_text("Replace Existing Surface Material");
    migrate_replace_chk_->set_pressed(false);
    mig_opts->add_child(migrate_replace_chk_);

    btn_run_migrate_ = memnew(godot::Button);
    btn_run_migrate_->set_text("Migrate Override Materials");
    btn_run_migrate_->connect("pressed", godot::Callable(this, "_on_run_migrate_pressed"));
    mig_opts->add_child(btn_run_migrate_);

    main_panel_->add_child(memnew(godot::HSeparator));

    auto *log_lbl = memnew(godot::Label);
    log_lbl->set_text("Activity Log");
    main_panel_->add_child(log_lbl);

    log_view_ = memnew(godot::TextEdit);
    log_view_->set_editable(false);
    log_view_->set_v_size_flags(godot::Control::SIZE_EXPAND_FILL);
    log_view_->set_custom_minimum_size(godot::Vector2(0.0f, 160.0f));
    main_panel_->add_child(log_view_);

    if (auto *insp = get_runtime_inspector()) {
        insp->inspect_object(materializer_.ptr());
    }
}

void MaterializerWorkspace::_open_dir_dialog(BrowseTarget p_target, const godot::String &p_title) {
    browse_target_ = p_target;
    if (!dir_dialog_) {
        dir_dialog_ = memnew(godot::FileDialog);
        tool_ui::configure_non_modal_window(dir_dialog_);
        dir_dialog_->set_file_mode(godot::FileDialog::FILE_MODE_OPEN_DIR);
        dir_dialog_->set_access(godot::FileDialog::ACCESS_RESOURCES);
        add_child(dir_dialog_);
        dir_dialog_->connect("dir_selected", godot::Callable(this, "_on_dir_selected"));
    }
    dir_dialog_->set_title(p_title);
    dir_dialog_->popup_centered_ratio(0.6f);
}

void MaterializerWorkspace::_append_log(const godot::String &p_line) {
    if (!log_view_) {
        return;
    }
    const godot::String existing = log_view_->get_text();
    log_view_->set_text(existing.is_empty() ? p_line : godot::vformat("%s\n%s", existing, p_line));
}

void MaterializerWorkspace::_rescan_editor_filesystem() {
    if (godot::EditorInterface *ei = godot::EditorInterface::get_singleton()) {
        if (godot::EditorFileSystem *efs = ei->get_resource_filesystem()) {
            efs->scan();
        }
    }
}

void MaterializerWorkspace::set_source_directory(const godot::String &p_dir) {
    source_directory_ = p_dir;
    if (source_edit_ && source_edit_->get_text() != p_dir) {
        source_edit_->set_text(p_dir);
    }
}

void MaterializerWorkspace::set_destination_directory(const godot::String &p_dir) {
    destination_directory_ = p_dir;
    if (dest_edit_ && dest_edit_->get_text() != p_dir) {
        dest_edit_->set_text(p_dir);
    }
}

void MaterializerWorkspace::set_materializer(const godot::Ref<Materializer> &p_materializer) {
    materializer_ = p_materializer;
}

godot::Dictionary MaterializerWorkspace::run_materialize() {
    if (materializer_.is_null()) {
        materializer_.instantiate();
    }
    if (source_edit_) {
        source_directory_ = source_edit_->get_text();
    }
    if (dest_edit_) {
        destination_directory_ = dest_edit_->get_text();
    }
    if (combine_orm_chk_) {
        materializer_->set_combine_orm_textures(combine_orm_chk_->is_pressed());
    }
    if (invert_spec_chk_) {
        materializer_->set_convert_specular_to_roughness(invert_spec_chk_->is_pressed());
    }
    if (overwrite_chk_) {
        materializer_->set_overwrite_existing_materials(overwrite_chk_->is_pressed());
    }

    const bool recursive = recursive_chk_ ? recursive_chk_->is_pressed() : true;
    const godot::Dictionary summary = materializer_->materialize_directory(
        source_directory_,
        destination_directory_,
        recursive
    );

    _rescan_editor_filesystem();
    _append_log(godot::vformat(
        "Materialized %d/%d texture sets (%d ORM packed) into %s",
        static_cast<int32_t>(summary.get("created_count", 0)),
        static_cast<int32_t>(summary.get("scanned_sets", 0)),
        static_cast<int32_t>(summary.get("packed_orm_count", 0)),
        destination_directory_
    ));
    emit_signal("materialized_batch", summary);
    return summary;
}

godot::Dictionary MaterializerWorkspace::run_override_migration() {
    if (materializer_.is_null()) {
        materializer_.instantiate();
    }
    if (migrate_edit_) {
        migration_directory_ = migrate_edit_->get_text();
    }
    const int32_t surface_idx = migrate_surface_spin_ ? static_cast<int32_t>(migrate_surface_spin_->get_value()) : 0;
    const bool replace        = migrate_replace_chk_ ? migrate_replace_chk_->is_pressed() : false;

    const godot::Dictionary summary = materializer_->migrate_material_overrides_in_folder(
        migration_directory_,
        surface_idx,
        true,
        replace
    );

    _rescan_editor_filesystem();
    _append_log(godot::vformat(
        "Override migration: scanned %d scene(s), migrated %d MeshInstance3D node(s).",
        static_cast<int32_t>(summary.get("processed_scenes", 0)),
        static_cast<int32_t>(summary.get("migrated_meshes", 0))
    ));
    emit_signal("override_migration_completed", summary);
    return summary;
}

godot::Dictionary MaterializerWorkspace::ingest_manifest_from_images(const godot::Dictionary &p_manifest) {
    if (materializer_.is_null()) {
        materializer_.instantiate();
    }
    const godot::Dictionary res = materializer_->ingest_manifest(p_manifest);
    if (static_cast<bool>(res.get("success", false))) {
        _rescan_editor_filesystem();
        const godot::String mat_path = res.get("material_path", "");
        _append_log(godot::vformat("Ingested IdeamImages manifest -> %s", mat_path));
        const godot::Ref<godot::Resource> mat_res = res.get("material", godot::Variant());
        if (mat_res.is_valid()) {
            open_asset(mat_res, "Materials");
        }
    } else {
        _append_log("Manifest ingest failed.");
    }
    return res;
}

void MaterializerWorkspace::_on_browse_source_pressed() {
    _open_dir_dialog(BROWSE_SOURCE, "Select Source Textures Directory");
}

void MaterializerWorkspace::_on_browse_dest_pressed() {
    _open_dir_dialog(BROWSE_DESTINATION, "Select Output Materials Directory");
}

void MaterializerWorkspace::_on_browse_migrate_pressed() {
    _open_dir_dialog(BROWSE_MIGRATION, "Select Scenes Folder for Override Migration");
}

void MaterializerWorkspace::_on_dir_selected(const godot::String &p_dir) {
    switch (browse_target_) {
        case BROWSE_SOURCE:
            set_source_directory(p_dir);
            break;
        case BROWSE_DESTINATION:
            set_destination_directory(p_dir);
            break;
        case BROWSE_MIGRATION:
            migration_directory_ = p_dir;
            if (migrate_edit_) {
                migrate_edit_->set_text(p_dir);
            }
            break;
        case BROWSE_NONE:
        default:
            break;
    }
    browse_target_ = BROWSE_NONE;
}

void MaterializerWorkspace::_on_run_materialize_pressed() {
    run_materialize();
}

void MaterializerWorkspace::_on_run_migrate_pressed() {
    run_override_migration();
}

void MaterializerWorkspace::_on_open_images_pressed() {
    ToolRegistry::get_singleton().invoke_service(
        godot::StringName("ideam.images.processor"),
        godot::StringName("open_asset"),
        godot::Dictionary()
    );
}

MaterializerWorkspace *MaterializerWorkspace::get_or_create_shared_workspace(godot::Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = godot::Object::cast_to<MaterializerWorkspace>(p_owner->get_child(i))) {
                return existing;
            }
        }
        auto *embedded = memnew(MaterializerWorkspace);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? godot::Object::cast_to<MaterializerWorkspace>(godot::ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? godot::Object::cast_to<godot::Window>(godot::ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    auto *inst = memnew(MaterializerWorkspace);
    godot::Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam Materializer Workspace",
        godot::Vector2i(1100, 700)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

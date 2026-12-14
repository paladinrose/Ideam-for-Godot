#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file materializer_workspace.h
 * @brief Editor `ToolWorkspace` (`MaterializerWorkspace`) for batch PBR texture-set scanning,
 *        ORM packing, `IdeamImages` manifest ingest, and `material_override` migration.
 *
 * Uses CDO-safe lazy `_ready()` UI setup, `ObjectID`-safe singleton window tracking, and
 * `ToolRegistry` service dispatch to hand off to `IdeamImages` without circular includes.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); all calls must run on the main thread.
 */

#include "export.h"
#include "godot/materials/materializer.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/text_edit.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Editor workspace driving `Materializer` directory scans, manifest ingestion, and scene migrations.
 */
class IDEAM_PRESENTATION_API MaterializerWorkspace : public ToolWorkspace {
    GDCLASS(MaterializerWorkspace, ToolWorkspace)

private:
    enum BrowseTarget : int32_t {
        BROWSE_NONE        = 0,
        BROWSE_SOURCE      = 1,
        BROWSE_DESTINATION = 2,
        BROWSE_MIGRATION   = 3
    };

    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    godot::Ref<Materializer> materializer_;
    godot::String source_directory_      = "res://textures";
    godot::String destination_directory_ = "res://materials";
    godot::String migration_directory_   = "res://";

    godot::VBoxContainer *main_panel_     = nullptr;
    godot::LineEdit *source_edit_         = nullptr;
    godot::LineEdit *dest_edit_           = nullptr;
    godot::CheckBox *recursive_chk_       = nullptr;
    godot::CheckBox *combine_orm_chk_     = nullptr;
    godot::CheckBox *invert_spec_chk_     = nullptr;
    godot::CheckBox *overwrite_chk_       = nullptr;
    godot::Button *btn_run_materialize_   = nullptr;

    godot::LineEdit *migrate_edit_        = nullptr;
    godot::SpinBox *migrate_surface_spin_ = nullptr;
    godot::CheckBox *migrate_replace_chk_ = nullptr;
    godot::Button *btn_run_migrate_       = nullptr;

    godot::Button *btn_open_images_       = nullptr;
    godot::TextEdit *log_view_            = nullptr;
    godot::FileDialog *dir_dialog_        = nullptr;
    BrowseTarget browse_target_           = BROWSE_NONE;

    void _build_workspace_panel();
    void _open_dir_dialog(BrowseTarget p_target, const godot::String &p_title);
    void _append_log(const godot::String &p_line);
    void _rescan_editor_filesystem();

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;

public:
    static constexpr const char *WORKSPACE_ID = "MaterializerWorkspace";

    MaterializerWorkspace();
    ~MaterializerWorkspace() override;

    void _ready() override;

    void set_source_directory(const godot::String &p_dir);
    [[nodiscard]] godot::String get_source_directory() const { return source_directory_; }

    void set_destination_directory(const godot::String &p_dir);
    [[nodiscard]] godot::String get_destination_directory() const { return destination_directory_; }

    void set_materializer(const godot::Ref<Materializer> &p_materializer);
    [[nodiscard]] godot::Ref<Materializer> get_materializer() const { return materializer_; }

    /** @brief Scans `source_directory` and saves generated `.tres` materials to `destination_directory`. */
    godot::Dictionary run_materialize();

    /** @brief Migrates `material_override` -> surface material across `.tscn` files in the migration directory. */
    godot::Dictionary run_override_migration();

    /** @brief Ingests an `IdeamImages` export manifest dictionary and logs the resulting `.tres` path. */
    godot::Dictionary ingest_manifest_from_images(const godot::Dictionary &p_manifest);

    void _on_browse_source_pressed();
    void _on_browse_dest_pressed();
    void _on_browse_migrate_pressed();
    void _on_dir_selected(const godot::String &p_dir);
    void _on_run_materialize_pressed();
    void _on_run_migrate_pressed();
    void _on_open_images_pressed();

    /** @brief Returns an embedded workspace under `p_owner` or focuses/creates the shared floating window. */
    static MaterializerWorkspace *get_or_create_shared_workspace(godot::Control *p_owner = nullptr);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED

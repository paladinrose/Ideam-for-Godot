#pragma once

/**
 * @file ideam_asset_picker.h
 * @brief Unified trans-environment (Editor + Runtime) asset, resource, and directory picker modal.
 *
 * Bridges Godot's Editor `EditorFileSystem` index (when `TOOLS_ENABLED` and running in-editor)
 * and runtime `DirAccess` / `ResourceLoader::get_resource_type` / `IdeamResourceRegistry`
 * behind one consistent UI and API—similar to `IdeamUndoRedo`.
 *
 * Separates asset discovery/filtering from loading/importing: returns typed metadata
 * (`source`, `path`, `resource_class`, `stable_id`, `resource`, `is_directory`, `context_tag`)
 * without force-loading disk resources during browsing or preview unless `PREVIEW_FULL_RESOURCE`
 * is explicitly requested.
 *
 * @note Thread-safety: Scene-tree Window/Control; must be mutated on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/confirmation_dialog.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace godot {
class Button;
class FileDialog;
class HBoxContainer;
class HSplitContainer;
class ItemList;
class Label;
class LineEdit;
class PanelContainer;
class TextureRect;
class Tree;
class TreeItem;
class VBoxContainer;
#ifdef TOOLS_ENABLED
class EditorFileSystemDirectory;
#endif
} // namespace godot

namespace ideam::godot_ext {

/**
 * @brief Unified Editor/Runtime asset, resource-class, live-instance, and directory selector.
 */
class IDEAM_FOUNDATION_API IdeamAssetPicker : public godot::ConfirmationDialog {
    GDCLASS(IdeamAssetPicker, godot::ConfirmationDialog)

public:
    enum SelectionMode : int32_t {
        SELECT_SINGLE_ASSET = 0,
        SELECT_MULTI_ASSET  = 1,
        SELECT_DIRECTORY    = 2,
        SELECT_SAVE_FILE    = 3
    };

    enum SourceFlag : uint32_t {
        SOURCE_PROJECT_RES    = 1u << 0,
        SOURCE_MOUNTED_PACKS  = 1u << 1,
        SOURCE_LIVE_INSTANCES = 1u << 2,
        SOURCE_USER_DATA      = 1u << 3,
        SOURCE_EXTERNAL_OS    = 1u << 4,
        SOURCE_ALL_VIRTUAL    = SOURCE_PROJECT_RES | SOURCE_MOUNTED_PACKS | SOURCE_LIVE_INSTANCES | SOURCE_USER_DATA,
        SOURCE_ALL            = SOURCE_ALL_VIRTUAL | SOURCE_EXTERNAL_OS
    };

    enum SourceKind : int32_t {
        SOURCE_KIND_PROJECT_RES   = 0,
        SOURCE_KIND_MOUNTED_PACK  = 1,
        SOURCE_KIND_LIVE_INSTANCE = 2,
        SOURCE_KIND_USER_DATA     = 3,
        SOURCE_KIND_EXTERNAL_OS   = 4
    };

    enum PreviewMode : int32_t {
        PREVIEW_NONE             = 0,
        PREVIEW_METADATA_ONLY    = 1,
        PREVIEW_CHEAP_THUMBNAILS = 2,
        PREVIEW_FULL_RESOURCE    = 3
    };

    enum ViewStyle : int32_t {
        VIEW_AUTO         = 0,
        VIEW_QUICK_LOAD   = 1,
        VIEW_FILE_BROWSER = 2
    };

private:
    struct IndexedEntry {
        godot::String path;
        godot::String display_name;
        godot::String resource_class;
        SourceKind source = SOURCE_KIND_PROJECT_RES;
        uint64_t stable_id = 0u;
        bool is_dir = false;
    };

    // Configuration properties
    SelectionMode selection_mode_ = SELECT_SINGLE_ASSET;
    PreviewMode preview_mode_ = PREVIEW_METADATA_ONLY;
    ViewStyle view_style_ = VIEW_AUTO;
    godot::BitField<SourceFlag> enabled_sources_ = SOURCE_ALL;
    SourceKind default_source_ = SOURCE_KIND_PROJECT_RES;
    godot::PackedStringArray allowed_resource_classes_;
    godot::PackedStringArray allowed_extensions_;
    bool allow_subclasses_ = true;
    godot::String root_directory_ = "res://";
    int64_t max_preview_image_bytes_ = 2 * 1024 * 1024;
    godot::StringName context_tag_;
    godot::String save_default_filename_ = "untitled";
    godot::String save_default_extension_;
    godot::String save_extension_hint_;

    // Active runtime state
    bool ui_built_ = false;
    SourceKind active_source_ = SOURCE_KIND_PROJECT_RES;
    bool browser_view_override_ = false;
    godot::String current_folder_ = "res://";
    godot::String current_search_query_;
    std::vector<IndexedEntry> cached_entries_;
    std::vector<IndexedEntry> visible_quick_entries_;
    std::vector<IndexedEntry> visible_browser_entries_;
    godot::PackedStringArray mounted_pack_paths_;
    std::unordered_map<std::string, godot::PackedStringArray> pack_introduced_paths_;

    // UI nodes
    godot::HSplitContainer *main_split_ = nullptr;
    godot::VBoxContainer *sidebar_vbox_ = nullptr;
    godot::ItemList *source_list_ = nullptr;
    godot::Button *mount_pack_btn_ = nullptr;

    godot::VBoxContainer *content_vbox_ = nullptr;
    godot::HBoxContainer *filter_bar_ = nullptr;
    godot::LineEdit *search_input_ = nullptr;
    godot::Button *view_toggle_btn_ = nullptr;
    godot::Label *filter_badge_lbl_ = nullptr;

    godot::VBoxContainer *quick_load_box_ = nullptr;
    godot::ItemList *quick_item_list_ = nullptr;

    godot::VBoxContainer *browser_box_ = nullptr;
    godot::HBoxContainer *breadcrumb_bar_ = nullptr;
    godot::Button *up_dir_btn_ = nullptr;
    godot::Label *current_dir_lbl_ = nullptr;
    godot::HSplitContainer *browser_split_ = nullptr;
    godot::Tree *folder_tree_ = nullptr;
    godot::ItemList *browser_item_list_ = nullptr;

    godot::HBoxContainer *save_name_bar_ = nullptr;
    godot::LineEdit *save_filename_edit_ = nullptr;
    godot::Label *save_extension_lbl_ = nullptr;

    godot::PanelContainer *detail_panel_ = nullptr;
    godot::TextureRect *preview_rect_ = nullptr;
    godot::Label *selected_name_lbl_ = nullptr;
    godot::Label *selected_path_lbl_ = nullptr;
    godot::Label *selected_meta_lbl_ = nullptr;

    godot::FileDialog *pack_file_dialog_ = nullptr;
    godot::FileDialog *external_file_dialog_ = nullptr;

    void _ensure_ui_built();
    void _build_ui();
    void _connect_signals();

    [[nodiscard]] bool _is_source_enabled(SourceKind p_source) const;
    [[nodiscard]] SourceKind _resolve_initial_source() const;
    [[nodiscard]] bool _is_using_browser_view() const;
    [[nodiscard]] godot::String _active_root_prefix() const;

    void _rebuild_source_list();
    void _sync_filter_badge_and_controls();
    void _scan_active_source();
    void _scan_project_res(std::vector<IndexedEntry> &r_out) const;
#ifdef TOOLS_ENABLED
    void _scan_editor_fs_dir(godot::EditorFileSystemDirectory *p_dir, const godot::String &p_prefix, std::vector<IndexedEntry> &r_out) const;
#endif
    void _scan_dir_recursive(const godot::String &p_dir_path, SourceKind p_source, std::vector<IndexedEntry> &r_out) const;
    void _scan_live_instances(std::vector<IndexedEntry> &r_out) const;
    void _scan_mounted_packs(std::vector<IndexedEntry> &r_out) const;

    [[nodiscard]] bool _matches_class_filter(const godot::String &p_detected_class) const;
    [[nodiscard]] bool _matches_entry_filters(const IndexedEntry &p_entry) const;
    [[nodiscard]] godot::String _detect_resource_class(const godot::String &p_path) const;

    void _refresh_active_view();
    void _populate_quick_load_list();
    void _populate_browser_tree();
    void _populate_browser_tree_branch(godot::TreeItem *p_parent, const godot::String &p_dir_path, const godot::PackedStringArray &p_dirs);
    void _populate_browser_list();

    void _open_external_file_dialog();
    void _configure_external_file_dialog();
    void _update_preview_for_entry(const IndexedEntry *p_entry);
    void _update_save_preview();
    void _clear_preview();

    [[nodiscard]] godot::Dictionary _entry_to_result(const IndexedEntry &p_entry) const;
    [[nodiscard]] godot::Dictionary _external_path_to_result(const godot::String &p_path, bool p_is_dir) const;
    void _emit_results_and_close(const godot::Array &p_results);

    // Callbacks
    void _on_source_list_selected(int p_index);
    void _on_search_text_changed(const godot::String &p_text);
    void _on_view_toggle_pressed();
    void _on_up_dir_pressed();
    void _on_folder_tree_selected();
    void _on_quick_item_selected(int p_index);
    void _on_quick_item_activated(int p_index);
    void _on_quick_multi_selected(int p_index, bool p_selected);
    void _on_browser_item_selected(int p_index);
    void _on_browser_item_activated(int p_index);
    void _on_browser_multi_selected(int p_index, bool p_selected);
    void _on_mount_pack_pressed();
    void _on_pack_file_selected(const godot::String &p_path);
    void _on_external_file_selected(const godot::String &p_path);
    void _on_external_files_selected(const godot::PackedStringArray &p_paths);
    void _on_external_dir_selected(const godot::String &p_dir);
    void _on_save_filename_changed(const godot::String &p_text);
    void _on_save_filename_submitted(const godot::String &p_text);
    void _on_dialog_confirmed();
    void _on_dialog_canceled();

protected:
    static void _bind_methods();

public:
    IdeamAssetPicker() = default;
    ~IdeamAssetPicker() override = default;

    void _ready() override;

    void set_selection_mode(SelectionMode p_mode);
    [[nodiscard]] SelectionMode get_selection_mode() const { return selection_mode_; }

    void set_preview_mode(PreviewMode p_mode);
    [[nodiscard]] PreviewMode get_preview_mode() const { return preview_mode_; }

    void set_view_style(ViewStyle p_style);
    [[nodiscard]] ViewStyle get_view_style() const { return view_style_; }

    void set_enabled_sources(godot::BitField<SourceFlag> p_sources);
    [[nodiscard]] godot::BitField<SourceFlag> get_enabled_sources() const { return enabled_sources_; }

    void set_default_source(SourceKind p_source);
    [[nodiscard]] SourceKind get_default_source() const { return default_source_; }

    void set_allowed_resource_classes(const godot::PackedStringArray &p_classes);
    [[nodiscard]] godot::PackedStringArray get_allowed_resource_classes() const { return allowed_resource_classes_; }

    void set_allowed_extensions(const godot::PackedStringArray &p_extensions);
    [[nodiscard]] godot::PackedStringArray get_allowed_extensions() const { return allowed_extensions_; }

    void set_allow_subclasses(bool p_allow);
    [[nodiscard]] bool get_allow_subclasses() const { return allow_subclasses_; }

    void set_root_directory(const godot::String &p_root);
    [[nodiscard]] godot::String get_root_directory() const { return root_directory_; }

    void set_max_preview_image_bytes(int64_t p_bytes);
    [[nodiscard]] int64_t get_max_preview_image_bytes() const { return max_preview_image_bytes_; }

    void set_context_tag(const godot::StringName &p_tag) { context_tag_ = p_tag; }
    [[nodiscard]] godot::StringName get_context_tag() const { return context_tag_; }

    void set_save_default_filename(const godot::String &p_name);
    [[nodiscard]] godot::String get_save_default_filename() const { return save_default_filename_; }

    void set_save_default_extension(const godot::String &p_ext);
    [[nodiscard]] godot::String get_save_default_extension() const { return save_default_extension_; }

    void set_save_extension_hint(const godot::String &p_hint);
    [[nodiscard]] godot::String get_save_extension_hint() const { return save_extension_hint_; }

    /**
     * @brief Convenience preset configuring filters and preview defaults for a Godot Resource class.
     */
    void configure_for_resource_type(
            const godot::StringName &p_resource_class,
            const godot::StringName &p_context_tag = godot::StringName());

    /**
     * @brief Convenience preset configuring this picker as a Save-File location dialog where
     *        the user chooses a directory and types only the base file name.
     */
    void configure_for_save_file(
            const godot::String &p_default_filename,
            const godot::String &p_default_extension = godot::String(),
            const godot::String &p_extension_hint = godot::String(),
            const godot::StringName &p_context_tag = godot::StringName(),
            const godot::String &p_start_directory = godot::String("res://"));

    /**
     * @brief Resolves a normalized target file path from directory + raw filename using active save extension rules.
     */
    [[nodiscard]] godot::String resolve_save_path(
            const godot::String &p_directory,
            const godot::String &p_raw_name) const;

    /**
     * @brief Refreshes enabled sources/indexes and displays the picker dialog centered.
     */
    void open_picker();

    /**
     * @brief Re-indexes the active source and repopulates the visible list/tree.
     */
    void refresh_sources();

    /**
     * @brief Mounts a `.pck` or `.zip` resource pack via `ProjectSettings::load_resource_pack()` and tracks newly exposed paths.
     */
    bool mount_resource_pack(const godot::String &p_pack_path);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::IdeamAssetPicker::SelectionMode);
VARIANT_BITFIELD_CAST(ideam::godot_ext::IdeamAssetPicker::SourceFlag);
VARIANT_ENUM_CAST(ideam::godot_ext::IdeamAssetPicker::SourceKind);
VARIANT_ENUM_CAST(ideam::godot_ext::IdeamAssetPicker::PreviewMode);
VARIANT_ENUM_CAST(ideam::godot_ext::IdeamAssetPicker::ViewStyle);

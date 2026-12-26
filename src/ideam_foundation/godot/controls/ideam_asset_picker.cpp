#include "godot/controls/ideam_asset_picker.h"

#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/classes/box_container.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/class_db_singleton.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/h_split_container.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/texture_rect.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/zip_reader.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_file_system_directory.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#endif

#include <algorithm>
#include <unordered_set>

using namespace godot;

namespace ideam::godot_ext {

namespace {

void configure_non_transient_dialog(Window *p_win) {
    if (!p_win) {
        return;
    }
    p_win->set_exclusive(false);
    p_win->set_transient(false);
    p_win->set_transient_to_focused(false);
}

bool is_internal_ignored_ext(const String &p_ext) {
    return p_ext == "import" || p_ext == "uid" || p_ext == "gdextension" ||
            p_ext == "dll" || p_ext == "pdb" || p_ext == "so" || p_ext == "dylib";
}

bool is_image_ext(const String &p_ext) {
    return p_ext == "png" || p_ext == "jpg" || p_ext == "jpeg" || p_ext == "webp" ||
            p_ext == "svg" || p_ext == "hdr" || p_ext == "exr" || p_ext == "tga" || p_ext == "bmp";
}

bool is_godot_text_or_bin_resource_ext(const String &p_ext) {
    return p_ext == "tres" || p_ext == "res" || p_ext == "tscn" || p_ext == "scn";
}

String normalize_ext_token(const String &p_ext) {
    String tok = p_ext.strip_edges().to_lower();
    while (tok.begins_with("*")) {
        tok = tok.substr(1);
    }
    while (tok.begins_with(".")) {
        tok = tok.substr(1);
    }
    return tok;
}

String normalize_dir_path(String p_path) {
    if (p_path.is_empty()) {
        return String("res://");
    }
    p_path = p_path.replace("\\", "/");
    if (p_path != "res://" && p_path != "user://" && p_path.ends_with("/")) {
        p_path = p_path.substr(0, p_path.length() - 1);
    }
    return p_path;
}

String extract_live_preview_name(const Ref<Resource> &p_res) {
    if (p_res.is_null()) {
        return String();
    }
    const Variant official = p_res->get("official_name");
    if (official.get_type() == Variant::STRING) {
        const String s = official;
        if (!s.is_empty()) {
            return s;
        }
    }
    if (!p_res->get_name().is_empty()) {
        return p_res->get_name();
    }
    const String path = p_res->get_path();
    if (!path.is_empty() && !path.contains("::")) {
        return path.get_file().get_basename();
    }
    return p_res->get_class();
}

String peek_tres_script_class(const String &p_path) {
    Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
    if (f.is_null()) {
        return String();
    }
    for (int i = 0; i < 4 && !f->eof_reached(); ++i) {
        const String line = f->get_line();
        if (line.begins_with("[gd_scene")) {
            return String("PackedScene");
        }
        if (line.begins_with("[gd_resource")) {
            const int sc_pos = line.find("script_class=\"");
            if (sc_pos >= 0) {
                const int start = sc_pos + 14;
                const int end = line.find("\"", start);
                if (end > start) {
                    return line.substr(start, end - start);
                }
            }
            const int type_pos = line.find("type=\"");
            if (type_pos >= 0) {
                const int start = type_pos + 6;
                const int end = line.find("\"", start);
                if (end > start) {
                    return line.substr(start, end - start);
                }
            }
            break;
        }
    }
    return String();
}

void collect_res_file_set(const String &p_dir_path, std::unordered_set<std::string> &r_paths) {
    Ref<DirAccess> dir = DirAccess::open(p_dir_path);
    if (dir.is_null()) {
        return;
    }
    dir->list_dir_begin();
    String entry = dir->get_next();
    while (!entry.is_empty()) {
        if (dir->current_is_dir()) {
            if (!entry.begins_with(".")) {
                collect_res_file_set(p_dir_path.path_join(entry), r_paths);
            }
        } else {
            String full = p_dir_path.path_join(entry);
            if (full.ends_with(".remap")) {
                full = full.trim_suffix(".remap");
            }
            r_paths.insert(full.utf8().get_data());
        }
        entry = dir->get_next();
    }
    dir->list_dir_end();
}

} // namespace

void IdeamAssetPicker::_bind_methods() {
    ADD_SIGNAL(MethodInfo(
            "asset_selected",
            PropertyInfo(Variant::DICTIONARY, "result")));
    ADD_SIGNAL(MethodInfo(
            "assets_selected",
            PropertyInfo(Variant::ARRAY, "results")));

    BIND_ENUM_CONSTANT(SELECT_SINGLE_ASSET);
    BIND_ENUM_CONSTANT(SELECT_MULTI_ASSET);
    BIND_ENUM_CONSTANT(SELECT_DIRECTORY);
    BIND_ENUM_CONSTANT(SELECT_SAVE_FILE);

    BIND_BITFIELD_FLAG(SOURCE_PROJECT_RES);
    BIND_BITFIELD_FLAG(SOURCE_MOUNTED_PACKS);
    BIND_BITFIELD_FLAG(SOURCE_LIVE_INSTANCES);
    BIND_BITFIELD_FLAG(SOURCE_USER_DATA);
    BIND_BITFIELD_FLAG(SOURCE_EXTERNAL_OS);
    BIND_BITFIELD_FLAG(SOURCE_ALL_VIRTUAL);
    BIND_BITFIELD_FLAG(SOURCE_ALL);

    BIND_ENUM_CONSTANT(SOURCE_KIND_PROJECT_RES);
    BIND_ENUM_CONSTANT(SOURCE_KIND_MOUNTED_PACK);
    BIND_ENUM_CONSTANT(SOURCE_KIND_LIVE_INSTANCE);
    BIND_ENUM_CONSTANT(SOURCE_KIND_USER_DATA);
    BIND_ENUM_CONSTANT(SOURCE_KIND_EXTERNAL_OS);

    BIND_ENUM_CONSTANT(PREVIEW_NONE);
    BIND_ENUM_CONSTANT(PREVIEW_METADATA_ONLY);
    BIND_ENUM_CONSTANT(PREVIEW_CHEAP_THUMBNAILS);
    BIND_ENUM_CONSTANT(PREVIEW_FULL_RESOURCE);

    BIND_ENUM_CONSTANT(VIEW_AUTO);
    BIND_ENUM_CONSTANT(VIEW_QUICK_LOAD);
    BIND_ENUM_CONSTANT(VIEW_FILE_BROWSER);

    ClassDB::bind_method(D_METHOD("set_selection_mode", "mode"), &IdeamAssetPicker::set_selection_mode);
    ClassDB::bind_method(D_METHOD("get_selection_mode"), &IdeamAssetPicker::get_selection_mode);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "selection_mode", PROPERTY_HINT_ENUM, "Single Asset,Multi Asset,Directory,Save File"),
            "set_selection_mode",
            "get_selection_mode");

    ClassDB::bind_method(D_METHOD("set_preview_mode", "mode"), &IdeamAssetPicker::set_preview_mode);
    ClassDB::bind_method(D_METHOD("get_preview_mode"), &IdeamAssetPicker::get_preview_mode);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "preview_mode", PROPERTY_HINT_ENUM, "None,Metadata Only,Cheap Thumbnails,Full Resource"),
            "set_preview_mode",
            "get_preview_mode");

    ClassDB::bind_method(D_METHOD("set_view_style", "style"), &IdeamAssetPicker::set_view_style);
    ClassDB::bind_method(D_METHOD("get_view_style"), &IdeamAssetPicker::get_view_style);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "view_style", PROPERTY_HINT_ENUM, "Auto,Quick Load,File Browser"),
            "set_view_style",
            "get_view_style");

    ClassDB::bind_method(D_METHOD("set_enabled_sources", "sources"), &IdeamAssetPicker::set_enabled_sources);
    ClassDB::bind_method(D_METHOD("get_enabled_sources"), &IdeamAssetPicker::get_enabled_sources);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "enabled_sources", PROPERTY_HINT_FLAGS, "Project (res://),Mounted Packs,Live Instances,User Data (user://),External OS"),
            "set_enabled_sources",
            "get_enabled_sources");

    ClassDB::bind_method(D_METHOD("set_default_source", "source"), &IdeamAssetPicker::set_default_source);
    ClassDB::bind_method(D_METHOD("get_default_source"), &IdeamAssetPicker::get_default_source);
    ADD_PROPERTY(
            PropertyInfo(Variant::INT, "default_source", PROPERTY_HINT_ENUM, "Project (res://),Mounted Packs,Live Instances,User Data (user://),External OS"),
            "set_default_source",
            "get_default_source");

    ClassDB::bind_method(D_METHOD("set_allowed_resource_classes", "classes"), &IdeamAssetPicker::set_allowed_resource_classes);
    ClassDB::bind_method(D_METHOD("get_allowed_resource_classes"), &IdeamAssetPicker::get_allowed_resource_classes);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "allowed_resource_classes"), "set_allowed_resource_classes", "get_allowed_resource_classes");

    ClassDB::bind_method(D_METHOD("set_allowed_extensions", "extensions"), &IdeamAssetPicker::set_allowed_extensions);
    ClassDB::bind_method(D_METHOD("get_allowed_extensions"), &IdeamAssetPicker::get_allowed_extensions);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "allowed_extensions"), "set_allowed_extensions", "get_allowed_extensions");

    ClassDB::bind_method(D_METHOD("set_allow_subclasses", "allow"), &IdeamAssetPicker::set_allow_subclasses);
    ClassDB::bind_method(D_METHOD("get_allow_subclasses"), &IdeamAssetPicker::get_allow_subclasses);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "allow_subclasses"), "set_allow_subclasses", "get_allow_subclasses");

    ClassDB::bind_method(D_METHOD("set_root_directory", "root"), &IdeamAssetPicker::set_root_directory);
    ClassDB::bind_method(D_METHOD("get_root_directory"), &IdeamAssetPicker::get_root_directory);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "root_directory"), "set_root_directory", "get_root_directory");

    ClassDB::bind_method(D_METHOD("set_max_preview_image_bytes", "bytes"), &IdeamAssetPicker::set_max_preview_image_bytes);
    ClassDB::bind_method(D_METHOD("get_max_preview_image_bytes"), &IdeamAssetPicker::get_max_preview_image_bytes);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_preview_image_bytes"), "set_max_preview_image_bytes", "get_max_preview_image_bytes");

    ClassDB::bind_method(D_METHOD("set_context_tag", "tag"), &IdeamAssetPicker::set_context_tag);
    ClassDB::bind_method(D_METHOD("get_context_tag"), &IdeamAssetPicker::get_context_tag);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "context_tag"), "set_context_tag", "get_context_tag");

    ClassDB::bind_method(D_METHOD("set_save_default_filename", "name"), &IdeamAssetPicker::set_save_default_filename);
    ClassDB::bind_method(D_METHOD("get_save_default_filename"), &IdeamAssetPicker::get_save_default_filename);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "save_default_filename"), "set_save_default_filename", "get_save_default_filename");

    ClassDB::bind_method(D_METHOD("set_save_default_extension", "extension"), &IdeamAssetPicker::set_save_default_extension);
    ClassDB::bind_method(D_METHOD("get_save_default_extension"), &IdeamAssetPicker::get_save_default_extension);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "save_default_extension"), "set_save_default_extension", "get_save_default_extension");

    ClassDB::bind_method(D_METHOD("set_save_extension_hint", "hint"), &IdeamAssetPicker::set_save_extension_hint);
    ClassDB::bind_method(D_METHOD("get_save_extension_hint"), &IdeamAssetPicker::get_save_extension_hint);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "save_extension_hint"), "set_save_extension_hint", "get_save_extension_hint");

    ClassDB::bind_method(
            D_METHOD("configure_for_resource_type", "resource_class", "context_tag"),
            &IdeamAssetPicker::configure_for_resource_type,
            DEFVAL(StringName()));
    ClassDB::bind_method(
            D_METHOD("configure_for_save_file", "default_filename", "default_extension", "extension_hint", "context_tag", "start_directory"),
            &IdeamAssetPicker::configure_for_save_file,
            DEFVAL(String()),
            DEFVAL(String()),
            DEFVAL(StringName()),
            DEFVAL(String("res://")));
    ClassDB::bind_method(
            D_METHOD("resolve_save_path", "directory", "raw_name"),
            &IdeamAssetPicker::resolve_save_path);
    ClassDB::bind_method(D_METHOD("open_picker"), &IdeamAssetPicker::open_picker);
    ClassDB::bind_method(D_METHOD("refresh_sources"), &IdeamAssetPicker::refresh_sources);
    ClassDB::bind_method(D_METHOD("mount_resource_pack", "pack_path"), &IdeamAssetPicker::mount_resource_pack);

    ClassDB::bind_method(D_METHOD("_on_source_list_selected", "index"), &IdeamAssetPicker::_on_source_list_selected);
    ClassDB::bind_method(D_METHOD("_on_search_text_changed", "text"), &IdeamAssetPicker::_on_search_text_changed);
    ClassDB::bind_method(D_METHOD("_on_view_toggle_pressed"), &IdeamAssetPicker::_on_view_toggle_pressed);
    ClassDB::bind_method(D_METHOD("_on_up_dir_pressed"), &IdeamAssetPicker::_on_up_dir_pressed);
    ClassDB::bind_method(D_METHOD("_on_folder_tree_selected"), &IdeamAssetPicker::_on_folder_tree_selected);
    ClassDB::bind_method(D_METHOD("_on_quick_item_selected", "index"), &IdeamAssetPicker::_on_quick_item_selected);
    ClassDB::bind_method(D_METHOD("_on_quick_item_activated", "index"), &IdeamAssetPicker::_on_quick_item_activated);
    ClassDB::bind_method(D_METHOD("_on_quick_multi_selected", "index", "selected"), &IdeamAssetPicker::_on_quick_multi_selected);
    ClassDB::bind_method(D_METHOD("_on_browser_item_selected", "index"), &IdeamAssetPicker::_on_browser_item_selected);
    ClassDB::bind_method(D_METHOD("_on_browser_item_activated", "index"), &IdeamAssetPicker::_on_browser_item_activated);
    ClassDB::bind_method(D_METHOD("_on_browser_multi_selected", "index", "selected"), &IdeamAssetPicker::_on_browser_multi_selected);
    ClassDB::bind_method(D_METHOD("_on_mount_pack_pressed"), &IdeamAssetPicker::_on_mount_pack_pressed);
    ClassDB::bind_method(D_METHOD("_on_pack_file_selected", "path"), &IdeamAssetPicker::_on_pack_file_selected);
    ClassDB::bind_method(D_METHOD("_on_external_file_selected", "path"), &IdeamAssetPicker::_on_external_file_selected);
    ClassDB::bind_method(D_METHOD("_on_external_files_selected", "paths"), &IdeamAssetPicker::_on_external_files_selected);
    ClassDB::bind_method(D_METHOD("_on_external_dir_selected", "dir"), &IdeamAssetPicker::_on_external_dir_selected);
    ClassDB::bind_method(D_METHOD("_on_save_filename_changed", "text"), &IdeamAssetPicker::_on_save_filename_changed);
    ClassDB::bind_method(D_METHOD("_on_save_filename_submitted", "text"), &IdeamAssetPicker::_on_save_filename_submitted);
    ClassDB::bind_method(D_METHOD("_on_dialog_confirmed"), &IdeamAssetPicker::_on_dialog_confirmed);
    ClassDB::bind_method(D_METHOD("_on_dialog_canceled"), &IdeamAssetPicker::_on_dialog_canceled);
}

void IdeamAssetPicker::_ready() {
    _ensure_ui_built();
}

void IdeamAssetPicker::_ensure_ui_built() {
    if (ui_built_) {
        return;
    }
    ui_built_ = true;

    set_title("Select Asset");
    set_min_size(Vector2i(860, 560));
    set_size(Vector2i(900, 600));
    set_wrap_controls(true);
    set_ok_button_text("Select");
    set_cancel_button_text("Cancel");
    configure_non_transient_dialog(this);

    _build_ui();
    _connect_signals();
}

void IdeamAssetPicker::_build_ui() {
    main_split_ = memnew(HSplitContainer);
    main_split_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    main_split_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    add_child(main_split_);

    // Left sidebar: sources & pack mounter
    sidebar_vbox_ = memnew(VBoxContainer);
    sidebar_vbox_->set_custom_minimum_size(Vector2(200.0f, 0.0f));
    sidebar_vbox_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    main_split_->add_child(sidebar_vbox_);

    auto *sources_lbl = memnew(Label);
    sources_lbl->set_text("Sources");
    sidebar_vbox_->add_child(sources_lbl);

    source_list_ = memnew(ItemList);
    source_list_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    source_list_->set_select_mode(ItemList::SELECT_SINGLE);
    sidebar_vbox_->add_child(source_list_);

    sidebar_vbox_->add_child(memnew(HSeparator));

    mount_pack_btn_ = memnew(Button);
    mount_pack_btn_->set_text("Mount Pack (.pck/.zip)...");
    sidebar_vbox_->add_child(mount_pack_btn_);

    // Right pane: filter bar, mode content, preview footer
    content_vbox_ = memnew(VBoxContainer);
    content_vbox_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    content_vbox_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    main_split_->add_child(content_vbox_);

    filter_bar_ = memnew(HBoxContainer);
    filter_bar_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    content_vbox_->add_child(filter_bar_);

    search_input_ = memnew(LineEdit);
    search_input_->set_placeholder("Filter by name or path...");
    search_input_->set_clear_button_enabled(true);
    search_input_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    filter_bar_->add_child(search_input_);

    view_toggle_btn_ = memnew(Button);
    view_toggle_btn_->set_text("Folders");
    view_toggle_btn_->set_tooltip_text("Toggle between Quick Load and Folder Browser views");
    filter_bar_->add_child(view_toggle_btn_);

    filter_badge_lbl_ = memnew(Label);
    filter_badge_lbl_->set_text("All");
    filter_badge_lbl_->set_modulate(Color(0.65f, 0.85f, 1.0f));
    filter_bar_->add_child(filter_badge_lbl_);

    // Quick-Load mode container
    quick_load_box_ = memnew(VBoxContainer);
    quick_load_box_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    quick_load_box_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    content_vbox_->add_child(quick_load_box_);

    quick_item_list_ = memnew(ItemList);
    quick_item_list_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    quick_item_list_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    quick_load_box_->add_child(quick_item_list_);

    // File Browser mode container
    browser_box_ = memnew(VBoxContainer);
    browser_box_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    browser_box_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    browser_box_->set_visible(false);
    content_vbox_->add_child(browser_box_);

    breadcrumb_bar_ = memnew(HBoxContainer);
    breadcrumb_bar_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    browser_box_->add_child(breadcrumb_bar_);

    up_dir_btn_ = memnew(Button);
    up_dir_btn_->set_text("Up");
    breadcrumb_bar_->add_child(up_dir_btn_);

    current_dir_lbl_ = memnew(Label);
    current_dir_lbl_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    current_dir_lbl_->set_text("res://");
    breadcrumb_bar_->add_child(current_dir_lbl_);

    browser_split_ = memnew(HSplitContainer);
    browser_split_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    browser_split_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    browser_box_->add_child(browser_split_);

    folder_tree_ = memnew(Tree);
    folder_tree_->set_custom_minimum_size(Vector2(200.0f, 0.0f));
    folder_tree_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    folder_tree_->set_hide_root(false);
    browser_split_->add_child(folder_tree_);

    browser_item_list_ = memnew(ItemList);
    browser_item_list_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    browser_item_list_->set_v_size_flags(Control::SIZE_EXPAND_FILL);
    browser_split_->add_child(browser_item_list_);

    // Save-File name bar (shown only in SELECT_SAVE_FILE mode)
    save_name_bar_ = memnew(HBoxContainer);
    save_name_bar_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    save_name_bar_->set_visible(false);
    content_vbox_->add_child(save_name_bar_);

    auto *save_lbl = memnew(Label);
    save_lbl->set_text("File Name:");
    save_name_bar_->add_child(save_lbl);

    save_filename_edit_ = memnew(LineEdit);
    save_filename_edit_->set_placeholder("Enter file name...");
    save_filename_edit_->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    save_name_bar_->add_child(save_filename_edit_);

    save_extension_lbl_ = memnew(Label);
    save_extension_lbl_->set_modulate(Color(0.55f, 0.85f, 1.0f));
    save_name_bar_->add_child(save_extension_lbl_);

    // Preview footer
    detail_panel_ = memnew(PanelContainer);
    detail_panel_->set_custom_minimum_size(Vector2(0.0f, 72.0f));
    content_vbox_->add_child(detail_panel_);

    auto *detail_hbox = memnew(HBoxContainer);
    detail_hbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    detail_panel_->add_child(detail_hbox);

    preview_rect_ = memnew(TextureRect);
    preview_rect_->set_custom_minimum_size(Vector2(64.0f, 64.0f));
    preview_rect_->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
    preview_rect_->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
    preview_rect_->set_visible(false);
    detail_hbox->add_child(preview_rect_);

    auto *meta_vbox = memnew(VBoxContainer);
    meta_vbox->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    meta_vbox->set_alignment(BoxContainer::ALIGNMENT_CENTER);
    detail_hbox->add_child(meta_vbox);

    selected_name_lbl_ = memnew(Label);
    selected_name_lbl_->set_text("No selection");
    meta_vbox->add_child(selected_name_lbl_);

    selected_path_lbl_ = memnew(Label);
    selected_path_lbl_->set_text("Path: -");
    selected_path_lbl_->set_modulate(Color(0.72f, 0.75f, 0.80f));
    meta_vbox->add_child(selected_path_lbl_);

    selected_meta_lbl_ = memnew(Label);
    selected_meta_lbl_->set_text("Type: -");
    selected_meta_lbl_->set_modulate(Color(0.55f, 0.78f, 1.0f));
    meta_vbox->add_child(selected_meta_lbl_);

    // Delegated child FileDialogs (non-transient)
    pack_file_dialog_ = memnew(FileDialog);
    pack_file_dialog_->set_title("Mount Godot Resource Pack");
    pack_file_dialog_->set_file_mode(FileDialog::FILE_MODE_OPEN_FILE);
    pack_file_dialog_->set_access(FileDialog::ACCESS_FILESYSTEM);
    pack_file_dialog_->add_filter("*.pck", "Godot Resource Pack (*.pck)");
    pack_file_dialog_->add_filter("*.zip", "ZIP Resource Pack (*.zip)");
    configure_non_transient_dialog(pack_file_dialog_);
    add_child(pack_file_dialog_);

    external_file_dialog_ = memnew(FileDialog);
    external_file_dialog_->set_title("Select External OS File");
    external_file_dialog_->set_access(FileDialog::ACCESS_FILESYSTEM);
    configure_non_transient_dialog(external_file_dialog_);
    add_child(external_file_dialog_);
}

void IdeamAssetPicker::_connect_signals() {
    source_list_->connect("item_selected", Callable(this, "_on_source_list_selected"));
    search_input_->connect("text_changed", Callable(this, "_on_search_text_changed"));
    view_toggle_btn_->connect("pressed", Callable(this, "_on_view_toggle_pressed"));
    up_dir_btn_->connect("pressed", Callable(this, "_on_up_dir_pressed"));
    folder_tree_->connect("item_selected", Callable(this, "_on_folder_tree_selected"));

    quick_item_list_->connect("item_selected", Callable(this, "_on_quick_item_selected"));
    quick_item_list_->connect("item_activated", Callable(this, "_on_quick_item_activated"));
    quick_item_list_->connect("multi_selected", Callable(this, "_on_quick_multi_selected"));

    browser_item_list_->connect("item_selected", Callable(this, "_on_browser_item_selected"));
    browser_item_list_->connect("item_activated", Callable(this, "_on_browser_item_activated"));
    browser_item_list_->connect("multi_selected", Callable(this, "_on_browser_multi_selected"));

    mount_pack_btn_->connect("pressed", Callable(this, "_on_mount_pack_pressed"));
    pack_file_dialog_->connect("file_selected", Callable(this, "_on_pack_file_selected"));
    external_file_dialog_->connect("file_selected", Callable(this, "_on_external_file_selected"));
    external_file_dialog_->connect("files_selected", Callable(this, "_on_external_files_selected"));
    external_file_dialog_->connect("dir_selected", Callable(this, "_on_external_dir_selected"));
    save_filename_edit_->connect("text_changed", Callable(this, "_on_save_filename_changed"));
    save_filename_edit_->connect("text_submitted", Callable(this, "_on_save_filename_submitted"));

    connect("confirmed", Callable(this, "_on_dialog_confirmed"));
    connect("canceled", Callable(this, "_on_dialog_canceled"));
}

void IdeamAssetPicker::set_selection_mode(SelectionMode p_mode) {
    selection_mode_ = p_mode;
    if (ui_built_) {
        _sync_filter_badge_and_controls();
    }
}

void IdeamAssetPicker::set_preview_mode(PreviewMode p_mode) {
    preview_mode_ = p_mode;
    if (ui_built_) {
        _sync_filter_badge_and_controls();
    }
}

void IdeamAssetPicker::set_view_style(ViewStyle p_style) {
    view_style_ = p_style;
    if (ui_built_) {
        _refresh_active_view();
    }
}

void IdeamAssetPicker::set_enabled_sources(BitField<SourceFlag> p_sources) {
    enabled_sources_ = p_sources;
    if (ui_built_) {
        _rebuild_source_list();
    }
}

void IdeamAssetPicker::set_default_source(SourceKind p_source) {
    default_source_ = p_source;
}

void IdeamAssetPicker::set_allowed_resource_classes(const PackedStringArray &p_classes) {
    allowed_resource_classes_.clear();
    for (int64_t i = 0; i < p_classes.size(); ++i) {
        const String cls = p_classes[i].strip_edges();
        if (!cls.is_empty() && !allowed_resource_classes_.has(cls)) {
            allowed_resource_classes_.push_back(cls);
        }
    }
    if (ui_built_) {
        _sync_filter_badge_and_controls();
    }
}

void IdeamAssetPicker::set_allowed_extensions(const PackedStringArray &p_extensions) {
    allowed_extensions_.clear();
    for (int64_t i = 0; i < p_extensions.size(); ++i) {
        const String norm = normalize_ext_token(p_extensions[i]);
        if (!norm.is_empty() && !allowed_extensions_.has(norm)) {
            allowed_extensions_.push_back(norm);
        }
    }
    if (ui_built_) {
        _sync_filter_badge_and_controls();
    }
}

void IdeamAssetPicker::set_allow_subclasses(bool p_allow) {
    allow_subclasses_ = p_allow;
}

void IdeamAssetPicker::set_root_directory(const String &p_root) {
    root_directory_ = normalize_dir_path(p_root);
}

void IdeamAssetPicker::set_max_preview_image_bytes(int64_t p_bytes) {
    max_preview_image_bytes_ = std::max<int64_t>(0, p_bytes);
}

void IdeamAssetPicker::set_save_default_filename(const String &p_name) {
    save_default_filename_ = p_name.strip_edges().is_empty() ? String("untitled") : p_name.strip_edges();
}

void IdeamAssetPicker::set_save_default_extension(const String &p_ext) {
    String norm = p_ext.strip_edges().to_lower();
    if (!norm.is_empty() && !norm.begins_with(".")) {
        norm = String(".") + norm;
    }
    save_default_extension_ = norm;
    if (ui_built_) {
        _sync_filter_badge_and_controls();
    }
}

void IdeamAssetPicker::set_save_extension_hint(const String &p_hint) {
    save_extension_hint_ = p_hint;
    if (ui_built_) {
        _sync_filter_badge_and_controls();
    }
}

void IdeamAssetPicker::configure_for_save_file(
        const String &p_default_filename,
        const String &p_default_extension,
        const String &p_extension_hint,
        const StringName &p_context_tag,
        const String &p_start_directory) {
    _ensure_ui_built();
    selection_mode_ = SELECT_SAVE_FILE;
    view_style_ = VIEW_FILE_BROWSER;
    preview_mode_ = PREVIEW_METADATA_ONLY;
    context_tag_ = p_context_tag;
    set_save_default_filename(p_default_filename);
    set_save_default_extension(p_default_extension);
    save_extension_hint_ = p_extension_hint;

    allowed_resource_classes_.clear();
    allowed_extensions_.clear();
    if (!save_default_extension_.is_empty()) {
        allowed_extensions_.push_back(normalize_ext_token(save_default_extension_));
    } else if (save_extension_hint_.to_lower().contains(".png")) {
        allowed_extensions_.push_back("png");
    }

    enabled_sources_ = SOURCE_PROJECT_RES | SOURCE_USER_DATA | SOURCE_EXTERNAL_OS;
    const String start_norm = normalize_dir_path(p_start_directory);
    root_directory_ = start_norm;
    const bool in_editor = Engine::get_singleton() && Engine::get_singleton()->is_editor_hint();
    if (in_editor && start_norm.begins_with("res://")) {
        default_source_ = SOURCE_KIND_PROJECT_RES;
    } else if (start_norm.begins_with("user://")) {
        default_source_ = SOURCE_KIND_USER_DATA;
    } else {
        default_source_ = SOURCE_KIND_USER_DATA;
        root_directory_ = "user://";
    }

    set_title("Save File");
    _sync_filter_badge_and_controls();
}

String IdeamAssetPicker::resolve_save_path(const String &p_directory, const String &p_raw_name) const {
    String name = p_raw_name.strip_edges().replace("\\", "/");
    while (name.begins_with("/")) {
        name = name.substr(1);
    }
    if (name.is_empty()) {
        name = save_default_filename_.is_empty() ? String("untitled") : save_default_filename_;
    }

    if (!save_default_extension_.is_empty()) {
        String norm_ext = save_default_extension_.strip_edges().to_lower();
        if (!norm_ext.begins_with(".")) {
            norm_ext = String(".") + norm_ext;
        }
        if (!name.to_lower().ends_with(norm_ext)) {
            name += norm_ext;
        }
    } else if (save_extension_hint_.to_lower().contains(".png") && name.to_lower().ends_with(".png")) {
        name = name.substr(0, name.length() - 4);
    }

    return normalize_dir_path(p_directory).path_join(name);
}

void IdeamAssetPicker::configure_for_resource_type(const StringName &p_resource_class, const StringName &p_context_tag) {
    _ensure_ui_built();
    context_tag_ = p_context_tag;
    allowed_resource_classes_.clear();
    allowed_extensions_.clear();

    const String cls_str(p_resource_class);
    if (!cls_str.is_empty()) {
        allowed_resource_classes_.push_back(cls_str);
        if (cls_str == "Image" || cls_str == "Texture2D") {
            const char *exts[] = { "png", "jpg", "jpeg", "webp", "svg", "hdr", "exr", "tga", "bmp" };
            for (const char *ext : exts) {
                allowed_extensions_.push_back(ext);
            }
            preview_mode_ = PREVIEW_CHEAP_THUMBNAILS;
        } else {
            preview_mode_ = PREVIEW_METADATA_ONLY;
        }
        set_title(String("Select ") + cls_str);
    } else {
        preview_mode_ = PREVIEW_METADATA_ONLY;
        set_title("Select Asset");
    }

    _sync_filter_badge_and_controls();
}

void IdeamAssetPicker::open_picker() {
    _ensure_ui_built();

    current_search_query_ = String();
    search_input_->set_text(String());
    browser_view_override_ = false;
    active_source_ = _resolve_initial_source();
    current_folder_ = _active_root_prefix();

    _rebuild_source_list();
    _sync_filter_badge_and_controls();
    _clear_preview();
    _scan_active_source();
    _refresh_active_view();

    if (selection_mode_ == SELECT_SAVE_FILE && save_filename_edit_) {
        save_filename_edit_->set_text(save_default_filename_);
        _update_save_preview();
    }

    popup_centered();
    if (selection_mode_ == SELECT_SAVE_FILE && save_filename_edit_) {
        save_filename_edit_->grab_focus();
        save_filename_edit_->select_all();
    } else if (!_is_using_browser_view()) {
        search_input_->grab_focus();
    }
}

void IdeamAssetPicker::refresh_sources() {
    if (!ui_built_) {
        return;
    }
    _scan_active_source();
    _refresh_active_view();
}

bool IdeamAssetPicker::mount_resource_pack(const String &p_pack_path) {
    if (p_pack_path.is_empty()) {
        return false;
    }

    std::unordered_set<std::string> before_paths;
    collect_res_file_set("res://", before_paths);

    const bool ok = ProjectSettings::get_singleton()->load_resource_pack(p_pack_path, false);
    if (!ok) {
        UtilityFunctions::printerr(vformat("[IdeamAssetPicker] Failed to load resource pack: %s", p_pack_path));
        return false;
    }

    if (!mounted_pack_paths_.has(p_pack_path)) {
        mounted_pack_paths_.push_back(p_pack_path);
    }

    PackedStringArray introduced;
    std::unordered_set<std::string> after_paths;
    collect_res_file_set("res://", after_paths);
    for (const auto &p : after_paths) {
        if (before_paths.find(p) == before_paths.end()) {
            introduced.push_back(String::utf8(p.c_str()));
        }
    }

    // Fallback for .zip packs whose entries already existed or shadowed project paths
    if (introduced.is_empty() && p_pack_path.to_lower().ends_with(".zip")) {
        Ref<ZIPReader> reader;
        reader.instantiate();
        if (reader->open(p_pack_path) == OK) {
            const PackedStringArray zip_files = reader->get_files();
            for (int64_t i = 0; i < zip_files.size(); ++i) {
                const String rel = zip_files[i];
                if (!rel.ends_with("/")) {
                    introduced.push_back(String("res://").path_join(rel));
                }
            }
            reader->close();
        }
    }

    pack_introduced_paths_[p_pack_path.utf8().get_data()] = introduced;

    if (ui_built_ && active_source_ == SOURCE_KIND_MOUNTED_PACK) {
        refresh_sources();
    }
    return true;
}

bool IdeamAssetPicker::_is_source_enabled(SourceKind p_source) const {
    const uint32_t mask = static_cast<uint32_t>(static_cast<int64_t>(enabled_sources_));
    switch (p_source) {
        case SOURCE_KIND_PROJECT_RES:
            return (mask & SOURCE_PROJECT_RES) != 0u;
        case SOURCE_KIND_MOUNTED_PACK:
            return (mask & SOURCE_MOUNTED_PACKS) != 0u;
        case SOURCE_KIND_LIVE_INSTANCE:
            return (mask & SOURCE_LIVE_INSTANCES) != 0u;
        case SOURCE_KIND_USER_DATA:
            return (mask & SOURCE_USER_DATA) != 0u;
        case SOURCE_KIND_EXTERNAL_OS:
            return (mask & SOURCE_EXTERNAL_OS) != 0u;
    }
    return false;
}

IdeamAssetPicker::SourceKind IdeamAssetPicker::_resolve_initial_source() const {
    if (_is_source_enabled(default_source_) && default_source_ != SOURCE_KIND_EXTERNAL_OS) {
        return default_source_;
    }
    const SourceKind order[] = {
        SOURCE_KIND_PROJECT_RES,
        SOURCE_KIND_LIVE_INSTANCE,
        SOURCE_KIND_MOUNTED_PACK,
        SOURCE_KIND_USER_DATA,
        SOURCE_KIND_EXTERNAL_OS
    };
    for (SourceKind src : order) {
        if (_is_source_enabled(src)) {
            return src;
        }
    }
    return SOURCE_KIND_PROJECT_RES;
}

bool IdeamAssetPicker::_is_using_browser_view() const {
    if (selection_mode_ == SELECT_DIRECTORY || selection_mode_ == SELECT_SAVE_FILE) {
        return true;
    }
    if (active_source_ == SOURCE_KIND_LIVE_INSTANCE) {
        return false;
    }
    if (view_style_ == VIEW_QUICK_LOAD) {
        return false;
    }
    if (view_style_ == VIEW_FILE_BROWSER) {
        return true;
    }
    // VIEW_AUTO
    if (browser_view_override_) {
        return true;
    }
    return active_source_ == SOURCE_KIND_USER_DATA;
}

String IdeamAssetPicker::_active_root_prefix() const {
    if (active_source_ == SOURCE_KIND_USER_DATA) {
        return root_directory_.begins_with("user://") ? root_directory_ : String("user://");
    }
    return root_directory_.begins_with("res://") ? root_directory_ : String("res://");
}

void IdeamAssetPicker::_rebuild_source_list() {
    if (!source_list_) {
        return;
    }
    source_list_->clear();

    struct SourceEntry {
        SourceKind kind;
        const char *label;
    };
    const SourceEntry entries[] = {
        { SOURCE_KIND_PROJECT_RES, "Project (res://)" },
        { SOURCE_KIND_MOUNTED_PACK, "Mounted Packs" },
        { SOURCE_KIND_LIVE_INSTANCE, "Live Instances" },
        { SOURCE_KIND_USER_DATA, "User Data (user://)" },
        { SOURCE_KIND_EXTERNAL_OS, "External OS File..." }
    };

    int selected_row = -1;
    for (const auto &entry : entries) {
        if (!_is_source_enabled(entry.kind)) {
            continue;
        }
        const int idx = source_list_->add_item(entry.label);
        source_list_->set_item_metadata(idx, static_cast<int32_t>(entry.kind));
        if (entry.kind == active_source_) {
            selected_row = idx;
        }
    }

    if (selected_row >= 0) {
        source_list_->select(selected_row);
    }

    if (mount_pack_btn_) {
        mount_pack_btn_->set_visible(_is_source_enabled(SOURCE_KIND_MOUNTED_PACK));
    }
}

void IdeamAssetPicker::_sync_filter_badge_and_controls() {
    const ItemList::SelectMode list_mode = (selection_mode_ == SELECT_MULTI_ASSET)
            ? ItemList::SELECT_MULTI
            : ItemList::SELECT_SINGLE;
    if (quick_item_list_) {
        quick_item_list_->set_select_mode(list_mode);
    }
    if (browser_item_list_) {
        browser_item_list_->set_select_mode(list_mode);
    }
    if (detail_panel_) {
        detail_panel_->set_visible(preview_mode_ != PREVIEW_NONE);
    }
    if (preview_rect_) {
        preview_rect_->set_visible(preview_mode_ >= PREVIEW_CHEAP_THUMBNAILS);
    }

    if (filter_badge_lbl_) {
        PackedStringArray parts;
        if (selection_mode_ == SELECT_DIRECTORY) {
            parts.push_back("Directories");
        } else if (selection_mode_ == SELECT_SAVE_FILE) {
            const String hint = save_extension_hint_.is_empty() ? save_default_extension_ : save_extension_hint_;
            parts.push_back(hint.is_empty() ? String("Save File") : (String("Save ") + hint));
        } else {
            for (int64_t i = 0; i < allowed_resource_classes_.size(); ++i) {
                parts.push_back(allowed_resource_classes_[i]);
            }
            for (int64_t i = 0; i < allowed_extensions_.size(); ++i) {
                parts.push_back(String("*.") + allowed_extensions_[i]);
            }
        }
        filter_badge_lbl_->set_text(parts.is_empty() ? String("All Assets") : String(", ").join(parts));
    }

    if (save_name_bar_) {
        save_name_bar_->set_visible(selection_mode_ == SELECT_SAVE_FILE);
    }
    if (save_extension_lbl_) {
        const String hint = save_extension_hint_.is_empty() ? save_default_extension_ : save_extension_hint_;
        save_extension_lbl_->set_text(hint);
        save_extension_lbl_->set_visible(!hint.is_empty());
    }
    set_ok_button_text(selection_mode_ == SELECT_SAVE_FILE ? "Save" : "Select");

    if (view_toggle_btn_) {
        const bool can_toggle = (selection_mode_ != SELECT_DIRECTORY) &&
                (selection_mode_ != SELECT_SAVE_FILE) &&
                (view_style_ == VIEW_AUTO) &&
                (active_source_ == SOURCE_KIND_PROJECT_RES || active_source_ == SOURCE_KIND_USER_DATA);
        view_toggle_btn_->set_visible(can_toggle);
        view_toggle_btn_->set_text(_is_using_browser_view() ? "Quick Load" : "Folders");
    }
}

void IdeamAssetPicker::_scan_active_source() {
    cached_entries_.clear();
    switch (active_source_) {
        case SOURCE_KIND_PROJECT_RES:
            _scan_project_res(cached_entries_);
            break;
        case SOURCE_KIND_USER_DATA:
            _scan_dir_recursive(_active_root_prefix(), SOURCE_KIND_USER_DATA, cached_entries_);
            break;
        case SOURCE_KIND_LIVE_INSTANCE:
            _scan_live_instances(cached_entries_);
            break;
        case SOURCE_KIND_MOUNTED_PACK:
            _scan_mounted_packs(cached_entries_);
            break;
        case SOURCE_KIND_EXTERNAL_OS:
            break;
    }

    std::sort(cached_entries_.begin(), cached_entries_.end(), [](const IndexedEntry &a, const IndexedEntry &b) {
        if (a.is_dir != b.is_dir) {
            return a.is_dir > b.is_dir;
        }
        return a.path < b.path;
    });
}

void IdeamAssetPicker::_scan_project_res(std::vector<IndexedEntry> &r_out) const {
    const String prefix = _active_root_prefix();
#ifdef TOOLS_ENABLED
    if (Engine::get_singleton()->is_editor_hint()) {
        if (EditorInterface *ei = EditorInterface::get_singleton()) {
            if (EditorFileSystem *efs = ei->get_resource_filesystem()) {
                if (EditorFileSystemDirectory *root = efs->get_filesystem()) {
                    _scan_editor_fs_dir(root, prefix, r_out);
                    return;
                }
            }
        }
    }
#endif
    _scan_dir_recursive(prefix, SOURCE_KIND_PROJECT_RES, r_out);
}

#ifdef TOOLS_ENABLED
void IdeamAssetPicker::_scan_editor_fs_dir(
        EditorFileSystemDirectory *p_dir,
        const String &p_prefix,
        std::vector<IndexedEntry> &r_out) const {
    if (!p_dir) {
        return;
    }

    const String dir_path = normalize_dir_path(p_dir->get_path());
    if (p_prefix != "res://" && !dir_path.is_empty() && !dir_path.begins_with(p_prefix) && !p_prefix.begins_with(dir_path)) {
        return;
    }

    if ((selection_mode_ == SELECT_DIRECTORY || selection_mode_ == SELECT_SAVE_FILE) && !dir_path.is_empty() && dir_path.begins_with(p_prefix)) {
        IndexedEntry dir_entry;
        dir_entry.path = dir_path;
        dir_entry.display_name = dir_path == "res://" ? String("res://") : dir_path.get_file();
        dir_entry.resource_class = "Directory";
        dir_entry.source = SOURCE_KIND_PROJECT_RES;
        dir_entry.is_dir = true;
        r_out.push_back(std::move(dir_entry));
    }

    const int file_count = p_dir->get_file_count();
    for (int i = 0; i < file_count; ++i) {
        const String file_path = p_dir->get_file_path(i);
        if (!file_path.begins_with(p_prefix)) {
            continue;
        }
        const String ext = file_path.get_extension().to_lower();
        if (is_internal_ignored_ext(ext)) {
            continue;
        }

        IndexedEntry entry;
        entry.path = file_path;
        entry.display_name = file_path.get_file();
        entry.resource_class = String(p_dir->get_file_type(i));
        entry.source = SOURCE_KIND_PROJECT_RES;
        entry.is_dir = false;
        r_out.push_back(std::move(entry));
    }

    const int sub_count = p_dir->get_subdir_count();
    for (int i = 0; i < sub_count; ++i) {
        _scan_editor_fs_dir(p_dir->get_subdir(i), p_prefix, r_out);
    }
}
#endif

void IdeamAssetPicker::_scan_dir_recursive(
        const String &p_dir_path,
        SourceKind p_source,
        std::vector<IndexedEntry> &r_out) const {
    const String norm_dir = normalize_dir_path(p_dir_path);
    if (selection_mode_ == SELECT_DIRECTORY || selection_mode_ == SELECT_SAVE_FILE) {
        IndexedEntry dir_entry;
        dir_entry.path = norm_dir;
        dir_entry.display_name = (norm_dir == "res://" || norm_dir == "user://") ? norm_dir : norm_dir.get_file();
        dir_entry.resource_class = "Directory";
        dir_entry.source = p_source;
        dir_entry.is_dir = true;
        r_out.push_back(std::move(dir_entry));
    }

    Ref<DirAccess> dir = DirAccess::open(norm_dir);
    if (dir.is_null()) {
        return;
    }

    dir->list_dir_begin();
    String entry_name = dir->get_next();
    while (!entry_name.is_empty()) {
        if (dir->current_is_dir()) {
            if (!entry_name.begins_with(".")) {
                _scan_dir_recursive(norm_dir.path_join(entry_name), p_source, r_out);
            }
        } else {
            String full_path = norm_dir.path_join(entry_name);
            if (full_path.ends_with(".remap")) {
                full_path = full_path.trim_suffix(".remap");
            }
            const String ext = full_path.get_extension().to_lower();
            if (!is_internal_ignored_ext(ext)) {
                IndexedEntry item;
                item.path = full_path;
                item.display_name = full_path.get_file();
                item.resource_class = _detect_resource_class(full_path);
                item.source = p_source;
                item.is_dir = false;
                r_out.push_back(std::move(item));
            }
        }
        entry_name = dir->get_next();
    }
    dir->list_dir_end();
}

void IdeamAssetPicker::_scan_live_instances(std::vector<IndexedEntry> &r_out) const {
    const TypedArray<Resource> live = IdeamResourceRegistry::list_live_resources();
    for (int64_t i = 0; i < live.size(); ++i) {
        Ref<Resource> res = live[i];
        if (res.is_null()) {
            continue;
        }
        const uint64_t sid = IdeamResourceRegistry::register_resource(res);
        IndexedEntry entry;
        entry.path = res->get_path();
        entry.display_name = extract_live_preview_name(res);
        entry.resource_class = res->get_class();
        entry.source = SOURCE_KIND_LIVE_INSTANCE;
        entry.stable_id = sid;
        entry.is_dir = false;
        r_out.push_back(std::move(entry));
    }
}

void IdeamAssetPicker::_scan_mounted_packs(std::vector<IndexedEntry> &r_out) const {
    std::unordered_set<std::string> seen;
    for (int64_t p = 0; p < mounted_pack_paths_.size(); ++p) {
        const auto it = pack_introduced_paths_.find(mounted_pack_paths_[p].utf8().get_data());
        if (it == pack_introduced_paths_.end()) {
            continue;
        }
        const PackedStringArray &paths = it->second;
        for (int64_t i = 0; i < paths.size(); ++i) {
            const String path = paths[i];
            const std::string key = path.utf8().get_data();
            if (!seen.insert(key).second) {
                continue;
            }
            const String ext = path.get_extension().to_lower();
            if (is_internal_ignored_ext(ext)) {
                continue;
            }
            IndexedEntry entry;
            entry.path = path;
            entry.display_name = path.get_file();
            entry.resource_class = _detect_resource_class(path);
            entry.source = SOURCE_KIND_MOUNTED_PACK;
            entry.is_dir = false;
            r_out.push_back(std::move(entry));
        }
    }
}

String IdeamAssetPicker::_detect_resource_class(const String &p_path) const {
    const String ext = p_path.get_extension().to_lower();
    if (ext == "tres") {
        const String header_cls = peek_tres_script_class(p_path);
        return header_cls.is_empty() ? String("Resource") : header_cls;
    }
    if (ext == "tscn" || ext == "scn") {
        return String("PackedScene");
    }
    if (ext == "res") {
        return String("Resource");
    }
    return String();
}

bool IdeamAssetPicker::_matches_class_filter(const String &p_detected_class) const {
    if (allowed_resource_classes_.is_empty()) {
        return true;
    }
    if (p_detected_class.is_empty()) {
        return false;
    }
    ClassDBSingleton *cdb = ClassDBSingleton::get_singleton();
    for (int64_t i = 0; i < allowed_resource_classes_.size(); ++i) {
        const String &expected = allowed_resource_classes_[i];
        if (p_detected_class == expected) {
            return true;
        }
        if (allow_subclasses_ && cdb && cdb->class_exists(p_detected_class) &&
                cdb->is_parent_class(p_detected_class, expected)) {
            return true;
        }
    }
    return false;
}

bool IdeamAssetPicker::_matches_entry_filters(const IndexedEntry &p_entry) const {
    if (selection_mode_ == SELECT_DIRECTORY) {
        return p_entry.is_dir;
    }
    if (selection_mode_ == SELECT_SAVE_FILE) {
        if (p_entry.is_dir) {
            return true;
        }
        if (allowed_extensions_.is_empty()) {
            return true;
        }
        const String ext = p_entry.path.get_extension().to_lower();
        return !ext.is_empty() && allowed_extensions_.has(ext);
    }
    if (p_entry.is_dir) {
        return false;
    }

    if (allowed_resource_classes_.is_empty() && allowed_extensions_.is_empty()) {
        return true;
    }

    const String ext = p_entry.path.get_extension().to_lower();
    if (!allowed_extensions_.is_empty() && !ext.is_empty() && allowed_extensions_.has(ext)) {
        return true;
    }

    if (!allowed_resource_classes_.is_empty()) {
        if (_matches_class_filter(p_entry.resource_class)) {
            return true;
        }
        if (!ext.is_empty() && !is_godot_text_or_bin_resource_ext(ext)) {
            if (ResourceLoader *loader = ResourceLoader::get_singleton()) {
                for (int64_t i = 0; i < allowed_resource_classes_.size(); ++i) {
                    const PackedStringArray recognized =
                            loader->get_recognized_extensions_for_type(allowed_resource_classes_[i]);
                    if (recognized.has(ext)) {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

void IdeamAssetPicker::_refresh_active_view() {
    _sync_filter_badge_and_controls();
    const bool use_browser = _is_using_browser_view();
    if (quick_load_box_) {
        quick_load_box_->set_visible(!use_browser);
    }
    if (browser_box_) {
        browser_box_->set_visible(use_browser);
    }

    if (use_browser) {
        _populate_browser_tree();
        _populate_browser_list();
    } else {
        _populate_quick_load_list();
    }
}

void IdeamAssetPicker::_populate_quick_load_list() {
    if (!quick_item_list_) {
        return;
    }
    quick_item_list_->clear();
    visible_quick_entries_.clear();

    const String query = current_search_query_.strip_edges().to_lower();
    for (const IndexedEntry &entry : cached_entries_) {
        if (!_matches_entry_filters(entry)) {
            continue;
        }
        if (!query.is_empty()) {
            const bool match_name = entry.display_name.to_lower().contains(query);
            const bool match_path = entry.path.to_lower().contains(query);
            const bool match_cls = entry.resource_class.to_lower().contains(query);
            if (!match_name && !match_path && !match_cls) {
                continue;
            }
        }

        String tag = entry.resource_class;
        if (tag.is_empty()) {
            const String ext = entry.path.get_extension().to_upper();
            tag = ext.is_empty() ? String("File") : ext;
        }

        String loc = entry.path;
        if (entry.source == SOURCE_KIND_LIVE_INSTANCE) {
            loc = String("#0x") + String::num_int64(static_cast<int64_t>(entry.stable_id), 16);
            if (!entry.path.is_empty()) {
                loc += String(" (") + entry.path + String(")");
            }
        }

        const String row_text = entry.display_name + String("  [") + tag + String("]  —  ") + loc;
        const int idx = quick_item_list_->add_item(row_text);
        quick_item_list_->set_item_tooltip(idx, entry.path.is_empty() ? entry.display_name : entry.path);
        visible_quick_entries_.push_back(entry);
    }
}

void IdeamAssetPicker::_populate_browser_tree() {
    if (!folder_tree_) {
        return;
    }
    folder_tree_->clear();

    const String root_prefix = _active_root_prefix();
    TreeItem *root = folder_tree_->create_item();
    root->set_text(0, root_prefix);
    root->set_metadata(0, root_prefix);
    root->set_collapsed(false);

    PackedStringArray dir_paths;
    for (const IndexedEntry &entry : cached_entries_) {
        String dir_path;
        if (entry.is_dir) {
            dir_path = normalize_dir_path(entry.path);
        } else if (!entry.path.is_empty()) {
            dir_path = normalize_dir_path(entry.path.get_base_dir());
        }
        if (!dir_path.is_empty() && dir_path != root_prefix && dir_path.begins_with(root_prefix)) {
            // Ensure intermediate parent directories are also present
            String cursor = dir_path;
            while (!cursor.is_empty() && cursor != root_prefix && cursor.begins_with(root_prefix)) {
                if (!dir_paths.has(cursor)) {
                    dir_paths.push_back(cursor);
                }
                const String parent = normalize_dir_path(cursor.get_base_dir());
                if (parent == cursor) {
                    break;
                }
                cursor = parent;
            }
        }
    }
    dir_paths.sort();
    _populate_browser_tree_branch(root, root_prefix, dir_paths);

    if (current_dir_lbl_) {
        current_dir_lbl_->set_text(current_folder_);
    }
}

void IdeamAssetPicker::_populate_browser_tree_branch(
        TreeItem *p_parent,
        const String &p_dir_path,
        const PackedStringArray &p_dirs) {
    for (int64_t i = 0; i < p_dirs.size(); ++i) {
        const String &candidate = p_dirs[i];
        if (normalize_dir_path(candidate.get_base_dir()) == p_dir_path && candidate != p_dir_path) {
            TreeItem *child = folder_tree_->create_item(p_parent);
            child->set_text(0, candidate.get_file());
            child->set_metadata(0, candidate);
            child->set_collapsed(true);
            if (candidate == current_folder_) {
                child->select(0);
            }
            _populate_browser_tree_branch(child, candidate, p_dirs);
        }
    }
    if (p_dir_path == current_folder_) {
        p_parent->select(0);
    }
}

void IdeamAssetPicker::_populate_browser_list() {
    if (!browser_item_list_) {
        return;
    }
    browser_item_list_->clear();
    visible_browser_entries_.clear();

    if (current_dir_lbl_) {
        current_dir_lbl_->set_text(current_folder_);
    }

    const String query = current_search_query_.strip_edges().to_lower();
    const String norm_cur = normalize_dir_path(current_folder_);

    for (const IndexedEntry &entry : cached_entries_) {
        if (!_matches_entry_filters(entry)) {
            continue;
        }
        if (entry.is_dir) {
            const String parent = normalize_dir_path(entry.path.get_base_dir());
            if (entry.path == norm_cur || parent != norm_cur) {
                continue;
            }
        } else {
            const String parent = normalize_dir_path(entry.path.get_base_dir());
            if (parent != norm_cur) {
                continue;
            }
        }

        if (!query.is_empty() && !entry.display_name.to_lower().contains(query)) {
            continue;
        }

        const String tag = entry.resource_class.is_empty()
                ? entry.path.get_extension().to_upper()
                : entry.resource_class;
        const String label = tag.is_empty()
                ? entry.display_name
                : (entry.display_name + String("  [") + tag + String("]"));
        const int idx = browser_item_list_->add_item(label);
        browser_item_list_->set_item_tooltip(idx, entry.path);
        visible_browser_entries_.push_back(entry);
    }
}

void IdeamAssetPicker::_clear_preview() {
    if (preview_rect_) {
        preview_rect_->set_texture(Ref<Texture2D>());
    }
    if (selection_mode_ == SELECT_SAVE_FILE) {
        _update_save_preview();
        return;
    }
    if (selected_name_lbl_) {
        selected_name_lbl_->set_text(selection_mode_ == SELECT_DIRECTORY ? current_folder_ : String("No selection"));
    }
    if (selected_path_lbl_) {
        selected_path_lbl_->set_text(selection_mode_ == SELECT_DIRECTORY ? (String("Directory: ") + current_folder_) : String("Path: -"));
    }
    if (selected_meta_lbl_) {
        selected_meta_lbl_->set_text("Type: -");
    }
}

void IdeamAssetPicker::_update_save_preview() {
    const String raw = save_filename_edit_ ? save_filename_edit_->get_text() : save_default_filename_;
    const String resolved = resolve_save_path(current_folder_, raw);
    if (selected_name_lbl_) {
        selected_name_lbl_->set_text(resolved.get_file());
    }
    if (selected_path_lbl_) {
        const String suffix = (save_default_extension_.is_empty() && !save_extension_hint_.is_empty())
                ? save_extension_hint_
                : String();
        selected_path_lbl_->set_text(String("Target: ") + resolved + suffix);
    }
    if (selected_meta_lbl_) {
        if (!save_default_extension_.is_empty() && FileAccess::file_exists(resolved)) {
            selected_meta_lbl_->set_text("File already exists (will overwrite)");
        } else {
            const String hint = save_extension_hint_.is_empty() ? save_default_extension_ : save_extension_hint_;
            selected_meta_lbl_->set_text(hint.is_empty() ? String("Ready to save") : (String("Format: ") + hint));
        }
    }
}

void IdeamAssetPicker::_update_preview_for_entry(const IndexedEntry *p_entry) {
    if (!p_entry || preview_mode_ == PREVIEW_NONE) {
        _clear_preview();
        return;
    }

    if (selected_name_lbl_) {
        selected_name_lbl_->set_text(p_entry->display_name);
    }
    if (selected_path_lbl_) {
        const String path_text = p_entry->path.is_empty()
                ? (String("Live ID: #0x") + String::num_int64(static_cast<int64_t>(p_entry->stable_id), 16))
                : p_entry->path;
        selected_path_lbl_->set_text(String("Path: ") + path_text);
    }

    String meta_str = p_entry->resource_class.is_empty()
            ? p_entry->path.get_extension().to_upper()
            : p_entry->resource_class;
    if (meta_str.is_empty()) {
        meta_str = "File";
    }

    if (!p_entry->is_dir && !p_entry->path.is_empty() && FileAccess::file_exists(p_entry->path)) {
        Ref<FileAccess> f = FileAccess::open(p_entry->path, FileAccess::READ);
        if (f.is_valid()) {
            const uint64_t len = f->get_length();
            if (len < 1024u) {
                meta_str += vformat(" | %d B", static_cast<int64_t>(len));
            } else {
                meta_str += vformat(" | %.1f KB", static_cast<double>(len) / 1024.0);
            }
        }
    }
    if (selected_meta_lbl_) {
        selected_meta_lbl_->set_text(String("Type: ") + meta_str);
    }

    if (!preview_rect_) {
        return;
    }
    preview_rect_->set_texture(Ref<Texture2D>());
    if (preview_mode_ < PREVIEW_CHEAP_THUMBNAILS || p_entry->is_dir) {
        return;
    }

    const String ext = p_entry->path.get_extension().to_lower();
    if (is_image_ext(ext) && !p_entry->path.is_empty()) {
        Ref<FileAccess> f = FileAccess::open(p_entry->path, FileAccess::READ);
        if (f.is_valid() && static_cast<int64_t>(f->get_length()) <= max_preview_image_bytes_) {
            Ref<Image> img = Image::load_from_file(p_entry->path);
            if (img.is_valid() && !img->is_empty()) {
                preview_rect_->set_texture(ImageTexture::create_from_image(img));
                return;
            }
        }
    }

    if (preview_mode_ == PREVIEW_FULL_RESOURCE) {
        Ref<Resource> res;
        if (p_entry->source == SOURCE_KIND_LIVE_INSTANCE && p_entry->stable_id != 0u) {
            res = IdeamResourceRegistry::find_by_id(p_entry->stable_id);
        } else if (!p_entry->path.is_empty() && p_entry->path.begins_with("res://")) {
            ResourceLoader *loader = ResourceLoader::get_singleton();
            if (loader && loader->exists(p_entry->path)) {
                res = loader->load(p_entry->path);
            }
        }
        if (res.is_valid()) {
            if (auto *tex = Object::cast_to<Texture2D>(res.ptr())) {
                preview_rect_->set_texture(Ref<Texture2D>(tex));
            }
            const String rich_name = extract_live_preview_name(res);
            if (!rich_name.is_empty() && selected_name_lbl_) {
                selected_name_lbl_->set_text(rich_name);
            }
        }
    }
}

Dictionary IdeamAssetPicker::_entry_to_result(const IndexedEntry &p_entry) const {
    Dictionary res_dict;
    res_dict["source"] = static_cast<int32_t>(p_entry.source);
    res_dict["path"] = p_entry.path;
    res_dict["resource_class"] = StringName(p_entry.resource_class);
    res_dict["stable_id"] = static_cast<int64_t>(p_entry.stable_id);
    if (p_entry.source == SOURCE_KIND_LIVE_INSTANCE && p_entry.stable_id != 0u) {
        const Ref<Resource> live_res = IdeamResourceRegistry::find_by_id(p_entry.stable_id);
        res_dict["resource"] = live_res.is_valid() ? Variant(live_res) : Variant();
    } else {
        res_dict["resource"] = Variant();
    }
    res_dict["is_directory"] = p_entry.is_dir;
    res_dict["context_tag"] = context_tag_;
    return res_dict;
}

Dictionary IdeamAssetPicker::_external_path_to_result(const String &p_path, bool p_is_dir) const {
    Dictionary res_dict;
    res_dict["source"] = static_cast<int32_t>(SOURCE_KIND_EXTERNAL_OS);
    res_dict["path"] = p_path;
    res_dict["resource_class"] = p_is_dir ? StringName("Directory") : StringName();
    res_dict["stable_id"] = static_cast<int64_t>(0);
    res_dict["resource"] = Variant();
    res_dict["is_directory"] = p_is_dir;
    res_dict["context_tag"] = context_tag_;
    return res_dict;
}

void IdeamAssetPicker::_emit_results_and_close(const Array &p_results) {
    if (p_results.is_empty()) {
        return;
    }
    const Dictionary first = p_results[0];
    emit_signal("asset_selected", first);
    emit_signal("assets_selected", p_results);
    hide();
}

void IdeamAssetPicker::_configure_external_file_dialog() {
    if (!external_file_dialog_) {
        return;
    }
    external_file_dialog_->clear_filters();

    switch (selection_mode_) {
        case SELECT_SINGLE_ASSET:
            external_file_dialog_->set_file_mode(FileDialog::FILE_MODE_OPEN_FILE);
            external_file_dialog_->set_title("Select External File");
            break;
        case SELECT_MULTI_ASSET:
            external_file_dialog_->set_file_mode(FileDialog::FILE_MODE_OPEN_FILES);
            external_file_dialog_->set_title("Select External Files");
            break;
        case SELECT_DIRECTORY:
            external_file_dialog_->set_file_mode(FileDialog::FILE_MODE_OPEN_DIR);
            external_file_dialog_->set_title("Select External Directory");
            return;
        case SELECT_SAVE_FILE:
            external_file_dialog_->set_file_mode(FileDialog::FILE_MODE_SAVE_FILE);
            external_file_dialog_->set_title("Save External File");
            if (!save_default_extension_.is_empty()) {
                external_file_dialog_->add_filter(String("*") + save_default_extension_, save_default_extension_);
            } else {
                external_file_dialog_->add_filter("*.*", "All Files");
            }
            return;
    }

    PackedStringArray globs;
    for (int64_t i = 0; i < allowed_extensions_.size(); ++i) {
        globs.push_back(String("*.") + allowed_extensions_[i]);
    }
    if (!allowed_resource_classes_.is_empty()) {
        if (!globs.has("*.tres")) {
            globs.push_back("*.tres");
        }
        if (!globs.has("*.res")) {
            globs.push_back("*.res");
        }
    }

    if (!globs.is_empty()) {
        external_file_dialog_->add_filter(String(", ").join(globs), "Allowed Assets");
    } else {
        external_file_dialog_->add_filter("*.*", "All Files");
    }
}

void IdeamAssetPicker::_open_external_file_dialog() {
    _configure_external_file_dialog();
    if (external_file_dialog_) {
        external_file_dialog_->popup_centered_ratio(0.55f);
    }
}

void IdeamAssetPicker::_on_source_list_selected(int p_index) {
    if (!source_list_ || p_index < 0 || p_index >= source_list_->get_item_count()) {
        return;
    }
    const SourceKind chosen = static_cast<SourceKind>(static_cast<int32_t>(source_list_->get_item_metadata(p_index)));
    if (chosen == SOURCE_KIND_EXTERNAL_OS) {
        _open_external_file_dialog();
        return;
    }
    active_source_ = chosen;
    current_folder_ = _active_root_prefix();
    _clear_preview();
    _scan_active_source();
    _refresh_active_view();
}

void IdeamAssetPicker::_on_search_text_changed(const String &p_text) {
    current_search_query_ = p_text;
    if (_is_using_browser_view()) {
        _populate_browser_list();
    } else {
        _populate_quick_load_list();
    }
}

void IdeamAssetPicker::_on_view_toggle_pressed() {
    browser_view_override_ = !browser_view_override_;
    _refresh_active_view();
}

void IdeamAssetPicker::_on_up_dir_pressed() {
    const String prefix = _active_root_prefix();
    const String norm = normalize_dir_path(current_folder_);
    if (norm == prefix) {
        return;
    }
    const String parent = normalize_dir_path(norm.get_base_dir());
    current_folder_ = parent.begins_with(prefix) ? parent : prefix;
    _populate_browser_tree();
    _populate_browser_list();
    _clear_preview();
}

void IdeamAssetPicker::_on_folder_tree_selected() {
    if (!folder_tree_) {
        return;
    }
    TreeItem *sel = folder_tree_->get_selected();
    if (!sel) {
        return;
    }
    const Variant meta = sel->get_metadata(0);
    if (meta.get_type() == Variant::STRING) {
        current_folder_ = normalize_dir_path(String(meta));
        _populate_browser_list();
        _clear_preview();
    }
}

void IdeamAssetPicker::_on_quick_item_selected(int p_index) {
    if (p_index < 0 || p_index >= static_cast<int>(visible_quick_entries_.size())) {
        return;
    }
    _update_preview_for_entry(&visible_quick_entries_[p_index]);
}

void IdeamAssetPicker::_on_quick_multi_selected(int p_index, bool p_selected) {
    if (p_selected) {
        _on_quick_item_selected(p_index);
    }
}

void IdeamAssetPicker::_on_quick_item_activated(int p_index) {
    if (p_index < 0 || p_index >= static_cast<int>(visible_quick_entries_.size())) {
        return;
    }
    Array results;
    results.push_back(_entry_to_result(visible_quick_entries_[p_index]));
    _emit_results_and_close(results);
}

void IdeamAssetPicker::_on_browser_item_selected(int p_index) {
    if (p_index < 0 || p_index >= static_cast<int>(visible_browser_entries_.size())) {
        return;
    }
    const IndexedEntry &entry = visible_browser_entries_[p_index];
    if (selection_mode_ == SELECT_SAVE_FILE && !entry.is_dir && save_filename_edit_) {
        save_filename_edit_->set_text(entry.display_name.get_basename());
        _update_save_preview();
        return;
    }
    _update_preview_for_entry(&entry);
}

void IdeamAssetPicker::_on_browser_multi_selected(int p_index, bool p_selected) {
    if (p_selected) {
        _on_browser_item_selected(p_index);
    }
}

void IdeamAssetPicker::_on_browser_item_activated(int p_index) {
    if (p_index < 0 || p_index >= static_cast<int>(visible_browser_entries_.size())) {
        return;
    }
    const IndexedEntry &entry = visible_browser_entries_[p_index];
    if (entry.is_dir) {
        current_folder_ = normalize_dir_path(entry.path);
        _populate_browser_tree();
        _populate_browser_list();
        _clear_preview();
        return;
    }
    if (selection_mode_ == SELECT_SAVE_FILE && save_filename_edit_) {
        save_filename_edit_->set_text(entry.display_name.get_basename());
        _update_save_preview();
        _on_dialog_confirmed();
        return;
    }
    Array results;
    results.push_back(_entry_to_result(entry));
    _emit_results_and_close(results);
}

void IdeamAssetPicker::_on_mount_pack_pressed() {
    if (pack_file_dialog_) {
        pack_file_dialog_->popup_centered(Vector2i(700, 480));
    }
}

void IdeamAssetPicker::_on_pack_file_selected(const String &p_path) {
    if (mount_resource_pack(p_path)) {
        active_source_ = SOURCE_KIND_MOUNTED_PACK;
        _rebuild_source_list();
        _scan_active_source();
        _refresh_active_view();
    }
}

void IdeamAssetPicker::_on_external_file_selected(const String &p_path) {
    if (p_path.is_empty()) {
        return;
    }
    if (selection_mode_ == SELECT_SAVE_FILE) {
        const String resolved = resolve_save_path(p_path.get_base_dir(), p_path.get_file());
        Dictionary res = _external_path_to_result(resolved, false);
        res["directory"] = resolved.get_base_dir();
        res["file_name"] = resolved.get_file();
        Array results;
        results.push_back(res);
        _emit_results_and_close(results);
        return;
    }
    Array results;
    results.push_back(_external_path_to_result(p_path, false));
    _emit_results_and_close(results);
}

void IdeamAssetPicker::_on_external_files_selected(const PackedStringArray &p_paths) {
    Array results;
    for (int64_t i = 0; i < p_paths.size(); ++i) {
        if (!p_paths[i].is_empty()) {
            results.push_back(_external_path_to_result(p_paths[i], false));
        }
    }
    _emit_results_and_close(results);
}

void IdeamAssetPicker::_on_external_dir_selected(const String &p_dir) {
    if (p_dir.is_empty()) {
        return;
    }
    Array results;
    results.push_back(_external_path_to_result(p_dir, true));
    _emit_results_and_close(results);
}

void IdeamAssetPicker::_on_save_filename_changed(const String & /*p_text*/) {
    if (selection_mode_ == SELECT_SAVE_FILE) {
        _update_save_preview();
    }
}

void IdeamAssetPicker::_on_save_filename_submitted(const String & /*p_text*/) {
    if (selection_mode_ == SELECT_SAVE_FILE) {
        _on_dialog_confirmed();
    }
}

void IdeamAssetPicker::_on_dialog_confirmed() {
    if (selection_mode_ == SELECT_SAVE_FILE) {
        const String raw = save_filename_edit_ ? save_filename_edit_->get_text() : save_default_filename_;
        const String resolved = resolve_save_path(current_folder_, raw);
        Dictionary res;
        res["source"] = static_cast<int32_t>(active_source_);
        res["path"] = resolved;
        res["directory"] = normalize_dir_path(current_folder_);
        res["file_name"] = resolved.get_file();
        res["resource_class"] = StringName();
        res["stable_id"] = static_cast<int64_t>(0);
        res["resource"] = Variant();
        res["is_directory"] = false;
        res["context_tag"] = context_tag_;
        Array results;
        results.push_back(res);
        _emit_results_and_close(results);
        return;
    }

    if (selection_mode_ == SELECT_DIRECTORY) {
        IndexedEntry dir_entry;
        dir_entry.path = normalize_dir_path(current_folder_);
        dir_entry.display_name = dir_entry.path;
        dir_entry.resource_class = "Directory";
        dir_entry.source = active_source_;
        dir_entry.is_dir = true;
        if (browser_item_list_) {
            const PackedInt32Array sel = browser_item_list_->get_selected_items();
            if (!sel.is_empty() && sel[0] >= 0 && sel[0] < static_cast<int>(visible_browser_entries_.size())) {
                dir_entry = visible_browser_entries_[sel[0]];
            }
        }
        Array results;
        results.push_back(_entry_to_result(dir_entry));
        _emit_results_and_close(results);
        return;
    }

    const bool use_browser = _is_using_browser_view();
    ItemList *active_list = use_browser ? browser_item_list_ : quick_item_list_;
    const std::vector<IndexedEntry> &active_entries = use_browser ? visible_browser_entries_ : visible_quick_entries_;
    if (!active_list) {
        return;
    }

    const PackedInt32Array sel = active_list->get_selected_items();
    if (sel.is_empty()) {
        return;
    }

    Array results;
    for (int64_t i = 0; i < sel.size(); ++i) {
        const int idx = sel[i];
        if (idx >= 0 && idx < static_cast<int>(active_entries.size())) {
            results.push_back(_entry_to_result(active_entries[idx]));
        }
    }
    _emit_results_and_close(results);
}

void IdeamAssetPicker::_on_dialog_canceled() {
    _clear_preview();
}

} // namespace ideam::godot_ext

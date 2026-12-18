#include "godot/controls/theme_selector.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace ideam::godot_ext {

void ThemeSelector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("setup", "registry_path"), &ThemeSelector::setup);
    ClassDB::bind_method(D_METHOD("select_theme", "index"), &ThemeSelector::select_theme);

    ClassDB::bind_method(D_METHOD("_on_theme_selected", "index"), &ThemeSelector::_on_theme_selected);
    ClassDB::bind_method(D_METHOD("_on_load_pressed"), &ThemeSelector::_on_load_pressed);
    ClassDB::bind_method(D_METHOD("_on_file_selected", "path"), &ThemeSelector::_on_file_selected);

    ADD_SIGNAL(MethodInfo(
        "theme_applied",
        PropertyInfo(Variant::OBJECT, "theme", PROPERTY_HINT_RESOURCE_TYPE, "Theme"),
        PropertyInfo(Variant::INT, "index")
    ));
}

void ThemeSelector::_ensure_ui() {
    if (dropdown_) {
        return;
    }

    set_h_size_flags(SIZE_EXPAND_FILL);

    dropdown_ = memnew(godot::OptionButton);
    dropdown_->set_h_size_flags(SIZE_EXPAND_FILL);
    add_child(dropdown_);

    load_btn_ = memnew(godot::Button);
    load_btn_->set_text("Load Theme");
    add_child(load_btn_);

    file_dialog_ = memnew(godot::FileDialog);
    tool_ui::configure_non_modal_window(file_dialog_);
    file_dialog_->set_file_mode(godot::FileDialog::FILE_MODE_OPEN_FILE);
    file_dialog_->set_access(godot::FileDialog::ACCESS_RESOURCES);

    godot::PackedStringArray filters;
    filters.append("*.tres, *.theme ; Godot Theme Files");
    file_dialog_->set_filters(filters);
    add_child(file_dialog_);

    dropdown_->connect("item_selected", godot::Callable(this, "_on_theme_selected"));
    load_btn_->connect("pressed", godot::Callable(this, "_on_load_pressed"));
    file_dialog_->connect("file_selected", godot::Callable(this, "_on_file_selected"));
}

void ThemeSelector::_ready() {
    _ensure_ui();
}

void ThemeSelector::setup(const godot::String &p_registry_path) {
    _ensure_ui();
    registry_path_ = p_registry_path;
    registry_ = ThemeRegistry::load_registry(registry_path_);
    _refresh_list();
}

void ThemeSelector::_refresh_list() {
    _ensure_ui();
    dropdown_->clear();
    if (registry_.is_null()) {
        return;
    }

    godot::ResourceLoader *loader = godot::ResourceLoader::get_singleton();
    const godot::TypedArray<godot::String> paths = registry_->get_theme_paths();
    int valid_theme_count = 0;

    for (int i = 0; i < paths.size(); ++i) {
        const godot::String path = paths[i];
        if (path.is_empty() || (loader && !loader->exists(path))) {
            godot::UtilityFunctions::printerr("ThemeSelector: Theme path missing or invalid, skipping: ", path);
            continue;
        }

        dropdown_->add_item(path.get_file());
        const int item_idx = dropdown_->get_item_count() - 1;
        dropdown_->set_item_metadata(item_idx, path);
        ++valid_theme_count;
    }

    if (valid_theme_count == 0) {
        dropdown_->add_item("No Themes Found");
        dropdown_->set_item_metadata(0, "");
        dropdown_->set_disabled(true);
    } else {
        dropdown_->set_disabled(false);
    }
}

void ThemeSelector::_on_theme_selected(int p_index) {
    _ensure_ui();
    if (p_index < 0 || p_index >= dropdown_->get_item_count()) {
        return;
    }

    const godot::String theme_path = dropdown_->get_item_metadata(p_index);
    godot::Ref<godot::Theme> loaded_theme;

    if (!theme_path.is_empty()) {
        if (godot::ResourceLoader *loader = godot::ResourceLoader::get_singleton()) {
            loaded_theme = loader->load(theme_path);
        }
        if (loaded_theme.is_null()) {
            godot::UtilityFunctions::printerr("ThemeSelector: Failed to load theme at ", theme_path);
        }
    }

    emit_signal("theme_applied", loaded_theme, p_index);
}

void ThemeSelector::select_theme(int p_index) {
    _ensure_ui();
    if (p_index >= 0 && p_index < dropdown_->get_item_count()) {
        dropdown_->select(p_index);
        _on_theme_selected(p_index);
    }
}

void ThemeSelector::_on_load_pressed() {
    _ensure_ui();
    file_dialog_->popup_centered_ratio(0.5f);
}

void ThemeSelector::_on_file_selected(const godot::String &p_path) {
    if (registry_.is_null()) {
        return;
    }

    registry_->add_theme_path(p_path);
    registry_->save_registry(registry_path_);
    _refresh_list();

    int target_index = dropdown_->get_item_count() - 1;
    for (int i = 0; i < dropdown_->get_item_count(); ++i) {
        if (dropdown_->get_item_metadata(i) == p_path) {
            target_index = i;
            break;
        }
    }
    select_theme(target_index);
}

} // namespace ideam::godot_ext

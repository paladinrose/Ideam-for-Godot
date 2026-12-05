#include "godot/controls/theme_registry.h"

#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace ideam::godot_ext {

void ThemeRegistry::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_theme_paths", "paths"), &ThemeRegistry::set_theme_paths);
    ClassDB::bind_method(D_METHOD("get_theme_paths"), &ThemeRegistry::get_theme_paths);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "theme_paths", PROPERTY_HINT_ARRAY_TYPE, "String"),
        "set_theme_paths",
        "get_theme_paths"
    );

    ClassDB::bind_method(D_METHOD("add_theme_path", "path"), &ThemeRegistry::add_theme_path);
    ClassDB::bind_static_method("ThemeRegistry", D_METHOD("load_registry", "registry_path"), &ThemeRegistry::load_registry);
    ClassDB::bind_method(D_METHOD("save_registry", "registry_path"), &ThemeRegistry::save_registry);
}

void ThemeRegistry::set_theme_paths(const godot::TypedArray<godot::String> &p_paths) {
    if (p_paths == theme_paths_) {
        return;
    }
    theme_paths_ = p_paths;
    emit_changed();
}

godot::TypedArray<godot::String> ThemeRegistry::get_theme_paths() const {
    return theme_paths_;
}

void ThemeRegistry::add_theme_path(const godot::String &p_path) {
    if (p_path.is_empty() || theme_paths_.has(p_path)) {
        return;
    }
    theme_paths_.append(p_path);
    emit_changed();
}

godot::Ref<ThemeRegistry> ThemeRegistry::load_registry(const godot::String &p_registry_path) {
    godot::ResourceLoader *loader = godot::ResourceLoader::get_singleton();
    if (loader && !p_registry_path.is_empty() && loader->exists(p_registry_path)) {
        godot::Ref<ThemeRegistry> loaded = loader->load(p_registry_path);
        if (loaded.is_valid()) {
            return loaded;
        }
    }

    godot::Ref<ThemeRegistry> new_registry;
    new_registry.instantiate();
    return new_registry;
}

void ThemeRegistry::save_registry(const godot::String &p_registry_path) {
    godot::ResourceSaver *saver = godot::ResourceSaver::get_singleton();
    if (!saver || p_registry_path.is_empty()) {
        return;
    }
    const godot::Error err = saver->save(this, p_registry_path);
    if (err != godot::OK) {
        godot::UtilityFunctions::printerr("ThemeRegistry: Failed to save theme paths to ", p_registry_path);
    }
}

} // namespace ideam::godot_ext

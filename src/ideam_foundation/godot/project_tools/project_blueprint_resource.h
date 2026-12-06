#pragma once

/**
 * @file project_blueprint_resource.h
 * @brief Typed C++26 `Resource` schema for Ideam Project Tools.
 *
 * Replaces untyped `Dictionary` containers with inspectable, serializable Godot `Resource`s:
 * - `ProjectScriptSpec`: Templated GDScript generation specification.
 * - `ProjectResourceSpec`: Typed `Resource` instantiation and `@ref:` property wiring specification.
 * - `ProjectSceneNodeSpec` / `ProjectSceneSpec`: Recursive scene tree specification with owner wiring.
 * - `ProjectSettingPatch`: `ProjectSettings` and Autoload patch specification.
 * - `ProjectModuleManifest`: Per-plugin contribution unit bundling folders, scripts, resources, scenes, and patches.
 * - `ProjectBlueprintResource`: Root composite blueprint combining active module manifests and user overlays.
 *
 * @note Thread-safety: Godot `Resource` subclasses emitting `changed`; access on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

/**
 * @brief Specification for generating a templated `.gd` script in a target project folder.
 */
class IDEAM_FOUNDATION_API ProjectScriptSpec : public godot::Resource {
    GDCLASS(ProjectScriptSpec, godot::Resource)

private:
    godot::String target_folder_;
    godot::String script_name_;
    godot::String base_class_ = "Node";
    godot::String class_name_override_;
    godot::String template_name_ = "default";
    godot::Dictionary template_tokens_;
    bool enabled_ = true;

protected:
    static void _bind_methods();

public:
    ProjectScriptSpec() = default;
    ~ProjectScriptSpec() override = default;

    /** @brief Sets the destination folder relative to the project root. */
    void set_target_folder(const godot::String &p_folder) { target_folder_ = p_folder; emit_changed(); }
    /** @brief Returns the destination folder relative to the project root. */
    [[nodiscard]] godot::String get_target_folder() const { return target_folder_; }

    /** @brief Sets the generated `.gd` file stem (without extension). */
    void set_script_name(const godot::String &p_name) { script_name_ = p_name; emit_changed(); }
    /** @brief Returns the script filename stem. */
    [[nodiscard]] godot::String get_script_name() const { return script_name_; }

    /** @brief Sets the base Godot or Ideam class extended by the generated script. */
    void set_base_class(const godot::String &p_class) { base_class_ = p_class; emit_changed(); }
    /** @brief Returns the base class name. */
    [[nodiscard]] godot::String get_base_class() const { return base_class_; }

    /** @brief Sets an explicit GDScript `class_name` override. */
    void set_class_name_override(const godot::String &p_override) { class_name_override_ = p_override; emit_changed(); }
    /** @brief Returns the explicit `class_name` override, or empty when derived automatically. */
    [[nodiscard]] godot::String get_class_name_override() const { return class_name_override_; }

    /** @brief Sets the template name resolved from contributions or `res://script_templates/`. */
    void set_template_name(const godot::String &p_template) { template_name_ = p_template; emit_changed(); }
    /** @brief Returns the template name. */
    [[nodiscard]] godot::String get_template_name() const { return template_name_; }

    /** @brief Sets placeholder token substitutions applied to the script template text. */
    void set_template_tokens(const godot::Dictionary &p_tokens) { template_tokens_ = p_tokens; emit_changed(); }
    /** @brief Returns the template substitution token dictionary. */
    [[nodiscard]] godot::Dictionary get_template_tokens() const { return template_tokens_; }

    /** @brief Enables or disables this script spec during plan compilation. */
    void set_enabled(bool p_enabled) { enabled_ = p_enabled; emit_changed(); }
    /** @brief Returns `true` if this spec is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Resolves the final GDScript `class_name` identifier. */
    [[nodiscard]] godot::String get_effective_class_name() const;
    /** @brief Serializes this spec into a portable plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Reconstructs a `ProjectScriptSpec` from a plan `Dictionary`. */
    static godot::Ref<ProjectScriptSpec> from_plan_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Specification for instantiating and saving a typed `Resource` asset (`.tres` / `.res`).
 */
class IDEAM_FOUNDATION_API ProjectResourceSpec : public godot::Resource {
    GDCLASS(ProjectResourceSpec, godot::Resource)

private:
    godot::String target_folder_;
    godot::String resource_name_;
    godot::String resource_class_ = "Resource";
    godot::String file_extension_ = "tres";
    bool use_generated_script_    = false;
    godot::String generated_script_key_;
    godot::Dictionary properties_;
    bool enabled_ = true;

protected:
    static void _bind_methods();

public:
    ProjectResourceSpec() = default;
    ~ProjectResourceSpec() override = default;

    /** @brief Sets the destination folder relative to the project root. */
    void set_target_folder(const godot::String &p_folder) { target_folder_ = p_folder; emit_changed(); }
    /** @brief Returns the destination folder relative to the project root. */
    [[nodiscard]] godot::String get_target_folder() const { return target_folder_; }

    /** @brief Sets the resource file stem and `Resource.resource_name`. */
    void set_resource_name(const godot::String &p_name) { resource_name_ = p_name; emit_changed(); }
    /** @brief Returns the resource name. */
    [[nodiscard]] godot::String get_resource_name() const { return resource_name_; }

    /** @brief Sets the Godot/Ideam `Resource` subclass to instantiate. */
    void set_resource_class(const godot::String &p_class) { resource_class_ = p_class; emit_changed(); }
    /** @brief Returns the resource class name. */
    [[nodiscard]] godot::String get_resource_class() const { return resource_class_; }

    /** @brief Sets the output file extension (defaults to `"tres"`). */
    void set_file_extension(const godot::String &p_ext) { file_extension_ = p_ext; emit_changed(); }
    /** @brief Returns the output file extension. */
    [[nodiscard]] godot::String get_file_extension() const { return file_extension_; }

    /** @brief Toggles attaching a generated script from the blueprint to the instantiated resource. */
    void set_use_generated_script(bool p_use) { use_generated_script_ = p_use; emit_changed(); }
    /** @brief Returns `true` if a generated script is attached on instantiation. */
    [[nodiscard]] bool get_use_generated_script() const noexcept { return use_generated_script_; }

    /** @brief Sets the key identifying which generated script to attach (defaults to `resource_class`). */
    void set_generated_script_key(const godot::String &p_key) { generated_script_key_ = p_key; emit_changed(); }
    /** @brief Returns the generated script lookup key. */
    [[nodiscard]] godot::String get_generated_script_key() const { return generated_script_key_; }

    /** @brief Sets initial property assignments (supports `@ref:<resource_name>` cross-references). */
    void set_properties(const godot::Dictionary &p_props) { properties_ = p_props; emit_changed(); }
    /** @brief Returns the initial property dictionary. */
    [[nodiscard]] godot::Dictionary get_properties() const { return properties_; }

    /** @brief Enables or disables this resource spec during plan compilation. */
    void set_enabled(bool p_enabled) { enabled_ = p_enabled; emit_changed(); }
    /** @brief Returns `true` if this spec is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Serializes this spec into a portable plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Reconstructs a `ProjectResourceSpec` from a plan `Dictionary`. */
    static godot::Ref<ProjectResourceSpec> from_plan_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Recursive specification for one `Node` inside a scaffolded `PackedScene`.
 */
class IDEAM_FOUNDATION_API ProjectSceneNodeSpec : public godot::Resource {
    GDCLASS(ProjectSceneNodeSpec, godot::Resource)

private:
    godot::String node_name_  = "Root";
    godot::String node_class_ = "Node";
    bool use_generated_script_ = false;
    godot::String generated_script_key_;
    godot::Dictionary properties_;
    godot::TypedArray<ProjectSceneNodeSpec> sub_nodes_;

protected:
    static void _bind_methods();

public:
    ProjectSceneNodeSpec() = default;
    ~ProjectSceneNodeSpec() override = default;

    /** @brief Sets the Godot node name assigned on instantiation. */
    void set_node_name(const godot::String &p_name) { node_name_ = p_name; emit_changed(); }
    /** @brief Returns the Godot node name. */
    [[nodiscard]] godot::String get_node_name() const { return node_name_; }

    /** @brief Sets the instantiable `Node` class name. */
    void set_node_class(const godot::String &p_class) { node_class_ = p_class; emit_changed(); }
    /** @brief Returns the `Node` class name. */
    [[nodiscard]] godot::String get_node_class() const { return node_class_; }

    /** @brief Toggles attaching a generated script from the blueprint to this node. */
    void set_use_generated_script(bool p_use) { use_generated_script_ = p_use; emit_changed(); }
    /** @brief Returns `true` if a generated script is attached to this node. */
    [[nodiscard]] bool get_use_generated_script() const noexcept { return use_generated_script_; }

    /** @brief Sets the lookup key for the generated script (defaults to `node_class`). */
    void set_generated_script_key(const godot::String &p_key) { generated_script_key_ = p_key; emit_changed(); }
    /** @brief Returns the generated script lookup key. */
    [[nodiscard]] godot::String get_generated_script_key() const { return generated_script_key_; }

    /** @brief Sets property assignments applied to the instantiated node. */
    void set_properties(const godot::Dictionary &p_props) { properties_ = p_props; emit_changed(); }
    /** @brief Returns the node property dictionary. */
    [[nodiscard]] godot::Dictionary get_properties() const { return properties_; }

    /** @brief Replaces the list of child `ProjectSceneNodeSpec` definitions. */
    void set_sub_nodes(const godot::TypedArray<ProjectSceneNodeSpec> &p_nodes) { sub_nodes_ = p_nodes; emit_changed(); }
    /** @brief Returns the child `ProjectSceneNodeSpec` array. */
    [[nodiscard]] godot::TypedArray<ProjectSceneNodeSpec> get_sub_nodes() const { return sub_nodes_; }

    /** @brief Appends a child `ProjectSceneNodeSpec` to `sub_nodes`. */
    void add_sub_node(const godot::Ref<ProjectSceneNodeSpec> &p_node);

    /** @brief Recursively serializes this node spec and its children into a plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Recursively reconstructs a `ProjectSceneNodeSpec` from a plan `Dictionary`. */
    static godot::Ref<ProjectSceneNodeSpec> from_plan_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Specification for building and saving a `.tscn` `PackedScene` asset.
 */
class IDEAM_FOUNDATION_API ProjectSceneSpec : public godot::Resource {
    GDCLASS(ProjectSceneSpec, godot::Resource)

private:
    godot::String target_folder_;
    godot::String scene_name_;
    godot::Ref<ProjectSceneNodeSpec> root_node_;
    bool enabled_ = true;

protected:
    static void _bind_methods();

public:
    ProjectSceneSpec();
    ~ProjectSceneSpec() override = default;

    /** @brief Sets the destination folder relative to the project root. */
    void set_target_folder(const godot::String &p_folder) { target_folder_ = p_folder; emit_changed(); }
    /** @brief Returns the destination folder relative to the project root. */
    [[nodiscard]] godot::String get_target_folder() const { return target_folder_; }

    /** @brief Sets the `.tscn` scene filename stem. */
    void set_scene_name(const godot::String &p_name) { scene_name_ = p_name; emit_changed(); }
    /** @brief Returns the scene filename stem. */
    [[nodiscard]] godot::String get_scene_name() const { return scene_name_; }

    /** @brief Sets the root `ProjectSceneNodeSpec` defining the scene hierarchy. */
    void set_root_node(const godot::Ref<ProjectSceneNodeSpec> &p_root) { root_node_ = p_root; emit_changed(); }
    /** @brief Returns the root `ProjectSceneNodeSpec`. */
    [[nodiscard]] godot::Ref<ProjectSceneNodeSpec> get_root_node() const { return root_node_; }

    /** @brief Enables or disables this scene spec during plan compilation. */
    void set_enabled(bool p_enabled) { enabled_ = p_enabled; emit_changed(); }
    /** @brief Returns `true` if this spec is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Serializes this scene spec into a portable plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Reconstructs a `ProjectSceneSpec` from a plan `Dictionary`. */
    static godot::Ref<ProjectSceneSpec> from_plan_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Specification for patching a `ProjectSettings` key or registering a Godot Autoload singleton.
 */
class IDEAM_FOUNDATION_API ProjectSettingPatch : public godot::Resource {
    GDCLASS(ProjectSettingPatch, godot::Resource)

private:
    godot::String setting_path_;
    godot::Variant value_;
    bool is_autoload_ = false;
    bool enabled_     = true;

protected:
    static void _bind_methods();

public:
    ProjectSettingPatch() = default;
    ~ProjectSettingPatch() override = default;

    /** @brief Sets the `ProjectSettings` path (or autoload singleton name when `is_autoload` is `true`). */
    void set_setting_path(const godot::String &p_path) { setting_path_ = p_path; emit_changed(); }
    /** @brief Returns the setting or autoload path. */
    [[nodiscard]] godot::String get_setting_path() const { return setting_path_; }

    /** @brief Sets the value written into `ProjectSettings`. */
    void set_value(const godot::Variant &p_value) { value_ = p_value; emit_changed(); }
    /** @brief Returns the setting value. */
    [[nodiscard]] godot::Variant get_value() const { return value_; }

    /** @brief Marks this patch as a Godot `autoload/<name>` entry. */
    void set_is_autoload(bool p_autoload) { is_autoload_ = p_autoload; emit_changed(); }
    /** @brief Returns `true` when this patch registers an Autoload singleton. */
    [[nodiscard]] bool get_is_autoload() const noexcept { return is_autoload_; }

    /** @brief Enables or disables this setting patch during plan compilation. */
    void set_enabled(bool p_enabled) { enabled_ = p_enabled; emit_changed(); }
    /** @brief Returns `true` if this patch is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Serializes this patch into a portable plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Reconstructs a `ProjectSettingPatch` from a plan `Dictionary`. */
    static godot::Ref<ProjectSettingPatch> from_plan_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Per-plugin scaffold contribution bundling folders, scripts, resources, scenes, and setting patches.
 */
class IDEAM_FOUNDATION_API ProjectModuleManifest : public godot::Resource {
    GDCLASS(ProjectModuleManifest, godot::Resource)

private:
    godot::String module_id_;
    godot::String display_name_;
    godot::String plugin_domain_;
    godot::String description_;
    godot::PackedStringArray semantic_tags_;
    bool enabled_ = true;

    godot::PackedStringArray folders_;
    godot::TypedArray<ProjectScriptSpec> scripts_;
    godot::TypedArray<ProjectResourceSpec> resources_;
    godot::TypedArray<ProjectSceneSpec> scenes_;
    godot::TypedArray<ProjectSettingPatch> setting_patches_;

protected:
    static void _bind_methods();

public:
    ProjectModuleManifest() = default;
    ~ProjectModuleManifest() override = default;

    /** @brief Sets the unique module identifier. */
    void set_module_id(const godot::String &p_id) { module_id_ = p_id; emit_changed(); }
    /** @brief Returns the unique module identifier. */
    [[nodiscard]] godot::String get_module_id() const { return module_id_; }

    /** @brief Sets the human-readable module title. */
    void set_display_name(const godot::String &p_name) { display_name_ = p_name; emit_changed(); }
    /** @brief Returns the human-readable module title. */
    [[nodiscard]] godot::String get_display_name() const { return display_name_; }

    /** @brief Sets the owning domain or sidebar tab label (e.g. `"Games"`, `"Geometry"`). */
    void set_plugin_domain(const godot::String &p_domain) { plugin_domain_ = p_domain; emit_changed(); }
    /** @brief Returns the owning domain label. */
    [[nodiscard]] godot::String get_plugin_domain() const { return plugin_domain_; }

    /** @brief Sets a multi-line summary of the module's scaffold output. */
    void set_description(const godot::String &p_desc) { description_ = p_desc; emit_changed(); }
    /** @brief Returns the module description. */
    [[nodiscard]] godot::String get_description() const { return description_; }

    /** @brief Sets semantic discovery tags for workflow/agent filtering. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags) { semantic_tags_ = p_tags; emit_changed(); }
    /** @brief Returns semantic discovery tags. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Enables or disables the entire module during blueprint compilation. */
    void set_enabled(bool p_enabled) { enabled_ = p_enabled; emit_changed(); }
    /** @brief Returns `true` if this module is enabled. */
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    /** @brief Sets the folder paths created by this module. */
    void set_folders(const godot::PackedStringArray &p_folders) { folders_ = p_folders; emit_changed(); }
    /** @brief Returns the folder paths created by this module. */
    [[nodiscard]] godot::PackedStringArray get_folders() const { return folders_; }

    /** @brief Replaces the module's `ProjectScriptSpec` list. */
    void set_scripts(const godot::TypedArray<ProjectScriptSpec> &p_scripts) { scripts_ = p_scripts; emit_changed(); }
    /** @brief Returns the module's `ProjectScriptSpec` array. */
    [[nodiscard]] godot::TypedArray<ProjectScriptSpec> get_scripts() const { return scripts_; }

    /** @brief Replaces the module's `ProjectResourceSpec` list. */
    void set_resources(const godot::TypedArray<ProjectResourceSpec> &p_resources) { resources_ = p_resources; emit_changed(); }
    /** @brief Returns the module's `ProjectResourceSpec` array. */
    [[nodiscard]] godot::TypedArray<ProjectResourceSpec> get_resources() const { return resources_; }

    /** @brief Replaces the module's `ProjectSceneSpec` list. */
    void set_scenes(const godot::TypedArray<ProjectSceneSpec> &p_scenes) { scenes_ = p_scenes; emit_changed(); }
    /** @brief Returns the module's `ProjectSceneSpec` array. */
    [[nodiscard]] godot::TypedArray<ProjectSceneSpec> get_scenes() const { return scenes_; }

    /** @brief Replaces the module's `ProjectSettingPatch` list. */
    void set_setting_patches(const godot::TypedArray<ProjectSettingPatch> &p_patches) { setting_patches_ = p_patches; emit_changed(); }
    /** @brief Returns the module's `ProjectSettingPatch` array. */
    [[nodiscard]] godot::TypedArray<ProjectSettingPatch> get_setting_patches() const { return setting_patches_; }

    /** @brief Appends a unique folder path to `folders`. */
    void add_folder(const godot::String &p_folder);
    /** @brief Appends a `ProjectScriptSpec` to `scripts`. */
    void add_script_spec(const godot::Ref<ProjectScriptSpec> &p_spec);
    /** @brief Appends a `ProjectResourceSpec` to `resources`. */
    void add_resource_spec(const godot::Ref<ProjectResourceSpec> &p_spec);
    /** @brief Appends a `ProjectSceneSpec` to `scenes`. */
    void add_scene_spec(const godot::Ref<ProjectSceneSpec> &p_spec);
    /** @brief Appends a `ProjectSettingPatch` to `setting_patches`. */
    void add_setting_patch(const godot::Ref<ProjectSettingPatch> &p_patch);

    /** @brief Serializes this manifest and all child specs into a plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Reconstructs a `ProjectModuleManifest` from a plan `Dictionary`. */
    static godot::Ref<ProjectModuleManifest> from_plan_dictionary(const godot::Dictionary &p_dict);
};

/**
 * @brief Root composite blueprint resource aggregating `ProjectModuleManifest` entries for scaffolding.
 */
class IDEAM_FOUNDATION_API ProjectBlueprintResource : public godot::Resource {
    GDCLASS(ProjectBlueprintResource, godot::Resource)

private:
    godot::String blueprint_name_ = "NewIdeamProject";
    godot::String project_root_   = "res://";
    godot::String profile_overlay_id_;
    godot::TypedArray<ProjectModuleManifest> modules_;

protected:
    static void _bind_methods();

public:
    ProjectBlueprintResource() = default;
    ~ProjectBlueprintResource() override = default;

    /** @brief Sets the human-readable blueprint name. */
    void set_blueprint_name(const godot::String &p_name) { blueprint_name_ = p_name; emit_changed(); }
    /** @brief Returns the blueprint name. */
    [[nodiscard]] godot::String get_blueprint_name() const { return blueprint_name_; }

    /** @brief Sets the root `res://` or `user://` directory targeted by scaffolding. */
    void set_project_root(const godot::String &p_root) { project_root_ = p_root; emit_changed(); }
    /** @brief Returns the target project root directory. */
    [[nodiscard]] godot::String get_project_root() const { return project_root_; }

    /** @brief Sets an optional Tier 3 user profile overlay identifier. */
    void set_profile_overlay_id(const godot::String &p_id) { profile_overlay_id_ = p_id; emit_changed(); }
    /** @brief Returns the optional Tier 3 user profile overlay identifier. */
    [[nodiscard]] godot::String get_profile_overlay_id() const { return profile_overlay_id_; }

    /** @brief Replaces the list of `ProjectModuleManifest` contributions. */
    void set_modules(const godot::TypedArray<ProjectModuleManifest> &p_modules) { modules_ = p_modules; emit_changed(); }
    /** @brief Returns the array of `ProjectModuleManifest` entries. */
    [[nodiscard]] godot::TypedArray<ProjectModuleManifest> get_modules() const { return modules_; }

    /** @brief Adds or replaces (by `module_id`) a `ProjectModuleManifest` in `modules`. */
    void add_module(const godot::Ref<ProjectModuleManifest> &p_module);
    /** @brief Removes all modules matching `p_module_id`. */
    void remove_module_by_id(const godot::String &p_module_id);
    /** @brief Finds the first `ProjectModuleManifest` matching `p_module_id`, or null. */
    [[nodiscard]] godot::Ref<ProjectModuleManifest> find_module_by_id(const godot::String &p_module_id) const;

    /** @brief Serializes this composite blueprint into a portable plan `Dictionary`. */
    [[nodiscard]] godot::Dictionary to_plan_dictionary() const;
    /** @brief Reconstructs a `ProjectBlueprintResource` from a plan `Dictionary`. */
    static godot::Ref<ProjectBlueprintResource> from_plan_dictionary(const godot::Dictionary &p_dict);
};

} // namespace ideam::godot_ext

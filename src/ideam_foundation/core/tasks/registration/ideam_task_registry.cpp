#include "core/tasks/registration/ideam_task_registry.h"

#include "core/tasks/entry_fill_task.h"
#include "core/tasks/sub_graph_task.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace ideam::core {

IdeamTaskRegistry *IdeamTaskRegistry::singleton_ = nullptr;

namespace {

[[nodiscard]] godot::StringName normalize_domain(const godot::StringName &p_domain) {
    return godot::String(p_domain).is_empty() ? godot::StringName("Core") : p_domain;
}

[[nodiscard]] std::string to_std_key(const godot::StringName &p_name) {
    const godot::String s(p_name);
    const godot::CharString utf8 = s.utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

[[nodiscard]] godot::String to_global_dir(const godot::String &p_res_dir) {
    if (p_res_dir.begins_with("res://") || p_res_dir.begins_with("user://")) {
        if (auto *settings = godot::ProjectSettings::get_singleton()) {
            return settings->globalize_path(p_res_dir);
        }
    }
    return p_res_dir;
}

} // namespace

void IdeamTaskRegistry::_bind_methods() {
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_registered_task_names"),
            &IdeamTaskRegistry::get_registered_task_names);
    godot::ClassDB::bind_method(
            godot::D_METHOD("has_domain_pack", "domain"),
            &IdeamTaskRegistry::has_domain_pack);
    godot::ClassDB::bind_method(
            godot::D_METHOD("set_domain_pack_active", "domain", "active"),
            &IdeamTaskRegistry::set_domain_pack_active);
    godot::ClassDB::bind_method(
            godot::D_METHOD("sync_active_domains_from_config"),
            &IdeamTaskRegistry::sync_active_domains_from_config);
    godot::ClassDB::bind_method(
            godot::D_METHOD("are_active_manifests_valid"),
            &IdeamTaskRegistry::are_active_manifests_valid);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_outdated_active_domains"),
            &IdeamTaskRegistry::get_outdated_active_domains);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_active_domains"),
            &IdeamTaskRegistry::get_active_domains);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_domain_ui_prefix", "domain"),
            &IdeamTaskRegistry::get_domain_ui_prefix);
    godot::ClassDB::bind_method(
            godot::D_METHOD("bake_manifest"),
            &IdeamTaskRegistry::bake_manifest);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_manifest_version"),
            &IdeamTaskRegistry::get_manifest_version);
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_domain_manifest_version", "domain"),
            &IdeamTaskRegistry::get_domain_manifest_version);

    godot::ClassDB::bind_static_method(
            "IdeamTaskRegistry",
            godot::D_METHOD("get_ui_query_matrix", "domain"),
            &IdeamTaskRegistry::get_ui_query_matrix,
            DEFVAL(godot::StringName("Core")));
    godot::ClassDB::bind_static_method(
            "IdeamTaskRegistry",
            godot::D_METHOD("get_ui_transform_matrix", "domain"),
            &IdeamTaskRegistry::get_ui_transform_matrix,
            DEFVAL(godot::StringName("Core")));
    godot::ClassDB::bind_static_method(
            "IdeamTaskRegistry",
            godot::D_METHOD("get_ui_metadata_matrix", "domain"),
            &IdeamTaskRegistry::get_ui_metadata_matrix,
            DEFVAL(godot::StringName("Core")));
    godot::ClassDB::bind_static_method(
            "IdeamTaskRegistry",
            godot::D_METHOD("get_ui_utility_matrix"),
            &IdeamTaskRegistry::get_ui_utility_matrix);

    ADD_SIGNAL(godot::MethodInfo("manifest_updated"));
}

IdeamTaskRegistry::IdeamTaskRegistry() {
    register_named_factory(godot::StringName("Entry Fill"), []() -> std::unique_ptr<INativeTask> {
        return std::make_unique<EntryFillTask>();
    });
    register_utility_task_ui(
            godot::StringName("Entry Fill"),
            godot::StringName("EntryFillTaskResource"),
            godot::StringName("EntryFillTaskGraphNode"));

    register_named_factory(godot::StringName("Sub-Graph"), []() -> std::unique_ptr<INativeTask> {
        return std::make_unique<SubGraphTask>();
    });
    register_utility_task_ui(
            godot::StringName("Sub-Graph"),
            godot::StringName("SubGraphTaskResource"),
            godot::StringName("SubGraphTaskGraphNode"));

    TaskDomainPack core_pack;
    core_pack.domain_name = godot::StringName("Core");
    core_pack.ui_menu_prefix = godot::String();
    core_pack.manifest_path = godot::String(TaskManifest::MANIFEST_PATH);
    core_pack.expected_manifest_version = TaskManifest::CURRENT_MANIFEST_VERSION;
    core_pack.is_core = true;
    core_pack.is_active_in_editor = true;
    register_domain_pack(core_pack);
}

IdeamTaskRegistry::~IdeamTaskRegistry() {
    named_factories_.clear();
    transform_domain_factories_.clear();
    query_domain_factories_.clear();
    metadata_domain_factories_.clear();
    domain_packs_.clear();
    pending_utility_matrix_.clear();
    active_manifest_.unref();
    if (singleton_ == this) {
        singleton_ = nullptr;
    }
}

IdeamTaskRegistry *IdeamTaskRegistry::get_singleton() {
    if (!singleton_) {
        singleton_ = memnew(IdeamTaskRegistry);
    }
    return singleton_;
}

void IdeamTaskRegistry::cleanup() {
    if (singleton_) {
        memdelete(singleton_);
        singleton_ = nullptr;
    }
}

const TaskDomainPack *IdeamTaskRegistry::_find_domain_pack(const godot::StringName &p_domain) const {
    const auto it = domain_packs_.find(to_std_key(normalize_domain(p_domain)));
    return it != domain_packs_.end() ? &it->second : nullptr;
}

TaskDomainPack *IdeamTaskRegistry::_find_domain_pack_mut(const godot::StringName &p_domain) {
    const auto it = domain_packs_.find(to_std_key(normalize_domain(p_domain)));
    return it != domain_packs_.end() ? &it->second : nullptr;
}

void IdeamTaskRegistry::register_named_factory(const godot::StringName &p_name, NamedTaskFactory p_factory) {
    named_factories_[to_std_key(p_name)] = std::move(p_factory);
}

void IdeamTaskRegistry::register_utility_task_ui(
        const godot::StringName &p_name,
        const godot::StringName &p_resource_class,
        const godot::StringName &p_node_class) {
    godot::Dictionary task_def;
    task_def["resource_class"] = p_resource_class;
    task_def["node_class"] = p_node_class;
    pending_utility_matrix_[p_name] = task_def;

    if (active_manifest_.is_valid()) {
        active_manifest_->set_utility_matrix(pending_utility_matrix_);
    }
}

void IdeamTaskRegistry::register_transform_domain(const godot::StringName &p_domain, TransformDomainFactory p_factory) {
    transform_domain_factories_[to_std_key(p_domain)] = std::move(p_factory);
}

void IdeamTaskRegistry::register_query_domain(const godot::StringName &p_domain, QueryDomainFactory p_factory) {
    query_domain_factories_[to_std_key(p_domain)] = std::move(p_factory);
}

void IdeamTaskRegistry::register_metadata_domain(const godot::StringName &p_domain, MetadataDomainFactory p_factory) {
    metadata_domain_factories_[to_std_key(p_domain)] = std::move(p_factory);
}

void IdeamTaskRegistry::register_domain_pack(const TaskDomainPack &p_pack) {
    if (godot::String(p_pack.domain_name).is_empty()) {
        godot::UtilityFunctions::printerr("IdeamTaskRegistry: Cannot register a TaskDomainPack with an empty domain_name.");
        return;
    }

    TaskDomainPack pack = p_pack;
    if (pack.is_core) {
        pack.is_active_in_editor = true;
    }

    if (pack.create_transform) {
        transform_domain_factories_[to_std_key(pack.domain_name)] = pack.create_transform;
    }
    if (pack.create_query) {
        query_domain_factories_[to_std_key(pack.domain_name)] = pack.create_query;
    }
    if (pack.create_metadata) {
        metadata_domain_factories_[to_std_key(pack.domain_name)] = pack.create_metadata;
    }

    if (!pack.manifest.is_valid() && !pack.manifest_path.is_empty() && godot::FileAccess::file_exists(pack.manifest_path)) {
        if (auto *loader = godot::ResourceLoader::get_singleton()) {
            godot::Ref<godot::Resource> loaded = loader->load(pack.manifest_path);
            pack.manifest = loaded;
        }
    }

    if (!pack.manifest.is_valid()) {
        pack.manifest.instantiate();
        pack.manifest->set_plugin_domain(pack.domain_name);
    }

    const bool is_core_pack = pack.is_core || pack.domain_name == godot::StringName("Core");
    if (is_core_pack) {
        if (pack.manifest->get_utility_matrix().is_empty() && !pending_utility_matrix_.is_empty()) {
            pack.manifest->set_utility_matrix(pending_utility_matrix_);
        }
        active_manifest_ = pack.manifest;
    }

    domain_packs_[to_std_key(pack.domain_name)] = std::move(pack);
}

bool IdeamTaskRegistry::has_domain_pack(const godot::StringName &p_domain) const {
    return _find_domain_pack(p_domain) != nullptr;
}

void IdeamTaskRegistry::set_domain_pack_active(const godot::StringName &p_domain, bool p_active) {
    TaskDomainPack *pack = _find_domain_pack_mut(p_domain);
    if (!pack || pack->is_core || pack->is_active_in_editor == p_active) {
        return;
    }

    pack->is_active_in_editor = p_active;

    if (p_active && !pack->manifest_path.is_empty() && godot::FileAccess::file_exists(pack->manifest_path)) {
        if (auto *loader = godot::ResourceLoader::get_singleton()) {
            godot::Ref<TaskManifest> loaded = loader->load(pack->manifest_path);
            if (loaded.is_valid()) {
                pack->manifest = loaded;
            }
        }
    }

    emit_signal("manifest_updated");
}

void IdeamTaskRegistry::sync_active_domains_from_config() {
    godot::PackedStringArray enabled_plugins;
    if (auto *settings = godot::ProjectSettings::get_singleton()) {
        if (settings->has_setting("editor_plugins/enabled")) {
            enabled_plugins = settings->get_setting("editor_plugins/enabled");
        }
    }

    for (auto &kv : domain_packs_) {
        TaskDomainPack &pack = kv.second;
        if (pack.is_core) {
            pack.is_active_in_editor = true;
            continue;
        }

        const godot::String needle = godot::String(pack.domain_name).to_lower();
        bool found = false;
        for (int64_t i = 0; i < enabled_plugins.size(); ++i) {
            if (enabled_plugins[i].to_lower().contains(needle)) {
                found = true;
                break;
            }
        }
        pack.is_active_in_editor = found;
    }
}

bool IdeamTaskRegistry::are_active_manifests_valid() const {
    if (domain_packs_.empty()) {
        return false;
    }

    for (const auto &kv : domain_packs_) {
        const TaskDomainPack &pack = kv.second;
        if (!pack.is_core && !pack.is_active_in_editor) {
            continue;
        }
        if (!pack.manifest.is_valid() || pack.manifest->get_manifest_version() != pack.expected_manifest_version) {
            return false;
        }
    }
    return true;
}

godot::PackedStringArray IdeamTaskRegistry::get_outdated_active_domains() const {
    godot::PackedStringArray outdated;
    for (const auto &kv : domain_packs_) {
        const TaskDomainPack &pack = kv.second;
        if (!pack.is_core && !pack.is_active_in_editor) {
            continue;
        }
        if (!pack.manifest.is_valid() || pack.manifest->get_manifest_version() != pack.expected_manifest_version) {
            outdated.push_back(godot::String(pack.domain_name));
        }
    }
    return outdated;
}

godot::PackedStringArray IdeamTaskRegistry::get_active_domains() const {
    godot::PackedStringArray active;
    if (_find_domain_pack(godot::StringName("Core")) != nullptr) {
        active.push_back("Core");
    }
    for (const auto &kv : domain_packs_) {
        const TaskDomainPack &pack = kv.second;
        if (pack.domain_name == godot::StringName("Core")) {
            continue;
        }
        if (pack.is_core || pack.is_active_in_editor) {
            active.push_back(godot::String(pack.domain_name));
        }
    }
    return active;
}

godot::String IdeamTaskRegistry::get_domain_ui_prefix(const godot::StringName &p_domain) const {
    const TaskDomainPack *pack = _find_domain_pack(p_domain);
    return pack ? pack->ui_menu_prefix : godot::String();
}

void IdeamTaskRegistry::bake_manifest() {
    sync_active_domains_from_config();

    bool all_saved_ok = true;
    int baked_count = 0;

    for (auto &kv : domain_packs_) {
        TaskDomainPack &pack = kv.second;
        if (!pack.is_core && !pack.is_active_in_editor) {
            continue;
        }

        if (!pack.manifest.is_valid()) {
            pack.manifest.instantiate();
        }

        godot::Dictionary query_matrix = pack.manifest->get_query_matrix();
        godot::Dictionary transform_matrix = pack.manifest->get_transform_matrix();
        godot::Dictionary metadata_matrix = pack.manifest->get_metadata_matrix();

        if (pack.generate_query_ui) {
            query_matrix.clear();
            pack.generate_query_ui(query_matrix);
        }
        if (pack.generate_transform_ui) {
            transform_matrix.clear();
            pack.generate_transform_ui(transform_matrix);
        }
        if (pack.generate_metadata_ui) {
            metadata_matrix.clear();
            pack.generate_metadata_ui(metadata_matrix);
        }

        pack.manifest->set_plugin_domain(pack.domain_name);
        pack.manifest->set_query_matrix(query_matrix);
        pack.manifest->set_transform_matrix(transform_matrix);
        pack.manifest->set_metadata_matrix(metadata_matrix);

        if (pack.is_core || pack.domain_name == godot::StringName("Core")) {
            pack.manifest->set_utility_matrix(pending_utility_matrix_);
            active_manifest_ = pack.manifest;
        }

        pack.manifest->set_manifest_version(pack.expected_manifest_version);

        if (pack.manifest_path.is_empty()) {
            baked_count++;
            continue;
        }

        const godot::String base_dir = to_global_dir(pack.manifest_path.get_base_dir());
        if (!base_dir.is_empty() && !godot::DirAccess::dir_exists_absolute(base_dir)) {
            godot::DirAccess::make_dir_recursive_absolute(base_dir);
        }

        auto *saver = godot::ResourceSaver::get_singleton();
        const godot::Error err = saver ? saver->save(pack.manifest, pack.manifest_path) : godot::ERR_UNAVAILABLE;
        if (err == godot::OK) {
            baked_count++;
        } else {
            all_saved_ok = false;
            godot::UtilityFunctions::printerr(
                    "IdeamTaskRegistry: Failed to save manifest for domain '",
                    pack.domain_name,
                    "' at ",
                    pack.manifest_path);
        }
    }

    if (all_saved_ok && baked_count > 0) {
        emit_signal("manifest_updated");
    }
}

godot::Ref<TaskManifest> IdeamTaskRegistry::get_domain_manifest(const godot::StringName &p_domain) const {
    const TaskDomainPack *pack = _find_domain_pack(p_domain);
    return pack ? pack->manifest : godot::Ref<TaskManifest>();
}

int IdeamTaskRegistry::get_manifest_version() const {
    return get_domain_manifest_version(godot::StringName("Core"));
}

int IdeamTaskRegistry::get_domain_manifest_version(const godot::StringName &p_domain) const {
    const godot::Ref<TaskManifest> man = get_domain_manifest(p_domain);
    return man.is_valid() ? man->get_manifest_version() : 0;
}

std::unique_ptr<INativeTask> IdeamTaskRegistry::create(const godot::StringName &p_name) const {
    const auto it = named_factories_.find(to_std_key(p_name));
    if (it != named_factories_.end() && it->second) {
        return it->second();
    }
    return nullptr;
}

std::unique_ptr<INativeTask> IdeamTaskRegistry::create_transform_task(
        const godot::StringName &p_domain,
        uint32_t p_logic_id,
        uint32_t p_view_id,
        uint32_t p_strategy_id,
        uint32_t p_type_id) const {
    const auto it = transform_domain_factories_.find(to_std_key(normalize_domain(p_domain)));
    if (it != transform_domain_factories_.end() && it->second) {
        return it->second(p_logic_id, p_view_id, p_strategy_id, p_type_id);
    }
    return nullptr;
}

std::unique_ptr<INativeTask> IdeamTaskRegistry::create_query_task(
        const godot::StringName &p_domain,
        uint32_t p_op_id,
        uint32_t p_logic_id,
        uint32_t p_view_id,
        uint32_t p_strategy_id,
        uint32_t p_type_id) const {
    const auto it = query_domain_factories_.find(to_std_key(normalize_domain(p_domain)));
    if (it != query_domain_factories_.end() && it->second) {
        return it->second(p_op_id, p_logic_id, p_view_id, p_strategy_id, p_type_id);
    }
    return nullptr;
}

std::unique_ptr<INativeTask> IdeamTaskRegistry::create_metadata_task(
        const godot::StringName &p_domain,
        uint32_t p_logic_id,
        uint32_t p_view_id,
        uint32_t p_strategy_id,
        uint32_t p_type_id) const {
    const auto it = metadata_domain_factories_.find(to_std_key(normalize_domain(p_domain)));
    if (it != metadata_domain_factories_.end() && it->second) {
        return it->second(p_logic_id, p_view_id, p_strategy_id, p_type_id);
    }
    return nullptr;
}

godot::PackedStringArray IdeamTaskRegistry::get_registered_task_names() const {
    godot::PackedStringArray out;
    for (const auto &kv : named_factories_) {
        out.append(godot::String::utf8(kv.first.c_str(), static_cast<int>(kv.first.size())));
    }
    return out;
}

godot::Dictionary IdeamTaskRegistry::get_domain_query_matrix(const godot::StringName &p_domain) const {
    const godot::Ref<TaskManifest> man = get_domain_manifest(p_domain);
    return man.is_valid() ? man->get_query_matrix() : godot::Dictionary();
}

godot::Dictionary IdeamTaskRegistry::get_domain_transform_matrix(const godot::StringName &p_domain) const {
    const godot::Ref<TaskManifest> man = get_domain_manifest(p_domain);
    return man.is_valid() ? man->get_transform_matrix() : godot::Dictionary();
}

godot::Dictionary IdeamTaskRegistry::get_domain_metadata_matrix(const godot::StringName &p_domain) const {
    const godot::Ref<TaskManifest> man = get_domain_manifest(p_domain);
    return man.is_valid() ? man->get_metadata_matrix() : godot::Dictionary();
}

godot::Dictionary IdeamTaskRegistry::get_ui_query_matrix(const godot::StringName &p_domain) {
    return singleton_ ? singleton_->get_domain_query_matrix(p_domain) : godot::Dictionary();
}

godot::Dictionary IdeamTaskRegistry::get_ui_transform_matrix(const godot::StringName &p_domain) {
    return singleton_ ? singleton_->get_domain_transform_matrix(p_domain) : godot::Dictionary();
}

godot::Dictionary IdeamTaskRegistry::get_ui_metadata_matrix(const godot::StringName &p_domain) {
    return singleton_ ? singleton_->get_domain_metadata_matrix(p_domain) : godot::Dictionary();
}

godot::Dictionary IdeamTaskRegistry::get_ui_utility_matrix() {
    if (!singleton_) {
        return godot::Dictionary();
    }
    if (singleton_->active_manifest_.is_valid()) {
        const godot::Dictionary mat = singleton_->active_manifest_->get_utility_matrix();
        if (!mat.is_empty()) {
            return mat;
        }
    }
    return singleton_->pending_utility_matrix_;
}

} // namespace ideam::core

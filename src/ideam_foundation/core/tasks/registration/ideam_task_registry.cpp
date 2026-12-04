#include "core/tasks/registration/ideam_task_registry.h"

#include "core/tasks/entry_fill_task.h"
#include "core/tasks/sub_graph_task.h"

namespace ideam::core {

IdeamTaskRegistry *IdeamTaskRegistry::singleton_ = nullptr;

namespace {

[[nodiscard]] std::string to_std_key(const godot::StringName &p_name) {
    const godot::String s(p_name);
    const godot::CharString utf8 = s.utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

} // namespace

void IdeamTaskRegistry::_bind_methods() {
    godot::ClassDB::bind_method(
            godot::D_METHOD("get_registered_task_names"),
            &IdeamTaskRegistry::get_registered_task_names);
}

IdeamTaskRegistry::IdeamTaskRegistry() {
    // Register built-in foundation structural tasks.
    register_named_factory(godot::StringName("Entry Fill"), []() -> std::unique_ptr<INativeTask> {
        return std::make_unique<EntryFillTask>();
    });
    register_named_factory(godot::StringName("Sub-Graph"), []() -> std::unique_ptr<INativeTask> {
        return std::make_unique<SubGraphTask>();
    });
}

IdeamTaskRegistry::~IdeamTaskRegistry() {
    named_factories_.clear();
    transform_domain_factories_.clear();
    query_domain_factories_.clear();
    metadata_domain_factories_.clear();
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

void IdeamTaskRegistry::register_named_factory(const godot::StringName &p_name, NamedTaskFactory p_factory) {
    named_factories_[to_std_key(p_name)] = std::move(p_factory);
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
    const auto it = transform_domain_factories_.find(to_std_key(p_domain));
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
    const auto it = query_domain_factories_.find(to_std_key(p_domain));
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
    const auto it = metadata_domain_factories_.find(to_std_key(p_domain));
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

} // namespace ideam::core

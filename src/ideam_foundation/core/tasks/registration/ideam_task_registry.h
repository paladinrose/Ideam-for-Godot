#pragma once

/**
 * @file ideam_task_registry.h
 * @brief Pack-extensible runtime factory registry for DOD native tasks.
 *
 * Implements ADR 0003:
 * - Decouples task execution factories from monolithic compile-time sub-registries.
 * - Downstream packs (`ideam_spatial`, `ideam_presentation`, `ideam_runtime_sim`,
 *   `ideam_worldgen`, `ideam_narrative_ai`) register their domain task factories at
 *   module init time without modifying `ideam_foundation`.
 * - Decoupled from editor `GraphNode` UI classes (Stage B attaches UI factories separately).
 */

#include "export.h"
#include "core/memory/memory_common.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/registration/task_manifest.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

namespace ideam::core {

/**
 * @brief Central singleton registry mapping task names and domain/logic IDs to `INativeTask` factories.
 */
class IDEAM_FOUNDATION_API IdeamTaskRegistry : public godot::Object {
    GDCLASS(IdeamTaskRegistry, godot::Object)

public:
    using NamedTaskFactory = std::function<std::unique_ptr<INativeTask>()>;
    using TransformDomainFactory = std::function<std::unique_ptr<INativeTask>(
            uint32_t p_logic_id, uint32_t p_view_id, uint32_t p_strategy_id, uint32_t p_type_id)>;
    using QueryDomainFactory = std::function<std::unique_ptr<INativeTask>(
            uint32_t p_op_id, uint32_t p_logic_id, uint32_t p_view_id, uint32_t p_strategy_id, uint32_t p_type_id)>;
    using MetadataDomainFactory = std::function<std::unique_ptr<INativeTask>(
            uint32_t p_logic_id, uint32_t p_view_id, uint32_t p_strategy_id, uint32_t p_type_id)>;

private:
    static IdeamTaskRegistry *singleton_;

    std::unordered_map<std::string, NamedTaskFactory> named_factories_;
    std::unordered_map<std::string, TransformDomainFactory> transform_domain_factories_;
    std::unordered_map<std::string, QueryDomainFactory> query_domain_factories_;
    std::unordered_map<std::string, MetadataDomainFactory> metadata_domain_factories_;

protected:
    static void _bind_methods();

public:
    IdeamTaskRegistry();
    ~IdeamTaskRegistry() override;

    /**
     * @brief Returns the active `IdeamTaskRegistry` singleton (creating it on first access).
     */
    static IdeamTaskRegistry *get_singleton();

    /**
     * @brief Clears all registered factories and destroys the singleton during module teardown.
     */
    static void cleanup();

    /**
     * @brief Registers a named task factory (e.g., `"Entry Fill"`, `"Sub-Graph"`).
     */
    void register_named_factory(const godot::StringName &p_name, NamedTaskFactory p_factory);

    /**
     * @brief Registers a per-domain Transform task factory for cross-DLL extensibility.
     */
    void register_transform_domain(const godot::StringName &p_domain, TransformDomainFactory p_factory);

    /**
     * @brief Registers a per-domain Query task factory for cross-DLL extensibility.
     */
    void register_query_domain(const godot::StringName &p_domain, QueryDomainFactory p_factory);

    /**
     * @brief Registers a per-domain Metadata task factory for cross-DLL extensibility.
     */
    void register_metadata_domain(const godot::StringName &p_domain, MetadataDomainFactory p_factory);

    /**
     * @brief Instantiates a named native task by registry key, or returns `nullptr` if unregistered.
     */
    [[nodiscard]] std::unique_ptr<INativeTask> create(const godot::StringName &p_name) const;

    /**
     * @brief Instantiates a Transform task from the specified plugin domain.
     */
    [[nodiscard]] std::unique_ptr<INativeTask> create_transform_task(
            const godot::StringName &p_domain,
            uint32_t p_logic_id,
            uint32_t p_view_id,
            uint32_t p_strategy_id,
            uint32_t p_type_id) const;

    /**
     * @brief Instantiates a Query task from the specified plugin domain.
     */
    [[nodiscard]] std::unique_ptr<INativeTask> create_query_task(
            const godot::StringName &p_domain,
            uint32_t p_op_id,
            uint32_t p_logic_id,
            uint32_t p_view_id,
            uint32_t p_strategy_id,
            uint32_t p_type_id) const;

    /**
     * @brief Instantiates a Metadata task from the specified plugin domain.
     */
    [[nodiscard]] std::unique_ptr<INativeTask> create_metadata_task(
            const godot::StringName &p_domain,
            uint32_t p_logic_id,
            uint32_t p_view_id,
            uint32_t p_strategy_id,
            uint32_t p_type_id) const;

    /**
     * @brief Returns the list of all registered named task identifiers.
     */
    [[nodiscard]] godot::PackedStringArray get_registered_task_names() const;
};

} // namespace ideam::core

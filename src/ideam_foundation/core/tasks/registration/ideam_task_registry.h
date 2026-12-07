#pragma once

/**
 * @file ideam_task_registry.h
 * @brief Pack-extensible runtime factory & manifest registry for DOD native tasks.
 *
 * Implements ADR 0003:
 * - Decouples task execution factories and domain manifests from monolithic compile-time sub-registries.
 * - Downstream packs (`ideam_spatial`, `ideam_presentation`, `ideam_runtime_sim`,
 *   `ideam_worldgen`, `ideam_narrative_ai`) register their domain task packs/factories at
 *   module init time without modifying `ideam_foundation`.
 * - Strictly decoupled from editor `GraphNode` UI headers (`core/` never includes `godot/tasks/`).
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
#include <string>
#include <unordered_map>

namespace ideam::core {

/**
 * @brief Canonical memory view axis indices used by DOD task matrix descriptors.
 */
enum class MemoryView : uint32_t {
    SingleElementView = 0,
    MultiElementView,
    SparseSetView,
    PagedView,
    RingView,
    StencilView,
    AtomicView,
    SwapView,
    StaticStencilView,
    BridgeView,
    AOSOA_Tight_AVX2,
    AOSOA_Tight_AVX512,
    AOSOA_STD430_AVX2,
    AOSOA_STD430_AVX512,
    AOSOA_STD140_AVX2,
    AOSOA_STD140_AVX512,
    Count
};

/**
 * @brief Canonical storage strategy axis indices used by DOD task matrix descriptors.
 */
enum class MemoryStrategy : uint32_t {
    FlatStrategy = 0,
    SoAStrategy,
    AoSStrategy,
    Spatial2DStrategy,
    Spatial3DStrategy,
    Spatial4DStrategy,
    TiledSoAStrategy,
    RingStrategy,
    PagedStrategy,
    Count
};

/**
 * @brief Canonical scalar/vector element type axis indices used by DOD task matrix descriptors.
 */
enum class MemoryTypes : uint32_t {
    BOOL = 0,
    BYTE,
    INT32,
    INT64,
    FLOAT32,
    FLOAT64,
    VECTOR2,
    VECTOR3,
    VECTOR4,
    VECTOR2I,
    VECTOR3I,
    VECTOR4I,
    VECTOR2D,
    VECTOR3D,
    VECTOR4D,
    COLOR,
    CUSTOM,
    Count
};

/**
 * @brief Shared DRY stride constants and flat-index helpers for 3D (Transform/Metadata) and 4D (Query) matrices.
 */
struct TaskMatrixStrides {
    static constexpr uint64_t O_COUNT = 2; // QueryOp::CULL (0) / QueryOp::ADD (1)
    static constexpr uint64_t V_COUNT = static_cast<uint64_t>(MemoryView::Count);
    static constexpr uint64_t S_COUNT = static_cast<uint64_t>(MemoryStrategy::Count);
    static constexpr uint64_t T_COUNT = static_cast<uint64_t>(MemoryTypes::Count);

    static constexpr uint64_t S_STRIDE = T_COUNT;
    static constexpr uint64_t V_STRIDE = S_COUNT * T_COUNT;
    static constexpr uint64_t O_STRIDE = V_COUNT * S_COUNT * T_COUNT;

    [[nodiscard]] static constexpr uint64_t flat_index_3d(uint32_t p_view, uint32_t p_strategy, uint32_t p_type) noexcept {
        return (static_cast<uint64_t>(p_view) * V_STRIDE) +
               (static_cast<uint64_t>(p_strategy) * S_STRIDE) +
               static_cast<uint64_t>(p_type);
    }

    [[nodiscard]] static constexpr uint64_t flat_index_4d(uint32_t p_op, uint32_t p_view, uint32_t p_strategy, uint32_t p_type) noexcept {
        return (static_cast<uint64_t>(p_op) * O_STRIDE) +
               flat_index_3d(p_view, p_strategy, p_type);
    }

    [[nodiscard]] static constexpr uint32_t extract_strategy_3d(uint64_t p_hash) noexcept {
        return static_cast<uint32_t>((p_hash % V_STRIDE) / T_COUNT);
    }

    [[nodiscard]] static constexpr uint32_t extract_strategy_4d(uint64_t p_hash) noexcept {
        return extract_strategy_3d(p_hash % O_STRIDE);
    }
};

using NamedTaskFactory = std::function<std::unique_ptr<INativeTask>()>;
using TransformDomainFactory = std::function<std::unique_ptr<INativeTask>(
        uint32_t p_logic_id, uint32_t p_view_id, uint32_t p_strategy_id, uint32_t p_type_id)>;
using QueryDomainFactory = std::function<std::unique_ptr<INativeTask>(
        uint32_t p_op_id, uint32_t p_logic_id, uint32_t p_view_id, uint32_t p_strategy_id, uint32_t p_type_id)>;
using MetadataDomainFactory = std::function<std::unique_ptr<INativeTask>(
        uint32_t p_logic_id, uint32_t p_view_id, uint32_t p_strategy_id, uint32_t p_type_id)>;

/**
 * @brief Descriptor and UI/execution dispatch table for an isolated task domain pack.
 */
struct TaskDomainPack {
    godot::StringName domain_name;
    godot::String ui_menu_prefix;
    godot::String manifest_path;
    int expected_manifest_version = 1;
    bool is_core = false;
    bool is_active_in_editor = false;

    godot::Ref<TaskManifest> manifest;

    void (*generate_query_ui)(godot::Dictionary &) = nullptr;
    void (*generate_transform_ui)(godot::Dictionary &) = nullptr;
    void (*generate_metadata_ui)(godot::Dictionary &) = nullptr;

    TransformDomainFactory create_transform;
    QueryDomainFactory create_query;
    MetadataDomainFactory create_metadata;
};

/**
 * @brief Central singleton registry mapping task names, domain packs, and manifests to `INativeTask` factories.
 */
class IDEAM_FOUNDATION_API IdeamTaskRegistry : public godot::Object {
    GDCLASS(IdeamTaskRegistry, godot::Object)

public:
    using NamedTaskFactory = ideam::core::NamedTaskFactory;
    using TransformDomainFactory = ideam::core::TransformDomainFactory;
    using QueryDomainFactory = ideam::core::QueryDomainFactory;
    using MetadataDomainFactory = ideam::core::MetadataDomainFactory;

private:
    static IdeamTaskRegistry *singleton_;

    std::unordered_map<std::string, NamedTaskFactory> named_factories_;
    std::unordered_map<std::string, TransformDomainFactory> transform_domain_factories_;
    std::unordered_map<std::string, QueryDomainFactory> query_domain_factories_;
    std::unordered_map<std::string, MetadataDomainFactory> metadata_domain_factories_;
    std::unordered_map<std::string, TaskDomainPack> domain_packs_;

    godot::Dictionary pending_utility_matrix_;
    godot::Ref<TaskManifest> active_manifest_;

    [[nodiscard]] const TaskDomainPack *_find_domain_pack(const godot::StringName &p_domain) const;
    [[nodiscard]] TaskDomainPack *_find_domain_pack_mut(const godot::StringName &p_domain);

protected:
    static void _bind_methods();

public:
    IdeamTaskRegistry();
    ~IdeamTaskRegistry() override;

    /** @brief Returns the active `IdeamTaskRegistry` singleton (creating it on first access). */
    static IdeamTaskRegistry *get_singleton();

    /** @brief Clears all registered factories and destroys the singleton during module teardown. */
    static void cleanup();

    /** @brief Registers a named task factory (e.g., `"Entry Fill"`, `"Sub-Graph"`). */
    void register_named_factory(const godot::StringName &p_name, NamedTaskFactory p_factory);

    /** @brief Registers lightweight class-name metadata for a utility task without coupling to Godot UI headers. */
    void register_utility_task_ui(
            const godot::StringName &p_name,
            const godot::StringName &p_resource_class,
            const godot::StringName &p_node_class);

    /** @brief Registers a per-domain Transform task factory for cross-DLL extensibility. */
    void register_transform_domain(const godot::StringName &p_domain, TransformDomainFactory p_factory);

    /** @brief Registers a per-domain Query task factory for cross-DLL extensibility. */
    void register_query_domain(const godot::StringName &p_domain, QueryDomainFactory p_factory);

    /** @brief Registers a per-domain Metadata task factory for cross-DLL extensibility. */
    void register_metadata_domain(const godot::StringName &p_domain, MetadataDomainFactory p_factory);

    /** @brief Registers a domain pack descriptor, loading its manifest if present on disk. */
    void register_domain_pack(const TaskDomainPack &p_pack);

    /** @brief Returns `true` if a domain pack with the specified name is registered. */
    [[nodiscard]] bool has_domain_pack(const godot::StringName &p_domain) const;

    /** @brief Toggles editor visibility/activation for a non-core domain pack and reloads its manifest if enabled. */
    void set_domain_pack_active(const godot::StringName &p_domain, bool p_active);

    /** @brief Alias for `set_domain_pack_active()`. */
    void set_domain_active(const godot::StringName &p_domain, bool p_active) {
        set_domain_pack_active(p_domain, p_active);
    }

    /** @brief Synchronizes active domain flags from enabled project editor plugins. */
    void sync_active_domains_from_config();

    /** @brief Returns `true` when every active domain pack holds a manifest matching its expected version. */
    [[nodiscard]] bool are_active_manifests_valid() const;

    /** @brief Returns domain names whose active manifests are missing or outdated. */
    [[nodiscard]] godot::PackedStringArray get_outdated_active_domains() const;

    /** @brief Returns the ordered list of currently active domain pack identifiers. */
    [[nodiscard]] godot::PackedStringArray get_active_domains() const;

    /** @brief Returns the editor context-menu prefix configured for `p_domain`. */
    [[nodiscard]] godot::String get_domain_ui_prefix(const godot::StringName &p_domain) const;

    /** @brief Rebuilds and saves `TaskManifest` resources for all currently active domain packs. */
    void bake_manifest();

    /** @brief Returns the active `"Core"` domain `TaskManifest`. */
    [[nodiscard]] godot::Ref<TaskManifest> get_active_manifest() const { return active_manifest_; }

    /** @brief Returns the `TaskManifest` associated with `p_domain`. */
    [[nodiscard]] godot::Ref<TaskManifest> get_domain_manifest(const godot::StringName &p_domain) const;

    /** @brief Returns the `"Core"` manifest version (or `0` if unavailable). */
    [[nodiscard]] int get_manifest_version() const;

    /** @brief Returns the manifest version for `p_domain` (or `0` if unavailable). */
    [[nodiscard]] int get_domain_manifest_version(const godot::StringName &p_domain) const;

    /** @brief Instantiates a named native task by registry key, or returns `nullptr` if unregistered. */
    [[nodiscard]] std::unique_ptr<INativeTask> create(const godot::StringName &p_name) const;

    /** @brief Instantiates a Transform task from the specified plugin domain. */
    [[nodiscard]] std::unique_ptr<INativeTask> create_transform_task(
            const godot::StringName &p_domain,
            uint32_t p_logic_id,
            uint32_t p_view_id,
            uint32_t p_strategy_id,
            uint32_t p_type_id) const;

    /** @brief Instantiates a Query task from the specified plugin domain. */
    [[nodiscard]] std::unique_ptr<INativeTask> create_query_task(
            const godot::StringName &p_domain,
            uint32_t p_op_id,
            uint32_t p_logic_id,
            uint32_t p_view_id,
            uint32_t p_strategy_id,
            uint32_t p_type_id) const;

    /** @brief Instantiates a Metadata task from the specified plugin domain. */
    [[nodiscard]] std::unique_ptr<INativeTask> create_metadata_task(
            const godot::StringName &p_domain,
            uint32_t p_logic_id,
            uint32_t p_view_id,
            uint32_t p_strategy_id,
            uint32_t p_type_id) const;

    /** @brief Returns the list of all registered named task identifiers. */
    [[nodiscard]] godot::PackedStringArray get_registered_task_names() const;

    /** @brief Returns the Query UI metadata matrix for `p_domain`. */
    [[nodiscard]] godot::Dictionary get_domain_query_matrix(const godot::StringName &p_domain) const;

    /** @brief Returns the Transform UI metadata matrix for `p_domain`. */
    [[nodiscard]] godot::Dictionary get_domain_transform_matrix(const godot::StringName &p_domain) const;

    /** @brief Returns the Metadata UI metadata matrix for `p_domain`. */
    [[nodiscard]] godot::Dictionary get_domain_metadata_matrix(const godot::StringName &p_domain) const;

    /** @brief Static accessor returning the Query UI metadata matrix for `p_domain` (defaults to `"Core"`). */
    [[nodiscard]] static godot::Dictionary get_ui_query_matrix(const godot::StringName &p_domain = godot::StringName("Core"));

    /** @brief Static accessor returning the Transform UI metadata matrix for `p_domain` (defaults to `"Core"`). */
    [[nodiscard]] static godot::Dictionary get_ui_transform_matrix(const godot::StringName &p_domain = godot::StringName("Core"));

    /** @brief Static accessor returning the Metadata UI metadata matrix for `p_domain` (defaults to `"Core"`). */
    [[nodiscard]] static godot::Dictionary get_ui_metadata_matrix(const godot::StringName &p_domain = godot::StringName("Core"));

    /** @brief Static accessor returning the registered utility task UI matrix (`name -> {resource_class, node_class}`). */
    [[nodiscard]] static godot::Dictionary get_ui_utility_matrix();
};

} // namespace ideam::core

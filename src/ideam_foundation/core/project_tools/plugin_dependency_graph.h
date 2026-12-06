#pragma once

/**
 * @file plugin_dependency_graph.h
 * @brief Pure C++26 DOD plugin dependency DAG solver for topological ordering and cascade analysis.
 *
 * Operates strictly on contiguous POD spans with zero Godot dependencies or inner-loop heap
 * dispatch overhead, enabling deterministic enable/disable cascade planning and active-set audits.
 *
 * @note Thread-safety: All functions are stateless, pure value transforms over read-only spans.
 */

#include <algorithm>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace ideam::core::project_tools {

/**
 * @brief Architectural pack tier matching Ideam's 6-DLL dependency DAG.
 */
enum class PluginTier : uint8_t {
    FOUNDATION   = 0, ///< Tier 0: `ideam_foundation`
    SPATIAL      = 1, ///< Tier 1: `ideam_spatial`
    PACK_TIER2   = 2, ///< Tier 2: `ideam_presentation`, `ideam_runtime_sim`, `ideam_worldgen`
    NARRATIVE_AI = 3  ///< Tier 3: `ideam_narrative_ai`
};

/**
 * @brief 16-byte cache-aligned directed edge (`plugin_index` depends on `dependency_index`).
 */
struct alignas(16) PluginDependencyEdgePOD {
    uint32_t plugin_index     = 0u;
    uint32_t dependency_index = 0u;
    uint8_t is_optional       = 0u; ///< `0` = required hard dependency, `1` = optional soft hook.
    uint8_t _pad[7]           = {};
};

static_assert(std::is_trivially_copyable_v<PluginDependencyEdgePOD>);
static_assert(sizeof(PluginDependencyEdgePOD) == 16);

/**
 * @brief 16-byte cache-aligned node state entry representing one Ideam plugin in the manifest.
 */
struct alignas(16) PluginNodeStatePOD {
    uint32_t plugin_index = 0u;
    uint8_t tier          = 0u;
    uint8_t active        = 0u; ///< Non-zero when the plugin is currently active/enabled.
    uint8_t pack_id       = 0u;
    uint8_t _pad[9]       = {};
};

static_assert(std::is_trivially_copyable_v<PluginNodeStatePOD>);
static_assert(sizeof(PluginNodeStatePOD) == 16);

/**
 * @brief Result of topological sorting over required plugin dependency edges.
 */
struct TopologicalOrderResult {
    std::vector<uint32_t> order;
    bool has_cycle = false;
};

/**
 * @brief Result of enable-cascade analysis when activating a target plugin.
 */
struct EnableCascadeResult {
    std::vector<uint32_t> missing_required; ///< Inactive required dependencies in enable order.
    std::vector<uint32_t> missing_optional; ///< Inactive optional dependencies (soft recommendations).
    std::vector<uint32_t> enable_order;     ///< `missing_required` followed by `target_index` when valid.
    bool has_cycle = false;
};

/**
 * @brief Result of disable-cascade analysis when deactivating a target plugin.
 */
struct DisableCascadeResult {
    std::vector<uint32_t> affected_dependents; ///< Active required dependents in reverse-topological order.
    std::vector<uint32_t> soft_dependents;     ///< Active optional dependents that degrade gracefully.
};

/**
 * @brief Unsatisfied required dependency detected during an active ecosystem audit.
 */
struct ActiveAuditEntry {
    uint32_t plugin_index             = 0u;
    uint32_t missing_dependency_index = 0u;
};

namespace detail {

[[nodiscard]] inline bool is_valid_index(uint32_t p_idx, size_t p_count) noexcept {
    return static_cast<size_t>(p_idx) < p_count;
}

[[nodiscard]] inline std::vector<uint32_t> build_node_tiers(std::span<const PluginNodeStatePOD> p_nodes) {
    std::vector<uint32_t> tiers(p_nodes.size(), 0u);
    for (size_t i = 0; i < p_nodes.size(); ++i) {
        tiers[i] = p_nodes[i].tier;
    }
    return tiers;
}

} // namespace detail

/**
 * @brief Computes a deterministic topological ordering (dependencies before dependents) via Kahn's algorithm.
 * @param p_nodes Contiguous plugin node state entries indexed `0..N-1`.
 * @param p_edges Contiguous dependency edges (`plugin_index -> dependency_index`).
 * @return Topological order and cycle flag (`has_cycle = true` if required edges form a cycle).
 */
[[nodiscard]] inline TopologicalOrderResult topological_sort_plugins(
        std::span<const PluginNodeStatePOD> p_nodes,
        std::span<const PluginDependencyEdgePOD> p_edges) {
    TopologicalOrderResult result;
    const size_t n = p_nodes.size();
    if (n == 0u) {
        return result;
    }

    std::vector<uint32_t> indegree(n, 0u);
    std::vector<std::vector<uint32_t>> dependents(n);
    const std::vector<uint32_t> tiers = detail::build_node_tiers(p_nodes);

    for (const auto &edge : p_edges) {
        if (edge.is_optional != 0u) {
            continue;
        }
        if (!detail::is_valid_index(edge.plugin_index, n) ||
            !detail::is_valid_index(edge.dependency_index, n) ||
            edge.plugin_index == edge.dependency_index) {
            if (edge.plugin_index == edge.dependency_index && detail::is_valid_index(edge.plugin_index, n)) {
                result.has_cycle = true;
            }
            continue;
        }
        dependents[edge.dependency_index].push_back(edge.plugin_index);
        ++indegree[edge.plugin_index];
    }

    std::vector<uint32_t> ready;
    ready.reserve(n);
    for (uint32_t i = 0u; i < static_cast<uint32_t>(n); ++i) {
        if (indegree[i] == 0u) {
            ready.push_back(i);
        }
    }

    auto order_cmp = [&tiers](uint32_t p_a, uint32_t p_b) noexcept {
        if (tiers[p_a] != tiers[p_b]) {
            return tiers[p_a] > tiers[p_b]; // min-heap via pop_back/sort descending
        }
        return p_a > p_b;
    };

    result.order.reserve(n);
    while (!ready.empty()) {
        std::sort(ready.begin(), ready.end(), order_cmp);
        const uint32_t current = ready.back();
        ready.pop_back();
        result.order.push_back(current);

        for (const uint32_t dep : dependents[current]) {
            if (--indegree[dep] == 0u) {
                ready.push_back(dep);
            }
        }
    }

    if (result.order.size() != n) {
        result.has_cycle = true;
    }
    return result;
}

/**
 * @brief Computes missing transitive required and optional dependencies when enabling `p_target_index`.
 * @param p_target_index Index of the plugin being enabled.
 * @param p_nodes Contiguous plugin node states.
 * @param p_edges Contiguous dependency edges.
 * @return Enable cascade plan containing `missing_required` and full `enable_order` in topological order.
 */
[[nodiscard]] inline EnableCascadeResult compute_enable_closure(
        uint32_t p_target_index,
        std::span<const PluginNodeStatePOD> p_nodes,
        std::span<const PluginDependencyEdgePOD> p_edges) {
    EnableCascadeResult result;
    const size_t n = p_nodes.size();
    if (!detail::is_valid_index(p_target_index, n)) {
        return result;
    }

    std::vector<uint8_t> required_closure(n, 0u);
    std::vector<uint8_t> optional_closure(n, 0u);
    std::vector<uint32_t> stack;
    stack.push_back(p_target_index);
    required_closure[p_target_index] = 1u;

    while (!stack.empty()) {
        const uint32_t cur = stack.back();
        stack.pop_back();
        for (const auto &edge : p_edges) {
            if (edge.plugin_index != cur || !detail::is_valid_index(edge.dependency_index, n)) {
                continue;
            }
            if (edge.dependency_index == cur && edge.is_optional == 0u) {
                result.has_cycle = true;
                continue;
            }
            if (edge.is_optional == 0u) {
                if (required_closure[edge.dependency_index] == 0u) {
                    required_closure[edge.dependency_index] = 1u;
                    stack.push_back(edge.dependency_index);
                }
            } else {
                optional_closure[edge.dependency_index] = 1u;
            }
        }
    }

    const TopologicalOrderResult topo = topological_sort_plugins(p_nodes, p_edges);
    result.has_cycle = result.has_cycle || topo.has_cycle;

    for (const uint32_t idx : topo.order) {
        if (required_closure[idx] != 0u && idx != p_target_index) {
            if (p_nodes[idx].active == 0u) {
                result.missing_required.push_back(idx);
                result.enable_order.push_back(idx);
            }
        } else if (optional_closure[idx] != 0u && required_closure[idx] == 0u && p_nodes[idx].active == 0u) {
            result.missing_optional.push_back(idx);
        }
    }
    result.enable_order.push_back(p_target_index);
    return result;
}

/**
 * @brief Computes all active downstream plugins impacted if `p_target_index` is disabled.
 * @param p_target_index Index of the plugin being disabled.
 * @param p_nodes Contiguous plugin node states.
 * @param p_edges Contiguous dependency edges.
 * @return Required active dependents ordered leaf-first (safe disable order) plus active soft dependents.
 */
[[nodiscard]] inline DisableCascadeResult compute_disable_cascade(
        uint32_t p_target_index,
        std::span<const PluginNodeStatePOD> p_nodes,
        std::span<const PluginDependencyEdgePOD> p_edges) {
    DisableCascadeResult result;
    const size_t n = p_nodes.size();
    if (!detail::is_valid_index(p_target_index, n)) {
        return result;
    }

    std::vector<uint8_t> affected(n, 0u);
    std::vector<uint8_t> soft(n, 0u);
    std::vector<uint32_t> stack;
    stack.push_back(p_target_index);

    while (!stack.empty()) {
        const uint32_t cur = stack.back();
        stack.pop_back();
        for (const auto &edge : p_edges) {
            if (edge.dependency_index != cur || !detail::is_valid_index(edge.plugin_index, n)) {
                continue;
            }
            if (edge.plugin_index == p_target_index || p_nodes[edge.plugin_index].active == 0u) {
                continue;
            }
            if (edge.is_optional == 0u) {
                if (affected[edge.plugin_index] == 0u) {
                    affected[edge.plugin_index] = 1u;
                    stack.push_back(edge.plugin_index);
                }
            } else {
                soft[edge.plugin_index] = 1u;
            }
        }
    }

    const TopologicalOrderResult topo = topological_sort_plugins(p_nodes, p_edges);
    // Reverse topological order so leaf dependents disable before their prerequisites.
    for (auto it = topo.order.rbegin(); it != topo.order.rend(); ++it) {
        const uint32_t idx = *it;
        if (affected[idx] != 0u) {
            result.affected_dependents.push_back(idx);
        } else if (soft[idx] != 0u) {
            result.soft_dependents.push_back(idx);
        }
    }
    return result;
}

/**
 * @brief Audits all active nodes for missing active required dependencies.
 * @param p_nodes Contiguous plugin node states.
 * @param p_edges Contiguous dependency edges.
 * @return Vector of `(plugin_index, missing_dependency_index)` pairs.
 */
[[nodiscard]] inline std::vector<ActiveAuditEntry> validate_active_set(
        std::span<const PluginNodeStatePOD> p_nodes,
        std::span<const PluginDependencyEdgePOD> p_edges) {
    std::vector<ActiveAuditEntry> violations;
    const size_t n = p_nodes.size();
    for (const auto &edge : p_edges) {
        if (edge.is_optional != 0u) {
            continue;
        }
        if (!detail::is_valid_index(edge.plugin_index, n) ||
            !detail::is_valid_index(edge.dependency_index, n)) {
            continue;
        }
        if (p_nodes[edge.plugin_index].active != 0u && p_nodes[edge.dependency_index].active == 0u) {
            violations.push_back({edge.plugin_index, edge.dependency_index});
        }
    }
    return violations;
}

} // namespace ideam::core::project_tools

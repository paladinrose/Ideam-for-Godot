#pragma once

/**
 * @file budget_distribution_core.h
 * @brief Pure C++26 DOD PODs and allocation-free solvers for arbitrary N-category weighted
 *        distributions, exact stratified batch quotas (Hamilton / largest-remainder), and
 *        deterministic weighted seeded sampling.
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/primitives`), zero `godot-cpp` includes.
 * @note Alignment & Layout: `BudgetCategoryPOD` is `alignas(32)` and exactly 32 bytes,
 *       trivially copyable and safe for contiguous SoA/AoS arena slices.
 * @note Thread-safety: All free functions are stateless and reentrant; callers own the
 *       passed spans and thread-local `SeedStreamPOD`.
 */

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <type_traits>

namespace ideam::core::primitives {

/**
 * @brief Visual/detail focus hierarchy tier shared by budgets, palettes, and stratification.
 */
enum class FocusTier : uint8_t {
    BACKGROUND   = 0u, ///< Ambient/uniform backdrop elements.
    SECONDARY    = 1u, ///< Local variance, supporting props, and transition bands.
    FOCAL        = 2u, ///< Primary landmarks, vignettes, and active stations.
    HERO_OUTLIER = 3u  ///< Hero characters, quest-givers, and intentional outliers (bypass-eligible).
};

inline constexpr uint8_t kBudgetCategoryFlagActive = 1u << 0;

/**
 * @brief Contiguous POD descriptor for a single category inside a normalized budget distribution.
 * @note Size: 32 bytes (`alignas(32)`), trivially copyable.
 */
struct alignas(32) BudgetCategoryPOD {
    uint32_t category_hash  = 0u;      ///< FNV-1a 32-bit hash of the category name.
    float    raw_weight     = 0.0f;    ///< Non-negative author-supplied weight.
    float    normalized_pct = 0.0f;    ///< Normalized share in `[0.0f, 1.0f]` summing to `1.0f`.
    float    cdf_upper      = 0.0f;    ///< Inclusive cumulative distribution upper bound.
    uint32_t tag_mask       = 0u;      ///< Optional compact bitmask of semantic tags.
    uint16_t min_quota      = 0u;      ///< Minimum guaranteed count in stratified batches.
    uint16_t max_quota      = 0xFFFFu; ///< Maximum allowed count in stratified batches (`0xFFFF` = unbounded).
    uint8_t  focus_tier     = 0u;      ///< `FocusTier` cast to `uint8_t`.
    uint8_t  flags          = kBudgetCategoryFlagActive; ///< Bit 0: active/enabled.
    uint8_t  reserved[6]    = {0};     ///< Explicit padding to 32 bytes.
};

static_assert(sizeof(BudgetCategoryPOD) == 32, "BudgetCategoryPOD must be exactly 32 bytes.");
static_assert(alignof(BudgetCategoryPOD) == 32, "BudgetCategoryPOD must be 32-byte aligned.");
static_assert(std::is_trivially_copyable_v<BudgetCategoryPOD>, "BudgetCategoryPOD must be trivially copyable.");
static_assert(std::is_standard_layout_v<BudgetCategoryPOD>, "BudgetCategoryPOD must be standard layout.");

/**
 * @brief Returns `true` when the category entry is marked active.
 * @param p_cat Category POD to inspect.
 * @return `true` if `kBudgetCategoryFlagActive` is set.
 */
[[nodiscard]] constexpr bool is_budget_category_active(const BudgetCategoryPOD &p_cat) noexcept {
    return (p_cat.flags & kBudgetCategoryFlagActive) != 0u;
}

/**
 * @brief Normalizes active category weights to sum to `1.0f` and rebuilds monotonic CDF bounds.
 *
 * Negative weights are clamped to `0.0f`. Inactive entries receive `0.0f` share and retain
 * the previous CDF upper bound. If all active entries have zero weight, weight is distributed
 * uniformly across all active entries.
 *
 * @param p_categories Contiguous mutable span of category descriptors.
 * @return `true` if at least one active category exists; `false` otherwise.
 */
inline bool normalize_budget_categories(std::span<BudgetCategoryPOD> p_categories) noexcept {
    double weight_sum = 0.0;
    uint32_t active_count = 0u;
    int64_t last_active = -1;

    for (size_t i = 0; i < p_categories.size(); ++i) {
        BudgetCategoryPOD &cat = p_categories[i];
        if (!is_budget_category_active(cat)) {
            cat.normalized_pct = 0.0f;
            continue;
        }
        const float clamped = (std::isfinite(cat.raw_weight) && cat.raw_weight > 0.0f) ? cat.raw_weight : 0.0f;
        cat.raw_weight = clamped;
        weight_sum += static_cast<double>(clamped);
        ++active_count;
        last_active = static_cast<int64_t>(i);
    }

    if (active_count == 0u || last_active < 0) {
        for (BudgetCategoryPOD &cat : p_categories) {
            cat.normalized_pct = 0.0f;
            cat.cdf_upper = 0.0f;
        }
        return false;
    }

    const bool use_uniform = (weight_sum <= 0.0);
    double cumulative = 0.0;
    for (size_t i = 0; i < p_categories.size(); ++i) {
        BudgetCategoryPOD &cat = p_categories[i];
        if (!is_budget_category_active(cat)) {
            cat.cdf_upper = static_cast<float>(cumulative);
            continue;
        }
        const double share = use_uniform
            ? (1.0 / static_cast<double>(active_count))
            : (static_cast<double>(cat.raw_weight) / weight_sum);
        cat.normalized_pct = static_cast<float>(share);
        cumulative += share;
        if (static_cast<int64_t>(i) == last_active) {
            cat.cdf_upper = 1.0f;
        } else {
            cat.cdf_upper = static_cast<float>(std::min(cumulative, 1.0));
        }
    }

    return true;
}

/**
 * @brief Draws a single active category index using the pre-normalized CDF bounds.
 * @param p_categories Normalized category span (call `normalize_budget_categories()` first).
 * @param r_rng Caller-owned deterministic RNG stream.
 * @return Selected index in `[0, p_categories.size())`, or `-1` if no active category exists.
 */
[[nodiscard]] inline int32_t sample_weighted_index(
        std::span<const BudgetCategoryPOD> p_categories,
        SeedStreamPOD &r_rng) noexcept {
    if (p_categories.empty()) {
        return -1;
    }

    const float u = r_rng.next_unit_float();
    int32_t last_active = -1;
    for (size_t i = 0; i < p_categories.size(); ++i) {
        const BudgetCategoryPOD &cat = p_categories[i];
        if (!is_budget_category_active(cat) || cat.normalized_pct <= 0.0f) {
            continue;
        }
        last_active = static_cast<int32_t>(i);
        if (u <= cat.cdf_upper) {
            return static_cast<int32_t>(i);
        }
    }
    return last_active;
}

/**
 * @brief Computes exact stratified integer quotas via the Largest Remainder (Hamilton) method
 *        while honoring per-category `min_quota` and `max_quota` bounds.
 *
 * Completely allocation-free and safe for arbitrary category counts `N`.
 *
 * @param p_categories Normalized category span.
 * @param p_total_count Target sum of assigned quotas.
 * @param r_out_counts Output span of size `>= p_categories.size()` receiving per-category counts.
 * @param p_tie_rng Optional RNG stream used to break exact remainder ties deterministically.
 * @return Actual total count assigned (equals `p_total_count` whenever min/max caps allow).
 */
inline uint32_t compute_stratified_quotas(
        std::span<const BudgetCategoryPOD> p_categories,
        uint32_t p_total_count,
        std::span<uint32_t> r_out_counts,
        SeedStreamPOD *p_tie_rng = nullptr) noexcept {
    const size_t n = std::min(p_categories.size(), r_out_counts.size());
    for (size_t i = 0; i < r_out_counts.size(); ++i) {
        r_out_counts[i] = 0u;
    }
    if (n == 0u || p_total_count == 0u) {
        return 0u;
    }

    // 1. Seed counts from floored ideal quotas clamped to [min_quota, max_quota].
    uint64_t assigned = 0u;
    for (size_t i = 0; i < n; ++i) {
        const BudgetCategoryPOD &cat = p_categories[i];
        if (!is_budget_category_active(cat)) {
            continue;
        }
        const uint32_t min_q = static_cast<uint32_t>(cat.min_quota);
        const uint32_t max_q = std::max<uint32_t>(min_q, static_cast<uint32_t>(cat.max_quota));
        const double ideal = static_cast<double>(cat.normalized_pct) * static_cast<double>(p_total_count);
        const uint32_t floored = static_cast<uint32_t>(std::floor(std::max(0.0, ideal)));
        const uint32_t clamped = std::clamp(floored, min_q, max_q);
        r_out_counts[i] = clamped;
        assigned += clamped;
    }

    // 2. If min_quota overshot total_count, trim down slots preferring lowest priority/smallest deficit.
    while (assigned > static_cast<uint64_t>(p_total_count)) {
        size_t best_idx = n;
        double worst_excess = -1e30;
        for (size_t i = 0; i < n; ++i) {
            const BudgetCategoryPOD &cat = p_categories[i];
            if (!is_budget_category_active(cat) || r_out_counts[i] == 0u) {
                continue;
            }
            const double ideal = static_cast<double>(cat.normalized_pct) * static_cast<double>(p_total_count);
            const double excess = static_cast<double>(r_out_counts[i]) - ideal;
            const bool is_above_min = r_out_counts[i] > static_cast<uint32_t>(cat.min_quota);
            const double score = excess + (is_above_min ? 1e6 : 0.0);
            if (score > worst_excess) {
                worst_excess = score;
                best_idx = i;
            }
        }
        if (best_idx == n) {
            break;
        }
        --r_out_counts[best_idx];
        --assigned;
    }

    // 3. Distribute remaining slots by largest fractional deficit (Hamilton method) respecting max_quota.
    const uint32_t tie_offset = (p_tie_rng != nullptr) ? p_tie_rng->next_range_u32(static_cast<uint32_t>(n)) : 0u;
    while (assigned < static_cast<uint64_t>(p_total_count)) {
        size_t best_idx = n;
        double best_deficit = -1e30;
        constexpr double kTieEps = 1e-12;

        for (size_t step = 0; step < n; ++step) {
            const size_t i = (step + static_cast<size_t>(tie_offset)) % n;
            const BudgetCategoryPOD &cat = p_categories[i];
            if (!is_budget_category_active(cat)) {
                continue;
            }
            const uint32_t min_q = static_cast<uint32_t>(cat.min_quota);
            const uint32_t max_q = std::max<uint32_t>(min_q, static_cast<uint32_t>(cat.max_quota));
            if (r_out_counts[i] >= max_q) {
                continue;
            }
            const double ideal = static_cast<double>(cat.normalized_pct) * static_cast<double>(p_total_count);
            const double deficit = ideal - static_cast<double>(r_out_counts[i]);
            if (best_idx == n || deficit > best_deficit + kTieEps) {
                best_deficit = deficit;
                best_idx = i;
            }
        }

        if (best_idx == n) {
            break;
        }
        ++r_out_counts[best_idx];
        ++assigned;
    }

    return static_cast<uint32_t>(assigned);
}

/**
 * @brief Populates an exact stratified batch of category indices and optionally Fisher-Yates shuffles it.
 * @param p_categories Normalized category span.
 * @param p_scratch_counts Caller-owned scratch buffer of length `>= p_categories.size()`.
 * @param r_out_indices Output span receiving category indices.
 * @param p_seed Deterministic seed for tie-breaking and Fisher-Yates shuffling.
 * @param p_shuffle When `true`, shuffles the output slice deterministically.
 * @return Number of indices written to `r_out_indices`.
 */
inline uint32_t fill_stratified_batch(
        std::span<const BudgetCategoryPOD> p_categories,
        std::span<uint32_t> p_scratch_counts,
        std::span<int32_t> r_out_indices,
        uint64_t p_seed,
        bool p_shuffle = true) noexcept {
    SeedStreamPOD rng(p_seed);
    const uint32_t target = static_cast<uint32_t>(r_out_indices.size());
    if (target == 0u || p_categories.empty() || p_scratch_counts.size() < p_categories.size()) {
        return 0u;
    }

    compute_stratified_quotas(p_categories, target, p_scratch_counts, &rng);

    uint32_t write_pos = 0u;
    for (size_t i = 0; i < p_categories.size() && write_pos < target; ++i) {
        const uint32_t c = p_scratch_counts[i];
        for (uint32_t k = 0; k < c && write_pos < target; ++k) {
            r_out_indices[write_pos++] = static_cast<int32_t>(i);
        }
    }

    if (p_shuffle && write_pos > 1u) {
        for (uint32_t i = write_pos - 1u; i > 0u; --i) {
            const uint32_t j = rng.next_range_u32(i + 1u);
            std::swap(r_out_indices[i], r_out_indices[j]);
        }
    }

    return write_pos;
}

} // namespace ideam::core::primitives

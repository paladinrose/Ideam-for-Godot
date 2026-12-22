#pragma once

/**
 * @file budget_quota_sampler_transform_logic.h
 * @brief Byte-sized Tier 0 `TransformLogic` filling an `int32_t` category-index buffer from
 *        `BudgetCategoryPOD` entries via exact Hamilton stratified quotas or weighted sampling.
 *
 * Uses 2 buffers (`target_buffer_id`, `categories_buffer_id`).
 * Intentionally omits `execute_range()` because exact stratified Hamilton quotas operate globally
 * across the entire batch.
 */

#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/budget_distribution_core.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/utilities/seed_stream.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief Populates an `int32_t` buffer with stratified or weighted category indices.
 */
template <typename T = int32_t>
struct alignas(64) BudgetQuotaSamplerTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::INT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 256u * sizeof(uint32_t); // Scratch for up to 256 categories

    static constexpr std::string_view display_name = "Budget Quota Sampler";
    static constexpr std::string_view ui_category  = "Primitives/Budget";

    uint32_t target_buffer_id     = INVALID_ID;
    uint32_t categories_buffer_id = INVALID_ID;
    uint64_t seed                 = 42ULL;
    uint8_t  stratified           = 1u;
    uint8_t  shuffle              = 1u;
    uint8_t  reserved_pad[46]     = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *name, godot::Variant::Type type, const char *hint = "") {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = type;
            if (hint[0] != '\0') d["hint_string"] = hint;
            props.push_back(d);
        };
        add_prop("categories_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("seed", godot::Variant::INT);
        add_prop("stratified", godot::Variant::BOOL);
        add_prop("shuffle", godot::Variant::BOOL);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))     target_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("categories_buffer_id")) categories_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["categories_buffer_id"]));
        if (p_props.has("seed"))                 seed                 = static_cast<uint64_t>(static_cast<int64_t>(p_props["seed"]));
        if (p_props.has("stratified"))           stratified           = static_cast<bool>(p_props["stratified"]) ? 1u : 0u;
        if (p_props.has("shuffle"))              shuffle              = static_cast<bool>(p_props["shuffle"]) ? 1u : 0u;
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        const GrantPartPOD *target_part = p_context.get_grant_part(target_buffer_id);
        const GrantPartPOD *cats_part = p_context.get_grant_part(categories_buffer_id);
        if (!target_part || !target_part->raw_base_ptr || !cats_part || !cats_part->raw_base_ptr) {
            return;
        }
        const size_t cat_count = cats_part->capacity_bytes / sizeof(primitives::BudgetCategoryPOD);
        const int64_t elem_count = target_part->selection.capacity;
        if (cat_count == 0u || elem_count <= 0) {
            return;
        }
        const std::span<const primitives::BudgetCategoryPOD> cats(
                reinterpret_cast<const primitives::BudgetCategoryPOD *>(cats_part->raw_base_ptr),
                cat_count);

        if (stratified != 0u && cat_count <= 256u) {
            uint32_t stack_scratch[256] = {0};
            uint32_t *scratch_ptr = p_context.local_workspace
                ? reinterpret_cast<uint32_t *>(p_context.local_workspace)
                : stack_scratch;
            std::span<int32_t> out_span(reinterpret_cast<int32_t *>(target_part->raw_base_ptr), static_cast<size_t>(elem_count));
            primitives::fill_stratified_batch(cats, std::span<uint32_t>(scratch_ptr, cat_count), out_span, seed, shuffle != 0u);
        } else {
            const SeedStreamPOD root_rng(seed);
            for (int64_t i = 0; i < elem_count; ++i) {
                SeedStreamPOD lane_rng = root_rng.fork(static_cast<uint64_t>(i));
                p_view[i] = static_cast<T>(primitives::sample_weighted_index(cats, lane_rng));
            }
        }
    }
};

static_assert(sizeof(BudgetQuotaSamplerTransformLogic<>) == 64);
static_assert(IsTransformLogic<BudgetQuotaSamplerTransformLogic<>>);

} // namespace ideam::core

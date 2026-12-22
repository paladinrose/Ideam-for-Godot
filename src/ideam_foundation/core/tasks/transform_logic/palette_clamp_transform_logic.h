#pragma once

/**
 * @file palette_clamp_transform_logic.h
 * @brief Byte-sized, range-parallel Tier 0 `TransformLogic` clamping `godot::Color` arrays
 *        against `PaletteTierClampPOD` envelopes indexed by `selection.lod_levels[]` (when present).
 *
 * Uses 2 buffers (`target_buffer_id`, `clamp_buffer_id`).
 * Implements `execute_range()` for automatic `WorkerThreadPool` 64-element slicing.
 */

#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/palette_budget_core.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief Clamps a `Color` buffer in place against per-tier HSV/value/contrast envelopes.
 */
template <typename T = godot::Color>
struct alignas(64) PaletteClampTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::COLOR;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Palette Budget Clamp";
    static constexpr std::string_view ui_category  = "Primitives/Color";

    uint32_t target_buffer_id = INVALID_ID;
    uint32_t clamp_buffer_id  = INVALID_ID;
    uint8_t  force_bypass     = 0u;
    uint8_t  reserved_pad[55] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        godot::Dictionary cbuf;
        cbuf["name"] = "clamp_buffer_id";
        cbuf["type"] = godot::Variant::INT;
        cbuf["hint_string"] = "buffer_option";
        props.push_back(cbuf);

        godot::Dictionary fb;
        fb["name"] = "force_bypass";
        fb["type"] = godot::Variant::BOOL;
        props.push_back(fb);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("clamp_buffer_id"))  clamp_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["clamp_buffer_id"]));
        if (p_props.has("force_bypass"))     force_bypass     = static_cast<bool>(p_props["force_bypass"]) ? 1u : 0u;
    }

    template <typename T_View, typename T_Strategy>
    void execute_range(
            const TaskContextPOD &p_context,
            T_View &p_view,
            int64_t p_start,
            int64_t p_count) const noexcept {
        if (force_bypass != 0u || p_count <= 0) return;
        const GrantPartPOD *target_part = p_context.get_grant_part(target_buffer_id);
        const GrantPartPOD *clamp_part = p_context.get_grant_part(clamp_buffer_id);
        if (!target_part || !clamp_part || !clamp_part->raw_base_ptr || clamp_part->capacity_bytes < sizeof(primitives::PaletteTierClampPOD)) {
            return;
        }
        const size_t clamp_count = clamp_part->capacity_bytes / sizeof(primitives::PaletteTierClampPOD);
        const auto *clamps = reinterpret_cast<const primitives::PaletteTierClampPOD *>(clamp_part->raw_base_ptr);
        const uint8_t *lods = target_part->selection.lod_levels;

        const int64_t end = p_start + p_count;
        for (int64_t i = p_start; i < end; ++i) {
            const size_t tier_idx = (lods && clamp_count >= 4u) ? static_cast<size_t>(lods[i] & 3u) : 0u;
            godot::Color &col = p_view[i];
            const primitives::LinearColorPOD in{col.r, col.g, col.b, col.a};
            const primitives::LinearColorPOD out = primitives::clamp_color(in, clamps[tier_idx], false);
            col.r = out.r;
            col.g = out.g;
            col.b = out.b;
            col.a = out.a;
        }
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        const GrantPartPOD *target_part = p_context.get_grant_part(target_buffer_id);
        if (!target_part || !target_part->raw_base_ptr) return;
        const int64_t total = target_part->selection.capacity;
        if (total <= 0) return;
        execute_range<T_View, T_Strategy>(p_context, p_view, 0, total);
    }
};

static_assert(sizeof(PaletteClampTransformLogic<>) == 64);
static_assert(IsTransformLogic<PaletteClampTransformLogic<>>);

} // namespace ideam::core

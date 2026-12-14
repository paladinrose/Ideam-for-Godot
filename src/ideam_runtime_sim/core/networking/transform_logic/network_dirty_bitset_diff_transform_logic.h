#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/networking/networking_determinism.h"
#include "core/networking/networking_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief `NetworkDirtyBitsetDiffTransformLogic<T, T_Strategy, T_View>`
 *
 * Compares elements in `target_buffer_id` against `baseline_buffer_id` with epsilon
 * tolerance and sets `dirty_bit_value` inside `dirty_mask_buffer_id`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkDirtyBitsetDiffTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::ANY_NUMERIC | DataType::GODOT_VECTOR_TYPES;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Network Dirty Bitset Diff";
    static constexpr std::string_view ui_category  = "Networking/Replication";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id     = INVALID_ID;
    uint32_t baseline_buffer_id   = INVALID_ID;
    uint32_t dirty_mask_buffer_id = INVALID_ID;
    float change_epsilon          = 0.0001f;
    uint32_t dirty_bit_value      = 1u;
    bool canonicalize_floats      = true;
    bool update_baseline_on_diff  = false;
    uint8_t reserved_padding[42]  = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_buffer_id");
        add_buf("baseline_buffer_id");
        add_buf("dirty_mask_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = 0;
            d["hint_string"] = "";
            props.push_back(d);
        };
        add_prop("change_epsilon", godot::Variant::FLOAT, 0.0001f);
        add_prop("dirty_bit_value", godot::Variant::INT, 1);
        add_prop("canonicalize_floats", godot::Variant::BOOL, true);
        add_prop("update_baseline_on_diff", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("baseline_buffer_id")) {
            baseline_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["baseline_buffer_id"]));
        }
        if (p_props.has("dirty_mask_buffer_id")) {
            dirty_mask_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["dirty_mask_buffer_id"]));
        }
        if (p_props.has("change_epsilon")) {
            change_epsilon = std::max(0.0f, static_cast<float>(p_props["change_epsilon"]));
        }
        if (p_props.has("dirty_bit_value")) {
            dirty_bit_value = static_cast<uint32_t>(static_cast<int64_t>(p_props["dirty_bit_value"]));
        }
        if (p_props.has("canonicalize_floats")) {
            canonicalize_floats = static_cast<bool>(p_props["canonicalize_floats"]);
        }
        if (p_props.has("update_baseline_on_diff")) {
            update_baseline_on_diff = static_cast<bool>(p_props["update_baseline_on_diff"]);
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_range(
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view,
        int64_t p_start,
        int64_t p_count
    ) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            if (p_count <= 0) {
                return;
            }
            const GrantPartPOD *cur_part  = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            const GrantPartPOD *base_part = p_ctx.get_grant_part(baseline_buffer_id);
            const GrantPartPOD *mask_part = p_ctx.get_grant_part(dirty_mask_buffer_id);
            if (!cur_part || !cur_part->raw_base_ptr ||
                !base_part || !base_part->raw_base_ptr ||
                !mask_part || !mask_part->raw_base_ptr) {
                return;
            }

            const uint32_t cur_stride  = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), cur_part->element_stride);
            const uint32_t base_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), base_part->element_stride);
            const uint32_t mask_stride = std::max<uint32_t>(sizeof(uint32_t), mask_part->element_stride);

            const int64_t total = std::min<int64_t>({
                static_cast<int64_t>(cur_part->capacity_bytes / cur_stride),
                static_cast<int64_t>(base_part->capacity_bytes / base_stride),
                static_cast<int64_t>(mask_part->capacity_bytes / mask_stride)
            });
            const int64_t end = std::min<int64_t>(total, p_start + p_count);

            for (int64_t i = std::max<int64_t>(0, p_start); i < end; ++i) {
                const auto &cur  = *reinterpret_cast<const ValueType *>(cur_part->raw_base_ptr + static_cast<size_t>(i) * cur_stride);
                auto &base       = *reinterpret_cast<ValueType *>(base_part->raw_base_ptr + static_cast<size_t>(i) * base_stride);
                auto &mask       = *reinterpret_cast<uint32_t *>(mask_part->raw_base_ptr + static_cast<size_t>(i) * mask_stride);

                bool dirty = false;
                if constexpr (std::is_same_v<ValueType, float>) {
                    const float a = canonicalize_floats ? networking::canonicalize_float32(cur) : cur;
                    const float b = canonicalize_floats ? networking::canonicalize_float32(base) : base;
                    dirty = std::abs(a - b) > change_epsilon;
                } else if constexpr (std::is_same_v<ValueType, double>) {
                    const double a = canonicalize_floats ? networking::canonicalize_float64(cur) : cur;
                    const double b = canonicalize_floats ? networking::canonicalize_float64(base) : base;
                    dirty = std::abs(a - b) > static_cast<double>(change_epsilon);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    dirty = (cur - base).length_squared() > (change_epsilon * change_epsilon);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector3>) {
                    dirty = (cur - base).length_squared() > (change_epsilon * change_epsilon);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector4>) {
                    dirty = (cur - base).length_squared() > (change_epsilon * change_epsilon);
                } else {
                    dirty = (cur != base);
                }

                if (dirty) {
                    mask |= dirty_bit_value;
                    if (update_baseline_on_diff) {
                        base = cur;
                    }
                }
            }
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        const GrantPartPOD *part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
        if (!part) {
            return;
        }
        execute_range<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view, 0, part->selection.element_count);
    }
};

static_assert(sizeof(NetworkDirtyBitsetDiffTransformLogic<>) == 64, "NetworkDirtyBitsetDiffTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<NetworkDirtyBitsetDiffTransformLogic<>>, "NetworkDirtyBitsetDiffTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

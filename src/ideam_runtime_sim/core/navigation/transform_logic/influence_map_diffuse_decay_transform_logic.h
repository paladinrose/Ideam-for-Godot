#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/strategies.h"
#include "core/memory/views/swap_view.h"
#include "core/navigation/navigation_common.h"
#include "core/navigation/navigation_ops.h"
#include "core/navigation/navigation_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `InfluenceMapDiffuseDecayTransformLogic<T>`
 *
 * Advances a contiguous 2D float influence map with 5-point Laplacian diffusion and
 * exponential/linear decay over a double-buffered `SwapView`, supporting `WorkerThreadPool`
 * row slicing via `execute_range`.
 */
template <typename T = float>
struct alignas(64) InfluenceMapDiffuseDecayTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SwapView<ValueType, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::SWAP_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::FLOAT32;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Influence Map Diffuse & Decay";
    static constexpr std::string_view ui_category  = "Navigation/InfluenceMap";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id    = INVALID_ID; ///< 4B: Double-buffered float influence grid
    int32_t grid_width           = 64;         ///< 4B: Grid columns
    int32_t grid_height          = 64;         ///< 4B: Grid rows
    float decay_rate             = 0.5f;       ///< 4B: Decay rate
    float diffusion_rate         = 0.2f;       ///< 4B: Diffusion factor [0, 1]
    float min_value              = -10.0f;     ///< 4B: Clamp minimum
    float max_value              = 10.0f;      ///< 4B: Clamp maximum
    uint8_t decay_mode           = static_cast<uint8_t>(InfluenceDecayMode::INFLUENCE_DECAY_EXPONENTIAL); ///< 1B
    uint8_t reserved_padding[35] = {0};        ///< 35B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary buf_prop;
        buf_prop["name"]        = "target_buffer_id";
        buf_prop["type"]        = godot::Variant::INT;
        buf_prop["hint_string"] = "buffer_option";
        props.push_back(buf_prop);

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def,
                            int p_hint = 0, const char *p_hint_str = "") {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = p_hint;
            d["hint_string"] = p_hint_str;
            props.push_back(d);
        };
        add_prop("grid_width", godot::Variant::INT, 64);
        add_prop("grid_height", godot::Variant::INT, 64);
        add_prop("decay_rate", godot::Variant::FLOAT, 0.5f);
        add_prop("diffusion_rate", godot::Variant::FLOAT, 0.2f);
        add_prop("min_value", godot::Variant::FLOAT, -10.0f);
        add_prop("max_value", godot::Variant::FLOAT, 10.0f);
        add_prop("decay_mode", godot::Variant::INT, 0, 2, "Exponential,Linear");
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("grid_width")) {
            grid_width = std::max<int32_t>(1, static_cast<int32_t>(p_props["grid_width"]));
        }
        if (p_props.has("grid_height")) {
            grid_height = std::max<int32_t>(1, static_cast<int32_t>(p_props["grid_height"]));
        }
        if (p_props.has("decay_rate")) {
            decay_rate = std::max(0.0f, static_cast<float>(p_props["decay_rate"]));
        }
        if (p_props.has("diffusion_rate")) {
            diffusion_rate = std::clamp(static_cast<float>(p_props["diffusion_rate"]), 0.0f, 1.0f);
        }
        if (p_props.has("min_value")) {
            min_value = static_cast<float>(p_props["min_value"]);
        }
        if (p_props.has("max_value")) {
            max_value = static_cast<float>(p_props["max_value"]);
        }
        if (p_props.has("decay_mode")) {
            decay_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["decay_mode"]), 0, 1));
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_range(
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view,
        int64_t p_start,
        int64_t p_count
    ) const {
        if constexpr (std::is_same_v<T_ActiveStrategy, FlatStrategy> &&
                      requires { p_view.read_head; p_view.write_head; }) {
            if (p_count <= 0 || grid_width <= 0 || grid_height <= 0 || !p_view.read_head || !p_view.write_head) {
                return;
            }
            const GrantPartPOD *part = navigation::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!part) {
                return;
            }
            const size_t total_cells = static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
            if (part->capacity_bytes < total_cells * sizeof(float)) {
                return;
            }

            const int32_t row_start = std::clamp<int32_t>(static_cast<int32_t>(p_start / grid_width), 0, grid_height);
            const int32_t row_end   = std::clamp<int32_t>(
                static_cast<int32_t>((p_start + p_count + grid_width - 1) / grid_width),
                row_start,
                grid_height
            );

            InfluenceMapDescPOD desc{};
            desc.width          = grid_width;
            desc.height         = grid_height;
            desc.decay_rate     = decay_rate;
            desc.diffusion_rate = diffusion_rate;
            desc.min_value      = min_value;
            desc.max_value      = max_value;
            desc.dt             = std::max(0.0f, static_cast<float>(p_ctx.delta));
            desc.decay_mode     = static_cast<InfluenceDecayMode>(decay_mode);

            navigation::step_influence_map_diffusion_decay_range(
                reinterpret_cast<const float *>(p_view.read_head),
                reinterpret_cast<float *>(p_view.write_head),
                desc,
                row_start,
                row_end
            );
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        execute_range<T_ActiveView, T_ActiveStrategy>(
            p_ctx, p_view, 0, static_cast<int64_t>(grid_width) * static_cast<int64_t>(grid_height)
        );
    }
};

static_assert(sizeof(InfluenceMapDiffuseDecayTransformLogic<>) == 64, "InfluenceMapDiffuseDecayTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<InfluenceMapDiffuseDecayTransformLogic<>>, "InfluenceMapDiffuseDecayTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

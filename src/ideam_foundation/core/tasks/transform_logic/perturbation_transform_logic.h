#pragma once

/**
 * @file perturbation_transform_logic.h
 * @brief Byte-sized, range-parallel Tier 0 `TransformLogic` applying deterministic
 *        `PerturbationProfilePOD` jitter to `Vector3` positions respecting optional `SpatialZonePOD` exclusions.
 *
 * Uses 3 buffers (`target_buffer_id`, `profile_buffer_id`, optional `zones_buffer_id`).
 * Implements `execute_range()` for automatic `WorkerThreadPool` 64-element slicing.
 */

#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/perturbation_profile_core.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/utilities/seed_stream.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief Applies seeded bounded position perturbation in place across `Vector3` buffers.
 */
template <typename T = godot::Vector3>
struct alignas(64) PerturbationTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Perturbation Jitter";
    static constexpr std::string_view ui_category  = "Primitives/Spatial";

    uint32_t target_buffer_id  = INVALID_ID;
    uint32_t profile_buffer_id = INVALID_ID;
    uint32_t zones_buffer_id   = INVALID_ID;
    uint32_t pad0              = 0u;
    uint64_t seed              = 1337ULL;
    uint8_t  reserved_pad[40]  = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *name, godot::Variant::Type type, const char *hint = "") {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = type;
            if (hint[0] != '\0') d["hint_string"] = hint;
            props.push_back(d);
        };
        add_prop("profile_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("zones_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("seed", godot::Variant::INT);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))  target_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("profile_buffer_id")) profile_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["profile_buffer_id"]));
        if (p_props.has("zones_buffer_id"))   zones_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["zones_buffer_id"]));
        if (p_props.has("seed"))              seed              = static_cast<uint64_t>(static_cast<int64_t>(p_props["seed"]));
    }

    template <typename T_View, typename T_Strategy>
    void execute_range(
            const TaskContextPOD &p_context,
            T_View &p_view,
            int64_t p_start,
            int64_t p_count) const noexcept {
        if (p_count <= 0) return;
        const GrantPartPOD *prof_part = p_context.get_grant_part(profile_buffer_id);
        if (!prof_part || !prof_part->raw_base_ptr || prof_part->capacity_bytes < sizeof(primitives::PerturbationProfilePOD)) {
            return;
        }
        const auto &profile = *reinterpret_cast<const primitives::PerturbationProfilePOD *>(prof_part->raw_base_ptr);

        std::span<const primitives::SpatialZonePOD> zones;
        if (const GrantPartPOD *z_part = p_context.get_grant_part(zones_buffer_id)) {
            if (z_part->raw_base_ptr && z_part->capacity_bytes >= sizeof(primitives::SpatialZonePOD)) {
                zones = std::span<const primitives::SpatialZonePOD>(
                        reinterpret_cast<const primitives::SpatialZonePOD *>(z_part->raw_base_ptr),
                        z_part->capacity_bytes / sizeof(primitives::SpatialZonePOD));
            }
        }

        const SeedStreamPOD root_rng(seed);
        const int64_t end = p_start + p_count;
        for (int64_t i = p_start; i < end; ++i) {
            godot::Vector3 &pos = p_view[i];
            const float base[3] = {pos.x, pos.y, pos.z};
            SeedStreamPOD lane_rng = root_rng.fork(static_cast<uint64_t>(i));
            const auto sample = primitives::evaluate_perturbation(profile, base, lane_rng, zones);
            pos.x += sample.delta_position[0];
            pos.y += sample.delta_position[1];
            pos.z += sample.delta_position[2];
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

static_assert(sizeof(PerturbationTransformLogic<>) == 64);
static_assert(IsTransformLogic<PerturbationTransformLogic<>>);

} // namespace ideam::core

#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/physics/physics_common.h"
#include "core/physics/physics_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief `BoundaryConstraintTransformLogic<T>`
 *
 * Enforces spatial AABB limits (`CLAMP`, `WRAP`, `BOUNCE`). Bouncing automatically inverts
 * and dampens the corresponding velocity axis in `velocity_buffer_id`.
 */
template <typename T = godot::Vector3>
struct alignas(64) BoundaryConstraintTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::ANY_VECTOR3;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Boundary Constraint";
    static constexpr std::string_view ui_category  = "Physics/Constraints";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t position_buffer_id   = INVALID_ID;          ///< 4B: Primary position buffer
    uint32_t velocity_buffer_id   = INVALID_ID;          ///< 4B: Optional velocity buffer (for BOUNCE)
    T bounds_min{};                                      ///< 12B (Vector3/Vector3i): Minimum AABB corner
    T bounds_max{};                                      ///< 12B (Vector3/Vector3i): Maximum AABB corner
    float bounce_dampening        = 0.8f;                ///< 4B: Velocity reflection multiplier
    BoundaryMode mode             = BoundaryMode::CLAMP; ///< 1B: Clamp / Wrap / Bounce mode
    uint8_t reserved_padding[27]  = {0};                 ///< 27B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary pos_prop;
        pos_prop["name"]        = "position_buffer_id";
        pos_prop["type"]        = godot::Variant::INT;
        pos_prop["hint_string"] = "buffer_option";
        props.push_back(pos_prop);

        godot::Dictionary vel_prop;
        vel_prop["name"]        = "velocity_buffer_id";
        vel_prop["type"]        = godot::Variant::INT;
        vel_prop["hint_string"] = "buffer_option";
        props.push_back(vel_prop);

        godot::Dictionary mode_prop;
        mode_prop["name"]        = "mode";
        mode_prop["type"]        = godot::Variant::INT;
        mode_prop["hint"]        = godot::PROPERTY_HINT_ENUM;
        mode_prop["hint_string"] = "Clamp,Wrap,Bounce";
        props.push_back(mode_prop);

        godot::Dictionary damp_prop;
        damp_prop["name"]        = "bounce_dampening";
        damp_prop["type"]        = godot::Variant::FLOAT;
        damp_prop["default"]     = 0.8f;
        damp_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        damp_prop["hint_string"] = "0.0,2.0,0.01";
        props.push_back(damp_prop);

        godot::Dictionary type_hints;
        godot::Dictionary float_vec_hint;
        float_vec_hint["type"]        = godot::Variant::VECTOR3;
        float_vec_hint["hint"]        = godot::PROPERTY_HINT_NONE;
        float_vec_hint["hint_string"] = "suffix:m";

        godot::Dictionary int_vec_hint;
        int_vec_hint["type"]        = godot::Variant::VECTOR3I;
        int_vec_hint["hint"]        = godot::PROPERTY_HINT_NONE;
        int_vec_hint["hint_string"] = "";

        type_hints[static_cast<uint32_t>(MemoryTypes::VECTOR3)]  = float_vec_hint;
        type_hints[static_cast<uint32_t>(MemoryTypes::VECTOR3D)] = float_vec_hint;
        type_hints[static_cast<uint32_t>(MemoryTypes::VECTOR3I)] = int_vec_hint;

        godot::Dictionary min_prop;
        min_prop["name"]       = "bounds_min";
        min_prop["type"]       = "T";
        min_prop["type_hints"] = type_hints;
        props.push_back(min_prop);

        godot::Dictionary max_prop;
        max_prop["name"]       = "bounds_max";
        max_prop["type"]       = "T";
        max_prop["type_hints"] = type_hints;
        props.push_back(max_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return position_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("position_buffer_id")) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["position_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && position_buffer_id == INVALID_ID) {
            position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("velocity_buffer_id")) {
            velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["velocity_buffer_id"]));
        }
        if (p_props.has("mode")) {
            mode = static_cast<BoundaryMode>(std::clamp<int64_t>(static_cast<int64_t>(p_props["mode"]), 0, 2));
        }
        if (p_props.has("bounce_dampening")) {
            bounce_dampening = static_cast<float>(p_props["bounce_dampening"]);
        }
        if (p_props.has("bounds_min")) {
            bounds_min = static_cast<T>(p_props["bounds_min"]);
        }
        if (p_props.has("bounds_max")) {
            bounds_max = static_cast<T>(p_props["bounds_max"]);
        }
    }

    template <typename T_View, typename T_Strategy>
    inline void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        const GrantPartPOD *pos_part = physics::detail::resolve_primary_grant_part(p_context, position_buffer_id);
        if (!pos_part) {
            return;
        }
        const MemoryBufferSelectionPOD &sel = pos_part->selection;
        const int64_t pos_cap = static_cast<int64_t>(pos_part->capacity_bytes / sizeof(T));
        int64_t count = (sel.element_count > 0) ? std::min(sel.element_count, pos_cap) : pos_cap;
        if (count <= 0) {
            return;
        }

        T *velocities = nullptr;
        int64_t vel_cap = 0;
        if (mode == BoundaryMode::BOUNCE && velocity_buffer_id != INVALID_ID) {
            if (const GrantPartPOD *vel_part = p_context.get_grant_part(velocity_buffer_id)) {
                if (vel_part->raw_base_ptr) {
                    velocities = reinterpret_cast<T *>(vel_part->raw_base_ptr);
                    vel_cap = static_cast<int64_t>(vel_part->capacity_bytes / sizeof(T));
                }
            }
        }

        for (int64_t i = 0; i < count; ++i) {
            T pos = physics::detail::read_view_1d<T>(p_view, i);
            bool modified = false;
            T *vel_ptr = (velocities && i < vel_cap) ? &velocities[i] : nullptr;

            pos.x = _resolve_axis(pos.x, bounds_min.x, bounds_max.x, vel_ptr, 0, modified);
            pos.y = _resolve_axis(pos.y, bounds_min.y, bounds_max.y, vel_ptr, 1, modified);
            pos.z = _resolve_axis(pos.z, bounds_min.z, bounds_max.z, vel_ptr, 2, modified);

            if (modified) {
                physics::detail::write_view_1d<T>(p_view, i, pos);
            }
        }
    }

private:
    template <typename T_Scalar>
    [[nodiscard]] inline T_Scalar _resolve_axis(
        T_Scalar p_val,
        T_Scalar p_min,
        T_Scalar p_max,
        T *p_vel,
        int p_axis,
        bool &r_modified
    ) const noexcept {
        if (p_val < p_min) {
            r_modified = true;
            if (mode == BoundaryMode::WRAP) {
                return p_max;
            }
            if (mode == BoundaryMode::BOUNCE && p_vel) {
                if (p_axis == 0) p_vel->x = static_cast<decltype(p_vel->x)>(p_vel->x * -bounce_dampening);
                if (p_axis == 1) p_vel->y = static_cast<decltype(p_vel->y)>(p_vel->y * -bounce_dampening);
                if (p_axis == 2) p_vel->z = static_cast<decltype(p_vel->z)>(p_vel->z * -bounce_dampening);
            }
            return p_min;
        }
        if (p_val > p_max) {
            r_modified = true;
            if (mode == BoundaryMode::WRAP) {
                return p_min;
            }
            if (mode == BoundaryMode::BOUNCE && p_vel) {
                if (p_axis == 0) p_vel->x = static_cast<decltype(p_vel->x)>(p_vel->x * -bounce_dampening);
                if (p_axis == 1) p_vel->y = static_cast<decltype(p_vel->y)>(p_vel->y * -bounce_dampening);
                if (p_axis == 2) p_vel->z = static_cast<decltype(p_vel->z)>(p_vel->z * -bounce_dampening);
            }
            return p_max;
        }
        return p_val;
    }
};

static_assert(sizeof(BoundaryConstraintTransformLogic<godot::Vector3>) == 64, "BoundaryConstraintTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<BoundaryConstraintTransformLogic<godot::Vector3>>, "BoundaryConstraintTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core

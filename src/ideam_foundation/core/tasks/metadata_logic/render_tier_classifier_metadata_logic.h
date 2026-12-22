#pragma once

/**
 * @file render_tier_classifier_metadata_logic.h
 * @brief Wave 1 Tier 0 `MetadataLogic` classifying entities into multi-representation LOD tiers
 *        (`0 = Impostor/HLOD`, `1 = LowPoly`, `2 = HighPoly + Vector Tile`, `3 = Live SDF`)
 *        and propagating cross-domain `group_masks[]` flags with zero sibling-pack includes.
 *
 * Uses 2 buffers (`target_buffer_id`, `entity_input_buffer_id`), well within the 4-buffer grant budget.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/render_tier_contract.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief Classifies entities by VR stereo screen-size + hysteresis + damage flags onto `lod_levels[]` and `group_masks[]`.
 */
template <typename T = godot::Vector3>
struct alignas(64) RenderTierClassifierMetadataLogic {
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

    static constexpr std::string_view display_name = "VR Render Tier Classifier (Wave 1)";
    static constexpr std::string_view ui_category  = "Primitives/Rendering";

    // --- Strictly 64-Byte Cache-Aligned State ---
    uint32_t target_buffer_id       = INVALID_ID; // 4B
    uint32_t entity_input_buffer_id = INVALID_ID; // 4B
    float    eye_x                  = 0.0f;       // 4B
    float    eye_y                  = 0.0f;       // 4B -> 16B
    float    eye_z                  = 0.0f;       // 4B
    float    ipd_half               = 0.032f;     // 4B (64mm default stereo IPD)
    float    focal_scale            = 900.0f;     // 4B
    float    tier0_max_px           = 24.0f;      // 4B -> 32B
    float    tier1_max_px           = 96.0f;      // 4B
    float    tier2_max_px           = 280.0f;     // 4B
    float    hysteresis_ratio       = 0.12f;      // 4B
    float    max_sdf_distance       = 12.0f;      // 4B -> 48B
    uint8_t  write_lod_levels       = 1u;         // 1B
    uint8_t  write_group_masks      = 1u;         // 1B
    uint8_t  reserved_pad[14]       = {0u};       // 14B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *name, godot::Variant::Type type, const char *hint = "") {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = type;
            if (hint[0] != '\0') d["hint_string"] = hint;
            props.push_back(d);
        };
        add_prop("entity_input_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("eye_x", godot::Variant::FLOAT);
        add_prop("eye_y", godot::Variant::FLOAT);
        add_prop("eye_z", godot::Variant::FLOAT);
        add_prop("ipd_half", godot::Variant::FLOAT);
        add_prop("focal_scale", godot::Variant::FLOAT);
        add_prop("tier0_max_px", godot::Variant::FLOAT);
        add_prop("tier1_max_px", godot::Variant::FLOAT);
        add_prop("tier2_max_px", godot::Variant::FLOAT);
        add_prop("hysteresis_ratio", godot::Variant::FLOAT);
        add_prop("max_sdf_distance", godot::Variant::FLOAT);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))       target_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("entity_input_buffer_id")) entity_input_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["entity_input_buffer_id"]));
        if (p_props.has("eye_x"))                  eye_x                  = static_cast<float>(static_cast<double>(p_props["eye_x"]));
        if (p_props.has("eye_y"))                  eye_y                  = static_cast<float>(static_cast<double>(p_props["eye_y"]));
        if (p_props.has("eye_z"))                  eye_z                  = static_cast<float>(static_cast<double>(p_props["eye_z"]));
        if (p_props.has("ipd_half"))               ipd_half               = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["ipd_half"])));
        if (p_props.has("focal_scale"))            focal_scale            = std::max(1.0f, static_cast<float>(static_cast<double>(p_props["focal_scale"])));
        if (p_props.has("tier0_max_px"))           tier0_max_px           = std::max(1.0f, static_cast<float>(static_cast<double>(p_props["tier0_max_px"])));
        if (p_props.has("tier1_max_px"))           tier1_max_px           = std::max(2.0f, static_cast<float>(static_cast<double>(p_props["tier1_max_px"])));
        if (p_props.has("tier2_max_px"))           tier2_max_px           = std::max(3.0f, static_cast<float>(static_cast<double>(p_props["tier2_max_px"])));
        if (p_props.has("hysteresis_ratio"))       hysteresis_ratio       = std::clamp(static_cast<float>(static_cast<double>(p_props["hysteresis_ratio"])), 0.0f, 0.45f);
        if (p_props.has("max_sdf_distance"))       max_sdf_distance       = std::max(0.1f, static_cast<float>(static_cast<double>(p_props["max_sdf_distance"])));
        if (p_props.has("write_lod_levels"))       write_lod_levels       = static_cast<bool>(p_props["write_lod_levels"]) ? 1u : 0u;
        if (p_props.has("write_group_masks"))      write_group_masks      = static_cast<bool>(p_props["write_group_masks"]) ? 1u : 0u;
    }

    template <typename T_View, typename T_Strategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_context,
        T_View &p_view
    ) const noexcept {
        (void)p_view;
        const int64_t limit = r_selection.capacity;
        if (limit <= 0) {
            return;
        }
        const GrantPartPOD *in_part = p_context.get_grant_part(entity_input_buffer_id);
        if (!in_part || !in_part->raw_base_ptr || in_part->capacity_bytes < sizeof(RenderTierEntityInputPOD)) {
            return;
        }
        const auto *inputs = reinterpret_cast<const RenderTierEntityInputPOD *>(in_part->raw_base_ptr);
        const int64_t input_count = static_cast<int64_t>(in_part->capacity_bytes / sizeof(RenderTierEntityInputPOD));

        const float eye_l[3] = {eye_x - ipd_half, eye_y, eye_z};
        const float eye_r[3] = {eye_x + ipd_half, eye_y, eye_z};

        auto classify_one = [&](int64_t idx) noexcept {
            if (idx < 0 || idx >= input_count) {
                return;
            }
            const auto res = classify_render_tier_vr(
                inputs[idx],
                eye_l,
                eye_r,
                focal_scale,
                tier0_max_px,
                tier1_max_px,
                tier2_max_px,
                hysteresis_ratio,
                max_sdf_distance
            );
            if (write_lod_levels != 0u && r_selection.lod_levels) {
                r_selection.lod_levels[idx] = static_cast<uint8_t>(res.tier);
            }
            if (write_group_masks != 0u && r_selection.group_masks) {
                const uint32_t old_mask = r_selection.group_masks[idx];
                r_selection.group_masks[idx] = (old_mask & ~render_tier_flags::MANAGED_MASK) | res.group_mask;
            }
        };

        r_selection.for_each_selected(
            limit,
            [&](int64_t start, int64_t count) noexcept {
                for (int64_t i = 0; i < count; ++i) {
                    classify_one(start + i);
                }
            },
            classify_one
        );
    }
};

static_assert(sizeof(RenderTierClassifierMetadataLogic<>) == 64, "RenderTierClassifierMetadataLogic must be 64 bytes.");
static_assert(IsMetadataLogic<RenderTierClassifierMetadataLogic<>>, "RenderTierClassifierMetadataLogic must satisfy IsMetadataLogic.");

} // namespace ideam::core

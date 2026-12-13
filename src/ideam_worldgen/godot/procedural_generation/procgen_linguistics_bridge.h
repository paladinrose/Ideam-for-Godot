#pragma once

/**
 * @file procgen_linguistics_bridge.h
 * @brief Cycle-free neutral `ToolRegistry` & reflection bridge for optional `IdeamLinguistics` seme masks.
 */

#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::godot_ext::procgen::detail {

/// Neutral `ToolRegistry` service ID optionally registered by `ideam_narrative_ai` (`IdeamLinguistics`).
inline constexpr const char *IDEAM_LINGUISTICS_SEME_SERVICE_ID = "ideam.linguistics.seme_extractor";

/**
 * @brief Extracts low 32-bit nuclear and peripheral seme masks from an opaque tag-set `Resource`.
 *
 * Queries `ToolRegistry` service `"ideam.linguistics.seme_extractor"` first and falls back to
 * dynamic method/metadata reflection so `ideam_worldgen` has zero compile-time dependency on
 * `ideam_narrative_ai`.
 */
inline void extract_tag_set_seme_masks(
    const godot::Ref<godot::Resource> &p_tag_set,
    uint32_t &r_nuclear_lo32,
    uint32_t &r_peripheral_lo32
) {
    r_nuclear_lo32    = 0u;
    r_peripheral_lo32 = 0u;
    if (p_tag_set.is_null()) {
        return;
    }

    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_LINGUISTICS_SEME_SERVICE_ID))) {
        if (hook->invoke) {
            godot::Dictionary args;
            args["resource"] = p_tag_set;
            const godot::Variant res = hook->invoke(godot::StringName("extract_from_tag_set"), args);
            if (res.get_type() == godot::Variant::DICTIONARY) {
                const godot::Dictionary d = res;
                r_nuclear_lo32    = static_cast<uint32_t>(static_cast<int64_t>(d.get("nuclear_seme_mask_lo32", 0)));
                r_peripheral_lo32 = static_cast<uint32_t>(static_cast<int64_t>(d.get("peripheral_seme_mask_lo32", 0)));
                return;
            }
        }
    }

    godot::Object *obj = p_tag_set.ptr();
    if (obj->has_method("get_nuclear_seme_mask_lo32")) {
        r_nuclear_lo32 = static_cast<uint32_t>(static_cast<int64_t>(obj->call("get_nuclear_seme_mask_lo32")));
    } else if (obj->has_meta("ideam_nuclear_seme_mask")) {
        r_nuclear_lo32 = static_cast<uint32_t>(static_cast<int64_t>(obj->get_meta("ideam_nuclear_seme_mask")));
    }

    if (obj->has_method("get_peripheral_seme_mask_lo32")) {
        r_peripheral_lo32 = static_cast<uint32_t>(static_cast<int64_t>(obj->call("get_peripheral_seme_mask_lo32")));
    } else if (obj->has_meta("ideam_peripheral_seme_mask")) {
        r_peripheral_lo32 = static_cast<uint32_t>(static_cast<int64_t>(obj->get_meta("ideam_peripheral_seme_mask")));
    }
}

/**
 * @brief Extracts low 32-bit nuclear and peripheral seme masks attached to an arbitrary Godot `Object`.
 */
inline void extract_object_seme_masks(
    godot::Object *p_object,
    uint32_t &r_nuclear_lo32,
    uint32_t &r_peripheral_lo32
) {
    r_nuclear_lo32    = 0u;
    r_peripheral_lo32 = 0u;
    if (!p_object) {
        return;
    }

    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_LINGUISTICS_SEME_SERVICE_ID))) {
        if (hook->invoke) {
            godot::Dictionary args;
            args["object"] = godot::Variant(p_object);
            const godot::Variant res = hook->invoke(godot::StringName("extract_from_object"), args);
            if (res.get_type() == godot::Variant::DICTIONARY) {
                const godot::Dictionary d = res;
                r_nuclear_lo32    = static_cast<uint32_t>(static_cast<int64_t>(d.get("nuclear_seme_mask_lo32", 0)));
                r_peripheral_lo32 = static_cast<uint32_t>(static_cast<int64_t>(d.get("peripheral_seme_mask_lo32", 0)));
                return;
            }
        }
    }

    if (p_object->has_meta("ideam_nuclear_seme_mask")) {
        r_nuclear_lo32 = static_cast<uint32_t>(static_cast<int64_t>(p_object->get_meta("ideam_nuclear_seme_mask")));
    }
    if (p_object->has_meta("ideam_peripheral_seme_mask")) {
        r_peripheral_lo32 = static_cast<uint32_t>(static_cast<int64_t>(p_object->get_meta("ideam_peripheral_seme_mask")));
    }
    if (p_object->has_method("get_semantic_tags")) {
        const godot::Variant v = p_object->call("get_semantic_tags");
        if (v.get_type() == godot::Variant::OBJECT) {
            godot::Ref<godot::Resource> res = v;
            if (res.is_valid()) {
                uint32_t nuc = 0u;
                uint32_t per = 0u;
                extract_tag_set_seme_masks(res, nuc, per);
                r_nuclear_lo32    |= nuc;
                r_peripheral_lo32 |= per;
            }
        }
    }
}

} // namespace ideam::godot_ext::procgen::detail

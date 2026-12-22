#include "godot/primitives/response_catalog_resource.h"

#include "core/primitives/response_catalog_core.h"
#include "core/utilities/seed_stream.h"

#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

namespace {

std::string _str_key(const godot::Variant &p_var) {
    const godot::CharString utf8 = godot::String(p_var).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

} // namespace

void ResponseCatalogResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    BIND_ENUM_CONSTANT(ACK_NONE);
    BIND_ENUM_CONSTANT(ACK_YES_AND);
    BIND_ENUM_CONSTANT(ACK_NO_BECAUSE);
    BIND_ENUM_CONSTANT(ACK_DEFLECT);

    BIND_ENUM_CONSTANT(REGISTER_GROUNDED);
    BIND_ENUM_CONSTANT(REGISTER_THEATRICAL);
    BIND_ENUM_CONSTANT(REGISTER_CARTOON);

    ClassDB::bind_method(D_METHOD("set_catalog_name", "name"), &ResponseCatalogResource::set_catalog_name);
    ClassDB::bind_method(D_METHOD("get_catalog_name"), &ResponseCatalogResource::get_catalog_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "catalog_name"), "set_catalog_name", "get_catalog_name");

    ClassDB::bind_method(D_METHOD("set_constraint_matrix", "matrix"), &ResponseCatalogResource::set_constraint_matrix);
    ClassDB::bind_method(D_METHOD("get_constraint_matrix"), &ResponseCatalogResource::get_constraint_matrix);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "constraint_matrix", godot::PROPERTY_HINT_RESOURCE_TYPE, "ConstraintMatrixResource"),
            "set_constraint_matrix",
            "get_constraint_matrix");

    ClassDB::bind_method(D_METHOD("set_category_distribution", "distribution"), &ResponseCatalogResource::set_category_distribution);
    ClassDB::bind_method(D_METHOD("get_category_distribution"), &ResponseCatalogResource::get_category_distribution);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "category_distribution", godot::PROPERTY_HINT_RESOURCE_TYPE, "BudgetDistributionResource"),
            "set_category_distribution",
            "get_category_distribution");

    ClassDB::bind_method(D_METHOD("set_modifier_schema", "schema"), &ResponseCatalogResource::set_modifier_schema);
    ClassDB::bind_method(D_METHOD("get_modifier_schema"), &ResponseCatalogResource::get_modifier_schema);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "modifier_schema", godot::PROPERTY_HINT_RESOURCE_TYPE, "ParametricModifierSchema"),
            "set_modifier_schema",
            "get_modifier_schema");

    ClassDB::bind_method(D_METHOD("set_responses", "responses"), &ResponseCatalogResource::set_responses);
    ClassDB::bind_method(D_METHOD("get_responses"), &ResponseCatalogResource::get_responses);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "responses"), "set_responses", "get_responses");

    ClassDB::bind_method(
            D_METHOD(
                    "add_response",
                    "id",
                    "stimulus_category",
                    "archetype",
                    "acknowledgment_mode",
                    "register_level",
                    "base_weight",
                    "tags",
                    "dial_affinities",
                    "payload",
                    "budget_category"),
            &ResponseCatalogResource::add_response,
            DEFVAL(godot::StringName()),
            DEFVAL(static_cast<int>(ACK_YES_AND)),
            DEFVAL(static_cast<int>(REGISTER_GROUNDED)),
            DEFVAL(1.0f),
            DEFVAL(godot::PackedStringArray()),
            DEFVAL(godot::Dictionary()),
            DEFVAL(godot::Dictionary()),
            DEFVAL(godot::StringName()));

    ClassDB::bind_method(D_METHOD("remove_response", "id"), &ResponseCatalogResource::remove_response);
    ClassDB::bind_method(D_METHOD("clear_responses"), &ResponseCatalogResource::clear_responses);
    ClassDB::bind_method(D_METHOD("get_response_count"), &ResponseCatalogResource::get_response_count);
    ClassDB::bind_method(D_METHOD("get_response_ids"), &ResponseCatalogResource::get_response_ids);

    ClassDB::bind_method(
            D_METHOD(
                    "score_candidates",
                    "stimulus_category",
                    "archetype",
                    "dial_overrides",
                    "matrix_coords",
                    "required_ack_mode",
                    "min_register",
                    "max_register"),
            &ResponseCatalogResource::score_candidates,
            DEFVAL(godot::StringName()),
            DEFVAL(godot::Dictionary()),
            DEFVAL(godot::PackedStringArray()),
            DEFVAL(-1),
            DEFVAL(-1),
            DEFVAL(-1));

    ClassDB::bind_method(
            D_METHOD(
                    "select_response",
                    "stimulus_category",
                    "archetype",
                    "dial_overrides",
                    "seed",
                    "matrix_coords",
                    "required_ack_mode",
                    "min_register",
                    "max_register"),
            &ResponseCatalogResource::select_response,
            DEFVAL(godot::StringName()),
            DEFVAL(godot::Dictionary()),
            DEFVAL(int64_t(0)),
            DEFVAL(godot::PackedStringArray()),
            DEFVAL(-1),
            DEFVAL(-1),
            DEFVAL(-1));

    ClassDB::bind_method(
            D_METHOD(
                    "select_response_id",
                    "stimulus_category",
                    "archetype",
                    "dial_overrides",
                    "seed",
                    "matrix_coords",
                    "required_ack_mode",
                    "min_register",
                    "max_register"),
            &ResponseCatalogResource::select_response_id,
            DEFVAL(godot::StringName()),
            DEFVAL(godot::Dictionary()),
            DEFVAL(int64_t(0)),
            DEFVAL(godot::PackedStringArray()),
            DEFVAL(-1),
            DEFVAL(-1),
            DEFVAL(-1));
}

void ResponseCatalogResource::set_catalog_name(const godot::String &p_name) {
    catalog_name_ = p_name;
    emit_changed();
}

void ResponseCatalogResource::set_constraint_matrix(const godot::Ref<ConstraintMatrixResource> &p_matrix) {
    constraint_matrix_ = p_matrix;
    emit_changed();
}

void ResponseCatalogResource::set_category_distribution(const godot::Ref<BudgetDistributionResource> &p_dist) {
    category_distribution_ = p_dist;
    emit_changed();
}

void ResponseCatalogResource::set_modifier_schema(const godot::Ref<ParametricModifierSchema> &p_schema) {
    modifier_schema_ = p_schema;
    emit_changed();
}

void ResponseCatalogResource::set_responses(const godot::Array &p_responses) {
    responses_ = p_responses;
    emit_changed();
}

void ResponseCatalogResource::add_response(
        const godot::StringName &p_id,
        const godot::StringName &p_stimulus_category,
        const godot::StringName &p_archetype,
        int p_acknowledgment_mode,
        int p_register_level,
        float p_base_weight,
        const godot::PackedStringArray &p_tags,
        const godot::Dictionary &p_dial_affinities,
        const godot::Dictionary &p_payload,
        const godot::StringName &p_budget_category) {
    godot::Dictionary entry;
    entry["id"] = p_id;
    entry["stimulus_category"] = p_stimulus_category;
    entry["archetype"] = p_archetype;
    entry["budget_category"] = p_budget_category;
    entry["acknowledgment_mode"] = std::clamp(p_acknowledgment_mode, 0, 3);
    entry["register_level"] = std::clamp(p_register_level, 0, 2);
    entry["base_weight"] = std::max(0.0f, p_base_weight);
    entry["tags"] = p_tags;
    entry["dial_affinities"] = p_dial_affinities.duplicate(true);
    entry["payload"] = p_payload.duplicate(true);
    entry["enabled"] = true;

    for (int i = 0; i < responses_.size(); ++i) {
        if (responses_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = responses_[i];
        if (godot::StringName(existing.get("id", godot::StringName())) == p_id) {
            responses_[i] = entry;
            emit_changed();
            return;
        }
    }
    responses_.push_back(entry);
    emit_changed();
}

bool ResponseCatalogResource::remove_response(const godot::StringName &p_id) {
    for (int i = 0; i < responses_.size(); ++i) {
        if (responses_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = responses_[i];
        if (godot::StringName(existing.get("id", godot::StringName())) == p_id) {
            responses_.remove_at(i);
            emit_changed();
            return true;
        }
    }
    return false;
}

void ResponseCatalogResource::clear_responses() {
    responses_.clear();
    emit_changed();
}

int ResponseCatalogResource::get_response_count() const {
    return static_cast<int>(responses_.size());
}

godot::PackedStringArray ResponseCatalogResource::get_response_ids() const {
    godot::PackedStringArray out;
    out.resize(responses_.size());
    for (int i = 0; i < responses_.size(); ++i) {
        if (responses_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = responses_[i];
            out.set(i, godot::String(d.get("id", "")));
        }
    }
    return out;
}

godot::Array ResponseCatalogResource::score_candidates(
        const godot::StringName &p_stimulus_category,
        const godot::StringName &p_archetype,
        const godot::Dictionary &p_dial_overrides,
        const godot::PackedStringArray &p_matrix_coords,
        int p_required_ack_mode,
        int p_min_register,
        int p_max_register) const {
    using namespace ideam::core::primitives;

    // 1. Resolve normalized dial map (via ParametricModifierSchema if attached, otherwise direct).
    std::unordered_map<std::string, uint8_t> dial_name_to_idx;
    std::vector<float> normalized_dials;

    if (modifier_schema_.is_valid()) {
        const godot::Dictionary merged = modifier_schema_->merge_overrides(
                modifier_schema_->get_active_values(), p_dial_overrides);
        const godot::PackedStringArray field_names = modifier_schema_->get_field_names();
        const godot::PackedFloat32Array norm_vec = modifier_schema_->get_normalized_dial_vector(merged);
        normalized_dials.reserve(static_cast<size_t>(norm_vec.size()));
        for (int64_t i = 0; i < field_names.size() && i < norm_vec.size(); ++i) {
            const uint8_t idx = static_cast<uint8_t>(std::min<int64_t>(i, 254));
            dial_name_to_idx[_str_key(field_names[i])] = idx;
            normalized_dials.push_back(norm_vec[i]);
        }
    } else {
        const godot::Array keys = p_dial_overrides.keys();
        normalized_dials.reserve(static_cast<size_t>(keys.size()));
        for (int i = 0; i < keys.size() && i < 254; ++i) {
            const godot::Variant v = p_dial_overrides[keys[i]];
            float f = 0.0f;
            if (v.get_type() == godot::Variant::BOOL) {
                f = static_cast<bool>(v) ? 1.0f : 0.0f;
            } else if (v.get_type() == godot::Variant::INT || v.get_type() == godot::Variant::FLOAT) {
                f = std::clamp(static_cast<float>(static_cast<double>(v)), 0.0f, 1.0f);
            } else {
                continue;
            }
            dial_name_to_idx[_str_key(keys[i])] = static_cast<uint8_t>(normalized_dials.size());
            normalized_dials.push_back(f);
        }
    }

    // 2. Cache BudgetDistributionResource normalized weights by category name.
    std::unordered_map<std::string, float> budget_weights;
    if (category_distribution_.is_valid()) {
        const godot::PackedStringArray cat_names = category_distribution_->get_category_names();
        const godot::PackedFloat32Array cat_w = category_distribution_->get_normalized_weights();
        for (int64_t i = 0; i < cat_names.size() && i < cat_w.size(); ++i) {
            budget_weights[_str_key(cat_names[i])] = cat_w[i];
        }
    }

    // 3. Filter and score matching entries.
    struct ScoredEntry {
        godot::Dictionary data;
        float weight = 0.0f;
    };
    std::vector<ScoredEntry> scored;
    scored.reserve(static_cast<size_t>(responses_.size()));

    for (int i = 0; i < responses_.size(); ++i) {
        if (responses_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary entry = responses_[i];
        if (!static_cast<bool>(entry.get("enabled", true))) {
            continue;
        }

        const godot::StringName entry_stim = entry.get("stimulus_category", godot::StringName());
        if (!p_stimulus_category.is_empty() && !entry_stim.is_empty() && entry_stim != p_stimulus_category) {
            continue;
        }

        const godot::StringName entry_arch = entry.get("archetype", godot::StringName());
        if (!p_archetype.is_empty() && !entry_arch.is_empty() && entry_arch != p_archetype) {
            continue;
        }

        const int ack_mode = static_cast<int>(entry.get("acknowledgment_mode", ACK_YES_AND));
        if (p_required_ack_mode >= 0 && ack_mode != p_required_ack_mode) {
            continue;
        }

        const int reg_level = static_cast<int>(entry.get("register_level", REGISTER_GROUNDED));
        if (p_min_register >= 0 && reg_level < p_min_register) {
            continue;
        }
        if (p_max_register >= 0 && reg_level > p_max_register) {
            continue;
        }

        const godot::PackedStringArray tags = entry.get("tags", godot::PackedStringArray());
        if (constraint_matrix_.is_valid() && p_matrix_coords.size() > 0) {
            if (!constraint_matrix_->evaluate_tags(p_matrix_coords, tags)) {
                continue;
            }
        }

        float category_mult = 1.0f;
        const godot::StringName budget_cat = entry.get("budget_category", godot::StringName());
        if (!budget_cat.is_empty() && !budget_weights.empty()) {
            const auto it = budget_weights.find(_str_key(budget_cat));
            if (it != budget_weights.end()) {
                category_mult = it->second;
            }
        }

        ResponseEntryPOD pod;
        pod.base_weight = static_cast<float>(static_cast<double>(entry.get("base_weight", 1.0)));
        pod.acknowledgment_mode = static_cast<uint8_t>(std::clamp(ack_mode, 0, 3));
        pod.register_level = static_cast<uint8_t>(std::clamp(reg_level, 0, 2));
        pod.flags = kResponseEntryFlagActive;

        float extra_dial_factor = 1.0f;
        const godot::Dictionary affinities = entry.get("dial_affinities", godot::Dictionary());
        if (!affinities.is_empty()) {
            const godot::Array aff_keys = affinities.keys();
            size_t slot = 0;
            for (int k = 0; k < aff_keys.size(); ++k) {
                const auto it = dial_name_to_idx.find(_str_key(aff_keys[k]));
                if (it == dial_name_to_idx.end()) {
                    continue;
                }
                const godot::Variant av = affinities[aff_keys[k]];
                float target = 0.5f;
                float gain = 3.0f;
                if (av.get_type() == godot::Variant::VECTOR2) {
                    const godot::Vector2 vec = av;
                    target = std::clamp(vec.x, 0.0f, 1.0f);
                    gain = std::max(0.0f, vec.y);
                } else if (av.get_type() == godot::Variant::FLOAT || av.get_type() == godot::Variant::INT) {
                    target = std::clamp(static_cast<float>(static_cast<double>(av)), 0.0f, 1.0f);
                    gain = 3.0f;
                } else {
                    continue;
                }

                if (slot < 4) {
                    pod.dial_indices[slot] = it->second;
                    pod.dial_targets[slot] = target;
                    pod.dial_gains[slot] = gain;
                    ++slot;
                } else if (gain > 0.0f && static_cast<size_t>(it->second) < normalized_dials.size()) {
                    const float diff = std::clamp(normalized_dials[it->second], 0.0f, 1.0f) - target;
                    extra_dial_factor *= std::exp(-gain * diff * diff);
                }
            }
        }

        const float final_weight = compute_response_modulated_weight(pod, normalized_dials, category_mult) * extra_dial_factor;
        if (final_weight <= 0.0f) {
            continue;
        }

        godot::Dictionary candidate;
        candidate["id"] = entry.get("id", godot::StringName());
        candidate["modulated_weight"] = final_weight;
        candidate["acknowledgment_mode"] = ack_mode;
        candidate["register_level"] = reg_level;
        candidate["tags"] = tags;
        const godot::Dictionary payload = entry.get("payload", godot::Dictionary());
        candidate["payload"] = payload.duplicate(true);
        scored.push_back({candidate, final_weight});
    }

    std::stable_sort(scored.begin(), scored.end(), [](const ScoredEntry &a, const ScoredEntry &b) {
        return a.weight > b.weight;
    });

    godot::Array out;
    for (const ScoredEntry &s : scored) {
        out.push_back(s.data);
    }
    return out;
}

godot::Dictionary ResponseCatalogResource::select_response(
        const godot::StringName &p_stimulus_category,
        const godot::StringName &p_archetype,
        const godot::Dictionary &p_dial_overrides,
        int64_t p_seed,
        const godot::PackedStringArray &p_matrix_coords,
        int p_required_ack_mode,
        int p_min_register,
        int p_max_register) const {
    const godot::Array candidates = score_candidates(
            p_stimulus_category,
            p_archetype,
            p_dial_overrides,
            p_matrix_coords,
            p_required_ack_mode,
            p_min_register,
            p_max_register);
    if (candidates.is_empty()) {
        return godot::Dictionary();
    }

    std::vector<float> weights;
    weights.reserve(static_cast<size_t>(candidates.size()));
    for (int i = 0; i < candidates.size(); ++i) {
        const godot::Dictionary c = candidates[i];
        weights.push_back(static_cast<float>(static_cast<double>(c.get("modulated_weight", 0.0))));
    }

    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    const int32_t chosen = ideam::core::primitives::select_weighted_response_index(weights, rng);
    if (chosen < 0 || chosen >= candidates.size()) {
        return godot::Dictionary();
    }
    return godot::Dictionary(candidates[chosen]);
}

godot::StringName ResponseCatalogResource::select_response_id(
        const godot::StringName &p_stimulus_category,
        const godot::StringName &p_archetype,
        const godot::Dictionary &p_dial_overrides,
        int64_t p_seed,
        const godot::PackedStringArray &p_matrix_coords,
        int p_required_ack_mode,
        int p_min_register,
        int p_max_register) const {
    const godot::Dictionary chosen = select_response(
            p_stimulus_category,
            p_archetype,
            p_dial_overrides,
            p_seed,
            p_matrix_coords,
            p_required_ack_mode,
            p_min_register,
            p_max_register);
    if (chosen.is_empty()) {
        return godot::StringName();
    }
    return godot::StringName(chosen.get("id", godot::StringName()));
}

} // namespace ideam::godot_ext

#include "godot/primitives/palette_budget_resource.h"

#include "core/utilities/hash_and_serialization.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <string>

namespace ideam::godot_ext {

namespace {

std::string _role_to_std(const godot::StringName &p_name) {
    const godot::CharString utf8 = godot::String(p_name).utf8();
    return std::string(utf8.get_data(), static_cast<size_t>(utf8.length()));
}

godot::Dictionary _make_clamp_dict(
        float p_min_sat,
        float p_max_sat,
        float p_min_val,
        float p_max_val,
        float p_hue_shift_limit,
        float p_contrast_scale,
        bool p_bypass_clamp) {
    godot::Dictionary d;
    d["min_saturation"] = std::clamp(std::min(p_min_sat, p_max_sat), 0.0f, 1.0f);
    d["max_saturation"] = std::clamp(std::max(p_min_sat, p_max_sat), 0.0f, 1.0f);
    d["min_value"] = std::max(0.0f, std::min(p_min_val, p_max_val));
    d["max_value"] = std::max(0.0f, std::max(p_min_val, p_max_val));
    d["hue_shift_limit"] = std::clamp(p_hue_shift_limit, 0.0f, 0.5f);
    d["contrast_scale"] = std::max(0.0f, p_contrast_scale);
    d["bypass_clamp"] = p_bypass_clamp;
    return d;
}

ideam::core::primitives::LinearColorPOD _to_pod(const godot::Color &p_c) noexcept {
    return {p_c.r, p_c.g, p_c.b, p_c.a};
}

godot::Color _from_pod(const ideam::core::primitives::LinearColorPOD &p_c) noexcept {
    return godot::Color(p_c.r, p_c.g, p_c.b, p_c.a);
}

} // namespace

PaletteBudgetResource::PaletteBudgetResource() {
    // Keep swatch_distribution_ null by default to avoid ClassDB instantiated-resource warnings.
    // Default "Squint Test" envelopes: tighter backdrop, wider focal, hero bypass enabled.
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)] =
            _make_clamp_dict(0.0f, 0.45f, 0.20f, 0.72f, 0.04f, 0.90f, false);
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_SECONDARY)] =
            _make_clamp_dict(0.0f, 0.65f, 0.15f, 0.85f, 0.06f, 1.00f, false);
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_FOCAL)] =
            _make_clamp_dict(0.05f, 0.90f, 0.12f, 0.95f, 0.08f, 1.08f, false);
    tier_clamps_[static_cast<int>(BudgetDistributionResource::FOCUS_HERO_OUTLIER)] =
            _make_clamp_dict(0.0f, 1.0f, 0.0f, 1.0f, 0.5f, 1.00f, true);
}

void PaletteBudgetResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_palette_name", "name"), &PaletteBudgetResource::set_palette_name);
    ClassDB::bind_method(D_METHOD("get_palette_name"), &PaletteBudgetResource::get_palette_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "palette_name"), "set_palette_name", "get_palette_name");

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &PaletteBudgetResource::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &PaletteBudgetResource::get_undo_redo);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "undo_redo", godot::PROPERTY_HINT_NONE, "", godot::PROPERTY_USAGE_NONE),
            "set_undo_redo",
            "get_undo_redo");

    ClassDB::bind_method(D_METHOD("get_snapshot_state"), &PaletteBudgetResource::get_snapshot_state);
    ClassDB::bind_method(D_METHOD("apply_snapshot_state", "state"), &PaletteBudgetResource::apply_snapshot_state);
    ClassDB::bind_method(
            D_METHOD("begin_undo_transaction", "action_name"),
            &PaletteBudgetResource::begin_undo_transaction,
            DEFVAL(godot::String("Edit Palette Budget")));
    ClassDB::bind_method(D_METHOD("commit_undo_transaction"), &PaletteBudgetResource::commit_undo_transaction);
    ClassDB::bind_method(D_METHOD("cancel_undo_transaction"), &PaletteBudgetResource::cancel_undo_transaction);

    ClassDB::bind_method(D_METHOD("set_swatch_distribution", "distribution"), &PaletteBudgetResource::set_swatch_distribution);
    ClassDB::bind_method(D_METHOD("get_swatch_distribution"), &PaletteBudgetResource::get_swatch_distribution);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "swatch_distribution", godot::PROPERTY_HINT_RESOURCE_TYPE, "BudgetDistributionResource"),
            "set_swatch_distribution",
            "get_swatch_distribution");

    ClassDB::bind_method(D_METHOD("set_swatches", "swatches"), &PaletteBudgetResource::set_swatches);
    ClassDB::bind_method(D_METHOD("get_swatches"), &PaletteBudgetResource::get_swatches);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "swatches"), "set_swatches", "get_swatches");

    ClassDB::bind_method(D_METHOD("set_tier_clamps", "clamps"), &PaletteBudgetResource::set_tier_clamps);
    ClassDB::bind_method(D_METHOD("get_tier_clamps"), &PaletteBudgetResource::get_tier_clamps);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "tier_clamps"), "set_tier_clamps", "get_tier_clamps");

    ClassDB::bind_method(
            D_METHOD("add_swatch", "role", "color", "weight", "focus_tier", "is_accent", "hue_jitter", "val_jitter"),
            &PaletteBudgetResource::add_swatch,
            DEFVAL(1.0f),
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false),
            DEFVAL(0.02f),
            DEFVAL(0.05f));
    ClassDB::bind_method(D_METHOD("remove_swatch", "role"), &PaletteBudgetResource::remove_swatch);
    ClassDB::bind_method(D_METHOD("clear_swatches"), &PaletteBudgetResource::clear_swatches);
    ClassDB::bind_method(D_METHOD("get_swatch_count"), &PaletteBudgetResource::get_swatch_count);
    ClassDB::bind_method(D_METHOD("get_swatch_colors"), &PaletteBudgetResource::get_swatch_colors);
    ClassDB::bind_method(D_METHOD("get_swatch_percentages"), &PaletteBudgetResource::get_swatch_percentages);
    ClassDB::bind_method(D_METHOD("set_swatch_weight_at", "index", "weight"), &PaletteBudgetResource::set_swatch_weight_at);
    ClassDB::bind_method(
            D_METHOD("update_swatch_at", "index", "role", "color", "weight", "focus_tier", "is_accent", "hue_jitter", "val_jitter"),
            &PaletteBudgetResource::update_swatch_at,
            DEFVAL(0.02f),
            DEFVAL(0.05f));
    ClassDB::bind_method(
            D_METHOD("apply_starter_preset", "preset_id"),
            &PaletteBudgetResource::apply_starter_preset,
            DEFVAL(0));

    ClassDB::bind_method(
            D_METHOD("set_tier_clamp", "focus_tier", "min_sat", "max_sat", "min_val", "max_val", "bypass_clamp", "contrast_scale", "hue_shift_limit"),
            &PaletteBudgetResource::set_tier_clamp,
            DEFVAL(false),
            DEFVAL(1.0f),
            DEFVAL(0.08f));
    ClassDB::bind_method(D_METHOD("get_tier_clamp", "focus_tier"), &PaletteBudgetResource::get_tier_clamp);

    ClassDB::bind_method(
            D_METHOD("clamp_color", "color", "focus_tier", "force_bypass"),
            &PaletteBudgetResource::clamp_color,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("clamp_colors", "colors", "focus_tier", "force_bypass"),
            &PaletteBudgetResource::clamp_colors,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false));

    ClassDB::bind_method(
            D_METHOD("sample_color", "seed", "focus_tier", "force_bypass"),
            &PaletteBudgetResource::sample_color,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(false));
    ClassDB::bind_method(
            D_METHOD("sample_color_batch", "count", "seed", "focus_tier", "stratified", "force_bypass"),
            &PaletteBudgetResource::sample_color_batch,
            DEFVAL(static_cast<int>(BudgetDistributionResource::FOCUS_BACKGROUND)),
            DEFVAL(true),
            DEFVAL(false));
}

void PaletteBudgetResource::set_palette_name(const godot::String &p_name) {
    palette_name_ = p_name;
    emit_changed();
}

void PaletteBudgetResource::set_swatch_distribution(const godot::Ref<BudgetDistributionResource> &p_dist) {
    swatch_distribution_ = p_dist;
    emit_changed();
}

void PaletteBudgetResource::set_swatches(const godot::Array &p_swatches) {
    swatches_ = p_swatches;
    emit_changed();
}

void PaletteBudgetResource::set_tier_clamps(const godot::Dictionary &p_clamps) {
    tier_clamps_ = p_clamps;
    emit_changed();
}

void PaletteBudgetResource::set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    if (p_undo_redo.is_valid()) {
        undo_redo_ = p_undo_redo;
    }
}

godot::Ref<IdeamUndoRedo> PaletteBudgetResource::get_undo_redo() const {
    return _resolve_undo_redo();
}

godot::Ref<IdeamUndoRedo> PaletteBudgetResource::_resolve_undo_redo() const {
    if (undo_redo_.is_null()) {
        undo_redo_.instantiate();
    }
#ifdef TOOLS_ENABLED
    if (auto *eng = godot::Engine::get_singleton(); eng && eng->is_editor_hint()) {
        if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service("ideam.editor_undo_redo")) {
            if (auto *ed_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr)) {
                undo_redo_->set_editor_undo_redo(ed_ur);
            }
        }
    }
#endif
    return undo_redo_;
}

bool PaletteBudgetResource::_should_record_undo() const {
    if (applying_undo_redo_ || undo_tx_active_) {
        return false;
    }
    if (undo_redo_.is_valid()) {
        return true;
    }
    auto *eng = godot::Engine::get_singleton();
    return eng != nullptr && eng->is_editor_hint();
}

void PaletteBudgetResource::_commit_mutation(
        const godot::String &p_action_name,
        const godot::Dictionary &p_before,
        godot::UndoRedo::MergeMode p_merge) {
    const godot::Dictionary after = get_snapshot_state();
    godot::Ref<IdeamUndoRedo> ur = _resolve_undo_redo();
    if (ur.is_valid()) {
        ur->create_action(p_action_name, p_merge, nullptr);
        ur->add_do_method(godot::Callable(this, "apply_snapshot_state").bind(after));
        ur->add_undo_method(godot::Callable(this, "apply_snapshot_state").bind(p_before));
        ur->commit_action(false);
    }
    ToolRegistry::get_singleton().mark_external_resource_dirty(godot::Ref<godot::Resource>(this));
}

godot::Dictionary PaletteBudgetResource::get_snapshot_state() const {
    godot::Dictionary d;
    d["palette_name"] = palette_name_;
    d["swatches"]     = swatches_.duplicate(true);
    d["tier_clamps"]  = tier_clamps_.duplicate(true);
    d["categories"]   = swatch_distribution_.is_valid()
            ? swatch_distribution_->get_categories().duplicate(true)
            : godot::Array();
    return d;
}

void PaletteBudgetResource::apply_snapshot_state(const godot::Dictionary &p_state) {
    const bool prev_applying = applying_undo_redo_;
    applying_undo_redo_ = true;
    if (p_state.has("palette_name")) {
        palette_name_ = godot::String(p_state["palette_name"]);
    }
    if (p_state.has("swatches") && p_state["swatches"].get_type() == godot::Variant::ARRAY) {
        swatches_ = godot::Array(p_state["swatches"]).duplicate(true);
    }
    if (p_state.has("tier_clamps") && p_state["tier_clamps"].get_type() == godot::Variant::DICTIONARY) {
        tier_clamps_ = godot::Dictionary(p_state["tier_clamps"]).duplicate(true);
    }
    if (p_state.has("categories") && p_state["categories"].get_type() == godot::Variant::ARRAY) {
        const godot::Array cats = p_state["categories"];
        if (!cats.is_empty() || swatch_distribution_.is_valid()) {
            if (swatch_distribution_.is_null()) {
                swatch_distribution_.instantiate();
                swatch_distribution_->set_distribution_name("Palette Swatch Weights");
            }
            swatch_distribution_->set_categories(cats.duplicate(true));
        }
    }
    applying_undo_redo_ = prev_applying;
    ToolRegistry::get_singleton().mark_external_resource_dirty(godot::Ref<godot::Resource>(this));
    emit_changed();
}

void PaletteBudgetResource::begin_undo_transaction(const godot::String &p_action_name) {
    if (undo_tx_active_) {
        return;
    }
    undo_tx_active_ = true;
    undo_tx_dirty_  = false;
    undo_tx_name_   = p_action_name.is_empty() ? godot::String("Edit Palette Budget") : p_action_name;
    undo_tx_before_ = get_snapshot_state();
}

void PaletteBudgetResource::commit_undo_transaction() {
    if (!undo_tx_active_) {
        return;
    }
    undo_tx_active_ = false;
    const bool was_dirty = undo_tx_dirty_;
    undo_tx_dirty_ = false;
    const godot::Dictionary before = undo_tx_before_;
    const godot::String name = undo_tx_name_;
    undo_tx_before_.clear();
    undo_tx_name_ = godot::String();
    if (!was_dirty) {
        return;
    }
    if (undo_redo_.is_valid() || (godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint())) {
        _commit_mutation(name, before);
    } else {
        ToolRegistry::get_singleton().mark_external_resource_dirty(godot::Ref<godot::Resource>(this));
    }
}

void PaletteBudgetResource::cancel_undo_transaction() {
    if (!undo_tx_active_) {
        return;
    }
    undo_tx_active_ = false;
    const bool was_dirty = undo_tx_dirty_;
    undo_tx_dirty_ = false;
    const godot::Dictionary before = undo_tx_before_;
    undo_tx_before_.clear();
    undo_tx_name_ = godot::String();
    if (was_dirty) {
        apply_snapshot_state(before);
    }
}

void PaletteBudgetResource::add_swatch(
        const godot::StringName &p_role,
        const godot::Color &p_color,
        float p_weight,
        int p_focus_tier,
        bool p_is_accent,
        float p_hue_jitter,
        float p_val_jitter) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();

    const int clamped_tier = std::clamp(p_focus_tier, 0, 3);
    godot::Dictionary entry;
    entry["role"] = p_role;
    entry["color"] = p_color;
    entry["focus_tier"] = clamped_tier;
    entry["is_accent"] = p_is_accent;
    entry["hue_jitter"] = std::max(0.0f, p_hue_jitter);
    entry["val_jitter"] = std::max(0.0f, p_val_jitter);

    bool updated = false;
    for (int i = 0; i < swatches_.size(); ++i) {
        if (swatches_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = swatches_[i];
        if (godot::StringName(existing.get("role", godot::StringName())) == p_role) {
            swatches_[i] = entry;
            updated = true;
            break;
        }
    }
    if (!updated) {
        swatches_.push_back(entry);
    }

    if (swatch_distribution_.is_null()) {
        swatch_distribution_.instantiate();
        swatch_distribution_->set_distribution_name("Palette Swatch Weights");
    }
    godot::PackedStringArray tags;
    if (p_is_accent) {
        tags.push_back("accent");
    }
    swatch_distribution_->add_category(p_role, std::max(0.0f, p_weight), clamped_tier, tags);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Add Palette Swatch", before);
}

bool PaletteBudgetResource::remove_swatch(const godot::StringName &p_role) {
    for (int i = 0; i < swatches_.size(); ++i) {
        if (swatches_[i].get_type() != godot::Variant::DICTIONARY) {
            continue;
        }
        const godot::Dictionary existing = swatches_[i];
        if (godot::StringName(existing.get("role", godot::StringName())) == p_role) {
            const bool rec = _should_record_undo();
            const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
            swatches_.remove_at(i);
            if (swatch_distribution_.is_valid()) {
                swatch_distribution_->remove_category(p_role);
            }
            emit_changed();
            if (undo_tx_active_) undo_tx_dirty_ = true;
            else if (rec) _commit_mutation("Remove Palette Swatch", before);
            return true;
        }
    }
    return false;
}

void PaletteBudgetResource::clear_swatches() {
    if (swatches_.is_empty()) {
        return;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    swatches_.clear();
    if (swatch_distribution_.is_valid()) {
        swatch_distribution_->clear_categories();
    }
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Clear Palette Swatches", before);
}

int PaletteBudgetResource::get_swatch_count() const {
    return static_cast<int>(swatches_.size());
}

godot::PackedColorArray PaletteBudgetResource::get_swatch_colors() const {
    godot::PackedColorArray out;
    out.resize(swatches_.size());
    for (int i = 0; i < swatches_.size(); ++i) {
        if (swatches_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = swatches_[i];
            out.set(i, godot::Color(d.get("color", godot::Color(0.5f, 0.5f, 0.5f, 1.0f))));
        }
    }
    return out;
}

godot::PackedFloat32Array PaletteBudgetResource::get_swatch_percentages() const {
    const int64_t count = swatches_.size();
    godot::PackedFloat32Array out;
    if (count <= 0) {
        return out;
    }
    if (swatch_distribution_.is_valid() && swatch_distribution_->get_category_count() == static_cast<int>(count)) {
        const godot::PackedFloat32Array pcts = swatch_distribution_->get_normalized_percentages();
        if (pcts.size() == count) {
            return pcts;
        }
    }
    out.resize(count);
    const float share = 100.0f / static_cast<float>(count);
    for (int64_t i = 0; i < count; ++i) {
        out.set(i, share);
    }
    return out;
}

bool PaletteBudgetResource::set_swatch_weight_at(int p_index, float p_weight) {
    if (p_index < 0 || p_index >= swatches_.size()) {
        return false;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const float w = std::max(0.001f, p_weight);
    if (swatch_distribution_.is_null()) {
        swatch_distribution_.instantiate();
        swatch_distribution_->set_distribution_name("Palette Swatch Weights");
    }
    if (swatch_distribution_->get_category_count() != static_cast<int>(swatches_.size())) {
        // Rebuild distribution categories to match swatch order exactly.
        swatch_distribution_->clear_categories();
        for (int i = 0; i < swatches_.size(); ++i) {
            if (swatches_[i].get_type() != godot::Variant::DICTIONARY) continue;
            const godot::Dictionary d = swatches_[i];
            const godot::StringName role = d.get("role", godot::StringName("Swatch"));
            const int tier = std::clamp<int>(static_cast<int>(d.get("focus_tier", 0)), 0, 3);
            godot::PackedStringArray tags;
            if (static_cast<bool>(d.get("is_accent", false))) {
                tags.push_back("accent");
            }
            swatch_distribution_->add_category(role, (i == p_index) ? w : 1.0f, tier, tags);
        }
        emit_changed();
        if (undo_tx_active_) undo_tx_dirty_ = true;
        else if (rec) _commit_mutation("Adjust Palette Weight", before, godot::UndoRedo::MERGE_ENDS);
        return true;
    }

    godot::Array cats = swatch_distribution_->get_categories();
    if (p_index >= cats.size() || cats[p_index].get_type() != godot::Variant::DICTIONARY) {
        return false;
    }
    godot::Dictionary c = cats[p_index];
    c["weight"] = w;
    cats[p_index] = c;
    swatch_distribution_->set_categories(cats);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Adjust Palette Weight", before, godot::UndoRedo::MERGE_ENDS);
    return true;
}

bool PaletteBudgetResource::update_swatch_at(
        int p_index,
        const godot::StringName &p_role,
        const godot::Color &p_color,
        float p_weight,
        int p_focus_tier,
        bool p_is_accent,
        float p_hue_jitter,
        float p_val_jitter) {
    if (p_index < 0 || p_index >= swatches_.size()) {
        return false;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const int clamped_tier = std::clamp(p_focus_tier, 0, 3);
    const float w = std::max(0.001f, p_weight);

    godot::Dictionary entry;
    entry["role"] = p_role;
    entry["color"] = p_color;
    entry["focus_tier"] = clamped_tier;
    entry["is_accent"] = p_is_accent;
    entry["hue_jitter"] = std::max(0.0f, p_hue_jitter);
    entry["val_jitter"] = std::max(0.0f, p_val_jitter);
    swatches_[p_index] = entry;

    if (swatch_distribution_.is_null()) {
        swatch_distribution_.instantiate();
        swatch_distribution_->set_distribution_name("Palette Swatch Weights");
    }
    godot::Array cats = swatch_distribution_->get_categories();
    if (cats.size() == swatches_.size() && cats[p_index].get_type() == godot::Variant::DICTIONARY) {
        godot::Dictionary c = cats[p_index];
        c["name"] = p_role;
        c["weight"] = w;
        c["focus_tier"] = clamped_tier;
        godot::PackedStringArray tags;
        if (p_is_accent) {
            tags.push_back("accent");
        }
        c["tags"] = tags;
        cats[p_index] = c;
        swatch_distribution_->set_categories(cats);
    } else {
        swatch_distribution_->clear_categories();
        for (int i = 0; i < swatches_.size(); ++i) {
            if (swatches_[i].get_type() != godot::Variant::DICTIONARY) continue;
            const godot::Dictionary d = swatches_[i];
            const godot::StringName role = d.get("role", godot::StringName("Swatch"));
            const int tier = std::clamp<int>(static_cast<int>(d.get("focus_tier", 0)), 0, 3);
            godot::PackedStringArray tags;
            if (static_cast<bool>(d.get("is_accent", false))) {
                tags.push_back("accent");
            }
            swatch_distribution_->add_category(role, (i == p_index) ? w : 1.0f, tier, tags);
        }
    }
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Edit Palette Swatch", before, godot::UndoRedo::MERGE_ENDS);
    return true;
}

void PaletteBudgetResource::apply_starter_preset(int p_preset_id) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const bool prev_applying = applying_undo_redo_;
    applying_undo_redo_ = true;

    swatches_.clear();
    if (swatch_distribution_.is_null()) {
        swatch_distribution_.instantiate();
        swatch_distribution_->set_distribution_name("Palette Swatch Weights");
    }
    swatch_distribution_->clear_categories();

    switch (p_preset_id) {
        case 1: // Alchemist Workshop
            palette_name_ = "Alchemist Workshop";
            add_swatch("Oak", godot::Color(0.36f, 0.25f, 0.17f, 1.0f), 55.0f, BudgetDistributionResource::FOCUS_BACKGROUND, false, 0.02f, 0.05f);
            add_swatch("Pewter", godot::Color(0.42f, 0.45f, 0.49f, 1.0f), 25.0f, BudgetDistributionResource::FOCUS_SECONDARY, false, 0.01f, 0.04f);
            add_swatch("Emerald", godot::Color(0.18f, 0.72f, 0.46f, 1.0f), 12.0f, BudgetDistributionResource::FOCUS_FOCAL, true, 0.03f, 0.06f);
            add_swatch("Gold", godot::Color(0.95f, 0.74f, 0.22f, 1.0f), 8.0f, BudgetDistributionResource::FOCUS_HERO_OUTLIER, true, 0.02f, 0.04f);
            set_tier_clamp(0, 0.05f, 0.48f, 0.16f, 0.65f, false, 0.92f, 0.04f);
            set_tier_clamp(1, 0.05f, 0.60f, 0.18f, 0.80f, false, 1.00f, 0.06f);
            set_tier_clamp(2, 0.15f, 0.92f, 0.20f, 0.95f, false, 1.10f, 0.08f);
            set_tier_clamp(3, 0.0f, 1.0f, 0.0f, 1.0f, true, 1.00f, 0.50f);
            break;
        case 2: // Pastel Storybook
            palette_name_ = "Pastel Storybook";
            add_swatch("Linen", godot::Color(0.91f, 0.87f, 0.79f, 1.0f), 50.0f, BudgetDistributionResource::FOCUS_BACKGROUND, false, 0.02f, 0.03f);
            add_swatch("Sage", godot::Color(0.57f, 0.71f, 0.59f, 1.0f), 25.0f, BudgetDistributionResource::FOCUS_SECONDARY, false, 0.03f, 0.04f);
            add_swatch("Terracotta", godot::Color(0.84f, 0.49f, 0.39f, 1.0f), 15.0f, BudgetDistributionResource::FOCUS_FOCAL, true, 0.03f, 0.05f);
            add_swatch("Cobalt", godot::Color(0.28f, 0.48f, 0.82f, 1.0f), 10.0f, BudgetDistributionResource::FOCUS_HERO_OUTLIER, true, 0.02f, 0.05f);
            set_tier_clamp(0, 0.02f, 0.35f, 0.45f, 0.92f, false, 0.88f, 0.04f);
            set_tier_clamp(1, 0.05f, 0.52f, 0.35f, 0.90f, false, 0.95f, 0.06f);
            set_tier_clamp(2, 0.15f, 0.72f, 0.30f, 0.95f, false, 1.02f, 0.08f);
            set_tier_clamp(3, 0.0f, 1.0f, 0.0f, 1.0f, true, 1.00f, 0.50f);
            break;
        case 3: // High-Contrast Noir
            palette_name_ = "High-Contrast Noir";
            add_swatch("Charcoal", godot::Color(0.14f, 0.15f, 0.18f, 1.0f), 60.0f, BudgetDistributionResource::FOCUS_BACKGROUND, false, 0.01f, 0.03f);
            add_swatch("Indigo", godot::Color(0.22f, 0.24f, 0.42f, 1.0f), 22.0f, BudgetDistributionResource::FOCUS_SECONDARY, false, 0.02f, 0.04f);
            add_swatch("Cyan", godot::Color(0.12f, 0.86f, 0.95f, 1.0f), 10.0f, BudgetDistributionResource::FOCUS_FOCAL, true, 0.02f, 0.04f);
            add_swatch("Magenta", godot::Color(0.96f, 0.20f, 0.62f, 1.0f), 8.0f, BudgetDistributionResource::FOCUS_HERO_OUTLIER, true, 0.02f, 0.04f);
            set_tier_clamp(0, 0.0f, 0.30f, 0.08f, 0.42f, false, 1.10f, 0.03f);
            set_tier_clamp(1, 0.05f, 0.55f, 0.12f, 0.60f, false, 1.15f, 0.05f);
            set_tier_clamp(2, 0.25f, 1.00f, 0.45f, 1.00f, false, 1.20f, 0.06f);
            set_tier_clamp(3, 0.0f, 1.0f, 0.0f, 1.0f, true, 1.00f, 0.50f);
            break;
        default: // 0: 70/20/10 Studio
            palette_name_ = "70/20/10 Studio";
            add_swatch("Stone", godot::Color(0.68f, 0.65f, 0.60f, 1.0f), 70.0f, BudgetDistributionResource::FOCUS_BACKGROUND, false, 0.02f, 0.04f);
            add_swatch("Slate", godot::Color(0.36f, 0.44f, 0.52f, 1.0f), 20.0f, BudgetDistributionResource::FOCUS_SECONDARY, false, 0.02f, 0.05f);
            add_swatch("Ember", godot::Color(0.92f, 0.42f, 0.22f, 1.0f), 10.0f, BudgetDistributionResource::FOCUS_FOCAL, true, 0.02f, 0.05f);
            set_tier_clamp(0, 0.0f, 0.45f, 0.20f, 0.72f, false, 0.90f, 0.04f);
            set_tier_clamp(1, 0.0f, 0.65f, 0.15f, 0.85f, false, 1.00f, 0.06f);
            set_tier_clamp(2, 0.05f, 0.90f, 0.12f, 0.95f, false, 1.08f, 0.08f);
            set_tier_clamp(3, 0.0f, 1.0f, 0.0f, 1.0f, true, 1.00f, 0.50f);
            break;
    }
    applying_undo_redo_ = prev_applying;
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Apply Palette Preset", before);
}

void PaletteBudgetResource::set_tier_clamp(
        int p_focus_tier,
        float p_min_sat,
        float p_max_sat,
        float p_min_val,
        float p_max_val,
        bool p_bypass_clamp,
        float p_contrast_scale,
        float p_hue_shift_limit) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const int tier = std::clamp(p_focus_tier, 0, 3);
    tier_clamps_[tier] = _make_clamp_dict(
            p_min_sat, p_max_sat, p_min_val, p_max_val, p_hue_shift_limit, p_contrast_scale, p_bypass_clamp);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Edit Palette Tier Clamp", before, godot::UndoRedo::MERGE_ENDS);
}

godot::Dictionary PaletteBudgetResource::get_tier_clamp(int p_focus_tier) const {
    const int tier = std::clamp(p_focus_tier, 0, 3);
    if (tier_clamps_.has(tier)) {
        const godot::Dictionary d = tier_clamps_[tier];
        return d.duplicate(true);
    }
    return _make_clamp_dict(0.0f, 1.0f, 0.0f, 1.0f, 0.08f, 1.0f, tier == BudgetDistributionResource::FOCUS_HERO_OUTLIER);
}

ideam::core::primitives::PaletteTierClampPOD PaletteBudgetResource::get_tier_clamp_pod(uint8_t p_tier) const {
    using namespace ideam::core::primitives;
    PaletteTierClampPOD pod;
    const int clamped_tier = std::clamp<int>(p_tier, 0, 3);
    pod.focus_tier = static_cast<uint8_t>(clamped_tier);

    if (tier_clamps_.has(clamped_tier)) {
        const godot::Dictionary d = tier_clamps_[clamped_tier];
        pod.min_saturation = static_cast<float>(static_cast<double>(d.get("min_saturation", 0.0)));
        pod.max_saturation = static_cast<float>(static_cast<double>(d.get("max_saturation", 1.0)));
        pod.min_value = static_cast<float>(static_cast<double>(d.get("min_value", 0.0)));
        pod.max_value = static_cast<float>(static_cast<double>(d.get("max_value", 1.0)));
        pod.hue_shift_limit = static_cast<float>(static_cast<double>(d.get("hue_shift_limit", 0.08)));
        pod.contrast_scale = static_cast<float>(static_cast<double>(d.get("contrast_scale", 1.0)));
        pod.bypass_clamp = static_cast<bool>(d.get("bypass_clamp", false)) ? 1u : 0u;
    } else if (clamped_tier == BudgetDistributionResource::FOCUS_HERO_OUTLIER) {
        pod.bypass_clamp = 1u;
    }
    return pod;
}

std::vector<ideam::core::primitives::PaletteSwatchPOD> PaletteBudgetResource::compile_swatch_pods() const {
    using namespace ideam::core::primitives;
    std::vector<PaletteSwatchPOD> pods;
    pods.reserve(static_cast<size_t>(swatches_.size()));
    for (int i = 0; i < swatches_.size(); ++i) {
        PaletteSwatchPOD pod;
        if (swatches_[i].get_type() == godot::Variant::DICTIONARY) {
            const godot::Dictionary d = swatches_[i];
            const godot::StringName role = d.get("role", godot::StringName());
            pod.role_hash = ideam::core::hash_fnv1a_32(_role_to_std(role));
            pod.color = _to_pod(godot::Color(d.get("color", godot::Color(0.5f, 0.5f, 0.5f, 1.0f))));
            pod.focus_tier = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(d.get("focus_tier", 0)), 0, 3));
            pod.is_accent = static_cast<bool>(d.get("is_accent", false)) ? 1u : 0u;
            pod.hue_jitter = static_cast<float>(static_cast<double>(d.get("hue_jitter", 0.02)));
            pod.val_jitter = static_cast<float>(static_cast<double>(d.get("val_jitter", 0.05)));
        }
        pods.push_back(pod);
    }
    return pods;
}

godot::Color PaletteBudgetResource::clamp_color(
        const godot::Color &p_color,
        int p_focus_tier,
        bool p_force_bypass) const {
    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    return _from_pod(ideam::core::primitives::clamp_color(_to_pod(p_color), clamp_pod, p_force_bypass));
}

godot::PackedColorArray PaletteBudgetResource::clamp_colors(
        const godot::PackedColorArray &p_colors,
        int p_focus_tier,
        bool p_force_bypass) const {
    const int64_t count = p_colors.size();
    godot::PackedColorArray out;
    out.resize(count);
    if (count == 0) {
        return out;
    }

    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    std::vector<ideam::core::primitives::LinearColorPOD> buf(static_cast<size_t>(count));
    for (int64_t i = 0; i < count; ++i) {
        buf[static_cast<size_t>(i)] = _to_pod(p_colors[i]);
    }
    ideam::core::primitives::clamp_color_batch(buf, clamp_pod, p_force_bypass);
    for (int64_t i = 0; i < count; ++i) {
        out.set(i, _from_pod(buf[static_cast<size_t>(i)]));
    }
    return out;
}

godot::Color PaletteBudgetResource::sample_color(
        int64_t p_seed,
        int p_focus_tier,
        bool p_force_bypass) const {
    const auto swatch_pods = compile_swatch_pods();
    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    if (swatch_pods.empty()) {
        return godot::Color(0.5f, 0.5f, 0.5f, 1.0f);
    }

    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    int32_t idx = -1;
    if (swatch_distribution_.is_valid() && swatch_distribution_->get_category_count() == static_cast<int>(swatch_pods.size())) {
        const auto dist_pods = swatch_distribution_->compile_pods();
        idx = ideam::core::primitives::sample_weighted_index(dist_pods, rng);
    }
    if (idx < 0 || static_cast<size_t>(idx) >= swatch_pods.size()) {
        idx = static_cast<int32_t>(rng.next_range_u32(static_cast<uint32_t>(swatch_pods.size())));
    }

    return _from_pod(ideam::core::primitives::sample_swatch_color(swatch_pods[static_cast<size_t>(idx)], clamp_pod, rng, p_force_bypass));
}

godot::PackedColorArray PaletteBudgetResource::sample_color_batch(
        int p_count,
        int64_t p_seed,
        int p_focus_tier,
        bool p_stratified,
        bool p_force_bypass) const {
    godot::PackedColorArray out;
    if (p_count <= 0) {
        return out;
    }

    const auto swatch_pods = compile_swatch_pods();
    if (swatch_pods.empty()) {
        return out;
    }

    const auto clamp_pod = get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 3)));
    ideam::core::SeedStreamPOD rng(static_cast<uint64_t>(p_seed));
    out.resize(p_count);

    std::vector<int32_t> indices(static_cast<size_t>(p_count), 0);
    if (p_stratified && swatch_distribution_.is_valid() &&
        swatch_distribution_->get_category_count() == static_cast<int>(swatch_pods.size())) {
        const auto dist_pods = swatch_distribution_->compile_pods();
        std::vector<uint32_t> scratch(dist_pods.size(), 0u);
        ideam::core::primitives::fill_stratified_batch(dist_pods, scratch, indices, static_cast<uint64_t>(p_seed), true);
    } else if (swatch_distribution_.is_valid() &&
               swatch_distribution_->get_category_count() == static_cast<int>(swatch_pods.size())) {
        const auto dist_pods = swatch_distribution_->compile_pods();
        for (int i = 0; i < p_count; ++i) {
            const int32_t picked = ideam::core::primitives::sample_weighted_index(dist_pods, rng);
            indices[static_cast<size_t>(i)] = (picked >= 0) ? picked : 0;
        }
    } else {
        for (int i = 0; i < p_count; ++i) {
            indices[static_cast<size_t>(i)] = static_cast<int32_t>(rng.next_range_u32(static_cast<uint32_t>(swatch_pods.size())));
        }
    }

    for (int i = 0; i < p_count; ++i) {
        const int32_t idx = std::clamp<int32_t>(indices[static_cast<size_t>(i)], 0, static_cast<int32_t>(swatch_pods.size()) - 1);
        out.set(i, _from_pod(ideam::core::primitives::sample_swatch_color(swatch_pods[static_cast<size_t>(idx)], clamp_pod, rng, p_force_bypass)));
    }
    return out;
}

} // namespace ideam::godot_ext
